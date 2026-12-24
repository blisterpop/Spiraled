/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (MONSUN) */
/* SPIRAL – der Klangkern. Reines C, keine Abhängigkeit von der FM-1-Plattform: dieselben Dateien laufen in der
 * Firmware (app.c) und später in einem VST-Plugin.
 *
 * Ein monophoner Synth nach dem Konzept des Dreadbox Typhon: zwei VCOs, deren Wellen-Kombinationen ein Regler
 * (WAVE) überblendet, ein 24-dB-Ladder-Tiefpass, zwei ADSR-Hüllkurven mit TIME-Reglern, drei Modulatoren
 * (LFO / Hüllkurve / Zufall / Step) mit mehreren Zielen, drei FX-Blöcke (Verzerrung, Chorus/Ensemble/Flanger,
 * Delay/Reverb). (SPIRAL: the Spiral voice; no sequencer, GROOVE or STORM.)
 *
 * Ein Klang (mn_patch) besteht aus Bytes 0..127, genau so, wie die Firmware ihn speichert. */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------- die Parameter --- */
/* ein Modulator: 12 Parameter hintereinander (MO_* ist der Abstand zum Anfang) */
enum { MO_MODE, MO_SYNC, MO_LRATE, MO_LWAVE, MO_LFADE, MO_EA, MO_EDR, MO_ES, MO_RRATE, MO_RLAG, MO_RPROB, MO_SCOUNT,
       MO_N };

enum {
    /* die linke Panelseite */
    P_CUTOFF,   /* (SPIRALED: MONSUN's WAVE and TUNE 2 removed: the Spiral voice has no VCOs) */
    P_RESON, P_EGLVL, P_FTIME, P_ATIME,
    /* Hüllkurven */
    P_FA, P_FD, P_FS, P_FR, P_AA, P_AD, P_AS, P_AR,
    /* SET */
    P_GLIDE, P_VCOLVL, P_TRACK, P_FFM, P_VCALVL, P_LEGATO, P_GMODE, P_VELCUT, P_VELVCA,
    /* der Hochpass vor den FX (FX1-Seite am Original) */
    P_HPCUT, P_HPRES,
    /* FX1: Verzerrung */
    P_X1TYPE, P_X1GAIN, P_X1LVL, P_X1MIX,
    /* FX2: Chorus, Ensemble, Flanger */
    P_X2TYPE, P_X2DEPTH, P_X2SPD, P_X2WIDTH, P_X2FEED, P_X2MIX,
    /* FX3: Delay, Ping Pong, Reverbs */
    P_X3TYPE, P_X3P1, P_X3P2, P_X3FEED, P_X3DAMP, P_X3MIX, P_X3SYNC,
    /* Modulatoren */
    P_M1, P_M2 = P_M1 + MO_N, P_M3 = P_M2 + MO_N,
    /* SPIRAL (blisterpop): the Spiral voice from Jimmy Lem's Max for Live device (2025-02-16, v0.4) */
    P_SBLEND = P_M3 + MO_N, P_SJUICE, P_SSPIN, P_SWARP,
    /* SPIRALED (phase 3): the filter switcher and its character knobs */
    P_FTYPE, P_FDRIVE, P_FSLOPE, P_FBASS, P_FBITE, P_FMORPH,
    /* SPIRALED (phase 3b): each modulator's JITT/SMTH knob (64 = neither; left jitter, right smooth) */
    P_M1JS, P_M2JS, P_M3JS,
    /* SPIRALED: COLOR, a 2-band tilt after the filter (2 kHz / 4 kHz, ±8 dB) */
    P_FCOLOR,
    /* SPIRALED (controls batch): SUB (center off; right a sine, left a square, an octave down), EG1/EG2 LOOP
     * (0 off, else the time after which the EG starts again while the key is held), EG1/EG2 VEL (how much velocity
     * scales the EG as a modulation source), DIODE ASYM (lopsided saturation into the diode filter) */
    P_SUB, P_E1LOOP, P_E2LOOP, P_E1VEL, P_E2VEL, P_FASYM,
    /* SPIRALED: MS WIDTH: 0 off, else its high pass follows CUTOFF from 5 octaves below up to it */
    P_FWIDTH,
    /* SPIRALED: PING PONG's DRFT knob */
    P_X3DRFT,
    /* SPIRALED (voice and EG batch): two audible copies of saw 2, DETUNE apart, BALANCE against the Spiral; NOISE (center
     * off; right white, left stepped, following the note); both EGs' attack CURVE (64 straight) and JITT */
    P_SDET, P_SBAL, P_NOISE, P_ECURVE, P_EJITT,
    P_FXORD,                             /* SPIRALED: the order of DIRT, MOD, TIME (one of 6; hold FX, turn SELECT) */
    /* SPIRALED (SPIRAL 3): the two copies' SHAPE (0 saw, 64 square, 127 triangle) and WIDTH (0 even .. narrow, leaning),
     * RING (the Spiral times the copies), SYNC (the copies up to 3 octaves up, restarting with the note's cycle).
     * New knobs go at the end: a sound saved before keeps its numbers (app.c old_patch) */
    P_SHAPE, P_WIDTH, P_RING, P_SYNC,
    MN_NP
};
#define P_MOD(m) (P_M1 + (m) * MO_N)

