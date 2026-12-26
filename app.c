/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (MONSUN) */
/* SPIRALED (after MONSUN): Bedienung, Seiten, Presets, Sequencer-Editor, Bildschirm. Teil des Unity-Builds (device/unity.c,
 * host/plat_host.c), nach der Plattform: gfx.c und announce.c sind sichtbar. Der Klang ist dsp/spiral_core.c.
 *
 * Bedienung (wie das Panel des Typhon, auf die Knöpfe des FM-1 verteilt)
 *   K1..K4     die vier Regler der Seite
 *   HOME       CHARACTER (the filter's knobs), SPIRAL (BLEND, JUICE, SPIN, WARP), SPIRAL 2 (DETUNE, BALANCE, SUB, NOISE),
 *              SPIRAL 3 (SHAPE, WIDTH, RING, SYNC)
 *   SEL        FILTER: CUTOFF, RESON, EG LEVEL, HP CUT
 *   ENV        FILTER EG (A D S R), nochmal: AMP EG
 *   LFO        LFO1 (were M1..M3), LFO1 ZIELE (+ STEP RATE), LFO2, LFO2 ZIELE, LFO3, LFO3 ZIELE (nacheinander)
 *   EDIT       SET: GLIDE, VCO LVL, VCF TRACK, VCF FFM; nochmal: VCA LVL, LEGATO, GLIDE MODE, HP RES
 *   FX         DIRT, MOD, TIME (were FX1..FX3), FX MORE (nacheinander)
 *   GLO        TEMPO, VEL>CUT, VEL>VCA, DELAY SYNC; nochmal: die globalen Einstellungen
 *   SELECT     CUTOFF (immer)         ALGORITHM   (FX pages)     PRESET   die 16 Plätze
 *   PLAY       FREEZE (short: while held; 0.5 s: latched)   SEQ   TAP TEMPO   REC   1 s halten: das Werks-Preset
 *   SAVE       speichern: PRESET wählt den Platz, SAVE nochmal speichert
 *   OCT- OCT+  die Oktave der Tasten
 *   Tasten     spielen (mit Anschlag)   (SPIRAL: no sequencer; ARP is HOLD) */
#include <stddef.h>
#include "fastmath.h"
#include "spiral_core.h"

#define SR 44100.0f

static mn_engine eng;
static mn_patch edit;                    /* der Klang in Arbeit (den die Engine spielt) */

/* ------------------------------------------------------------ Speicher --- */
#define SET_MAGIC 0x52525053u            /* "SPRR" (D LVL: 35 destinations) */
#define SET_MAGIC_O 0x4F525053u          /* "SPRO" (SPIRAL 3: 4 more knobs, 34 destinations) */
#define SET_MAGIC_D 0x44525053u          /* "SPRD" (FOLLOW: the sound in the settings with 5 modes); "SPRC" (SPIRAL: not MONSUN's settings; SPRB before the octave range -4..+4,
                                         * SPRA before the FX ORDER) */
#define SET_MAGIC_C 0x43525053u          /* "SPRC": its sound with 4 modes; loaded, moved to the 5-mode list */
#define SET_MAGIC_B 0x42525053u          /* "SPRB": oct 0..6 (3 = none); loaded, its octave moved up one to match */
#define OCT_MID 4                        /* SPIRALED: set.oct 0..8, 4 = no shift (-4 .. +4; was 0..6, 3) */
#define BANK_MAGIC 0x51525053u           /* "SPRQ" (D LVL: 35 destinations) */
#define BANK_MAGIC_P 0x50525053u         /* "SPRP" (SPIRAL 3: 4 more knobs, 34 destinations) */
#define BANK_MAGIC_N 0x4E525053u         /* "SPRN" (FOLLOW: 5 modulator modes; was SPRM) */
#define BANK_MAGIC_M 0x4D525053u         /* "SPRM": 4 modes; loaded, the modes moved to the 5-mode list */
#define NSLOTS 16
typedef struct {
    uint32_t magic;
    uint8_t slot, edited, oct, bend, mch, touch, rsv[2];
    mn_patch edit;
} settings_t;
typedef struct {
    uint32_t magic;
    mn_patch p[8];
} bank_t;
_Static_assert(sizeof(settings_t) <= PLAT_STORE_MAX, "die Einstellungen passen nicht in ein Speicherobjekt");
_Static_assert(sizeof(bank_t) <= PLAT_STORE_MAX, "eine Bank passt nicht in ein Speicherobjekt");
static settings_t set;
static bank_t bank[2];
static uint8_t set_dirty;
static uint32_t dirty_at;
#define QUIET_LEVEL 0.0005f              /* SPIRALED: -66 dB: under this the output counts as quiet */
#define QUIET_FRAMES 44100u              /* ... and this long (1 s) before the settings may be saved */
static volatile uint32_t quiet_n;        /* the frames it has been quiet (app_render) */

static int patch_ok(const mn_patch *p)
{
    int i, m;
    for (i = 0; i < MN_NP; i++)
        if (p->p[i] > 127u)
            return 0;
    for (m = 0; m < MN_NSRC; m++)
        for (i = 0; i < MN_NDEST; i++)
            if (p->lvl[m][i] > 127u)
                return 0;
    return p->bpm >= 30u && p->bpm <= 300u && p->name[MN_NAMELEN - 1] == 0;
}

/* SPIRALED: sounds saved by earlier builds are brought up to date when they load; what is new gets its default, all else
 * stays as it was. Two older layouts, each: name, tempo, the knobs, the levels (5 sources), the steps:
 *   form 1, before SPIRAL 3:  105 knobs, 30 destinations (without SHAPE WIDTH RING SYNC, D LVL)
 *   form 2, SPIRAL 3:         109 knobs, 34 destinations (without D LVL)
 * A new destination goes into both lines of old_dest */
typedef struct { uint8_t np, nd; uint16_t patch, settings, bank; } old_form;
static const old_form OLD[2] = {{105, 30, 314, 328, 2516}, {109, 34, 338, 352, 2708}};
_Static_assert(MN_NP == 109 && MN_NDEST == 35 && sizeof(mn_patch) == 342, "another layout: a new form in OLD, new magics");
_Static_assert(offsetof(mn_patch, p) == MN_NAMELEN + 2, "the knobs come right after the name and the tempo");

static int old_dest(int form, int i)     /* where a destination of that form is now */
{
    if (!form && i >= D_SHAPE)
        i += 4;
    return i < D_X1L ? i : i + 1;
}

static void patch_up(void *to, const void *from, int form)   /* (to and from may overlap) */
{
    uint8_t o[338];
    const old_form *w = &OLD[form];
    const uint8_t *lv = o + MN_NAMELEN + 2 + w->np;
    mn_patch n;
    int m, i;
    memcpy(o, from, w->patch);
    mn_patch_init(&n);
    memcpy(&n, o, (uint32_t)MN_NAMELEN + 2u + w->np);
    for (m = 0; m < MN_NSRC; m++)
        for (i = 0; i < w->nd; i++)
            n.lvl[m][old_dest(form, i)] = lv[m * w->nd + i];
    memcpy(n.mstep, lv + MN_NSRC * w->nd, sizeof n.mstep);
    memcpy(to, &n, sizeof n);
}

static mn_patch *slot_patch(int s) { return &bank[s >= 8].p[s & 7]; }

static void modes_up(mn_patch *p)        /* SPIRALED: a sound saved with 4 modes (LFO ENV RANDOM STEP) -> 5 (+ FOLLOW) */
{
    int m;
    for (m = 0; m < 3; m++) {
        uint8_t *v = &p->p[P_MOD(m) + MO_MODE];
        int i = (*v * 3 + 63) / 127;
        *v = (uint8_t)mn_list_value(P_MOD(m) + MO_MODE, i > 3 ? 3 : i);
    }
}

static void bank_load(int b)
{
    int i, got = plat_store_load(OBJ_BANK_A + (uint32_t)b, &bank[b], sizeof bank[b]), ok;
    uint32_t was = bank[b].magic;
    int form = was == BANK_MAGIC_P ? 1 : was == BANK_MAGIC_N || was == BANK_MAGIC_M ? 0 : -1;
    if (form >= 0 && got == (int)OLD[form].bank) {   /* SPIRALED: from an earlier build */
        for (i = 7; i >= 0; i--)         /* from the last: the new sounds are longer */
            patch_up(&bank[b].p[i], (const uint8_t *)bank[b].p + (uint32_t)i * OLD[form].patch, form);
        bank[b].magic = BANK_MAGIC;
        got = (int)sizeof bank[b];
    }
    ok = got == (int)sizeof bank[b] && bank[b].magic == BANK_MAGIC;
    for (i = 0; ok && i < 8; i++)
        ok = patch_ok(&bank[b].p[i]);
    if (ok && was == BANK_MAGIC_M)       /* SPIRALED: saved before FOLLOW */
        for (i = 0; i < 8; i++)
            modes_up(&bank[b].p[i]);
    if (!ok) {                           /* noch nichts gespeichert: die Werks-Presets */
        bank[b].magic = BANK_MAGIC;
        for (i = 0; i < 8; i++)
            mn_preset(&bank[b].p[i], b * 8 + i);
    }
}

static void dirty(void)
{
    set_dirty = 1;
    dirty_at = plat_ms();
}

static void edited(void)                 /* der Klang wurde geändert (noch nicht gespeichert) */
{
    set.edited = 1;
    mn_changed(&eng);
    dirty();
}


static void settings_load(void)
{
    int got = plat_store_load(OBJ_SETTINGS, &set, sizeof set);
    int form = set.magic == SET_MAGIC_O ? 1 : set.magic == SET_MAGIC_B || set.magic == SET_MAGIC_C || set.magic == SET_MAGIC_D ? 0 : -1;
    if (form >= 0 && got == (int)OLD[form].settings) {   /* SPIRALED: from an earlier build */
        patch_up(&set.edit, &set.edit, form);
        got = (int)sizeof set;
    }
    if (got == (int)sizeof set && (set.magic == SET_MAGIC_D || set.magic == SET_MAGIC_O))
        set.magic = SET_MAGIC;
    if (got == (int)sizeof set && set.magic == SET_MAGIC_B && set.oct <= 6u) {   /* SPIRALED: settings from before */
        set.oct++;
        set.magic = SET_MAGIC_C;
    }
    if (got == (int)sizeof set && set.magic == SET_MAGIC_C) {   /* SPIRALED: from before FOLLOW */
        modes_up(&set.edit);
        set.magic = SET_MAGIC;
    }
    if (got != (int)sizeof set || set.magic != SET_MAGIC
        || set.slot >= NSLOTS || !patch_ok(&set.edit) || set.oct > 2u * OCT_MID || set.bend < 1u || set.bend > 12u
        || set.mch > 16u) {
        memset(&set, 0, sizeof set);
        set.magic = SET_MAGIC;
        set.oct = OCT_MID;               /* keine Verschiebung */
        set.bend = 2;
        set.touch = 1;
        set.edit = *slot_patch(0);
    }
    edit = set.edit;
}

static uint8_t bk_hold;                  /* SPIRALED: a backup is streaming: no saving meanwhile */

static void settings_save(void)
{
    if (bk_hold)
        return;
    set.magic = SET_MAGIC;
    set.edit = edit;
    if (plat_store_save(OBJ_SETTINGS, &set, sizeof set) == 0)
        set_dirty = 0;
}

/* ---------------------------------------------- an die Engine (aus der Hauptschleife) --- */
/* die Ereignisse gehen in einen Ring, den der Audio-Interrupt leert; MIDI schreibt im Interrupt hinein, darum
 * hier mit gesperrten Interrupts */
static void e_on(int note, int vel)
{
    uint32_t f = plat_lock();
    mn_note_on(&eng, note, vel);
    plat_unlock(f);
}
static void e_off(int note)
{
    uint32_t f = plat_lock();
    mn_note_off(&eng, note);
    plat_unlock(f);
}
static void e_alloff(void)
{
    uint32_t f = plat_lock();
    mn_all_off(&eng);
    plat_unlock(f);
}
/* ------------------------------------------------------------------ Seiten --- */
enum { PG_MAIN, PG_FILTER, PG_FENV, PG_AENV, PG_M1, PG_M1D, PG_M2, PG_M2D, PG_M3, PG_M3D, PG_SET1, PG_SET2,
       PG_FX1, PG_FX2, PG_FX3, PG_FXP, PG_GLO1, PG_GLO2, PG_MAIN2, PG_FCHAR, PG_E1D, PG_E2D, PG_FILT2, PG_EGT, PG_MAIN3, NPAGES };
/* HOME: PG_FCHAR (CHARACTER, by the filter; the first page), PG_MAIN (SPIRAL), PG_MAIN2 (SPIRAL 2), PG_MAIN3 (SPIRAL 3); PG_E1D/PG_E2D: SPIRALED's EG1/EG2 DEST */
static const char *const PAGE_NAME[NPAGES] = {"VOICE", "FILTER", "EG1 (FILT)", "EG2 (AMP)", "MOD1", "MOD1 DEST", "MOD2",
                                              "MOD2 DEST", "MOD3", "MOD3 DEST", "SET", "SET 2", "DIRT", "MOD",
                                              "TIME", "FX MORE", "GLOBAL", "SETTINGS",
                                              "BODY", "CHARACTER", "EG1 (FILT) DEST", "EG2 (AMP) DEST",
                                              "FILTER 2", "ENV SHAPE", "STACK"};

enum { K_NONE, K_PARAM, K_LVL, K_DEST, K_MSEL, K_MVAL, K_TEMPO, K_BEND, K_MCH,
       K_TOUCH, K_THRESH };              /* SPIRALED: K_THRESH (id: the modulator): FOLLOW's THRESH, kept in RANDOM's PROB
                                          * upside down (PROB 127 = THRESH 0 = OFF) */
typedef struct { uint8_t kind, id; } kdef;

static const kdef PAGE_K[NPAGES][4] = {
    {{K_PARAM, P_SBLEND}, {K_PARAM, P_SJUICE}, {K_PARAM, P_SSPIN}, {K_PARAM, P_SWARP}},   /* SPIRAL */
    {{K_PARAM, P_FTYPE}, {K_PARAM, P_CUTOFF}, {K_PARAM, P_RESON}, {K_PARAM, P_EGLVL}},   /* SPIRALED: the switcher first; HP on FILTER 2 */
    {{K_PARAM, P_FA}, {K_PARAM, P_FD}, {K_PARAM, P_FS}, {K_PARAM, P_FR}},
    {{K_PARAM, P_AA}, {K_PARAM, P_AD}, {K_PARAM, P_AS}, {K_PARAM, P_AR}},
    {{0}}, {{0}}, {{0}}, {{0}}, {{0}}, {{0}},          /* die Modulatoren: nach ihrem Modus (kdef_of) */
    {{K_PARAM, P_GLIDE}, {K_PARAM, P_VCOLVL}, {K_PARAM, P_TRACK}, {K_PARAM, P_FFM}},   /* (SPIRALED: SUB on SPIRAL 2) */
    {{K_PARAM, P_VCALVL}, {K_PARAM, P_LEGATO}, {K_PARAM, P_GMODE}, {K_NONE, 0}},   /* SPIRALED: HP RES on FILTER 2 */
    {{K_PARAM, P_X1TYPE}, {K_PARAM, P_X1GAIN}, {K_PARAM, P_X1LVL}, {K_PARAM, P_X1MIX}},
    {{K_PARAM, P_X2TYPE}, {K_PARAM, P_X2DEPTH}, {K_PARAM, P_X2SPD}, {K_PARAM, P_X2MIX}},
    {{K_PARAM, P_X3TYPE}, {K_PARAM, P_X3P1}, {K_PARAM, P_X3P2}, {K_PARAM, P_X3MIX}},
    {{K_PARAM, P_X2WIDTH}, {K_PARAM, P_X2FEED}, {K_PARAM, P_X3FEED}, {K_PARAM, P_X3DAMP}},
    {{K_TEMPO, 0}, {K_PARAM, P_VELCUT}, {K_PARAM, P_VELVCA}, {K_PARAM, P_X3SYNC}},
    {{K_BEND, 0}, {K_MCH, 0}, {K_TOUCH, 0}, {K_NONE, 0}},
    {{K_PARAM, P_SDET}, {K_PARAM, P_SBAL}, {K_PARAM, P_SUB}, {K_PARAM, P_NOISE}},   /* SPIRAL 2: what is added to the Spiral */
    {{0}},                               /* SPIRALED: FILTER CHARACTER, by the filter type (kdef_of) */
    {{K_DEST, MN_SRC_EG1}, {K_LVL, MN_SRC_EG1}, {K_PARAM, P_E1LOOP}, {K_PARAM, P_E1VEL}},           /* SPIRALED: EG1 (FILT) DEST */
    {{K_DEST, MN_SRC_EG1 + 1}, {K_LVL, MN_SRC_EG1 + 1}, {K_PARAM, P_E2LOOP}, {K_PARAM, P_E2VEL}},   /* SPIRALED: EG2 (AMP) DEST */
    {{K_PARAM, P_HPCUT}, {K_PARAM, P_HPRES}, {K_NONE, 0}, {K_NONE, 0}},   /* SPIRALED: FILTER 2 (SEL again) */
    {{K_PARAM, P_FTIME}, {K_PARAM, P_ATIME}, {K_PARAM, P_ECURVE}, {K_PARAM, P_EJITT}},   /* SPIRALED: EG TIME (ENV, the last) */
    {{K_PARAM, P_SHAPE}, {K_PARAM, P_WIDTH}, {K_PARAM, P_RING}, {K_PARAM, P_SYNC}},   /* SPIRALED: SPIRAL 3 (HOME, the last): the copies' wave */
};