/* Art eines Parameters: Anzeige und Bedienung */
enum { MK_UNI, MK_BIP, MK_SW, MK_LIST };
typedef struct {
    const char *name;     /* lang (VST) */
    const char *label;    /* kurz, fürs Display */
    uint8_t def;          /* 0..127 */
    uint8_t kind;         /* MK_* */
    uint8_t n;            /* MK_LIST: Einträge */
    const char *const *names;   /* MK_LIST / MK_SW */
} mn_param_info;
extern const mn_param_info MN_PARAMS[MN_NP];

/* Listen */
enum { MODE_LFO, MODE_ENV, MODE_RND, MODE_STEP, MODE_FOLLOW, MN_NMODES };   /* SPIRALED: + FOLLOW */
enum { SYNC_FREE, SYNC_KEY, SYNC_BPM, SYNC_BPMKEY };
enum { LW_TRI, LW_SQR, LW_PULSE, LW_TRAP, LW_CHAOS, LW_WNDR, MN_NLW };   /* SPIRALED: + WNDR */
enum { X1_HARD, X1_FOLD, X1_SCURVE, X1_TRI, X1_SHRED, X1_FUZZ, X1_SPLIT, X1_GEIGER, X1_CRUSH, MN_NX1 };   /* SPIRALED: + FUZZ, SPLIT, GEIGER */
#define MN_NGEIGER 8
#define MN_NFXORD 6
extern const uint8_t MN_FXORD[MN_NFXORD][3];      /* SPIRALED: 0 DIRT, 1 MOD, 2 TIME */
extern const char *const MN_FXORD_NAME[MN_NFXORD];
int mn_fxord_find(const uint8_t *o);
extern const char *const MN_GEIGER_NAME[MN_NGEIGER];
float mn_split_hz(float v);
float mn_crush_bits(float v);
enum { X2_CHORUS, X2_ENSEMBLE, X2_FLANGER, X2_TREM, X2_VIB, MN_NX2 };   /* SPIRALED: + TREMOLO, VIBRATO */
enum { X3_DELAY, X3_TAPE, X3_PING,   /* SPIRALED: + TAPE */
       X3_LARGE, X3_SOFT, MN_NX3 };
enum { FT_LADDER, FT_MS20, FT_SVF, FT_DIODE, MN_NFT };   /* SPIRALED: the filter types */
extern const char *const MN_MODE_NAME[MN_NMODES];
extern const char *const MN_X1_NAME[MN_NX1], *const MN_X2_NAME[MN_NX2], *const MN_X3_NAME[MN_NX3];
extern const char *const MN_FT_NAME[MN_NFT];

/* die Ziele der Modulatoren (wie am Typhon). SPIRALED (DEST work, 18 Dec 2026): in the order the sound travels: the voice,
 * the filter, the amp and the envelopes, the effects (DIRT, MOD, TIME), then the modulators themselves (RATE, LVL: so
 * they modulate each other). New then: DETUNE, BALANCE, SUB, NOISE, EG1/EG2 TIME, DIRT GAIN, MOD FEED, TIME FEED.
 * Pitch first (D_CV, D_CV1: on a curve), the modulators last and together (D_M1R .. D_M3L) */