enum { R_HEAD = 1, R_MID = 2, R_OLED = 4, R_ALL = 7 };   /* was neu gezeichnet wird */

static struct {
    char msg[2][24];
    uint32_t msg_until;
    char big[2][20];
    uint32_t big_until;
    uint32_t knob_at[4], enc_at[NE];
    uint32_t keys, btn;
    uint8_t page, redraw;
    uint8_t hold;                        /* SPIRALED: HOLD (ARP) */
    uint8_t freeze, ntap;                /* SPIRALED: the FREEZE last shown (FZ_*); SEQ: taps for TEMPO */
    uint32_t tap_r, tap_t[4];
    uint8_t intro;                       /* die Eröffnung läuft */
    uint32_t intro_at, frame;
    int32_t peak_drawn;
    int bat_drawn;
    uint8_t dest[MN_NSRC], msel[3];      /* je Modulator: das Ziel und der Step, die gerade bearbeitet werden (+ EG1, EG2) */
    uint8_t saving, save_slot;           /* SAVE: der Platz wird gewählt */
    char sname[MN_NAMELEN];              /* SPIRALED: SAVE: the name being typed (7 letters, spaces at the end) */
    uint8_t scur;                        /* SPIRALED: SAVE: which letter (K1) */
    uint32_t save_until;
    uint32_t rec_t;                      /* REC gehalten seit */
    uint8_t glo_down, glo_used;          /* SPIRALED: GLO held (a turn meanwhile: that control to its default) */
    uint32_t glo_t;                      /* SPIRALED: when GLO went down (a long press opens RANDOM) */
    uint8_t rnd_open, rnd_pick;          /* SPIRALED: the RANDOM popup (LITE, MED, WILD, INIT, CANCEL) and the choice */
    uint8_t grab;                        /* SPIRALED: the effect picked up to move: 0 none, 1 DIRT, 2 MOD, 3 TIME */
    int8_t key_note[NKEYS];              /* die Note jeder gedrückten Taste */
    uint32_t load_at, load_shown;
    uint8_t hot;
    float scope[3][96];                  /* die Ausgänge der Modulatoren, zuletzt */
    uint8_t scope_pos;
} ui;

static float fabsf_(float x) { return x < 0.0f ? -x : x; }

static uint32_t txt_len(const char *s)
{
    uint32_t n = 0;
    while (s[n])
        n++;
    return n;
}
static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}
static void int_text(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}
static void dec1_text(float v, char *b)  /* eine Nachkommastelle */
{
    int32_t d = (int32_t)(v * 10.0f + (v < 0.0f ? -0.5f : 0.5f));
    if (d < 0) {
        *b++ = '-';
        d = -d;
    }
    int_text(d / 10, b);
    text_cat(b, ".");
    int_text(d % 10, b + txt_len(b));
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1200u;
    ui.redraw |= R_ALL;
    if (ann_on()) {
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) {
            text_cat(t, " ");
            text_cat(t, ui.msg[1]);
        }
        ann_say(t, 0, ANN_NOW);
    }
}

static void say_big(const char *a, const char *b)
{
    uint32_t i;
    for (i = 0; i < 19u && a[i]; i++)
        ui.big[0][i] = a[i];
    ui.big[0][i] = 0;
    for (i = 0; i < 19u && b[i]; i++)
        ui.big[1][i] = b[i];
    ui.big[1][i] = 0;
    ui.big_until = plat_ms() + 900u;
    ui.redraw |= R_ALL;
    if (ann_on()) {
        char t[44] = "";
        text_cat(t, ui.big[1]);
        text_cat(t, " ");
        text_cat(t, ui.big[0]);
        ann_say(t, 0, ANN_NOW);
    }
}

/* die Note als Name, wie am Typhon: C3 = MIDI 60 */
static void note_text(int n, char *t)
{
    static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    t[0] = 0;
    text_cat(t, NN[n % 12]);
    int_text(n / 12 - 2, t + txt_len(t));
}

static void ms_text(float ms, char *t)
{
    t[0] = 0;
    if (ms < 1000.0f) {
        int_text((int32_t)(ms + 0.5f), t);
        text_cat(t, "MS");
    } else {
        dec1_text(ms / 1000.0f, t);
        text_cat(t, "S");
    }
}
static void hz_text(float hz, char *t)
{
    t[0] = 0;
    if (hz < 10.0f) {
        dec1_text(hz, t);
        text_cat(t, "HZ");
    } else if (hz < 1000.0f) {
        int_text((int32_t)(hz + 0.5f), t);
        text_cat(t, "HZ");
    } else {
        dec1_text(hz / 1000.0f, t);
        text_cat(t, "K");
    }
}

/* ---------------------------------------------------------------- die Regler --- */
static volatile int *fz_pitch(int id)    /* SPIRALED: while a delay is frozen its TIME knobs are the loop's PITCH (TIME stays): where
                                          * that is kept (half semitones, 0 as caught), or 0: not now */
{
    if ((id != P_X3P1 && id != P_X3P2) || !ui.freeze || !eng.fx.fz_on || mn_list_index(P_X3TYPE, edit.p[P_X3TYPE]) > X3_PING)
        return 0;
    return &eng.fx.fz_st[id == P_X3P2];
}
static int mod_of_page(int pg) { return pg >= PG_M1 && pg <= PG_M3D ? (pg - PG_M1) / 2 : -1; }
static int mode_of(int m) { return mn_list_index(P_MOD(m) + MO_MODE, edit.p[P_MOD(m) + MO_MODE]); }
static int scount(int m) { return mn_list_index(P_MOD(m) + MO_SCOUNT, edit.p[P_MOD(m) + MO_SCOUNT]) + 1; }

static kdef kdef_of(int k)
{
    kdef d = {K_NONE, 0};
    int m = mod_of_page(ui.page);
    if (ui.page == PG_FCHAR) {           /* SPIRALED: DRIVE, then what this filter type has */
        static const uint8_t FK[MN_NFT][3] = {{P_FSLOPE, P_FBASS, P_FCOLOR}, {P_FWIDTH, P_FBITE, P_FCOLOR},
                                              {P_FMORPH, P_FBASS, P_FCOLOR}, {P_FBASS, P_FASYM, P_FCOLOR}};
        int ft = mn_list_index(P_FTYPE, edit.p[P_FTYPE]);
        d.kind = K_PARAM;
        d.id = k ? FK[ft][k - 1] : P_FDRIVE;
        if (!d.id)
            d.kind = K_NONE;
        return d;
    }
    if (ui.page == PG_FX3 && k == 2 && (mn_list_index(P_X3TYPE, edit.p[P_X3TYPE]) == X3_PING
                                        || mn_list_index(P_X3TYPE, edit.p[P_X3TYPE]) == X3_TAPE)) {
        d.kind = K_PARAM;                /* SPIRALED: PING PONG and TAPE have one TIME: K3 is their DRFT */
        d.id = P_X3DRFT;
        return d;
    }
    if (m < 0)
        return PAGE_K[ui.page][k];
    if ((ui.page - PG_M1) & 1) {         /* die Ziele: DEST, LVL, SYNC, and (SPIRALED) JITT/SMTH; in STEP mode: RATE */
        static const uint8_t KD[4] = {K_DEST, K_LVL, K_PARAM, K_PARAM};
        d.kind = KD[k];
        d.id = k == 2 ? (uint8_t)(P_MOD(m) + MO_SYNC) : k == 3 ? (uint8_t)(P_M1JS + m) : (uint8_t)m;
        if (k == 3 && mode_of(m) == MODE_STEP)
            d.id = (uint8_t)(P_MOD(m) + MO_RRATE);
        if (k == 2 && mode_of(m) == MODE_FOLLOW) {   /* SPIRALED: SYNC means nothing to FOLLOW: THRESH there */
            d.kind = K_THRESH;
            d.id = (uint8_t)m;
        }
        return d;
    }
    if (k == 0) {
        d.kind = K_PARAM;
        d.id = (uint8_t)(P_MOD(m) + MO_MODE);
        return d;
    }
    switch (mode_of(m)) {
    case MODE_LFO: d.kind = K_PARAM; d.id = (uint8_t)(P_MOD(m) + MO_LRATE + k - 1); break;
    case MODE_ENV:
    case MODE_FOLLOW: d.kind = K_PARAM; d.id = (uint8_t)(P_MOD(m) + MO_EA + k - 1); break;   /* (FOLLOW: ATT REL GAIN) */
    case MODE_RND: d.kind = K_PARAM; d.id = (uint8_t)(P_MOD(m) + MO_RRATE + k - 1); break;
    default:                             /* STEP: #, STEP, ->LVL */
        d.kind = k == 1 ? K_PARAM : k == 2 ? K_MSEL : K_MVAL;
        d.id = k == 1 ? (uint8_t)(P_MOD(m) + MO_SCOUNT) : (uint8_t)m;
        break;
    }
    return d;
}

/* der Name eines Reglers (die FX3-Regler heißen je nach Typ anders) */
static const char *knob_label(kdef d)
{
    switch (d.kind) {
    case K_PARAM:
        if (d.id == P_X3P1 || d.id == P_X3P2) {
            int t = mn_list_index(P_X3TYPE, edit.p[P_X3TYPE]);
            if (fz_pitch(d.id) && (t == X3_DELAY || d.id == P_X3P1))   /* SPIRALED */
                return t != X3_DELAY ? "PITCH" : d.id == P_X3P1 ? "PITCH L" : "PITCH R";
            if (t == X3_DELAY)
                return d.id == P_X3P1 ? "TIME L" : "TIME R";
            if (t == X3_PING || t == X3_TAPE)
                return d.id == P_X3P1 ? "TIME" : "-";
            return d.id == P_X3P1 ? "PRE" : "SIZE";
        }
        if (d.id == P_X1GAIN && mn_list_index(P_X1TYPE, edit.p[P_X1TYPE]) == X1_CRUSH)
            return "RATE";
        if (d.id >= P_M1 && d.id < P_M1 + 3 * MO_N && mode_of((d.id - P_M1) / MO_N) == MODE_FOLLOW) {   /* SPIRALED */
            int o = (d.id - P_M1) % MO_N;
            if (o == MO_EA)
                return "ATT";
            if (o == MO_EDR)
                return "REL";
            if (o == MO_ES)
                return "GAIN";
        }
        if (d.id == P_X1LVL) {           /* SPIRALED: LVL picks GEIGER's shape and where SPLIT splits */
            int t = mn_list_index(P_X1TYPE, edit.p[P_X1TYPE]);
            if (t == X1_CRUSH)
                return "BITS";
            if (t == X1_GEIGER)
                return "SHAPE";
            if (t == X1_SPLIT)
                return "SPLIT";
        }
        if (d.id == P_X3SYNC)
            return "DLY SYNC";
        if (ui.page == PG_FXP) {             /* FX MORE: welcher Block */
            if (d.id == P_X2WIDTH)
                return "MFX WD";   /* SPIRALED reface: short, like D TIME on a pedal */
            if (d.id == P_X2FEED)
                return mn_list_index(P_X2TYPE, edit.p[P_X2TYPE]) >= X2_TREM ? "MFX LF" : "MFX FD";
            if (d.id == P_X3FEED)
                return "T FEED";
            if (d.id == P_X3DAMP)
                return "T DAMP";
        }
        return MN_PARAMS[d.id].label;
    case K_LVL: return "LVL";
    case K_DEST: return "DEST";
    case K_MSEL: return "STEP";
    case K_MVAL: return "->LVL";
    case K_THRESH: return "THRESH";
    case K_TEMPO: return "TEMPO";
    case K_BEND: return "BEND";
    case K_MCH: return "MIDI CH";
    case K_TOUCH: return "VELOCITY";
    default: return "";
    }
}

/* der Wert eines Reglers als Zahl (0..127 für die Anzeige des Bogens), -1: keiner */
static int knob_get(kdef d)
{
    switch (d.kind) {
    case K_PARAM: return fz_pitch(d.id) ? 64 + *fz_pitch(d.id) : edit.p[d.id];
    case K_LVL: return edit.lvl[d.id][ui.dest[d.id]];
    case K_DEST: return ui.dest[d.id] * 127 / (MN_NDEST - 1);
    case K_MSEL: return scount(d.id) > 1 ? ui.msel[d.id] * 127 / (scount(d.id) - 1) : 0;
    case K_MVAL: return edit.mstep[d.id][ui.msel[d.id]];
    case K_THRESH: return 127 - edit.p[P_MOD(d.id) + MO_RPROB];
    case K_TEMPO: return ((int)edit.bpm - 30) * 127 / 270;
    case K_BEND: return (set.bend - 1) * 127 / 11;
    case K_MCH: return set.mch * 127 / 16;
    case K_TOUCH: return set.touch ? 127 : 0;
    default: return -1;
    }
}

static int knob_bip(kdef d)
{
    if (d.kind == K_LVL)
        return 1;
    return d.kind == K_PARAM && (MN_PARAMS[d.id].kind == MK_BIP || fz_pitch(d.id));
}

static void val_text(kdef d, char *t)
{
    int v = knob_get(d);
    t[0] = 0;
    switch (d.kind) {
    case K_PARAM: {
        const mn_param_info *pi = &MN_PARAMS[d.id];
        int id = d.id, m = id >= P_M1 && id < P_M1 + 3 * MO_N ? (id - P_M1) / MO_N : -1, o = m >= 0 ? (id - P_M1) % MO_N : -1;
        if (pi->kind == MK_LIST) {
            int i = mn_list_index(id, v);
            if (pi->names)
                text_cat(t, pi->names[i]);
            else
                int_text(i + 1, t);
            return;
        }
        if (pi->kind == MK_SW) {
            text_cat(t, pi->names[v >= 64]);
            return;
        }
        if (o == MO_LRATE || o == MO_RRATE) {
            int sync = mn_list_index(P_MOD(m) + MO_SYNC, edit.p[P_MOD(m) + MO_SYNC]);
            if (sync >= SYNC_BPM)
                text_cat(t, MN_DIV_NAME[(v * (MN_NDIV - 1) + 63) / 127]);
            else
                hz_text(mn_lfo_hz(v), t);
            return;
        }
        if (o == MO_EA || o == MO_EDR) {
            ms_text(mn_env_ms(v, o == MO_EA), t);
            return;
        }
        if (o == MO_ES && mode_of(m) == MODE_FOLLOW) {   /* SPIRALED: GAIN, +0 .. +24 dB */
            text_cat(t, "+");
            int_text((v * 24 + 63) / 127, t + txt_len(t));
            text_cat(t, " dB");
            return;
        }
        if (o == MO_RLAG) {
            ms_text((float)v * (float)v * (2000.0f / 16129.0f), t);
            return;
        }
        switch (id) {
        case P_CUTOFF: hz_text(mn_cutoff_hz(v), t); return;
        case P_SSPIN: hz_text(mn_spin_hz(v), t); return;     /* SPIRAL */
        case P_SWARP: hz_text(mn_warp_hz(v), t); return;
        case P_SJUICE: {             /* two decimals (0.00 .. 0.75) */
            int32_t c = (int32_t)(mn_juice(v) * 100.0f + 0.5f);
            int_text(c / 100, t);
            text_cat(t, c % 100 < 10 ? ".0" : ".");
            int_text(c % 100, t + txt_len(t));
            return;
        }
        case P_SBLEND: int_text((v * 100 + 63) / 127, t); text_cat(t, "%"); return;
        case P_FDRIVE: text_cat(t, "X"); dec1_text(mn_drive(v), t + 1); return;     /* SPIRALED */
        case P_M1JS:
        case P_M2JS:
        case P_M3JS:                     /* SPIRALED: JITT left, SMTH right */
            if (v == 64) {
                text_cat(t, "OFF");
                return;
            }
            text_cat(t, v < 64 ? "JITT " : "SMTH ");
            int_text(v < 64 ? ((64 - v) * 100 + 32) / 64 : ((v - 64) * 100 + 31) / 63, t + txt_len(t));
            text_cat(t, "%");
            return;
        case P_FSLOPE: int_text(24 - (v * 12 + 63) / 127, t); text_cat(t, " DB"); return;
        case P_FBASS:
        case P_FBITE: int_text((v * 100 + 63) / 127, t); text_cat(t, "%"); return;
        case P_FWIDTH:                   /* SPIRALED: how far below CUTOFF the MS's high pass stays */
            if (!v) {
                text_cat(t, "OFF");
                return;
            }
            dec1_text(mn_width_oct(v), t);
            text_cat(t, " OCT");
            return;
        case P_SUB:                      /* SPIRALED: right a sine, left a square */
            if (v == 64) {
                text_cat(t, "OFF");
                return;
            }
            text_cat(t, v > 64 ? "SINE " : "SQR ");
            int_text(v > 64 ? (v - 64) * 100 / 63 : (64 - v) * 100 / 64, t + txt_len(t));
            text_cat(t, "%");
            return;
        case P_X1GAIN:                   /* SPIRALED: the crusher's RATE: how many samples one is held for */
            if (mn_list_index(P_X1TYPE, edit.p[P_X1TYPE]) != X1_CRUSH)
                break;
            text_cat(t, "1/");
            dec1_text(1.0f + (float)v * (31.0f / 127.0f), t + 2);
            return;
        case P_X1LVL: {                  /* SPIRALED: BITS (left raw, right filtered), SHAPE, SPLIT */
            int ty = mn_list_index(P_X1TYPE, edit.p[P_X1TYPE]);
            if (ty == X1_CRUSH) {
                if (v == 64) {
                    text_cat(t, "CLEAN");
                    return;
                }
                text_cat(t, v < 64 ? "RAW " : "FILT ");
                int_text((int32_t)(mn_crush_bits(v) + 0.5f), t + txt_len(t));
                return;
            }
            if (ty == X1_GEIGER) {
                text_cat(t, MN_GEIGER_NAME[(v * (MN_NGEIGER - 1) + 63) / 127]);
                return;
            }
            if (ty == X1_SPLIT) {
                hz_text(mn_split_hz(v), t);
                return;
            }
            break;
        }
        case P_SDET: {                   /* SPIRALED: how far each copy is from the note */
            float ct = mn_detune_ct(v);
            if (v == 127)
                text_cat(t, "1 OCT");
            else if (ct < 99.5f) {
                if (ct < 9.95f)
                    dec1_text(ct, t);
                else
                    int_text((int32_t)(ct + 0.5f), t);
                text_cat(t, "CT");
            } else {
                dec1_text(ct * 0.01f, t);
                text_cat(t, "ST");
            }
            return;
        }
        case P_SBAL:                     /* SPIRALED: the Spiral alone .. the two copies alone (WAVES: SHAPE can make them any wave) */
            if (!v || v == 127) {
                text_cat(t, v ? "WAVES" : "SPIRAL");
                return;
            }
            int_text((v * 100 + 63) / 127, t);
            text_cat(t, "%");
            return;
        case P_SHAPE:                    /* SPIRALED (SPIRAL 3): the way from one wave to the next */
            if (!v || v == 64 || v == 127) {
                text_cat(t, !v ? "SAW" : v == 64 ? "SQUARE" : "TRI");
                return;
            }
            text_cat(t, v < 64 ? "SQR " : "TRI ");
            int_text((int32_t)((v < 64 ? mn_shape(v) : mn_shape(v) - 1.0f) * 100.0f + 0.5f), t + txt_len(t));
            text_cat(t, "%");
            return;
        case P_WIDTH:                    /* the pulse's width: 50 .. 5 % */
            int_text((int32_t)((1.0f - mn_width_mid((float)v / 127.0f)) * 100.0f + 0.5f), t);
            text_cat(t, "%");
            return;
        case P_SYNC:                     /* how far above the note */
            if (!v) {
                text_cat(t, "OFF");
                return;
            }
            text_cat(t, "+");
            dec1_text((float)v * (12.0f * MN_SYNC_OCT / 127.0f), t + 1);
            text_cat(t, "ST");
            return;
        case P_NOISE:                    /* SPIRALED: right white, left steps at the note's pitch */
        case P_ECURVE:                   /* SPIRALED: left a swell, right fast */
            if (v == 64) {
                text_cat(t, id == P_NOISE ? "OFF" : "LINE");
                return;
            }
            text_cat(t, id == P_NOISE ? (v > 64 ? "HISS " : "STEP ") : (v > 64 ? "FAST " : "EASE "));
            int_text(v > 64 ? (v - 64) * 100 / 63 : (64 - v) * 100 / 64, t + txt_len(t));
            return;
        case P_EJITT:
        case P_RING:
            if (!v)
                text_cat(t, "OFF");
            else {
                int_text((v * 100 + 63) / 127, t);
                text_cat(t, "%");
            }
            return;
        case P_E1LOOP:
        case P_E2LOOP:                   /* SPIRALED: 0 = no loop */
            if (!v)
                text_cat(t, "OFF");
            else
                ms_text(mn_loop_ms(v), t);
            return;
        case P_FCOLOR:                   /* SPIRALED: what 4 kHz gets (2 kHz the opposite) */
            if (v == 64) {
                text_cat(t, "FLAT");
                return;
            }
            text_cat(t, v > 64 ? "4K +" : "4K -");
            dec1_text(v > 64 ? (float)(v - 64) * (8.0f / 63.0f) : (float)(64 - v) * (8.0f / 64.0f), t + txt_len(t));
            return;
        case P_FMORPH:
            text_cat(t, v < 6 ? "LP" : v < 58 ? "LP-BP" : v < 70 ? "BP" : v < 122 ? "BP-HP" : "HP");
            return;
        case P_HPCUT:
            if (!v)
                text_cat(t, "OFF");
            else
                hz_text(20.0f * fm_exp2f((float)v / 127.0f * 10.0f), t);
            return;
        case P_FTIME:
        case P_ATIME: {                  /* bis 10x langsamer, bis 6x schneller */
            float b = ((float)v - 64.0f) / 63.0f;
            if (b > 1.0f)
                b = 1.0f;
            if (v == 64) {
                text_cat(t, "X1");
                return;
            }
            text_cat(t, b < 0.0f ? "SLOW " : "FAST ");
            dec1_text(b < 0.0f ? fm_exp2f(-b * 3.3219f) : fm_exp2f(b * 2.585f), t + txt_len(t));
            return;
        }
        case P_FA:
        case P_AA: ms_text(mn_env_ms(v, 1), t); return;
        case P_FD:
        case P_FR:
        case P_AD:
        case P_AR: ms_text(mn_env_ms(v, 0), t); return;
        case P_GLIDE:
            if (!v)
                text_cat(t, "OFF");
            else
                ms_text(mn_glide_ms(v), t);
            return;
        case P_TRACK: int_text(v * 200 / 127, t); text_cat(t, "%"); return;
        case P_X2SPD: {                  /* SPIRALED: 0.01 .. 20 Hz */
            float hz = mn_mod_spd(v);
            int c100 = (int)(hz * 100.0f + 0.5f);
            if (hz >= 0.995f) {
                hz_text(hz, t);
                return;
            }
            text_cat(t, c100 < 10 ? "0.0" : "0.");
            int_text(c100, t + txt_len(t));
            text_cat(t, "HZ");
            return;
        }
        case P_X3DRFT:                   /* SPIRALED: how far it wanders, in cents */
            if (mn_list_index(P_X3TYPE, edit.p[P_X3TYPE]) == X3_TAPE)
                int_text(v * 100 / 127, t);      /* (TAPE: the machine's state, steady .. worn out) */
            else if (!v)
                text_cat(t, "OFF");
            else {
                int_text((int32_t)(mn_drift_st(v) * 100.0f + 0.999f), t);
                text_cat(t, "CT");
            }
            return;
        case P_X3P1:
        case P_X3P2: {
            int ty = mn_list_index(P_X3TYPE, edit.p[P_X3TYPE]);
            if ((ty == X3_PING || ty == X3_TAPE) && id == P_X3P2) {
                text_cat(t, "-");
                return;
            }
            if (fz_pitch(id)) {   /* SPIRALED: frozen: in semitones from where it was caught */
                float s = 0.5f * (float)*fz_pitch(id);
                if (s > 0.04f)
                    text_cat(t, "+");
                dec1_text(s, t + txt_len(t));
                text_cat(t, "ST");
                return;
            }
            if (ty == X3_TAPE) {         /* SPIRALED: its own, longer times */
                if (edit.p[P_X3SYNC] >= 64)
                    text_cat(t, MN_TAPE_NAME[mn_tape_div(&eng, v)]);
                else
                    ms_text(mn_tape_ms(v), t);
                return;
            }
            if (ty <= X3_PING) {
                if (edit.p[P_X3SYNC] >= 64)
                    text_cat(t, MN_DIV_NAME[5 + (v * (MN_NDIV - 6) + 63) / 127]);
                else
                    ms_text(10.0f * fm_exp2f((float)v / 127.0f * 6.64f), t);
                return;
            }
            if (id == P_X3P1) {
                ms_text((float)v * (100.0f / 127.0f), t);
                return;
            }
            break;
        }
        default: break;
        }
        if (pi->kind == MK_BIP) {
            int b = (v - 64) * 100 / 63;
            if (b > 0)
                text_cat(t, "+");
            int_text(b, t + txt_len(t));
            return;
        }
        int_text(v * 100 / 127, t);
        return;
    }
    case K_LVL: {
        int dd = ui.dest[d.id];
        float b = ((float)v - 64.0f) / 63.0f;
        if (dd <= D_CV1 || (dd == D_DRFT && mn_list_index(P_X3TYPE, edit.p[P_X3TYPE]) <= X3_PING)) {   /* Tonhöhe in Halbtönen (SPIRALED: + DRFT on the delays) */
            float s = b * (b < 0.0f ? -b : b) * 24.0f;
            if (s > 0.04f)
                text_cat(t, "+");
            dec1_text(s, t + txt_len(t));
            text_cat(t, "ST");
        } else {
            int bb = (v - 64) * 100 / 63;
            if (bb > 0)
                text_cat(t, "+");
            int_text(bb, t + txt_len(t));
        }
        return;
    }
    case K_DEST: {
        int dd = ui.dest[d.id];
        if (dd == D_X1L) {               /* SPIRALED: by what DIRT's LVL is just now: D BITS, D SHAPE, D SPLIT, D LVL */
            kdef l = {K_PARAM, P_X1LVL};
            text_cat(t, "D ");
            text_cat(t, knob_label(l));
        } else
            text_cat(t, MN_DEST_NAME[dd]);
        return;
    }
    case K_MSEL: int_text(ui.msel[d.id] + 1, t); return;
    case K_MVAL: int_text(v * 100 / 127, t); return;
    case K_THRESH:                       /* SPIRALED: OFF, then -60 .. 0 dB */
        if (!v)
            text_cat(t, "OFF");
        else {
            int_text(-60 + (v - 1) * 60 / 126, t);
            text_cat(t, " dB");
        }
        return;
    case K_TEMPO: int_text(edit.bpm, t); return;
    case K_BEND: int_text(set.bend, t); text_cat(t, " ST"); return;
    case K_MCH:
        if (!set.mch)
            text_cat(t, "ALL");
        else
            int_text(set.mch, t);
        return;
    case K_TOUCH: text_cat(t, set.touch ? "ON" : "FIXED"); return;
    default: return;
    }
}

static int32_t accel(int k, int32_t e, int32_t mid, int32_t fast)
{
    uint32_t now = plat_ms(), dt = now - ui.enc_at[k];
    ui.enc_at[k] = now;
    if (dt < 35u)
        return e * fast;
    if (dt < 80u)
        return e * mid;
    return e;
}

static int iclamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* wie weit ein Regler pro Raste geht: auf HOME schnell (eine ganze Umdrehung in ~25 Rasten, schnell gedreht in ~6),
 * auf SEL und ENV etwas schneller als sonst, auf den anderen Seiten fein wie bisher */
static int32_t knob_step(int k, int32_t e)
{
    switch (ui.page) {
    case PG_MAIN: return accel(EN_K1 + k, e, 2, 4) * 5;
    case PG_FILTER:
    case PG_FILT2:
    case PG_FCHAR:
    case PG_FENV:
    case PG_EGT:
    case PG_AENV: return accel(EN_K1 + k, e, 2, 4) * 3;
    default: return accel(EN_K1 + k, e, 3, 6);
    }
}

/* SPIRALED: hold GLO and turn a control: it goes back to its default (as a double click in a plug-in). Only what the
 * sound is made of: the patch's knobs, the modulators' LVLs and steps, the tempo; not where you are (DEST, step) or the
 * settings */
static void knob_default(int k)
{
    kdef d = kdef_of(k);
    volatile int *fp;
    char t[24];
    switch (d.kind) {
    case K_PARAM:
        fp = fz_pitch(d.id);
        if (fp) {
            *fp = 0;
            break;
        }
        edit.p[d.id] = (uint8_t)(MN_PARAMS[d.id].kind == MK_LIST ? mn_list_value(d.id, MN_PARAMS[d.id].def) : MN_PARAMS[d.id].def);
        break;
    case K_LVL: edit.lvl[d.id][ui.dest[d.id]] = 64; break;
    case K_MVAL: edit.mstep[d.id][ui.msel[d.id]] = 64; break;
    case K_THRESH: edit.p[P_MOD(d.id) + MO_RPROB] = 127; break;   /* SPIRALED: OFF */
    case K_TEMPO: edit.bpm = 120; break;
    default: return;
    }
    ui.knob_at[k] = plat_ms();
    ui.redraw |= R_ALL;
    edited();
    t[0] = 0;
    text_cat(t, knob_label(d));
    say_big("DEFAULT", t);
}

static void knob_turn(int k, int32_t e)
{
    kdef d = kdef_of(k);
    int dir = e > 0 ? 1 : -1, a;
    if (d.kind == K_NONE)
        return;
    if (ui.glo_down) {                   /* SPIRALED: GLO held: back to the default */
        ui.glo_used = 1;
        knob_default(k);
        return;
    }
    ui.knob_at[k] = plat_ms();
    ui.redraw |= R_ALL;
    switch (d.kind) {
    case K_PARAM: {
        const mn_param_info *pi = &MN_PARAMS[d.id];
        volatile int *fp = fz_pitch(d.id);
        int v = edit.p[d.id];
        if (fp) {                        /* SPIRALED: the frozen loop's PITCH: right is up */
            *fp = iclamp(*fp + knob_step(k, e), -64, 63);
            return;
        }
        if (pi->kind == MK_LIST)         /* Listen: ein Eintrag pro Raste */
            v = mn_list_value(d.id, mn_list_index(d.id, v) + dir);
        else if (pi->kind == MK_SW)
            v = dir > 0 ? 127 : 0;
        else {
            int o = v;
            v = iclamp(v + knob_step(k, e), 0, 127);
            if (ui.page == PG_EGT && pi->kind == MK_BIP && (o - 64) * (v - 64) < 0)
                v = 64;                  /* SPIRALED: big steps don't jump over the middle */
        }
        if (v == edit.p[d.id])
            return;
        edit.p[d.id] = (uint8_t)v;
        if (d.id == P_MOD(0) + MO_SCOUNT || d.id == P_MOD(1) + MO_SCOUNT || d.id == P_MOD(2) + MO_SCOUNT) {
            int m = (d.id - P_M1) / MO_N;
            if (ui.msel[m] >= scount(m))
                ui.msel[m] = (uint8_t)(scount(m) - 1);
        }
        break;
    }
    case K_LVL:
        a = iclamp(edit.lvl[d.id][ui.dest[d.id]] + accel(EN_K1 + k, e, 2, 5), 0, 127);
        edit.lvl[d.id][ui.dest[d.id]] = (uint8_t)a;
        break;
    case K_DEST: ui.dest[d.id] = (uint8_t)iclamp(ui.dest[d.id] + dir, 0, MN_NDEST - 1); return;
    case K_MSEL: ui.msel[d.id] = (uint8_t)iclamp(ui.msel[d.id] + dir, 0, scount(d.id) - 1); return;
    case K_MVAL:
        edit.mstep[d.id][ui.msel[d.id]] = (uint8_t)iclamp(edit.mstep[d.id][ui.msel[d.id]] + accel(EN_K1 + k, e, 3, 6), 0, 127);
        break;
    case K_THRESH: {                     /* SPIRALED */
        uint8_t *pp = &edit.p[P_MOD(d.id) + MO_RPROB];
        a = iclamp(127 - *pp + knob_step(k, e), 0, 127);
        if (127 - a == *pp)
            return;
        *pp = (uint8_t)(127 - a);
        break;
    }
    case K_TEMPO: edit.bpm = (uint16_t)iclamp((int)edit.bpm + accel(EN_K1 + k, e, 2, 5), 30, 300); break;
    case K_BEND:
        set.bend = (uint8_t)iclamp(set.bend + dir, 1, 12);
        eng.bend_range = (float)set.bend;
        dirty();
        return;
    case K_MCH: set.mch = (uint8_t)iclamp(set.mch + dir, 0, 16); dirty(); return;
    case K_TOUCH: set.touch = dir > 0; dirty(); return;
    default: return;
    }
    edited();
}

static void page_set(int pg)
{
    int i;
    for (i = 0; i < 4; i++)              /* eine neue Seite: kein Regler leuchtet noch nach */
        ui.knob_at[i] = 0;
    ui.big_until = 0;
    ui.page = (uint8_t)pg;
    ui.redraw |= R_ALL;
    app_say(PAGE_NAME[pg], "");
}

/* MIDI CC, dasselbe Schema in jeder swtdr34mz-FM-1-Firmware: die vier Regler jeder Seite, in der Reihenfolge der Seiten,
 * ab CC 20 bis 63, danach weiter ab CC 102 (ab 64 liegen Pedale und die üblichen Controller); 0..127 über den ganzen Weg.
 * Die Seiten, die nur auswählen oder Steps bearbeiten (M DEST, GLOBAL, SEQ), sind nicht dabei. PROGRAM CHANGE: der Slot.
 * Sie kommen im Audio-Interrupt an und werden in app_frame erledigt. */
#define CQ 32
static volatile uint32_t cq[CQ], cq_w, cq_r;
static const uint8_t CC_PAGES[] = {PG_MAIN, PG_FILTER, PG_FENV, PG_AENV, PG_M1, PG_M2, PG_M3, PG_SET1, PG_SET2,
                                   PG_FX1, PG_FX2, PG_FX3, PG_FXP, PG_MAIN2,    /* SPIRAL 2: CC 110-113 (all in OWN_CC) */
                                   PG_FCHAR};   /* SPIRALED: FILTER CHARACTER: CC 114-117 (what each means: kdef_of) */