enum { D_CV, D_CV1, D_WAVE, D_COL, D_DET, D_BAL, D_SUB, D_NOISE,
       D_SHAPE, D_WIDTH, D_RING, D_SYNC,   /* SPIRALED (SPIRAL 3) */
       D_CUT, D_RES, D_FFM, D_EGL, D_HPF,
       D_VCA, D_E1T, D_E2T,
       D_X1G, D_X1L, D_FX1, D_X2F, D_X2S, D_FX2, D_X3F, D_DRFT, D_FX3,   /* (D_X1L: DIRT's LVL: SPLIT, SHAPE, BITS or the level; D_FX1..3: each effect's MIX; D_X2S: MOD's own LFO speed; D_DRFT: TIME's drift) */
       D_M1R, D_M1L, D_M2R, D_M2L, D_M3R, D_M3L,   /* (each LFO's RATE and LVL side by side on the DEST page) */
       MN_NDEST };
#define MN_NDEST_MAIN D_M1R
/* SPIRALED (phase 3c): the sources with a level to each destination: M1..M3, then EG1 (FILT) and EG2 (AMP) */
#define MN_NSRC 5
#define MN_SRC_EG1 3                /* the first 13: the sound (SPIRALED: CV2 out, COL in); the last 7: the second panel */
extern const char *const MN_DEST_NAME[MN_NDEST];
extern const char *const MN_DEST_LONG[MN_NDEST];

/* Tempo-Teilungen: für die Modulatoren (BPM) und das Delay (SYNC) */
#define MN_NDIV 15                       /* SPIRAL: 16 BARS .. 1/128 */
extern const char *const MN_DIV_NAME[MN_NDIV];
extern const float MN_DIV_BEATS[MN_NDIV];   /* Länge in Vierteln */


/* ---------------------------------------------------------------- ein Klang --- */
#define MN_MSTEPS 16

#define MN_NAMELEN 8
typedef struct {
    char name[MN_NAMELEN];               /* 7 Zeichen wie am Typhon, mit 0 */
    uint16_t bpm;                        /* 30..300 */
    uint8_t p[MN_NP];
    uint8_t lvl[MN_NSRC][MN_NDEST];      /* der LVL jedes Modulators zu jedem Ziel: 64 = 0 (SPIRALED: + EG1, EG2) */
    uint8_t mstep[3][MN_MSTEPS];         /* die Werte der Step-Modulatoren 0..127 */
} mn_patch;

void mn_patch_init(mn_patch *pt);        /* der INITIAL PRESET */

/* --------------------------------------------------------------- die Bausteine --- */
typedef struct { float phase; } mn_osc;
typedef struct { float s0, s1, s2, s3, t0, t1, t2, last, p3; } mn_ladder;
/* SPIRALED: a 2-pole TPT state-variable filter (two integrator states, plus the gain of its saturating feedback) */
typedef struct { float s1, s2, gam; } mn_svf;
/* SPIRALED: the diode ladder, four TPT integrators; m/c = its zero-delay solution for the current cutoff/resonance */
typedef struct { float s[4], m[16], c[4]; } mn_diode;
typedef struct {
    float level;
    int stage;                           /* 0 aus, 1 A, 2 D/S, 3 R */
    float a_inc, d_coef, r_coef, sus;
    int loop_n, loop_c;                  /* SPIRALED: LOOP every loop_n samples (0: off) */
    /* SPIRALED: CURVE: the attack is level += c_b + level * c_m (c_k 0: MONSUN's straight line). JITT: this pass's own
     * time (x jt) and height (pk), drawn at each key and each LOOP pass; ta, td, tr: the knobs' times in samples */
    float c_k, c_b, c_m, jitt, jt, pk, ta, td, tr;
    float mt;                            /* SPIRALED: EG1/EG2 TIME as a destination: the times x mt (1: as set) */
    int loop_j;                          /* this pass's LOOP length */
    uint32_t rs;
} mn_adsr;

typedef struct {
    float ph, out, target, held, fade, fade_t, chaos;
    int stage, cycles;                   /* ENV: 0 aus, 1 A, 2 D/S, 3 R */
    int step, step_n;                    /* STEP: der Step, und wie oft schon gezählt */
    float step_to;
    uint32_t rs;
    float wprev, wtgt;                   /* SPIRALED: WNDR, from where to where this cycle */
    uint32_t ws;                         /* SPIRALED: WNDR's and JITT's own random numbers (MONSUN's rs stays as it was) */
    float jph, jit, sm;                  /* SPIRALED: JITT (its clock, its value), SMTH (the smoothed output) */
    float fol;                           /* SPIRALED: FOLLOW, the followed level */
} mn_mod;

/* SPIRALED: TAPE's own times, short to long, with more dotted ones */
#define MN_NTAPE 23
extern const char *const MN_TAPE_NAME[MN_NTAPE];
extern const float MN_TAPE_BEATS[MN_NTAPE];
/* TAPE's memory: the delay's, as one mono tape at a sixth of the sample rate, 8 bits a slot (mu-law): 24 s */
#define MN_TAPE_DIV 6
#define MN_TAPE_SLOTS (MN_DLY_FRAMES * 4)

/* SPIRALED: DIRT's state, one per side: CRUSH's smooth RATE and its filter; S-CURVE's low end; SPLIT's crossover;
 * FUZZ's follower; a DC blocker for the lopsided types; TRI's moving peak; SHRED's and GEIGER's de-hiss filter */
typedef struct {
    float cr_v, cr_ph, cr_f[2], x1_lp, xo[2], fz_env, dc_x, dc_y, tri_z[2], hs[2];
} mn_dirt;

/* FX-Speicher: den gibt der Host (FM-1: der RAM-Pool) */
#define MN_DLY_FRAMES 44100              /* 1 s, wie am Typhon */
#define MN_CHO_FRAMES 2048               /* FX2 */
#define MN_REV_FLOATS 19200              /* die Reverbs: 12 Kämme, 8 Allpässe */

typedef struct {
    /* FX1 */
    float hp_l, hp_b;                    /* der Hochpass (SVF) */
    /* SPIRALED: DIRT's state: [0] left (or both, while it comes first in the chain), [1] right */
    mn_dirt ds[2];
    /* FX2 */
    float *cho;
    int cho_pos;
    float cho_ph, cho_fb;
    float ml[2], mh[2], mw, mw_w[3], vb_a;   /* SPIRALED: MOD's lo-fi (worn: ml, crushed: mh) and its wander; VIBRATO's depth */
    uint32_t mw_rs;
    int mh_n;
    /* FX3 */
    int16_t *dl, *dr;
    int dpos;
    float dsl, dsr, dfl, dfr, dhl, dhr;
    float *comb[12], *ap[8], cf[12];     /* Kämme 0..5 links, 6..11 rechts; Allpässe 0..3 links, 4..7 rechts */
    int clen[12], cpos[12], alen[8], apos[8];
    float rdh, rdh2;
    /* SPIRALED: FREEZE on the delays: the loop stands still in dl/dr and is played at any speed. [0] left, [1] right */
    int fz_on, fz_swap[2];      /* fz_swap: PING PONG's sides change places each time round */
    float fz_start[2], fz_len[2], fz_x[2], fz_ph[2], fz_rate[2];
    volatile int fz_st[2];               /* the frozen loop's PITCH, in half semitones, -64 .. 63 (left, right) */
    float y_last[2], y_dc[2];   /* no clicks at FREEZE on / off: the jump, fading */
    /* let go: the loop's level and its fall per sample, the wait before the delay starts afresh, the samples since then
     * (gated: older memory is not heard); the reverbs: the fade's samples left and its length */
    float rl_g, rl_k, rv_len;
    int rl_wait, gated, nw, rv_rel;
    /* SPIRALED: DRFT on the reverbs: the tail through a short moving delay (in dr, which rests) */
    int rd_pos, rd_fill;
    float rd_l, rd_r;
    /* SPIRALED: PING PONG's DRFT knob: a slow wander of its own */
    float wn_w[3], wn_x;                 /* (phase, from, to); how far the head is from TIME */
    int kind;                            /* SPIRALED: what ran last: 0 nothing yet, 1 a delay, 2 a reverb, 3 TAPE */
    /* SPIRALED: TAPE: the slot being written, the samples in it so far; the frozen loop; wow and flutter; the tone */
    int tp_w, tp_sub, tp_start, tp_len, tp_x, tp_i, tp_jump;
    float tp_acc, tp_f, tp_ph[2], tp_wow, tp_lp[2], tp_lq[2];
    uint32_t wn_rs;
    int ready;
} mn_fx;