/* SPIRALED: knobs whose CC doesn't come from their place on a page: the ones that moved keep their old CC (SUB, EG1/EG2
 * TIME, VCO LVL, the filter's), and the newest have 14 .. 19 and 85 .. 87 (free in the MIDI standard) */
static const uint8_t OWN_CC[][2] = {{24, P_CUTOFF}, {25, P_RESON}, {26, P_EGLVL}, {27, P_HPCUT}, {55, P_HPRES}, {113, P_FTYPE},
                                    {49, P_SUB}, {110, P_FTIME}, {111, P_ATIME}, {112, P_VCOLVL},
                                    {14, P_SDET}, {15, P_SBAL}, {16, P_NOISE}, {17, P_ECURVE}, {18, P_EJITT},
                                    {19, P_SHAPE}, {85, P_WIDTH}, {86, P_RING}, {87, P_SYNC},
                                    /* SPIRALED: EG DEST LOOP and VEL, the modulators' SYNC, JITT/SMTH and RATE (random / step) */
                                    {70, P_E1LOOP}, {71, P_E1VEL}, {72, P_E2LOOP}, {73, P_E2VEL},
                                    {74, P_MOD(0) + MO_SYNC}, {75, P_MOD(1) + MO_SYNC}, {76, P_MOD(2) + MO_SYNC},
                                    {77, P_M1JS}, {78, P_M2JS}, {79, P_M3JS},
                                    {80, P_MOD(0) + MO_RRATE}, {81, P_MOD(1) + MO_RRATE}, {82, P_MOD(2) + MO_RRATE}};
#define NOWN_CC (int)(sizeof OWN_CC / sizeof OWN_CC[0])
#define NCC_PAGES (int)(sizeof CC_PAGES)
static int cc_slot(uint32_t n)           /* page-in-the-list * 4 + knob of a CC, or -1 */
{
    int i = n >= 20u && n < 64u ? (int)n - 20 : n >= 102u && n < 120u ? 44 + (int)n - 102 : -1;
    return i < 4 * NCC_PAGES ? i : -1;
}
static void freeze_cc(int on);           /* SPIRALED: CC 89: FREEZE latched on or off */
static void hold_set(int on)             /* SPIRALED: HOLD (latch) on or off; the same as the ARP button */
{
    uint32_t f;
    if (ui.hold == on)
        return;
    ui.hold = on;
    f = plat_lock();
    mn_hold(&eng, on);
    plat_unlock(f);
    app_say("HOLD", on ? "ON" : "OFF");
}
static void cc_in(uint32_t n, uint32_t v)
{
    int i = cc_slot(n), k, own = -1;
    uint8_t was = ui.page;
    kdef d = {K_NONE, 0};
    if (n == 83u) {                      /* SPIRALED: CC 83 = HOLD (64 and up on) */
        hold_set(v >= 64u);
        return;
    }
    if (n == 89u) {                      /* SPIRALED: CC 89 = FREEZE, latched (64 and up on) */
        freeze_cc(v >= 64u);
        return;
    }
    for (k = 0; k < NOWN_CC; k++)
        if (n == OWN_CC[k][0])
            own = OWN_CC[k][1];
    if (own >= 0) {
        d.kind = K_PARAM;
        d.id = (uint8_t)own;
    } else {
        if (i < 0)
            return;
        ui.page = CC_PAGES[i / 4];
        d = kdef_of(i % 4);
        ui.page = was;
    }
    switch (d.kind) {
    case K_PARAM: {
        int x = (int)v;
        if (fz_pitch(d.id)) {            /* SPIRALED: CC 103 / 104 play the frozen loop's PITCH, 64 = as caught */
            *fz_pitch(d.id) = x - 64;
            break;
        }
        if (MN_PARAMS[d.id].kind == MK_LIST)
            x = mn_list_value(d.id, mn_list_index(d.id, x));
        else if (MN_PARAMS[d.id].kind == MK_SW)
            x = v >= 64u ? 127 : 0;
        if (x == edit.p[d.id])
            return;
        edit.p[d.id] = (uint8_t)x;
        break;
    }
    case K_LVL: edit.lvl[d.id][ui.dest[d.id]] = (uint8_t)v; break;
    case K_THRESH: edit.p[P_MOD(d.id) + MO_RPROB] = (uint8_t)(127 - v); break;   /* SPIRALED */
    case K_TEMPO: edit.bpm = (uint16_t)(30 + ((int)v * 270 + 63) / 127); break;
    default: return;
    }
    for (k = 0; k < 4; k++) {            /* the knob lights up if it is on the screen (SPIRALED: wherever it is) */
        kdef q = kdef_of(k);
        if (q.kind == d.kind && q.id == d.id)
            ui.knob_at[k] = plat_ms();
    }
    ui.redraw |= R_ALL;
    edited();
}
static void slot_load(int s);
static void cc_queue(void)
{
    while (cq_r != cq_w) {
        uint32_t q = cq[cq_r % CQ];
        cq_r++;
        if ((q >> 8 & 0xF0u) == 0xB0u)
            cc_in(q >> 16 & 0x7Fu, q >> 24 & 0x7Fu);
        else if ((q >> 16 & 0x7Fu) < NSLOTS)
            slot_load((int)(q >> 16 & 0x7Fu));
    }
}

/* ----------------------------------------------------------------- Presets --- */
static void slot_load(int s)
{
    char t[24] = "";
    set.slot = (uint8_t)s;
    edit = *slot_patch(s);
    set.edited = 0;
    mn_changed(&eng);
    dirty();
    t[0] = (char)('0' + (s + 1) / 10);
    t[1] = (char)('0' + (s + 1) % 10);
    t[2] = ' ';
    t[3] = 0;
    text_cat(t, edit.name);
    say_big(edit.name, t);
}

/* SPIRALED: naming in SAVE: K1 picks the letter, K2 changes it */
static const char NAME_CH[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+./#";
static int name_ix(char c)              /* its place in NAME_CH, -1: not there (no strchr on the device's libc) */
{
    int i;
    for (i = 0; NAME_CH[i]; i++)
        if (NAME_CH[i] == c)
            return i;
    return -1;
}
static void sname_start(void)
{
    int i, end = 0;
    for (i = 0; i < MN_NAMELEN - 1; i++) {
        char c = end ? 0 : edit.name[i];
        if (!c)
            end = 1;
        if (c >= 'a' && c <= 'z')
            c = (char)(c - 32);
        ui.sname[i] = c && name_ix(c) >= 0 ? c : ' ';
    }
    ui.sname[MN_NAMELEN - 1] = 0;
    ui.scur = 0;
}
static void sname_turn(int k, int32_t e)
{
    if (k == 0)
        ui.scur = (uint8_t)iclamp((int)ui.scur + (e > 0 ? 1 : -1), 0, MN_NAMELEN - 2);
    else if (k == 1) {
        int n = (int)sizeof NAME_CH - 1, i = name_ix(ui.sname[ui.scur]);
        ui.sname[ui.scur] = NAME_CH[((i + (e > 0 ? 1 : -1)) % n + n) % n];
    } else
        return;
    ui.save_until = plat_ms() + 15000u;
    ui.redraw |= R_OLED;
}
static void sname_apply(void)            /* the typed name onto the sound, spaces at the end cut (all spaces: kept as was) */
{
    int i, last = -1;
    for (i = 0; i < MN_NAMELEN - 1; i++)
        if (ui.sname[i] != ' ')
            last = i;
    if (last < 0)
        return;
    for (i = 0; i < MN_NAMELEN; i++)
        edit.name[i] = i <= last ? ui.sname[i] : 0;
}

static void slot_save(int s)
{
    int b = s >= 8;
    if (bk_hold) {                       /* SPIRALED: a backup is streaming */
        app_say("BACKUP RUNNING", "TRY AGAIN");
        return;
    }
    *slot_patch(s) = edit;
    bank[b].magic = BANK_MAGIC;
    if (plat_store_save(OBJ_BANK_A + (uint32_t)b, &bank[b], sizeof bank[b]) != 0) {
        app_say("SAVE FAILED", "");
        return;
    }
    set.slot = (uint8_t)s;
    set.edited = 0;
    dirty();
    app_say("SAVED", edit.name);
}

static void factory(void)                /* REC 1 s: der Platz zurück auf sein Werks-Preset (gespeichert erst mit SAVE) */
{
    mn_preset(&edit, set.slot);
    set.edited = 1;
    mn_changed(&eng);
    dirty();
    app_say("FACTORY", edit.name);
}

/* ---- SPIRALED RANDOM (a long press of GLO): LITE, MED, WILD change 3, 8 or 16 of the controls in RND_POOL from the
 *      sound loaded (LITE +-15%, MED +-30%, WILD anywhere); INIT is mn_patch_init. Volume and the play controls are
 *      never in the pool. The sound before the change is kept in rnd_prev (RAM only, for UNDO) ---- */
static mn_patch rnd_prev;                /* the sound before the last change (UNDO swaps it with the working one) */
static uint8_t rnd_has;                  /* a change has been made: UNDO has something to undo */
static uint32_t rnd_rs = 0x2545F491u;
static const uint8_t RND_POOL[] = {
    P_CUTOFF, P_RESON, P_FA, P_FD, P_FS, P_FR, P_AA, P_AD, P_AS, P_AR, P_HPCUT,
    P_X1GAIN, P_X1MIX, P_X2DEPTH, P_X2SPD, P_X2MIX, P_X3P1, P_X3FEED, P_X3MIX,
    P_SBLEND, P_SJUICE, P_SSPIN, P_SWARP, P_SHAPE, P_WIDTH, P_RING, P_SYNC,
    P_FDRIVE, P_FBITE, P_FMORPH, P_FCOLOR, P_SDET, P_SBAL, P_NOISE, P_SUB
};
#define RND_N ((int)(sizeof RND_POOL))

static uint32_t rnd_next(void)
{
    rnd_rs ^= rnd_rs << 13;
    rnd_rs ^= rnd_rs >> 17;
    rnd_rs ^= rnd_rs << 5;
    return rnd_rs;
}

static void rnd_apply(void)              /* GLO pressed on a choice: LITE / MED / WILD / INIT; CANCEL does nothing */
{
    static const char *const NAME[4] = {"LITE", "MED", "WILD", "INIT"};
    int pick = ui.rnd_pick, n, k;
    uint8_t pool[RND_N];
    if (pick >= 5)                       /* CANCEL */
        return;
    if (pick == 4) {                     /* UNDO: swaps with the sound before, so a second UNDO redoes */
        mn_patch t;
        if (!rnd_has) {
            app_say("RANDOM", "NOTHING TO UNDO");
            return;
        }
        t = edit;
        edit = rnd_prev;
        rnd_prev = t;
        edited();
        app_say("RANDOM", "UNDO");
        return;
    }
    rnd_prev = edit;
    rnd_has = 1;
    if (pick == 3) {
        mn_patch_init(&edit);
    } else {
        n = pick == 0 ? 3 : pick == 1 ? 8 : 16;
        for (k = 0; k < RND_N; k++)
            pool[k] = RND_POOL[k];
        for (k = 0; k < n; k++) {        /* the first n of a shuffle */
            int j = k + (int)(rnd_next() % (uint32_t)(RND_N - k));
            uint8_t t = pool[k];
            pool[k] = pool[j];
            pool[j] = t;
        }
        for (k = 0; k < n; k++) {
            int p = pool[k], v;
            if (pick == 2) {
                v = (int)(rnd_next() % 128u);
            } else {
                int span = pick == 0 ? 19 : 38;
                v = edit.p[p] + (int)(rnd_next() % (uint32_t)(2 * span + 1)) - span;
            }
            edit.p[p] = (uint8_t)iclamp(v, 0, 127);
        }
    }
    edited();
    app_say("RANDOM", NAME[pick]);
}

static void rnd_turn(int32_t e)          /* K1 on the popup */
{
    ui.rnd_pick = (uint8_t)iclamp((int)ui.rnd_pick + (e > 0 ? 1 : -1), 0, 5);
    ui.redraw |= R_ALL;
}

/* ------------------------------------------------------------------ Eingabe --- */
static int key_base(void) { return 53 + 12 * ((int)set.oct - OCT_MID); }   /* Taste 0 = F3 (MIDI 53) bei Oktave 0 */

static void keys_input(uint32_t keys)
{
    uint32_t k;
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) {
            int note = key_base() + (int)k, v = set.touch ? touch_vel(k) : 100;
            if (v <= 0)
                v = 100;
            if (note < 0 || note > 127)      /* SPIRALED: the whole MIDI range, as over MIDI (was 12 .. 115) */
                continue;
            ui.key_note[k] = (int8_t)note;
            e_on(note, v);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            if (ui.key_note[k] >= 0)
                e_off(ui.key_note[k]);
            ui.key_note[k] = -1;
        }
    }
}

/* SPIRALED: SEQ (taps) and PLAY (FREEZE) are read in the audio interrupt, every block: the main loop looks at the
 * buttons only between two drawings, and a quick click could come and go in one (a slow emulator's above all) */
enum { FZ_OFF, FZ_HELD, FZ_LATCHED };
static volatile uint32_t tap_at[8], tap_w;
static volatile uint8_t fz;
static void freeze_cc(int on)
{
    fz = on ? FZ_LATCHED : FZ_OFF;       /* the audio interrupt applies it on its next block, and the screen says so */
}
static void fast_buttons(void)
{
    static uint32_t was, play_t;
    uint32_t b = plat_buttons(), down = b & ~was, now = plat_ms();
    was = b;
    if (ui.intro || ui.saving)           /* a press ends the intro / cancels SAVE, and nothing else */
        down = 0;
    if (down >> B_SEQ & 1u) {
        tap_at[tap_w & 7u] = now;
        tap_w++;
    }
    if (down >> B_PLAY & 1u) {           /* FREEZE at once; latched: a press lets it go */
        fz = fz == FZ_OFF ? FZ_HELD : FZ_OFF;
        play_t = now;
    } else if (fz == FZ_HELD) {          /* let go within 0.5 s: off; later: latched */
        if (now - play_t >= 500u)
            fz = FZ_LATCHED;
        else if (!(b >> B_PLAY & 1u))
            fz = FZ_OFF;
    }
    if (eng.fz_drop) {                   /* TYPE went between a delay and a reverb */
        eng.fz_drop = 0;
        fz = FZ_OFF;
    }
    if (eng.freeze != (fz != FZ_OFF))
        mn_freeze(&eng, fz != FZ_OFF);
}

static void tap_tempo(uint32_t now)      /* 3+ taps on SEQ: the tempo of the last up to 4; every tap shows */
{
    char t[8] = "";
    if (ui.ntap && now - ui.tap_t[(ui.ntap - 1) & 3u] > 1500u)
        ui.ntap = 0;                     /* too slow: a new count */
    ui.tap_t[ui.ntap & 3u] = now;
    if (++ui.ntap >= 8)
        ui.ntap = 4;                     /* (the same place in the ring) */
    if (ui.ntap >= 3) {
        int n = ui.ntap > 4 ? 4 : ui.ntap, bpm;
        uint32_t span = now - ui.tap_t[(ui.ntap - (uint32_t)n) & 3u];
        bpm = (int)((60000u * (uint32_t)(n - 1) + span / 2u) / (span ? span : 1u));
        if (bpm >= 30 && bpm <= 300) {
            edit.bpm = (uint16_t)bpm;
            edited();
            int_text(bpm, t);
            app_say("TEMPO", t);
        } else
            app_say("TAP", "TOO FAST");
    } else {
        int_text(ui.ntap, t);
        app_say("TAP", t);
    }
}

static void fast_shown(void)             /* what fast_buttons saw: the tempo, the messages */
{
    uint8_t f = fz;
    while (ui.tap_r != tap_w)
        tap_tempo(tap_at[ui.tap_r++ & 7u]);
    if (f != ui.freeze) {
        if (f != FZ_OFF || ui.freeze == FZ_LATCHED)
            app_say("FREEZE", f == FZ_LATCHED ? "LATCHED" : f == FZ_HELD ? "" : "OFF");
        ui.freeze = f;
    }
}

/* SPIRALED: the FX pages in the chain's order (the patch's FX ORDER), then FX MORE: ALGORITHM walks them, the dots
 * show where you are */
static int fx_page_at(int pos)
{
    const uint8_t *ord = MN_FXORD[mn_list_index(P_FXORD, edit.p[P_FXORD])];
    return pos >= 3 ? PG_FXP : PG_FX1 + ord[pos < 0 ? 0 : pos];
}
static int fx_pos_of(int pg)
{
    const uint8_t *ord = MN_FXORD[mn_list_index(P_FXORD, edit.p[P_FXORD])];
    int i;
    for (i = 0; i < 3; i++)
        if (PG_FX1 + ord[i] == pg)
            return i;
    return 3;
}

static void button(uint32_t i)
{
    if (ui.saving && i != B_SAVE) {      /* SAVE abgebrochen */
        ui.saving = 0;
        app_say("SAVE", "CANCELLED");
        return;
    }
    if (ui.grab && i != B_FX) {          /* SPIRALED: any other button puts the effect down where it is */
        ui.grab = 0;
        ui.redraw |= R_ALL;
    }
    switch (i) {
    case B_HOME:                         /* SPIRALED: CHARACTER, SPIRAL, SPIRAL 2 */
        page_set(ui.page == PG_FCHAR ? PG_MAIN : ui.page == PG_MAIN ? PG_MAIN2
                 : ui.page == PG_MAIN2 ? PG_MAIN3 : PG_FCHAR);
        break;
    case B_SEL: page_set(ui.page == PG_FILTER ? PG_FILT2 : PG_FILTER); break;   /* SPIRALED: FILTER, FILTER 2 */
    case B_ENV:                          /* SPIRALED: EG1 (FILT), its DEST, EG2 (AMP), its DEST, EG TIME */
        page_set(ui.page == PG_FENV ? PG_E1D : ui.page == PG_E1D ? PG_AENV : ui.page == PG_AENV ? PG_E2D
                 : ui.page == PG_E2D ? PG_EGT : PG_FENV);
        break;
    case B_LFO: page_set(ui.page >= PG_M1 && ui.page < PG_M3D ? ui.page + 1 : PG_M1); break;
    case B_EDIT: page_set(ui.page == PG_SET1 ? PG_SET2 : PG_SET1); break;
    case B_FX:                           /* SPIRALED: from another page: the FX pages (the first effect in the chain);
                                          * on DIRT, MOD, TIME: a press picks the effect up (SELECT moves it), pressed
                                          * again puts it down. ALGORITHM moves between the FX pages. */
        if (ui.grab) {
            ui.grab = 0;
            app_say("FX ORDER", MN_FXORD_NAME[mn_list_index(P_FXORD, edit.p[P_FXORD])]);
            ui.redraw |= R_ALL;
            break;
        }
        if (ui.page >= PG_FX1 && ui.page <= PG_FX3) {
            static const char *const NM[3] = {"DIRT", "MOD", "TIME"};
            ui.grab = (uint8_t)(ui.page - PG_FX1 + 1);
            app_say(NM[ui.grab - 1], "PICKED UP");
            ui.redraw |= R_ALL;
            break;
        }
        if (ui.page == PG_FXP) {
            app_say("FX MORE", "NOTHING TO MOVE");
            break;
        }
        page_set(fx_page_at(0));
        break;
    case B_GLO:                          /* SPIRALED: GLO opens on letting go, unless a knob was turned meanwhile */
        if (ui.rnd_open) {               /* SPIRALED: RANDOM is open: GLO chooses */
            ui.rnd_open = 0;
            ui.glo_down = 0;
            ui.glo_used = 1;
            rnd_apply();
            ui.redraw |= R_ALL;
            break;
        }
        ui.glo_down = 1;
        ui.glo_used = 0;
        ui.glo_t = plat_ms();
        break;
    case B_ARP:                          /* SPIRALED: HOLD (latch), lit while on; not saved */
        hold_set(!ui.hold);
        break;
    case B_PLAY:
    case B_SEQ: break;                   /* SPIRALED: FREEZE, TAP TEMPO: fast_buttons */
    case B_REC: ui.rec_t = plat_ms(); break;   /* 1 s halten: das Werks-Preset */
    case B_SAVE:
        if (!ui.saving) {
            ui.saving = 1;
            ui.save_slot = set.slot;
            sname_start();                   /* SPIRALED: the name, to change with K1/K2 */
            ui.save_until = plat_ms() + 15000u;
            ui.redraw |= R_ALL;
        } else {
            ui.saving = 0;
            sname_apply();                   /* SPIRALED */
            slot_save(ui.save_slot);
        }
        break;
    case B_OCTDN:
    case B_OCTUP: {
        char t[8] = "";
        int o = iclamp((int)set.oct + (i == B_OCTUP ? 1 : -1), 0, 2 * OCT_MID);   /* SPIRALED: -4 .. +4 */
        set.oct = (uint8_t)o;
        dirty();
        if (o > OCT_MID)
            text_cat(t, "+");
        int_text(o - OCT_MID, t + txt_len(t));
        app_say("OCTAVE", t);
        break;
    }
    default: break;
    }
}

static void held_buttons(uint32_t btn)
{
    if (ui.rec_t) {
        if (!(btn >> B_REC & 1u))
            ui.rec_t = 0;
        else if (plat_ms() - ui.rec_t >= 1000u) {
            ui.rec_t = 0;
            factory();
        }
    }
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), i;
    int32_t e;
    touch_poll();
    keys = touch_keys();
    keys_input(keys);
    for (i = 0; i < NB; i++)
        if ((btn >> i & 1u) && !(ui.btn >> i & 1u))
            button(i);
    held_buttons(btn);
    if (ui.glo_down && !ui.glo_used && plat_ms() - ui.glo_t >= 600u) {   /* SPIRALED: a long press of GLO: RANDOM */
        ui.rnd_open = 1;
        ui.rnd_pick = 0;
        ui.glo_used = 1;                 /* letting go then does not open the GLOBAL pages */
        ui.redraw |= R_ALL;
    }
    if (ui.glo_down && !(btn >> B_GLO & 1u)) {   /* SPIRALED: GLO let go: its pages, unless it reset something */
        ui.glo_down = 0;
        if (!ui.glo_used)
            page_set(ui.page == PG_GLO1 ? PG_GLO2 : PG_GLO1);
    }
    fast_shown();
    for (i = 0; i < 4u; i++)
        if ((e = plat_enc(EN_K1 + (int)i)) != 0) {
            if (ui.rnd_open) {           /* SPIRALED: RANDOM open: K1 picks, the other knobs wait */
                if (i == 0u)
                    rnd_turn(e);
            } else if (ui.saving)
                sname_turn((int)i, e);   /* SPIRALED: in SAVE the knobs type the name */
            else
                knob_turn((int)i, e);
        }
    if (ui.rnd_open)
        (void)plat_enc(EN_SELECT);       /* SPIRALED: RANDOM open: SELECT is not used */
    else if ((e = plat_enc(EN_SELECT)) != 0 && ui.grab) {   /* SPIRALED: an effect picked up: SELECT moves it along the chain */
        const uint8_t *c = MN_FXORD[mn_list_index(P_FXORD, edit.p[P_FXORD])];
        uint8_t o[3];
        int k, at = 0, to;
        for (k = 0; k < 3; k++) {
            o[k] = c[k];
            if (c[k] == ui.grab - 1)
                at = k;
        }
        to = iclamp(at + (e > 0 ? 1 : -1), 0, 2);
        if (to != at) {
            uint8_t t = o[at];
            o[at] = o[to];
            o[to] = t;
            edit.p[P_FXORD] = (uint8_t)mn_list_value(P_FXORD, mn_fxord_find(o));
            edited();
        }
        say_big(MN_FXORD_NAME[mn_list_index(P_FXORD, edit.p[P_FXORD])], "FX ORDER");
    } else if (e != 0 && ui.glo_down) {  /* SPIRALED: GLO held: CUTOFF to its default */
        ui.glo_used = 1;
        edit.p[P_CUTOFF] = MN_PARAMS[P_CUTOFF].def;
        edited();
        say_big("DEFAULT", "CUTOFF");
    } else if (e != 0) {                 /* CUTOFF: der große Regler, auf jeder Seite */
        char t[12];
        edit.p[P_CUTOFF] = (uint8_t)iclamp(edit.p[P_CUTOFF] + accel(EN_SELECT, e, 2, 4), 0, 127);
        edited();
        hz_text(mn_cutoff_hz(edit.p[P_CUTOFF]), t);
        say_big(t, "CUTOFF");
    }
    if ((e = plat_enc(EN_ALGO)) != 0) {  /* SPIRALED: ALGORITHM is the way into FX: from any other page the first effect
                                          * in the chain; on the FX pages it moves along the chain, then FX MORE (the
                                          * filter is K1 on FILTER) */
        if (ui.page < PG_FX1 || ui.page > PG_FXP)
            page_set(fx_page_at(0));
        else if (!ui.grab)
            page_set(fx_page_at(iclamp(fx_pos_of(ui.page) + e, 0, 3)));
    }
    if ((e = plat_enc(EN_PRESET)) != 0) {
        int s = ((ui.saving ? ui.save_slot : set.slot) + NSLOTS + (e > 0 ? 1 : NSLOTS - 1)) % NSLOTS;
        if (ui.saving) {
            ui.save_slot = (uint8_t)s;
            ui.save_until = plat_ms() + 15000u;
            ui.redraw |= R_ALL;
        } else {
            slot_load(s);
        }
    }
    if (keys != ui.keys || btn != ui.btn)
        ui.redraw |= R_ALL;
    ui.keys = keys;
    ui.btn = btn;
}

void app_input_only(void) { input(); }

static void lights(void)
{
    static const uint8_t PAGE_BTN[NPAGES] = {B_HOME, B_SEL, B_ENV, B_ENV, B_LFO, B_LFO, B_LFO, B_LFO, B_LFO, B_LFO,
                                             B_EDIT, B_EDIT, B_FX, B_FX, B_FX, B_FX, B_GLO, B_GLO, B_HOME, B_HOME, B_ENV,
                                             B_ENV, B_SEL, B_ENV};
    uint32_t btn = 1u << PAGE_BTN[ui.page], dimb, lit = 0, k;
    if (ui.saving && (plat_ms() / 250u) & 1u)
        btn |= 1u << B_SAVE;
    if (set.oct != OCT_MID)
        btn |= 1u << (set.oct > OCT_MID ? B_OCTUP : B_OCTDN);
    if (ui.hold)
        btn |= 1u << B_ARP;              /* SPIRALED: HOLD on */
    if (ui.freeze)
        btn |= 1u << B_PLAY;             /* SPIRALED: FREEZE */
    for (k = 0; k < NKEYS; k++)          /* C-Tasten glimmen: Orientierung */
        if ((key_base() + (int)k) % 12 == 0)
            lit |= 1u << k;
    dimb = (1u << NB) - 1u;
    plat_lights(btn | (ui.btn & ~(1u << B_PLAY)), ui.keys, dimb & ~(1u << B_PLAY), lit, 1);
}

/* ----------------------------------------------------------------- Zeichnen --- */
/* Die Optik des Typhon, veredelt: ein Panel aus eloxiertem Aluminium in Anthrazit, der Name in leuchtendem Gelb,
 * Regler mit gerändeltem Rock und gebürsteter Alukappe auf einem leuchtenden türkisen Ring, und unten das OLED in
 * seinem gelben Rahmen, hinter Glas, mit lebendigen, leuchtenden Kurven (das echte Ausgangssignal, der Cutoff, die
 * Hüllkurven und Modulatoren, wie sie gerade laufen). Alles kantengeglättet (ui_gfx.h). */
/* SPIRALED reface (Dec 2026): "as if Ableton and Muji collaborated": a flat warm off-white panel, charcoal type,
 * a deep red (#7F0019) and a dark blue (#1B1B38), dark gray knobs, no glow. The old names stay, with new colors:
 * C_YEL = the red (what you touch), C_TEAL = the blue (the second color), C_WHITE = the ink. */
#undef C_PANEL
#define C_PANEL RGB(242, 240, 235)
#undef C_YEL
#define C_YEL RGB(127, 0, 25)
#undef C_YEL_DIM
#define C_YEL_DIM RGB(226, 200, 204)
#undef C_TEAL
#define C_TEAL RGB(27, 27, 56)
#undef C_TEAL_DIM
#define C_TEAL_DIM RGB(214, 211, 204)
#undef C_WHITE
#define C_WHITE RGB(43, 43, 42)
#undef C_SUB
#define C_SUB RGB(138, 135, 128)
#undef C_LINE
#define C_LINE RGB(214, 211, 204)
#undef C_OLED_DIM
#define C_OLED_DIM RGB(138, 135, 128)
#undef C_RED
#define C_RED RGB(127, 0, 25)
#define C_KNOB RGB(74, 73, 71)
#define C_TINT RGB(230, 227, 220)

#include "ui_gfx.h"

/* das Ausgangssignal fürs Oszilloskop (der Audio-Interrupt schreibt, die Anzeige liest) */
#define SCOPE_N 1024u
static float scope_ring[SCOPE_N];
static volatile uint32_t scope_w;
static volatile float out_peak;

static void ctext(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(cx - text_w(f, s) / 2, y, f, s, c);
}

/* ein abgerundetes Rechteck: senkrechter Verlauf, glatte Ecken */
static void rrect(int32_t x, int32_t y, int32_t w, int32_t h, float rad, col3 top, col3 bot, float a)
{
    int32_t i, j;
    for (j = 0; j < h; j++) {
        col3 c = mix3(top, bot, h > 1 ? (float)j / (float)(h - 1) : 0.0f);
        float py = (float)j + 0.5f, cy = py < rad ? rad : py > (float)h - rad ? (float)h - rad : py;
        if (!px_ok(0, y + j))
            continue;
        for (i = 0; i < w; i++) {
            float px = (float)i + 0.5f, cx = px < rad ? rad : px > (float)w - rad ? (float)w - rad : px, cov = 1.0f;
            if (cx != px && cy != py) {
                float dx = px - cx, dy = py - cy;
                cov = sat01(rad - fm_sqrtf(dx * dx + dy * dy) + 0.5f);
            }
            if (cov * a >= 0.996f) {
                if (px_ok(x + i, y + j))
                    px_put(x + i, y + j, c);
            } else {
                px_blend(x + i, y + j, c, cov * a);
            }
        }
    }
}

/* SPIRALED reface: one thin line in the given color (was a white core with a colored halo) */
static void neon(float x0, float y0, float x1, float y1, col3 c, float a)
{
    aa_line(x0, y0, x1, y1, c, a);
}

/* SPIRALED reface: no fill under the curves */
static void fill_col(int32_t x, float ytop, float ybase, col3 c, float a)
{
    (void)x; (void)ytop; (void)ybase; (void)c; (void)a;
}

/* ---- der Regler ---- */
static void knob_pro(float cx, float cy, float r, float v, int hot, int bip)
{                                        /* SPIRALED reface: a flat dark gray disc with a light pointer; the value as a
                                          * solid arc around it (red; blue on the two-way knobs), no glow */
    float va = -135.0f + 270.0f * sat01(v), a0 = bip ? 0.0f : -135.0f, rd = r * 0.72f, rr = r + 3.0f;
    float ux = fm_sinf(va * 0.0174533f), uy = -fm_cosf(va * 0.0174533f);
    col3 acc = c3(bip ? C_TEAL : C_YEL), disc = c3(C_KNOB), pnt = c3(C_PANEL);
    int32_t x, y, R = (int32_t)(rd + 2.0f);
    (void)hot;
    ring_arc(cx, cy, rr, 2.5f, -135.0f, 135.0f, c3(C_LINE), 1.0f, 0.0f);
    if (fabsf_(va - a0) > 0.8f)
        ring_arc(cx, cy, rr, 2.5f, va < a0 ? va : a0, va < a0 ? a0 : va, acc, 1.0f, 0.0f);
    for (y = (int32_t)cy - R; y <= (int32_t)cy + R; y++)
        for (x = (int32_t)cx - R; x <= (int32_t)cx + R; x++) {
            float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy, d = fm_sqrtf(dx * dx + dy * dy), proj, perp;
            col3 c = disc;
            if (!px_ok(x, y) || d > rd + 0.5f)
                continue;
            proj = dx * ux + dy * uy;
            perp = fabsf_(dx * uy - dy * ux);
            if (proj > -0.5f && proj < rd - 1.5f)
                c = mix3(c, pnt, sat01(1.3f - perp));
            px_blend(x, y, c, sat01(rd - d + 0.5f));
        }
}

/* ---- ein Wertschild unter dem Regler ---- */
static void value_pill(int32_t cx, int32_t y, const char *t, int hot)
{                                        /* SPIRALED reface: just the value (red while you turn it) */
    ctext(cx, y + 2, &FONT_XS, t, hot ? C_YEL : C_WHITE);
}

static void draw_knob(int k, int32_t cx, int32_t y, uint32_t now)
{
    kdef d = kdef_of(k);
    int v = knob_get(d), hot = ui.knob_at[k] && now - ui.knob_at[k] < 700u;
    char t[20];
    if (v < 0 || d.kind == K_NONE)
        return;
    if (hot)
        text_glow(cx - text_w(&FONT_XS, knob_label(d)) / 2, y, &FONT_XS, knob_label(d), C_YEL, C_YEL_DIM);
    else
        ctext(cx, y, &FONT_XS, knob_label(d), C_WHITE);
    knob_pro((float)cx, (float)(y + 38), 15.0f, (float)v / 127.0f, hot, knob_bip(d));
    val_text(d, t);
    value_pill(cx, y + 66, t, hot);
}

/* ---- die Seitengruppen: kleine Leuchtpunkte, wo man in der Gruppe ist ---- */
static void group_of(int pg, int *i, int *n)
{
    static const uint8_t G0[NPAGES] = {1, 0, 0, 2, 0, 1, 2, 3, 4, 5, 0, 1, 0, 1, 2, 3, 0, 1, 2, 0, 1, 3, 1, 4, 3};
    static const uint8_t GN[NPAGES] = {4, 2, 5, 5, 6, 6, 6, 6, 6, 6, 2, 2, 4, 4, 4, 4, 2, 2, 4, 4, 5, 5, 2, 5, 4};
    *i = G0[pg];
    *n = GN[pg];
}

/* ---- das OLED ---- */
#define OX0 7
#define OY0 5
#define OX1 233
#define OY1 95

static void oled_bezel(void)
{
    int32_t x;                           /* SPIRALED reface: no frame, a hairline across the top */
    for (x = 8; x < 232; x++)
        px_blend(x, 0, c3(C_WHITE), 0.8f);
}

static void oled_glass(void)             /* SPIRALED reface: no glass */
{
}