/* Ereignisse von der Bedienung an den Audio-Teil (Ring, ein Schreiber / ein Leser) */
enum { MEV_ON, MEV_OFF, MEV_ALLOFF, MEV_CLOCK, MEV_BEND, MEV_HOLD };   /* SPIRALED: + HOLD */
typedef struct { uint8_t type, a, b; } mn_ev;
#define MN_NEV 64

typedef struct {
    float sr;
    mn_patch *pt;                        /* der Klang, den die Bedienung bearbeitet */
    int dirty;                           /* der Klang hat sich geändert: neu umrechnen */
    /* Ereignisse */
    mn_ev ev[MN_NEV];
    volatile uint32_t ev_w, ev_r;
    /* Noten: der Stapel gehaltener Tasten (die letzte zählt) */
    uint8_t held[12];
    int nheld;
    uint8_t down[12];                    /* SPIRALED: HOLD (latch): the keys really down; held[] keeps the latched ones */
    int ndown, hold;
    int note;                            /* die klingende Note, -1 keine */
    float vel, pitch, pitch_to, glide_coef, bend, bend_range;
    int gate;
    /* Stimme */
    /* SPIRAL voice: three raw saws at the note, the spiral ramp, the cycle~ phase, the modulated biquad~ */
    float sp_p1, sp_p2, sp_p3, sp_ps, sp_pc;
    float sp_x1, sp_x2, sp_y1, sp_y2, sp_a2, sp_b1, sp_b2, sp_out;
    float u_sblend, u_sjuice, u_sspin, u_swarp;
    mn_ladder vcf;
    mn_svf ms_lp, ms_hp, svf;            /* SPIRALED: MS-20 (low pass, its high pass), SVF */
    mn_diode dio;                        /* SPIRALED: DIODE */
    int u_ftype;
    float u_drive, u_dmake, u_slope, u_bassf, u_bite, u_morph;
    float u_shape, u_width3, u_ring, u_sync, cop_dc, ring_dc;   /* SPIRALED (SPIRAL 3); the two: slow averages, taken out */
    float u_det, u_bal, det_o[2];        /* SPIRALED: the saw copies: DETUNE (octaves), BALANCE, how far each is from saw 2 */
    float u_noise, nz_ph, nz_v, nz_lp;          /* SPIRALED: NOISE; the stepped side's clock and value */
    uint32_t nz_rs;
    float u_sub, sub_ph, u_asym, asym_dc, u_e1vel, u_e2vel;   /* SPIRALED: SUB, DIODE ASYM, EG VEL */
    int fz_drop;                         /* SPIRALED: TYPE went between a delay and a reverb: FREEZE has let go (the app clears it) */
    int freeze;                          /* SPIRALED: FREEZE (PLAY): FX3 holds what it has */
    int col_on;                          /* SPIRALED: COLOR (two peaking biquads, 2 kHz and 4 kHz) */
    float col_c[2][5], col_z[2][2], u_coldb, col_db;
    mn_adsr fe, ae;
    float hb[46];
    int hb_pos;
    float dc_x, dc_y, drift1, drift2;
    uint32_t rs;
    int eco;
    /* Modulatoren */
    mn_mod mod[3];
    float fol_pk;                        /* SPIRALED: FOLLOW: the voice's peak (after the filter and amp, before the FX)
                                          * over the last 8 samples */
    float mmd[6];                        /* SPIRALED: M1..M3 RATE/LVL from the last pass (modulators reading each other) */
    float md[MN_NDEST];                  /* die Summe zu jedem Ziel, jetzt */
    float drift_w;                       /* SPIRALED: how far DRFT can reach (the levels to it, summed) */
    /* umgerechnet */
    float u_cut, u_res, u_egl, u_track, u_ffm, u_vco, u_vca, u_velcut, u_velvca;
    float u_glide, u_hp, u_hpq, u_width, u_wmake;  /* u_width: SPIRALED: the high pass = CUTOFF x this (0: off) */
    int legato, auto_glide;
    float lvl[MN_NSRC][MN_NDEST];
    /* der Takt (SPIRAL: no sequencer; the tempo is TEMPO or incoming MIDI clock) */
    uint32_t counter, last_clock;
    float ext_bpm;
    int ext;
    /* FX */
    mn_fx fx;
    float mono[256];
    float level_now;                     /* für die Anzeige */
    float cut_hz;                        /* der Cutoff, wie er gerade steht (Anzeige) */
} mn_engine;