static void oled_grid(void)              /* ein feines Raster wie auf einem Oszilloskop */
{
    int32_t x, y;
    for (y = 14; y <= 86; y += 12)
        for (x = 12; x <= 228; x += 4)
            px_blend(x, y, c3(C_LINE), y == 50 ? 1.0f : 0.6f);   /* SPIRALED reface: faint dots */
}

static void oled_title(const char *a, const char *b)
{
    int32_t x = cv_text(12, 7, &FONT_XS, a, C_OLED_DIM);
    if (b)
        cv_text(x + 6, 7, &FONT_XS, b, C_WHITE);
}

/* eine Wellenform-Vorschau (ohne Signal: so sieht die WAVE-Stellung aus) */
static float wave_preview(float ph, int wi, float r2)
{
    float p1 = ph - (float)(int)ph, p2 = ph * r2;
    p2 -= (float)(int)p2;
    switch (wi) {
    case 0: return 1.0f - 4.0f * fabsf_(p1 - 0.5f);
    case 1: return 2.0f * p1 - 1.0f;
    case 2: return (2.0f * p1 - 1.0f + 2.0f * p2 - 1.0f) * 0.5f;
    case 3: return (2.0f * p1 - 1.0f + (p2 < 0.5f ? 1.0f : -1.0f)) * 0.5f;
    case 4: return ((p1 < 0.5f ? 1.0f : -1.0f) + (p2 < 0.5f ? 1.0f : -1.0f)) * 0.5f;
    case 5: return p1 < 0.16f ? 1.0f : -0.6f;
    default: {
        float m = 1.0f - 4.0f * fabsf_(p2 - 0.5f), q = p1 + (wi == 6 ? 0.12f : 0.35f) * m;
        q -= (float)(int)q;
        if (q < 0.0f)
            q += 1.0f;
        return 1.0f - 4.0f * fabsf_(q - 0.5f);
    }
    }
}

static void oled_scope(void)             /* PANEL: das echte Ausgangssignal, auf einen Nulldurchgang getriggert */
{
    uint32_t w = scope_w, i, start = w - 240u, best = w - 240u;
    float pk = 0.0f, g, px = 0, py = 0;
    int j;
    col3 teal = c3(C_WHITE);             /* SPIRALED reface: the ink line */
    for (i = w - 600u; i != w - 240u; i++) {   /* der letzte steigende Nulldurchgang vor dem Fenster */
        float a = scope_ring[(i - 1u) % SCOPE_N], b = scope_ring[i % SCOPE_N];
        if (a <= 0.0f && b > 0.0f)
            best = i;
    }
    start = best;
    for (j = 0; j < 216; j++) {
        float v = fabsf_(scope_ring[(start + (uint32_t)j) % SCOPE_N]);
        if (v > pk)
            pk = v;
    }
    oled_grid();
    if (pk < 0.002f) {                   /* still: (SPIRAL) nothing but the grid */
    } else {
        g = 34.0f / (pk < 0.08f ? 0.08f : pk);
        for (j = 0; j < 216; j++) {
            float y = 50.0f - scope_ring[(start + (uint32_t)j) % SCOPE_N] * g, x = 12.0f + (float)j;
            y = y < 10.0f ? 10.0f : y > 90.0f ? 90.0f : y;
            fill_col((int32_t)x, y, 50.0f, teal, 0.10f);
            if (j)
                neon(px, py, x, y, teal, 1.0f);
            px = x;
            py = y;
        }
    }
    oled_title("VOICE", "");
}

static void oled_filter(void)            /* die Filterkurve, wie sie gerade wirklich steht (Hüllkurve, Modulatoren, Tasten):
                                          * sie atmet mit; wo der CUTOFF-Regler steht, zeigt eine blasse Linie
                                          * (SPIRALED: in the shape of the picked filter; a sketch, not a measurement) */
{
    float knob = (float)edit.p[P_CUTOFF] / 127.0f, q = (float)edit.p[P_RESON] / 127.0f;
    float hp = edit.p[P_HPCUT] ? (float)edit.p[P_HPCUT] / 127.0f : 0.0f, px = 0, py = 0, fc, peak_y = 90.0f, peak_x = 14.0f;
    int ft = mn_list_index(P_FTYPE, edit.p[P_FTYPE]);
    float slope = ft == FT_LADDER ? 24.0f - 12.0f * (float)edit.p[P_FSLOPE] / 127.0f : ft == FT_DIODE ? 24.0f : 12.0f;
    float morph = (float)edit.p[P_FMORPH] / 127.0f, hq = (float)edit.p[P_HPRES] / 127.0f;
    col3 teal = c3(C_WHITE), yel = c3(C_YEL);   /* SPIRALED reface: ink curve, red marks */
    int32_t x, y;
    fc = eng.cut_hz > 0.0f && eng.ae.stage ? sat01(fm_log2f(eng.cut_hz / 20.0f) / 10.0f) : knob;
    if (ft == FT_MS20 && edit.p[P_FWIDTH]) {   /* SPIRALED: WIDTH: the high pass under the cutoff */
        float h = sat01(fc - mn_width_oct(edit.p[P_FWIDTH]) / 10.0f);
        hp = h > hp ? h : hp;
    }
    oled_grid();
    for (y = 12; y < 90; y += 3)         /* der Regler: gestrichelt */
        px_blend(14 + (int32_t)(knob * 212.0f), y, yel, 0.6f);
    for (x = 0; x <= 212; x++) {
        float f = (float)x / 212.0f, d = (f - fc) * 10.0f, db, yy, bump;
        bump = d < 0.0f ? q * 18.0f * fm_exp2f(d * 3.0f) : q * 18.0f * fm_exp2f(-d * 6.0f);
        if (ft == FT_SVF) {              /* LP -> BP -> HP: 12 dB/oct on the side(s) it cuts */
            float lp = d < 0.0f ? 0.0f : -d * 12.0f, hpd = d > 0.0f ? 0.0f : d * 12.0f;
            float bp = (d < 0.0f ? d : -d) * 6.0f, m = morph * 2.0f;
            db = bump + (m < 1.0f ? lp + (bp - lp) * m : bp + (hpd - bp) * (m - 1.0f));
        } else {
            db = bump - (d > 0.0f ? d * slope : 0.0f);
            if (ft == FT_DIODE && d < 0.0f && d > -3.3f)   /* its stages load each other: a soft slope below cutoff */
                db -= (d + 3.3f) * 6.0f;
            else if (ft == FT_DIODE && d >= 0.0f)
                db -= 20.0f;
        }
        if (hp > 0.0f && f < hp)
            db -= (hp - f) * 120.0f;
        if (ft == FT_MS20 && hp > 0.0f)  /* MS-20: its high pass resonates too */
            db += hq * 18.0f * fm_exp2f(-fabsf_(f - hp) * 10.0f * (f < hp ? 6.0f : 3.0f));
        yy = 44.0f - db * 1.1f;
        yy = yy < 10.0f ? 10.0f : yy > 90.0f ? 90.0f : yy;
        if (yy < peak_y) {
            peak_y = yy;
            peak_x = 14.0f + (float)x;
        }
        fill_col(14 + x, yy, 90.0f, teal, 0.13f);
        if (x)
            neon(px, py, 14.0f + (float)x, yy, teal, 1.0f);
        px = 14.0f + (float)x;
        py = yy;
    }
    if (q > 0.08f) {                     /* die Resonanzspitze glüht */
        bloom(peak_x, peak_y, 6.0f + q * 6.0f, yel, 0.5f + 0.4f * q);
        aa_disc(peak_x, peak_y, 2.0f, yel, 1.0f);
    }
    {
        char t[16], a[20] = "";
        hz_text(eng.cut_hz > 0.0f && eng.ae.stage ? eng.cut_hz : mn_cutoff_hz(edit.p[P_CUTOFF]), t);
        text_cat(a, MN_FT_NAME[ft]);
        if (ft == FT_SVF) {
            int v = edit.p[P_FMORPH];
            text_cat(a, v < 6 ? " LP" : v < 58 ? " LP-BP" : v < 70 ? " BP" : v < 122 ? " BP-HP" : " HP");
        } else {
            text_cat(a, " ");
            int_text(ft == FT_LADDER ? 24 - (edit.p[P_FSLOPE] * 12 + 63) / 127 : ft == FT_DIODE ? 24 : 12, a + txt_len(a));
            text_cat(a, "DB");
        }
        oled_title(a, t);
    }
}

/* SPIRALED: the attack's shape (CURVE): how high at t (0 .. 1) */
static float attack_at(float t)
{
    float k = mn_curve_k(edit.p[P_ECURVE]);
    if (k == 0.0f)
        return t;
    return (1.0f - fm_exp2f(-k * 1.4427f * t)) / (1.0f - fm_exp2f(-k * 1.4427f));
}
static float attack_t(float lv)          /* and the other way round */
{
    float lo = 0.0f, hi = 1.0f;
    int i;
    for (i = 0; i < 10; i++) {
        float m = 0.5f * (lo + hi);
        if (attack_at(m) < lv)
            lo = m;
        else
            hi = m;
    }
    return lo;
}

static float env_parts(int filt, float *w)   /* the four parts' widths (roots of their times), and their sum */
{
    const uint8_t *p = edit.p;
    int tm = filt ? p[P_FTIME] : p[P_ATIME];
    float sc = tm < 64 ? fm_exp2f(-((float)tm - 64.0f) / 63.0f * 3.3219f) : fm_exp2f(-((float)tm - 64.0f) / 63.0f * 2.585f);
    w[0] = fm_sqrtf(mn_env_ms(filt ? p[P_FA] : p[P_AA], 1) * sc);
    w[1] = fm_sqrtf(mn_env_ms(filt ? p[P_FD] : p[P_AD], 0) * sc);
    w[2] = fm_sqrtf(300.0f);
    w[3] = fm_sqrtf(mn_env_ms(filt ? p[P_FR] : p[P_AR], 0) * sc);
    return w[0] + w[1] + w[2] + w[3];
}

/* eine ADSR-Kurve; dazu wo die Hüllkurve gerade steht (SPIRALED: tot = the time that fills the width; line its color) */
static void env_curve(int filt, float tot, col3 line)
{
    const uint8_t *p = edit.p;
    int s = filt ? p[P_FS] : p[P_AS];
    const mn_adsr *env = filt ? &eng.fe : &eng.ae;
    float wp[4], own = env_parts(filt, wp), sl = (float)s / 127.0f;
    float X0 = 14.0f, W = 212.0f * own / tot, Y0 = 16.0f, H = 70.0f, xa, xd, xs, xr, px = X0, py = Y0 + H;
    col3 yel = c3(C_YEL);
    int i;
    xa = X0 + wp[0] / own * W;
    xd = xa + wp[1] / own * W;
    xs = xd + wp[2] / own * W;
    xr = X0 + W;
    for (i = 1; i <= 64; i++) {          /* die Kurve, Stück für Stück, mit Fläche */
        float t = (float)i / 64.0f, x, lv;
        x = X0 + t * W;
        if (x <= xa)
            lv = attack_at((x - X0) / (xa - X0 + 0.01f));
        else if (x <= xd)
            lv = sl + (1.0f - sl) * fm_exp2f(-(x - xa) / (xd - xa + 0.01f) * 6.0f);
        else if (x <= xs)
            lv = sl + (1.0f - sl) * 0.0156f;
        else
            lv = sl * fm_exp2f(-(x - xs) / (xr - xs + 0.01f) * 6.0f);
        {
            float y = Y0 + H - lv * H;
            int32_t c;
            for (c = (int32_t)px; c < (int32_t)x; c++)
                fill_col(c, py + (y - py) * ((float)c - px) / (x - px + 0.01f), Y0 + H, line, 0.12f);
            neon(px, py, x, y, line, 1.0f);
            px = x;
            py = y;
        }
    }
    if (env->stage) {                    /* wo sie gerade steht: ein leuchtender Punkt */
        float lv = env->level, x;
        if (env->stage == 1)
            x = X0 + (xa - X0) * attack_t(lv / env->pk);
        else if (env->stage == 2)
            x = sl < 0.999f ? xa + (xd - xa) * sat01((1.0f - lv) / (1.0f - sl + 1e-4f)) : xd;
        else
            x = xs + (xr - xs) * sat01(1.0f - lv / (sl > 0.02f ? sl : 0.02f));
        bloom(x, Y0 + H - lv * H, 9.0f, yel, 0.9f);
        aa_disc(x, Y0 + H - lv * H, 2.2f, yel, 1.0f);
    }
}

static void oled_env(int filt)
{
    float w[4];
    oled_grid();
    env_curve(filt, env_parts(filt, w), c3(C_WHITE));
    oled_title(filt ? "EG1 (FILT) ADSR" : "EG2 (AMP) ADSR", 0);
}

/* SPIRALED: EG TIME: both, on the same scale (EG1 red, EG2 blue) */
static void oled_egt(void)
{
    float w[4], a = env_parts(1, w), b = env_parts(0, w), tot = a > b ? a : b;
    oled_grid();
    env_curve(0, tot, c3(C_TEAL));
    env_curve(1, tot, c3(C_YEL));
    cv_text(12, 7, &FONT_XS, "EG1", C_YEL);
    cv_text(12 + text_w(&FONT_XS, "EG1 "), 7, &FONT_XS, "EG2", C_TEAL);
}

/* die Ziele: Balken nach links und rechts, das gewählte gelb (SPIRALED: past HPF the list turns to the MOD panel:
 * M1..M3 RATE, LVL; and it serves EG1/EG2 as sources too) */
/* SPIRALED (DEST work): all 35 destinations, two to a row as before, in the order the sound travels (voice, filter, amp
 * and EGs, DIRT, MOD, TIME, then each LFO's RATE and LVL side by side). K1 (DEST) moves the red name; the rows scroll to
 * keep it in view (8 rows, 16 destinations show; a thin bar on the right shows where you are); K2 (LVL) sets it */
static void oled_dest(int m, const char *who, const char *right)
{
    static uint8_t top[MN_NSRC];         /* the first row shown, per page */
    enum { ROWS = 7, NROW = (MN_NDEST + 1) / 2, Y0 = 19, DY = 11, NAMEW = 58, HW = 24, BY = 5 };   /* SPIRALED: the
                                          * names one size up (FONT_XS; were FONT_T): 7 rows of two (were 8) */
    int r, c, sel = ui.dest[m], srow = sel / 2;
    (void)who;
    if (srow < top[m])
        top[m] = (uint8_t)srow;
    if (srow >= top[m] + ROWS)
        top[m] = (uint8_t)(srow - ROWS + 1);
    cv_text(12, 7, &FONT_T, "DESTINATION", C_OLED_DIM);
    if (right)
        cv_text(230 - text_w(&FONT_T, right), 7, &FONT_T, right, C_OLED_DIM);
    for (r = 0; r < ROWS && top[m] + r < NROW; r++)
        for (c = 0; c < 2; c++) {
            int d = (top[m] + r) * 2 + c, y = Y0 + r * DY, x0 = 12 + c * 112, mid = x0 + NAMEW + HW, x, v, w;
            if (d >= MN_NDEST)
                continue;
            v = edit.lvl[m][d];
            w = (v - 64) * HW / 63;
            cv_text(x0, y, &FONT_XS, MN_DEST_NAME[d], d == sel ? C_YEL : v != 64 ? C_WHITE : C_OLED_DIM);
            for (x = mid - HW; x <= mid + HW; x++)
                px_blend(x, y + BY, x == mid ? c3(C_SUB) : c3(C_LINE), 1.0f);
            if (v != 64) {
                col3 col = d == sel ? c3(C_YEL) : c3(C_TEAL);
                if (w == 0)
                    w = v > 64 ? 1 : -1;
                rrect(w > 0 ? mid : mid + w, y + BY - 2, w > 0 ? w + 1 : -w + 1, 5, 2.0f, col, col, 1.0f);
            }
        }
    {   /* where you are in the whole list */
        int h = ROWS * DY, th = h * ROWS / NROW, ty = (h - th) * top[m] / (NROW - ROWS);
        for (r = 0; r < h; r++)
            px_blend(237, Y0 - 1 + r, r >= ty && r < ty + th ? c3(C_WHITE) : c3(C_LINE), 1.0f);
    }
}

static void oled_mod(int m, int dest_page)
{
    int mode = mode_of(m), i;
    col3 teal = c3(C_TEAL), yel = c3(C_YEL);
    char t[24] = "MOD";                  /* SPIRALED (MOD1..MOD3; were LFO1..LFO3, before that M1..M3) */
    t[3] = (char)('1' + m);
    t[4] = 0;
    if (dest_page) {
        oled_dest(m, t, MN_MODE_NAME[mode]);
        return;
    }
    if (mode == MODE_STEP) {             /* die Step-Werte als Säulen; die laufende leuchtet */
        int cnt = scount(m), cur = mn_mod_step(&eng, m) % cnt;
        for (i = 0; i < cnt; i++) {
            int32_t w = 212 / cnt, x = 14 + i * w, h = edit.mstep[m][i] * 62 / 127;
            col3 c = i == ui.msel[m] ? yel : teal;
            float al = i == cur ? 1.0f : 0.55f;
            if (h > 0)
                rrect(x + 1, 88 - h, w - 3, h + 1, 2.0f, c, c, al * (i == cur ? 1.0f : 0.6f));
            if (i == cur)
                bloom((float)x + (float)w * 0.5f, (float)(88 - h), 10.0f, c, 0.8f);
        }
        oled_title(t, MN_MODE_NAME[mode]);
        return;
    }
    {   /* LFO, Hüllkurve, Zufall: der Ausgang über die Zeit, mit Fläche zur Nulllinie */
        int32_t x;
        float px = 0, py = 0;
        oled_grid();
        for (x = 0; x < 96; x++) {
            float v = ui.scope[m][(ui.scope_pos + (uint32_t)x) % 96u];
            float nx = 14.0f + (float)x * 2.22f, ny = 50.0f - v * 32.0f;
            int32_t c;
            if (x) {
                for (c = (int32_t)px; c < (int32_t)nx; c++)
                    fill_col(c, py + (ny - py) * ((float)c - px) / (nx - px), 50.0f, teal, 0.16f);
                neon(px, py, nx, ny, c3(C_WHITE), 1.0f);
            }
            px = nx;
            py = ny;
        }
        bloom(px, py, 9.0f, yel, 0.9f);
        aa_disc(px, py, 2.2f, yel, 1.0f);
        oled_title(t, MN_MODE_NAME[mode]);
    }
}

static void oled_fx(void)                /* die Kette FX1 -> FX2 -> FX3: die Blöcke leuchten mit ihrer Mischung */
{
    static const char *const T[3] = {"DIRT", "MOD", "TIME"};
    col3 teal = c3(C_TEAL), yel = c3(C_YEL);
    int i;
    const uint8_t *ord = MN_FXORD[mn_list_index(P_FXORD, edit.p[P_FXORD])];   /* SPIRALED: in the patch's order */
    for (i = 0; i < 3; i++) {
        int b = ord[i], up = ui.grab == b + 1;   /* (SPIRALED: picked up: lifted, solid) */
        int32_t x = 12 + i * 76, y0 = up ? -6 : 0;
        int on = ui.page == PG_FX1 + b || ui.page == PG_FXP || up;
        int mix = edit.p[b == 0 ? P_X1MIX : b == 1 ? P_X2MIX : P_X3MIX];
        float lit = up ? 1.0f : (float)mix / 127.0f;
        const char *nm = b == 0 ? MN_X1_NAME[mn_list_index(P_X1TYPE, edit.p[P_X1TYPE])]
                         : b == 1 ? MN_X2_NAME[mn_list_index(P_X2TYPE, edit.p[P_X2TYPE])]
                                  : MN_X3_NAME[mn_list_index(P_X3TYPE, edit.p[P_X3TYPE])];
        if (on)                          /* SPIRALED reface: a red edge on the block you are on; flat tint */
            rrect(x - 1, 17 + y0, 68, 52, 7.0f, yel, yel, 1.0f);
        rrect(x, 18 + y0, 66, 50, 6.0f, mix3(c3(C_TINT), up ? yel : teal, lit * 0.10f), mix3(c3(C_TINT), up ? yel : teal, lit * 0.10f), 1.0f);
        if (lit > 0.01f)
            bloom((float)x + 33.0f, 43.0f + (float)y0, 26.0f, up ? yel : teal, lit * 0.35f);
        if (on)
            text_glow(x + 33 - text_w(&FONT_XS, T[b]) / 2, 23 + y0, &FONT_XS, T[b], C_YEL, C_YEL_DIM);
        else
            ctext(x + 33, 23 + y0, &FONT_XS, T[b], C_OLED_DIM);
        ctext(x + 33, 42 + y0, &FONT_XS, nm, mix || up ? C_WHITE : C_OLED_DIM);
        rrect(x + 4, 76, 58, 5, 2.5f, c3(C_LINE), c3(C_LINE), 1.0f);
        if (mix)
            rrect(x + 4, 76, 4 + mix * 54 / 127, 5, 2.5f, teal, teal, 1.0f);
        if (i < 2) {
            neon((float)(x + 67), 43.0f, (float)(x + 75), 43.0f, c3(C_WHITE), 0.9f);
        }
    }
    cv_text(12, 84, &FONT_XS, "TURN ALGO", C_OLED_DIM);   /* SPIRALED: ALGO is the knob that picks the order */
}

static void oled_glo(void)
{
    char t[32] = "";
    col3 teal = c3(C_TEAL);
    int_text((int32_t)(mn_bpm(&eng) + 0.5f), t);
    cv_text(14, 10, &APP_BIG_FONT, t, C_WHITE);
    cv_text(16 + text_w(&APP_BIG_FONT, t), 28, &FONT_XS, eng.ext ? "BPM  MIDI CLOCK" : "BPM", C_TEAL);
    cv_text(130, 12, &FONT_XS, "KEYS", C_OLED_DIM);
    {
        char nn[12] = "";
        note_text(key_base(), nn);
        text_cat(nn, "-");
        note_text(key_base() + NKEYS - 1, nn + txt_len(nn));
        cv_text(166, 12, &FONT_XS, nn, C_WHITE);
    }
    {   /* die Rechenlast als leuchtender Balken */
        uint32_t cpu = plat_cpu_pct();
        char c[24] = "CPU ";
        int_text((int32_t)cpu, c + 4);
        text_cat(c, "%");
        if (eng.eco)
            text_cat(c, "  ECO");
        cv_text(14, 56, &FONT_XS, c, cpu > 80u ? C_RED : C_WHITE);
        rrect(14, 70, 212, 6, 3.0f, c3(C_LINE), c3(C_LINE), 1.0f);
        rrect(14, 70, 6 + (int32_t)(cpu > 100u ? 100u : cpu) * 206 / 100, 6, 3.0f,
              cpu > 80u ? c3(C_RED) : teal, cpu > 80u ? c3(C_RED) : teal, 1.0f);
    }
    cv_text(14, 82, &FONT_XS, "SPIRALED V" APP_VERSION, C_OLED_DIM);
}

static void oled_save(void)              /* SPIRALED: SAVE TO nn, the name being typed, what it replaces */
{
    char t[8] = " TO ";
    const mn_patch *p = slot_patch(ui.save_slot);
    int i, x0 = 120 - 7 * 20 / 2, w;
    t[4] = (char)('0' + (ui.save_slot + 1) / 10);
    t[5] = (char)('0' + (ui.save_slot + 1) % 10);
    t[6] = 0;
    w = text_w(&FONT_B, "SAVE") + text_w(&FONT_B, t);
    cv_text(cv_text(120 - w / 2, 6, &FONT_B, "SAVE", C_YEL), 6, &FONT_B, t, C_WHITE);
    for (i = 0; i < MN_NAMELEN - 1; i++) {   /* one box per letter; the one K1 is on in red, underlined */
        char c[2] = {ui.sname[i], 0};
        int x = x0 + i * 20, cur = i == ui.scur;
        if (c[0] != ' ')
            ctext(x + 10, 28, &APP_BIG_FONT, c, cur ? C_YEL : C_WHITE);
        rrect(x + 3, 60, 14, cur ? 3 : 1, 1.0f, cur ? c3(C_YEL) : c3(C_LINE), cur ? c3(C_YEL) : c3(C_LINE), 1.0f);
    }
    {
        char r[24] = "REPLACES ";
        text_cat(r, p->name);
        ctext(120, 68, &FONT_T, r, C_OLED_DIM);
    }
    ctext(120, 82, &FONT_T, "K1 LETTER   K2 CHANGE   PRESET SLOT   SAVE OK", C_OLED_DIM);
}

static int oled_animated(void)           /* diese Seiten bewegen sich: das OLED jeden zweiten Frame neu */
{
    return ui.page == PG_MAIN || ui.page == PG_MAIN2 || ui.page == PG_MAIN3 || ui.page == PG_FILTER || ui.page == PG_FILT2 || ui.page == PG_FCHAR || ui.page == PG_FENV
           || ui.page == PG_AENV || ui.page == PG_EGT
           || ui.page == PG_SET1 || ui.page == PG_SET2 || mod_of_page(ui.page) >= 0
           || ui.page == PG_GLO1 || ui.page == PG_GLO2;
}

static void oled_random(void)            /* SPIRALED: the RANDOM popup: K1 picks, GLO chooses */
{
    static const char *const ROW[6] = {"RAND LITE", "RAND MED", "RAND WILD", "INIT", "UNDO", "CANCEL"};
    int i;
    ctext(120, 10, &FONT_B, "TURN K1 TO PICK", C_YEL);
    for (i = 0; i < 6; i++) {            /* two columns, three rows: LITE MED / WILD INIT / UNDO CANCEL */
        int on = i == ui.rnd_pick, col = i & 1, row = i >> 1;
        char t[12] = "";
        text_cat(t, on ? "> " : "  ");
        text_cat(t, ROW[i]);
        ctext(col ? 170 : 70, 34 + row * 22, &FONT_T, t, on ? C_YEL : C_WHITE);
    }
    ctext(120, 106, &FONT_T, "K1 PICK   GLO OK", C_OLED_DIM);
}

static void draw_oled(void)
{
    int m = mod_of_page(ui.page);
    oled_bezel();
    if (ui.rnd_open)
        oled_random();
    else if (ui.saving)
        oled_save();
    else if (m >= 0)
        oled_mod(m, (ui.page - PG_M1) & 1);
    else
        switch (ui.page) {
        case PG_MAIN:
        case PG_MAIN2:
        case PG_MAIN3: oled_scope(); break;
        case PG_FILTER:
        case PG_FILT2:
        case PG_FCHAR: oled_filter(); break;
        case PG_FENV: oled_env(1); break;
        case PG_EGT: oled_egt(); break;
        case PG_E1D: oled_dest(MN_SRC_EG1, "EG1 (FILT)", 0); break;   /* SPIRALED */
        case PG_E2D: oled_dest(MN_SRC_EG1 + 1, "EG2 (AMP)", 0); break;
        case PG_AENV:
        case PG_SET1:
        case PG_SET2: oled_env(0); break;
        case PG_FX1:
        case PG_FX2:
        case PG_FX3:
        case PG_FXP: oled_fx(); break;
        default: oled_glo(); break;
        }
    oled_glass();
}

/* ---- der Akku: ein kleines Batteriesymbol mit drei Segmenten (plat_battery: 0..3; 4: USB versorgt das FM-1, dann
 *      ein Blitz; -1: noch nicht gelesen, nur der Umriss). Ein leerer Akku blinkt rot ---- */
static void draw_battery(float x, float y)
{
    int b = plat_battery(), i;
    col3 teal = c3(C_WHITE), frame = b < 0 ? c3(C_LINE) : c3(C_WHITE);   /* SPIRALED reface: ink, low = red */
    float w = 19.0f, h = 8.0f;
    rrect((int32_t)x, (int32_t)y, (int32_t)w, (int32_t)h, 2.0f, frame, frame, 1.0f);
    rrect((int32_t)x + 1, (int32_t)y + 1, (int32_t)w - 2, (int32_t)h - 2, 1.5f, c3(C_PANEL), c3(C_PANEL), 1.0f);
    rrect((int32_t)(x + w), (int32_t)y + 2, 2, (int32_t)h - 4, 0.8f, frame, frame, 1.0f);   /* der Pol */
    if (b == 4) {                        /* USB: ein Blitz, der Akku wird geladen oder nicht gebraucht */
        aa_line(x + 10.5f, y + 1.5f, x + 7.5f, y + 4.2f, teal, 1.0f);
        aa_line(x + 7.5f, y + 4.2f, x + 11.0f, y + 4.0f, teal, 1.0f);
        aa_line(x + 11.0f, y + 4.0f, x + 8.0f, y + 6.6f, teal, 1.0f);
        bloom(x + 9.5f, y + 4.0f, 6.0f, teal, 0.35f);
        return;
    }
    if (b < 0)
        return;
    if (b == 0) {                        /* leer: ein roter Rest, der blinkt */
        if ((plat_ms() / 500u) & 1u) {
            rrect((int32_t)x + 2, (int32_t)y + 2, 3, (int32_t)h - 4, 0.8f, c3(C_RED), c3(C_RED), 1.0f);
            bloom(x + 3.5f, y + 4.0f, 5.0f, c3(C_RED), 0.5f);
        }
        return;
    }
    for (i = 0; i < 3; i++) {            /* die Segmente: voll türkis, ein letztes gelb */
        col3 c = b == 1 ? c3(C_YEL) : teal;
        int on = i < b;
        rrect((int32_t)x + 2 + i * 5, (int32_t)y + 2, 4, (int32_t)h - 4, 0.8f,
              on ? c : c3(C_PANEL), on ? c : c3(C_PANEL), 1.0f);
    }
    if (b >= 1)
        bloom(x + 2.0f + (float)b * 2.5f, y + 4.0f, 7.0f, b == 1 ? c3(C_YEL) : teal, 0.18f);
}

/* ---- der Kopf: der Name leuchtet, der Platz, ein Pegel, das Tempo, der Transport ---- */
static void draw_head(uint32_t now)
{
    col3 yel = c3(C_YEL);
    char t[24];
    int32_t x;
    cv_begin(240, 30, C_PANEL);
    panel_bg(0, 30, 0);
    if (now < ui.msg_until) {
        x = cv_text(8, 3, &FONT_B, ui.msg[0], C_WHITE);
        text_glow(x + 8, 3, &FONT_B, ui.msg[1], C_YEL, C_YEL_DIM);
    } else {
        cv_text(8, 2, &FONT_B, "SPIRALED", C_WHITE);   /* SPIRALED reface: the name in ink; no MONO SYNTH */
        /* der Platz als Schild (SPIRALED reface: a hairline box; red when edited) */
        t[0] = (char)('0' + (set.slot + 1) / 10);
        t[1] = (char)('0' + (set.slot + 1) % 10);
        t[2] = set.edited ? '*' : 0;
        t[3] = 0;
        rrect(124, 6, 30, 18, 3.0f, set.edited ? yel : c3(C_WHITE), set.edited ? yel : c3(C_WHITE), 1.0f);
        rrect(125, 7, 28, 16, 2.0f, c3(C_PANEL), c3(C_PANEL), 1.0f);
        ctext(139, 9, &FONT_XS, t, set.edited ? C_YEL : C_WHITE);
        /* der Pegel: acht Segmente (SPIRALED reface: ink, the last red) */
        {
            float pk = out_peak, lv = fm_sqrtf(pk < 1.0f ? pk : 1.0f) * 8.0f;
            int i;
            for (i = 0; i < 8; i++) {
                col3 c = i < 7 ? c3(C_WHITE) : yel;
                int on = (float)i < lv;
                rrect(160 + i * 4, 9, 2, 12, 0.5f, on ? c : c3(C_LINE), on ? c : c3(C_LINE), 1.0f);
            }
        }
        t[0] = 0;
        int_text((int32_t)(mn_bpm(&eng) + 0.5f), t);
        cv_text(212 - text_w(&FONT_XS, t), 9, &FONT_XS, t, eng.ext ? C_TEAL : C_WHITE);
    }
    draw_battery(9.0f, 19.0f);           /* der Akku, unter dem Namen, auf jeder Seite (auch bei Meldungen) */
    /* die Kante (SPIRALED reface: a hairline) */
    for (x = 8; x < 232; x++)
        px_blend(x, 29, c3(C_WHITE), 0.8f);
    cv_blit(0, 0);
}

/* ---- die Mitte: die Seite und ihre vier Regler ---- */
static void draw_mid(uint32_t now)
{
    int gi, gn, i;
    cv_begin(240, 110, C_PANEL);
    panel_bg(0, 110, 30);
    {
        int32_t x = 8 + text_w(&FONT_XS, PAGE_NAME[ui.page]);
        text_glow(8, 3, &FONT_XS, PAGE_NAME[ui.page], C_YEL, C_YEL_DIM);
        cv_text(x + 8, 3, &FONT_XS, edit.name, C_SUB);
    }
    group_of(ui.page, &gi, &gn);
    if (ui.page >= PG_FX1 && ui.page <= PG_FXP)   /* SPIRALED: the FX dots follow the chain's order */
        gi = fx_pos_of(ui.page);
    for (i = 0; i < gn && gn > 1; i++) {     /* wo in der Gruppe: Leuchtpunkte */
        float x = 232.0f - (float)(gn - 1 - i) * 9.0f;
        if (i == gi) {
            bloom(x, 7.5f, 5.0f, c3(C_YEL), 0.8f);
            aa_disc(x, 7.5f, 2.4f, c3(C_YEL), 1.0f);
        } else {
            aa_disc(x, 7.5f, 2.0f, c3(C_LINE), 1.0f);
        }
    }
    if (now < ui.big_until) {
        bloom(120.0f, 56.0f, 70.0f, c3(C_YEL), 0.12f);
        ctext(120, 26, &FONT_XS, ui.big[1], C_SUB);
        text_glow(120 - text_w(&APP_BIG_FONT, ui.big[0]) / 2, 44, &APP_BIG_FONT, ui.big[0], C_YEL, C_YEL_DIM);
    } else {
        for (i = 0; i < 4; i++)
            draw_knob(i, 33 + i * 58, 16, now);
    }
    cv_blit(0, 30);
}

static void draw(uint32_t mask)
{
    uint32_t now = plat_ms();
    if (mask & R_HEAD)
        draw_head(now);
    if (mask & R_MID)
        draw_mid(now);
    if (mask & R_OLED) {
        cv_begin(240, 100, C_PANEL);
        panel_bg(0, 100, 140);
        draw_oled();
        cv_blit(0, 140);
    }
}

/* ---- SPIRALED: the intro, abstracted from the Blister Pop logo (two dotted discs over a head in profile). Four
 * dark-blue lines slide in from the right and settle; then, from the left, a red nose (angled), a half-oval eyebrow
 * and an ear draw themselves in; SPIRALED shows at the end. On the warm off-white, no glow. ---- */