/* ------------------------------------------------------------- die Schnittstelle --- */
void mn_init(mn_engine *e, float sr, mn_patch *pt);
void mn_fx_memory(mn_engine *e, int16_t *dl, int16_t *dr, float *cho, float *rev);
void mn_changed(mn_engine *e);           /* nach jeder Änderung am Klang */
void mn_render(mn_engine *e, float *l, float *r, int n);   /* n <= 256 */

/* aus der Bedienung (Hauptschleife): landen im Ring und wirken im nächsten Block */
void mn_note_on(mn_engine *e, int note, int vel);
void mn_note_off(mn_engine *e, int note);
void mn_all_off(mn_engine *e);
void mn_midi_clock(mn_engine *e);
void mn_freeze(mn_engine *e, int on);    /* SPIRALED: FX3 (delay / reverb) holds what is in it; dry still plays */
void mn_hold(mn_engine *e, int on);      /* SPIRALED: latch: released notes keep sounding until a new note or HOLD off */
void mn_bend(mn_engine *e, int v14);     /* 0..16383, 8192 Mitte */

int mn_tape_div(const mn_engine *e, int v);   /* SPIRALED: TAPE's TIME with DLY SYNC on: the division it plays */
float mn_mod_spd(int v);                 /* SPIRALED: the MOD effect's SPD, Hz */
float mn_tape_ms(int v);                 /* SPIRALED: TAPE's free TIME */
float mn_drift_st(int v);                /* SPIRALED: PING PONG's DRFT knob: how far it wanders, +- semitones (0: off) */
float mn_bpm(const mn_engine *e);
float mn_mod_out(const mn_engine *e, int m);   /* für die Anzeige: -1..1 */
int mn_mod_step(const mn_engine *e, int m);

/* Umrechnungen für die Anzeige */
float mn_cutoff_hz(int v);
float mn_env_ms(int v, int attack);
float mn_lfo_hz(int v);
float mn_glide_ms(int v);
float mn_spin_hz(int v);                 /* SPIRAL */
float mn_warp_hz(int v);
float mn_juice(int v);
float mn_shape(int v);
float mn_width_mid(float w);
#define MN_SYNC_OCT 3.0f
float mn_drive(int v);                  /* SPIRALED */
float mn_bassf(int v);
float mn_width_oct(int v);               /* SPIRALED: MS WIDTH in octaves (v 1..127; 0 = off) */
float mn_detune_ct(int v);               /* SPIRALED: DETUNE, cents each way (0 .. 1200) */
float mn_curve_k(int v);                 /* SPIRALED: CURVE: < 0 swell, 0 straight, > 0 fast */
float mn_loop_ms(int v);                 /* SPIRALED: EG LOOP, 0 = off */
int mn_list_index(int id, int v);        /* MK_LIST: welcher Eintrag */
int mn_list_value(int id, int idx);      /* der Bytewert eines Eintrags */

/* Werks-Presets */
#define MN_NPRESETS 16
void mn_preset(mn_patch *pt, int i);
const char *mn_preset_name(int i);

#ifdef __cplusplus
}
#endif