#define INTRO_MS 5200u                   /* SPIRALED: drawn by ~2 s, then the logo holds (was 2600: twice as long, Jimmy) */

/* a thick line with round ends (a capsule), antialiased */
static void cap_line(float x0, float y0, float x1, float y1, float w, col3 c, float a)
{
    float hw = w * 0.5f, dx = x1 - x0, dy = y1 - y0, ll = dx * dx + dy * dy;
    int32_t x, y, xa = (int32_t)((x0 < x1 ? x0 : x1) - hw - 1.0f), xb = (int32_t)((x0 > x1 ? x0 : x1) + hw + 1.0f);
    int32_t ya = (int32_t)((y0 < y1 ? y0 : y1) - hw - 1.0f), yb = (int32_t)((y0 > y1 ? y0 : y1) + hw + 1.0f);
    for (y = ya; y <= yb; y++)
        for (x = xa; x <= xb; x++) {
            float px = (float)x + 0.5f - x0, py = (float)y + 0.5f - y0, t = ll > 0.0f ? (px * dx + py * dy) / ll : 0.0f;
            float ex, ey;
            t = sat01(t);
            ex = px - t * dx;
            ey = py - t * dy;
            {
                float cov = sat01(hw - fm_sqrtf(ex * ex + ey * ey) + 0.5f);
                if (cov > 0.0f)
                    px_blend(x, y, c, a * cov);
            }
        }
}

/* a stroke along n points, drawn in up to fraction f of its length (0 .. 1) */
static void stroke_in(const float *pt, int n, float f, float w, col3 c)
{
    float tot = 0.0f, done = 0.0f, want;
    int i;
    if (f <= 0.0f)
        return;
    for (i = 1; i < n; i++) {
        float dx = pt[2 * i] - pt[2 * i - 2], dy = pt[2 * i + 1] - pt[2 * i - 1];
        tot += fm_sqrtf(dx * dx + dy * dy);
    }
    want = tot * sat01(f);
    for (i = 1; i < n && done < want; i++) {
        float x0 = pt[2 * i - 2], y0 = pt[2 * i - 1], dx = pt[2 * i] - x0, dy = pt[2 * i + 1] - y0;
        float l = fm_sqrtf(dx * dx + dy * dy), k = l > 0.0f && done + l > want ? (want - done) / l : 1.0f;
        cap_line(x0, y0, x0 + dx * k, y0 + dy * k, w, c, 1.0f);
        done += l;
    }
}

/* points along an ellipse from angle a0 to a1 (degrees: 0 = right, 90 = down) */
static int ell_pts(float *pt, float cx, float cy, float rx, float ry, float a0, float a1, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        float a = (a0 + (a1 - a0) * (float)i / (float)(n - 1)) * 0.0174533f;
        pt[2 * i] = cx + rx * fm_cosf(a);
        pt[2 * i + 1] = cy + ry * fm_sinf(a);
    }
    return n;
}

static float ease_out(float x) { x = sat01(x); return 1.0f - (1.0f - x) * (1.0f - x) * (1.0f - x); }

static void intro_scene(float t, int32_t y0, int32_t h)
{
    static const float LY[4] = {52.0f, 66.0f, 80.0f, 94.0f}, LX0[4] = {58.0f, 40.0f, 40.0f, 58.0f},
                       LX1[4] = {182.0f, 200.0f, 200.0f, 182.0f};   /* two discs, abstracted: short, long, long, short */
    static const float NOSE[] = {58.0f, 112.0f, 44.0f, 140.0f, 58.0f, 146.0f};   /* angled, as in the logo */
    col3 blue = c3(C_TEAL), red = c3(C_YEL);
    float pt[2 * 24];
    int i, n;
    (void)h;
    cv_oy = -y0;                          /* in screen coordinates: this strip is y0 .. y0+h */
    panel_bg(y0, h, y0);
    for (i = 0; i < 4; i++) {            /* the lines slide in from the right, one after another, and settle */
        float e = ease_out((t - 0.08f * (float)i) / 0.5f), off = (1.0f - e) * 220.0f;
        if (e > 0.0f)
            cap_line(LX0[i] + off, LY[i], LX1[i] + off, LY[i], 5.0f, blue, sat01(e * 3.0f));
    }
    stroke_in(NOSE, 3, (t - 0.75f) / 0.3f, 4.0f, red);   /* then from the left: the nose, */
    n = ell_pts(pt, 96.0f, 128.0f, 20.0f, 9.0f, 180.0f, 360.0f, 16);   /* a half-oval eyebrow, */
    stroke_in(pt, n, (t - 1.0f) / 0.3f, 4.0f, red);
    n = ell_pts(pt, 166.0f, 132.0f, 13.0f, 20.0f, -100.0f, 120.0f, 22);   /* and an ear (open to the face) */
    stroke_in(pt, n, (t - 1.25f) / 0.35f, 4.0f, red);
    n = ell_pts(pt, 166.0f, 133.0f, 5.0f, 8.0f, -60.0f, 100.0f, 10);   /* (its inner curl) */
    stroke_in(pt, n, (t - 1.5f) / 0.2f, 3.0f, red);
    {
        float a = sat01((t - 1.7f) / 0.35f);   /* SPIRALED shows at the end */
        if (a > 0.0f) {
            cv_text(120 - text_w(&APP_BIG_FONT, "SPIRALED") / 2, 168, &APP_BIG_FONT, "SPIRALED",
                    c565(mix3(c3(C_PANEL), blue, a)));
            ctext(120, 204, &FONT_XS, "by blisterpop, after MONSUN", c565(mix3(c3(C_PANEL), c3(C_SUB), a)));
            ctext(120, 220, &FONT_XS, "V" APP_VERSION, c565(mix3(c3(C_PANEL), c3(C_SUB), a)));
        }
    }
    cv_oy = 0;
}

static void intro_draw(float t)
{
    cv_begin(240, 110, C_PANEL);
    intro_scene(t, 0, 110);
    cv_blit(0, 0);
    cv_begin(240, 110, C_PANEL);
    intro_scene(t, 110, 110);
    cv_blit(0, 110);
    cv_begin(240, 20, C_PANEL);
    intro_scene(t, 220, 20);
    cv_blit(0, 220);
}

/* ------------------------------------------------------------ der Vertrag --- */
static int16_t fx_dl[MN_DLY_FRAMES] __attribute__((section(".pool")));
static int16_t fx_dr[MN_DLY_FRAMES] __attribute__((section(".pool")));
static float fx_cho[MN_CHO_FRAMES] __attribute__((section(".pool")));
static float fx_rev[MN_REV_FLOATS] __attribute__((section(".pool")));

void app_init(void)
{
    int i;
    ui.page = PG_FCHAR;                  /* SPIRALED: HOME's first page */
    bank_load(0);
    bank_load(1);
    settings_load();
    mn_init(&eng, SR, &edit);
    mn_fx_memory(&eng, fx_dl, fx_dr, fx_cho, fx_rev);
    eng.bend_range = (float)set.bend;
    for (i = 0; i < NKEYS; i++)
        ui.key_note[i] = -1;
}

/* SPIRALED: backup and restore (app.h APP_BACKUP_OBJS; fm1-base device/backup.c) */
int app_backup_playing(void)             /* a note sounds: no restore now */
{
    return eng.gate != 0;
}

void app_backup_flush(void)              /* what is not saved yet (the settings), saved before a backup */
{
    if (set_dirty)
        settings_save();
}

void app_backup_hold(int on)
{
    bk_hold = (uint8_t)(on != 0);
}

void app_backup_restored(void)           /* everything from the flash again, as at power-on */
{
    bank_load(0);
    bank_load(1);
    settings_load();
    set_dirty = 0;
    mn_changed(&eng);
    eng.bend_range = (float)set.bend;
    ui.redraw |= R_ALL;
    app_say("RESTORED", "FROM BACKUP");
}

static void midi_in(void)                /* im Audio-Interrupt: Noten, Pitch Bend, Clock, Transport */
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu, ty = st & 0xF0u;
        switch (st) {
        case 0xF8u: mn_midi_clock(&eng); continue;
        case 0xFAu:
        case 0xFBu:
        case 0xFCu: continue;            /* (SPIRAL: START / CONTINUE / STOP: nothing to start) */
        default: break;
        }
        if (st >= 0xF0u || (set.mch && (st & 0x0Fu) != set.mch - 1u))
            continue;
        if (ty == 0x90u && d2)
            mn_note_on(&eng, (int)d1, (int)d2);
        else if (ty == 0x80u || ty == 0x90u)
            mn_note_off(&eng, (int)d1);
        else if (ty == 0xE0u)
            mn_bend(&eng, (int)(d2 << 7 | d1));
        else if (ty == 0xB0u && (d1 == 123u || d1 == 120u))
            mn_all_off(&eng);
        else if ((ty == 0xB0u || ty == 0xC0u) && cq_w - cq_r < CQ)
            cq[cq_w++ % CQ] = pkt;       /* die Regler (CC 20 ...), PROGRAM CHANGE: für app_frame */
    }
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    float top = 0.0f;                    /* SPIRALED: this block's peak, either side */
    static float bl[256], br[256];
    float gain = (float)master_q12 * (1.0f / 4096.0f) * 8300000.0f;
    uint32_t i;
    if (n > 256u)
        n = 256u;
    midi_in();
    fast_buttons();
    mn_render(&eng, bl, br, (int)n);
    {
        uint32_t w = scope_w;
        float pk = out_peak * 0.92f;     /* der Pegel fürs Display: Spitze, langsam fallend */
        for (i = 0; i < n; i++) {
            float m = 0.5f * (bl[i] + br[i]), a = m < 0.0f ? -m : m;
            lr[2 * i] = (int32_t)(bl[i] * gain);
            lr[2 * i + 1] = (int32_t)(br[i] * gain);
            scope_ring[(w + i) % SCOPE_N] = m;
            if (a > pk)
                pk = a;
            if (bl[i] > top || -bl[i] > top)
                top = bl[i] < 0.0f ? -bl[i] : bl[i];
            if (br[i] > top || -br[i] > top)
                top = br[i] < 0.0f ? -br[i] : br[i];
        }
        if (top > QUIET_LEVEL)
            quiet_n = 0;
        else if (quiet_n < QUIET_FRAMES)
            quiet_n += n;
        scope_w = w + n;
        out_peak = pk;
    }
}

void app_panic(void)
{
    mn_all_off(&eng);
}

void app_splash(void)                    /* the start screen: the intro's first moment (the empty panel), so the
                                          * animation carries on from it */
{
    lcd_fill(0, 0, 240, 240, C_PANEL);
    intro_draw(0.0f);
}

void app_ui_init(void)
{
    lcd_fill(0, 0, 240, 240, C_PANEL);
    touch_on(1);
    ui.intro = 1;
    ui.intro_at = plat_ms();
    ui.redraw = R_ALL;
}

void app_frame(void)
{
    uint32_t now = plat_ms();
    int32_t m, pk;
    if (ui.intro) {                      /* die Eröffnung: bis sie durch ist, oder eine Taste / ein Knopf drückt */
        uint32_t t = now - ui.intro_at;
        if (t < INTRO_MS && !plat_keys() && !plat_buttons()) {
            intro_draw((float)t * 0.001f);
            plat_lights(0, 0, 0, 0, 0);
            return;
        }
        ui.intro = 0;
        ui.keys = plat_keys();           /* die Taste, die abgebrochen hat, spielt nicht */
        ui.btn = plat_buttons();
        ui.redraw = R_ALL;
    }
    input();
    cc_queue();                          /* MIDI CC / PROGRAM CHANGE */
    lights();
    ui.frame++;
    if (ann_on() && ann_where()) {
        char t[48] = "SPIRALED. ";
        text_cat(t, PAGE_NAME[ui.page]);
        text_cat(t, ". ");
        text_cat(t, edit.name);
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(now);
    if (ui.saving && now > ui.save_until) {
        ui.saving = 0;
        ui.redraw |= R_OLED;
    }
    for (m = 0; m < 3; m++)              /* das Oszilloskop der Modulatoren */
        ui.scope[m][ui.scope_pos] = mn_mod_out(&eng, m);
    ui.scope_pos = (uint8_t)((ui.scope_pos + 1u) % 96u);
    if (oled_animated() && !(ui.frame & 1u))   /* lebende Kurven: 30 Bilder pro Sekunde */
        ui.redraw |= R_OLED;
    pk = (int32_t)(fm_sqrtf(out_peak < 1.0f ? out_peak : 1.0f) * 8.0f);
    if (pk != ui.peak_drawn) {           /* der Pegel im Kopf */
        ui.peak_drawn = pk;
        ui.redraw |= R_HEAD;
    }
    if (ui.msg_until && now >= ui.msg_until) {
        ui.msg_until = 0;
        ui.redraw |= R_HEAD;
    }
    if (ui.big_until && now >= ui.big_until) {
        ui.big_until = 0;
        ui.redraw |= R_MID;
    }
    {   /* ein gedrehter Regler verlischt nach 0.7 s wieder */
        int k;
        for (k = 0; k < 4; k++)
            if (ui.knob_at[k] && now - ui.knob_at[k] >= 700u) {
                ui.knob_at[k] = 0;
                ui.redraw |= R_MID;
            }
    }
    if (now - ui.load_at >= 500u) {
        uint32_t l = plat_cpu_pct() | plat_xruns() << 8;
        ui.load_at = now;
        if (l != ui.load_shown)
            ui.load_shown = l;
        if (plat_battery() != ui.bat_drawn || plat_battery() == 0) {   /* der Akku im Kopf (leer: er blinkt) */
            ui.bat_drawn = plat_battery();
            ui.redraw |= R_HEAD;
        }
        /* bleibt die Last eine Sekunde über 88 %, rechnet die Stimme ohne Oversampling (ECO) weiter */
        if (plat_cpu_pct() > 88u && !eng.eco) {
            if (++ui.hot >= 2) {
                eng.eco = 1;
                app_say("ECO MODE", "CPU HIGH");
            }
        } else {
            ui.hot = 0;
        }
    }
    /* gespeichert nur, wenn keine Note klingt: Flash schreiben hält den Audio-Interrupt an */
    /* SPIRALED: and only once the output has been quiet for a second: the pause was heard as a gap in a reverb's or a
     * delay's tail */
    if (!eng.gate && set_dirty && now - dirty_at > 1500u && quiet_n >= QUIET_FRAMES)
        settings_save();
    if (ui.redraw) {
        uint32_t r = ui.redraw;
        ui.redraw = 0;
        draw(r);
    }
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "cutoff")) {
        *got = edit.p[P_CUTOFF];
        return 1;
    }
    if (!strcmp(what, "aa")) {
        *got = edit.p[P_AA];
        return 1;
    }
    if (!strcmp(what, "page"))
        *got = ui.page;
    else if (!strcmp(what, "slot"))
        *got = set.slot;
    else if (!strcmp(what, "edited"))
        *got = set.edited;
    else if (!strcmp(what, "bpm"))
        *got = edit.bpm;
    else if (!strcmp(what, "fzpitch"))   /* SPIRALED: half semitones */
        *got = eng.fx.fz_st[0];
    else if (!strcmp(what, "grab"))      /* SPIRALED: 0 none, 1 DIRT, 2 MOD, 3 TIME */
        *got = ui.grab;
    else if (!strcmp(what, "order"))     /* SPIRALED: FX ORDER, 0 .. 5 */
        *got = mn_list_index(P_FXORD, edit.p[P_FXORD]);
    else if (!strcmp(what, "freeze"))    /* SPIRALED */
        *got = eng.freeze;
    else if (!strcmp(what, "hold"))
        *got = eng.hold;
    else if (!strcmp(what, "note"))
        *got = eng.note;
    else if (!strcmp(what, "gate"))
        *got = eng.gate;
    else if (!strcmp(what, "oct"))
        *got = set.oct;
    else if (!strncmp(what, "namec", 5) && what[5] >= '0' && what[5] <= '6')   /* SPIRALED: a letter of the name */
        *got = (unsigned char)edit.name[what[5] - '0'];
    else if (!strcmp(what, "fol1"))       /* SPIRALED: LFO1 FOLLOW's level, in % */
        *got = (int)(eng.mod[0].fol * 100.0f + 0.5f);
    else if (!strcmp(what, "quiet"))     /* SPIRALED: ms the output has been quiet (up to 1000) */
        *got = (int)(quiet_n * 10u / 441u);
    else if (!strcmp(what, "dirty"))
        *got = set_dirty;
    else if (!strcmp(what, "rnd"))        /* SPIRALED: the RANDOM popup open, and its choice */
        *got = ui.rnd_open;
    else if (!strcmp(what, "rndpick"))
        *got = ui.rnd_pick;
    else if (!strcmp(what, "dest"))
        *got = ui.dest[0];
    else if (!strncmp(what, "dest", 4) && what[4] >= '1' && what[4] <= '0' + MN_NSRC)   /* SPIRALED: destN, source N */
        *got = ui.dest[what[4] - '1'];
    else if (!strncmp(what, "lvl", 3))   /* lvlMD: Modulator M, Ziel D */
        *got = edit.lvl[what[3] - '1'][atoi(what + 4)];
    else if (what[0] == 'p' && what[1] >= '0' && what[1] <= '9')   /* pN: Parameter N */
        *got = edit.p[atoi(what + 1)];
    else
        return 0;
    return 1;
}
#endif
