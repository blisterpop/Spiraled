/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (MONSUN) */
/* SPIRAL – die 16 Werks-Presets: Klang und Modulatoren (SPIRAL: no sequences). Teil von spiral_core.c
 *
 * Spickzettel (alle Werte 0..127):
 *   WAVE      0 TRI, 18 SAW, 36 2 SAW, 54 SAW+SQR, 73 2 SQR, 91 PULSE, 109 FM SOFT, 127 FM HARD
 *   CUTOFF    20 Hz * 2^(v/12.7)       50 = 300 Hz, 62 = 600 Hz, 74 = 1 kHz, 87 = 2 kHz, 99 = 4 kHz
 *   TUNE 2    64 = 0, 74 = +0.1, 101 = +5, 106 = +7, 114 = +12, 14 = -12 Halbtöne
 *   ATTACK    32 = 10 ms, 63 = 100 ms, 85 = 500 ms, 104 = 2 s
 *   DECAY/REL 56 = 100 ms, 71 = 300 ms, 88 = 1 s, 104 = 3 s
 *   LFO RATE  26 = 0.1 Hz, 44 = 0.3 Hz, 64 = 1 Hz, 89 = 5 Hz
 *   LVL       64 = 0, darüber +, darunter -; Tonhöhe: 64 + 63 * sqrt(Halbtöne / 24) */

typedef struct { uint8_t id, v; } pv_t;
typedef struct { uint8_t m, dest, v; } lv_t;
typedef struct {
    const char *name;
    uint16_t bpm;
    const pv_t *pv;
    uint8_t npv;
    const lv_t *lv;
    uint8_t nlv;
    const uint8_t *mstep;                /* 16 Werte für M1..M3 im STEP-Modus (0: keine) */
    uint8_t mstep_m;
} preset_t;

#define M(m, o) (uint8_t)(P_MOD(m) + (o))
#define N(a) (uint8_t)(sizeof(a) / sizeof((a)[0]))

/* 1 MONSUN: zwei verstimmte Sägen, satter Filter, ein Ping-Pong im Achtel */
static const pv_t PV_MONSUN[] = {
    {P_CUTOFF, 56}, {P_RESON, 62}, {P_EGLVL, 104}, {P_FD, 62}, {P_FS, 30}, {P_FR, 50},
    {P_AD, 70}, {P_AS, 100}, {P_AR, 45}, {P_X1TYPE, 32}, {P_X1GAIN, 50}, {P_X1MIX, 45}, {P_X3TYPE, 64},
    {P_X3P1, 60}, {P_X3FEED, 55}, {P_X3MIX, 28}, {P_X3DAMP, 30}, {M(0, MO_LRATE), 40}};
static const lv_t LV_MONSUN[] = {{0, D_CUT, 74}};

/* 2 DARK SUB: Säge und Sub-Oktave, kein Hall, gleitet nur gebunden */
static const pv_t PV_SUB[] = {
    {P_CUTOFF, 46}, {P_RESON, 25}, {P_EGLVL, 84}, {P_FD, 58}, {P_FS, 25},
    {P_AD, 60}, {P_AS, 115}, {P_AR, 35}, {P_GLIDE, 45}, {P_GMODE, 127}, {P_X1TYPE, 32}, {P_X1GAIN, 30},
    {P_X1MIX, 35}};

/* 3 ACID RAIN: eine Säge, Resonanz am Anschlag, harter Clip, gebundene Steps gleiten */
static const pv_t PV_ACID[] = {
    {P_CUTOFF, 44}, {P_RESON, 108}, {P_EGLVL, 112}, {P_FD, 50}, {P_FS, 0}, {P_FR, 40},
    {P_AD, 62}, {P_AS, 90}, {P_AR, 30}, {P_GLIDE, 38}, {P_GMODE, 127}, {P_LEGATO, 127}, {P_VELCUT, 80},
    {P_X1TYPE, 0}, {P_X1GAIN, 62}, {P_X1LVL, 80}, {P_X1MIX, 55}, {P_X3TYPE, 64}, {P_X3P1, 75},
    {P_X3FEED, 45}, {P_X3MIX, 30}, {P_X3DAMP, 20}};

/* 4 FM BELLS: weiche FM eine Oktave über, kurze Hüllkurve, großer Hall */
static const pv_t PV_BELLS[] = {
    {P_CUTOFF, 104}, {P_RESON, 10}, {P_EGLVL, 80}, {P_FD, 70}, {P_FS, 0},
    {P_AD, 92}, {P_AS, 0}, {P_AR, 88}, {P_X2TYPE, 0}, {P_X2MIX, 35}, {P_X3TYPE, 95}, {P_X3P1, 30},
    {P_X3P2, 100}, {P_X3FEED, 90}, {P_X3MIX, 55}, {M(0, MO_MODE), 32}, {M(0, MO_EA), 0}, {M(0, MO_EDR), 70}};
static const lv_t LV_BELLS[] = {{0, D_WAVE, 50}};

/* 5 TYPHOON LEAD: Säge + Rechteck auf der Quinte, Vibrato blendet ein, STORM halb */
static const pv_t PV_LEAD[] = {
    {P_CUTOFF, 80}, {P_RESON, 48}, {P_EGLVL, 90}, {P_FD, 66}, {P_FS, 70},
    {P_AA, 20}, {P_AD, 70}, {P_AS, 110}, {P_AR, 58}, {P_GLIDE, 52}, {P_GMODE, 127}, {P_X3TYPE, 0},
    {P_X3P1, 82}, {P_X3P2, 92}, {P_X3FEED, 50}, {P_X3MIX, 32}, {P_X3SYNC, 127},
    {M(0, MO_LRATE), 90}, {M(0, MO_LFADE), 100}, {M(0, MO_SYNC), 42}};
static const lv_t LV_LEAD[] = {{0, D_CV, 72}};

/* 6 WET SEASON: langsames Pad, Ensemble, großer Hall, STORM fast ganz */
static const pv_t PV_PAD[] = {
    {P_CUTOFF, 66}, {P_RESON, 30}, {P_EGLVL, 80}, {P_FA, 80}, {P_FD, 90},
    {P_FS, 60}, {P_FR, 95}, {P_AA, 85}, {P_AD, 80}, {P_AS, 120}, {P_AR, 98}, {P_X2TYPE, 32}, {P_X2MIX, 75},
    {P_X2SPD, 47}, {P_X3TYPE, 95}, {P_X3P2, 120}, {P_X3FEED, 100}, {P_X3MIX, 60},
    {M(0, MO_LRATE), 30}};
static const lv_t LV_PAD[] = {{0, D_CUT, 80}, {0, D_WAVE, 70}};

/* 7 THUNDER: harte FM, Foldback, Zufall im Filter */
static const pv_t PV_THUNDER[] = {
    {P_CUTOFF, 92}, {P_RESON, 40}, {P_EGLVL, 70}, {P_FD, 80}, {P_FS, 20},
    {P_AD, 90}, {P_AS, 60}, {P_AR, 90}, {P_X1TYPE, 16}, {P_X1GAIN, 80}, {P_X1MIX, 80}, {P_X3TYPE, 95},
    {P_X3P2, 127}, {P_X3FEED, 95}, {P_X3MIX, 45}, {M(1, MO_MODE), 64}, {M(1, MO_RRATE), 70}, {M(1, MO_RLAG), 40}};
static const lv_t LV_THUNDER[] = {{1, D_CUT, 100}, {1, D_FX1, 84}};

/* 8 HYDRO PLUCK: schmaler Puls, kurz, Chorus und Ping Pong im Achtel */
static const pv_t PV_PLUCK[] = {
    {P_CUTOFF, 52}, {P_RESON, 45}, {P_EGLVL, 110}, {P_FD, 52}, {P_FS, 0}, {P_FR, 50},
    {P_AD, 60}, {P_AS, 0}, {P_AR, 55}, {P_X2TYPE, 0}, {P_X2MIX, 45}, {P_X3TYPE, 64}, {P_X3P1, 60},
    {P_X3FEED, 60}, {P_X3MIX, 40}};

/* 9 SQUELCH: Säge + Rechteck, viel Resonanz, M1 als Hüllkurve auf den Filter */
static const pv_t PV_SQUELCH[] = {
    {P_CUTOFF, 40}, {P_RESON, 116}, {P_EGLVL, 64}, {P_AD, 62}, {P_AS, 100}, {P_AR, 40},
    {P_X1TYPE, 64}, {P_X1GAIN, 30}, {P_X1MIX, 30},
    {M(0, MO_MODE), 32}, {M(0, MO_EA), 20}, {M(0, MO_EDR), 58}, {M(0, MO_ES), 10}};
static const lv_t LV_SQUELCH[] = {{0, D_CUT, 120}, {0, D_RES, 54}};

/* 10 RAIN DROPS: Dreieck, Zufall im Sechzehntel auf Tonhöhe und Filter, kurz, viel Hall */
static const pv_t PV_RAIN[] = {
    {P_CUTOFF, 84}, {P_RESON, 70}, {P_EGLVL, 90}, {P_FD, 50}, {P_FS, 0}, {P_AD, 58}, {P_AS, 0},
    {P_AR, 60}, {P_X3TYPE, 95}, {P_X3P1, 50}, {P_X3P2, 110}, {P_X3FEED, 95}, {P_X3MIX, 60},
    {M(0, MO_MODE), 64}, {M(0, MO_SYNC), 85}, {M(0, MO_RRATE), 87}, {M(0, MO_RLAG), 0}, {M(0, MO_RPROB), 90}};   /* SPIRAL: rate 87 = 1/16 */
static const lv_t LV_RAIN[] = {{0, D_CV, 104}, {0, D_CUT, 90}};

/* 11 CYCLONE: STORM ganz, Flanger, ein Trapez-LFO dreht die Welle */
static const pv_t PV_CYCLONE[] = {
    {P_CUTOFF, 76}, {P_RESON, 55}, {P_EGLVL, 74}, {P_AA, 40}, {P_AS, 120},
    {P_AR, 80}, {P_X2TYPE, 64}, {P_X2MIX, 70}, {P_X2SPD, 33}, {P_X2FEED, 110}, {P_X3TYPE, 127},
    {P_X3FEED, 80}, {P_X3MIX, 40}, {M(1, MO_LWAVE), 76}, {M(1, MO_LRATE), 38}};
static const lv_t LV_CYCLONE[] = {{1, D_WAVE, 92}, {1, D_CUT, 74}};

/* 12 LOW PRESSURE: Drone; drei langsame Modulatoren auf Filter, Welle und Filter-FM */
static const pv_t PV_DRONE[] = {
    {P_CUTOFF, 52}, {P_RESON, 70}, {P_EGLVL, 64}, {P_FFM, 20}, {P_AA, 90},
    {P_AS, 127}, {P_AR, 104}, {P_X2TYPE, 32}, {P_X2MIX, 50}, {P_X3TYPE, 95}, {P_X3P1, 70}, {P_X3P2, 127},
    {P_X3FEED, 110}, {P_X3MIX, 70},
    {M(0, MO_LRATE), 26}, {M(1, MO_LRATE), 18}, {M(2, MO_MODE), 64},
    {M(2, MO_RRATE), 30}, {M(2, MO_RLAG), 110}};
static const lv_t LV_DRONE[] = {{0, D_CUT, 90}, {1, D_WAVE, 84}, {2, D_FFM, 96}};

/* 13 MONO BRASS: Säge, Filter-Attack, Vibrato blendet ein */
static const pv_t PV_BRASS[] = {
    {P_CUTOFF, 54}, {P_RESON, 22}, {P_EGLVL, 100}, {P_FA, 55}, {P_FD, 72},
    {P_FS, 50}, {P_AA, 32}, {P_AS, 110}, {P_AR, 52}, {P_X2TYPE, 32}, {P_X2MIX, 30}, {P_X3TYPE, 127},
    {P_X3MIX, 35}, {M(0, MO_LRATE), 88}, {M(0, MO_LFADE), 110}, {M(0, MO_SYNC), 42}};
static const lv_t LV_BRASS[] = {{0, D_CV, 70}};

/* 14 STEP STORM: der Step-Modulator klettert durch den Filter */
static const pv_t PV_STEP[] = {
    {P_CUTOFF, 40}, {P_RESON, 90}, {P_EGLVL, 74}, {P_AD, 70}, {P_AS, 90}, {P_AR, 40},
    {P_X1TYPE, 32}, {P_X1MIX, 40}, {P_X3TYPE, 64}, {P_X3P1, 75}, {P_X3MIX, 30},
    {M(0, MO_MODE), 95}, {M(0, MO_SCOUNT), 59},
    {M(0, MO_SYNC), 85}, {M(0, MO_RRATE), 87}};   /* SPIRAL: STEP at 1/16 (was the sequencer's division) */
static const lv_t LV_STEP[] = {{0, D_CUT, 108}};
static const uint8_t MS_STEP[16] = {0, 30, 70, 20, 100, 50, 10, 127, 0, 40, 90, 30, 110, 60, 20, 80};

/* 15 CRUSHED: der Bitcrusher ganz, ein harter Rhythmus */
static const pv_t PV_CRUSH[] = {
    {P_CUTOFF, 80}, {P_RESON, 40}, {P_EGLVL, 90}, {P_FD, 56}, {P_FS, 10}, {P_AD, 62},
    {P_AS, 60}, {P_X1TYPE, 127}, {P_X1GAIN, 50}, {P_X1LVL, 20}, {P_X1MIX, 100}, {P_X3TYPE, 64},
    {P_X3P1, 50}, {P_X3MIX, 25}, {M(0, MO_MODE), 64}, {M(0, MO_SYNC), 85}, {M(0, MO_RRATE), 78}};   /* SPIRAL: still 1/8T in the longer list */
static const lv_t LV_CRUSH[] = {{0, D_FX1, 40}, {0, D_CUT, 84}};

/* 16 EYE OF STORM: weiche FM, der Step-Modulator auf der Welle, Ensemble, ruhiger Hall */
static const pv_t PV_EYE[] = {
    {P_CUTOFF, 82}, {P_RESON, 30}, {P_EGLVL, 74}, {P_AA, 70}, {P_AD, 85},
    {P_AS, 110}, {P_AR, 96}, {P_X2TYPE, 32}, {P_X2MIX, 60}, {P_X3TYPE, 127}, {P_X3P2, 110}, {P_X3FEED, 100},
    {P_X3MIX, 55}, {M(2, MO_MODE), 95}, {M(2, MO_SCOUNT), 25},
    {M(2, MO_SYNC), 85}, {M(2, MO_RRATE), 69}};   /* SPIRAL: STEP at 1/8 (was the sequencer's division) */
static const lv_t LV_EYE[] = {{2, D_WAVE, 40}};
static const uint8_t MS_EYE[16] = {64, 100, 30, 127, 64, 100, 30, 127, 64, 64, 64, 64, 64, 64, 64, 64};

static const preset_t PRESETS[MN_NPRESETS] = {
    {"MONSUN", 118, PV_MONSUN, N(PV_MONSUN), LV_MONSUN, N(LV_MONSUN), 0, 0},
    {"DARKSUB", 124, PV_SUB, N(PV_SUB), 0, 0, 0, 0},
    {"ACIDRN", 128, PV_ACID, N(PV_ACID), 0, 0, 0, 0},
    {"FMBELLS", 100, PV_BELLS, N(PV_BELLS), LV_BELLS, N(LV_BELLS), 0, 0},
    {"TYPHOON", 120, PV_LEAD, N(PV_LEAD), LV_LEAD, N(LV_LEAD), 0, 0},
    {"WETSEAS", 90, PV_PAD, N(PV_PAD), LV_PAD, N(LV_PAD), 0, 0},
    {"THUNDER", 100, PV_THUNDER, N(PV_THUNDER), LV_THUNDER, N(LV_THUNDER), 0, 0},
    {"HYDRO", 112, PV_PLUCK, N(PV_PLUCK), 0, 0, 0, 0},
    {"SQUELCH", 126, PV_SQUELCH, N(PV_SQUELCH), LV_SQUELCH, N(LV_SQUELCH), 0, 0},
    {"RAINDRP", 96, PV_RAIN, N(PV_RAIN), LV_RAIN, N(LV_RAIN), 0, 0},
    {"CYCLONE", 110, PV_CYCLONE, N(PV_CYCLONE), LV_CYCLONE, N(LV_CYCLONE), 0, 0},
    {"LOWPRES", 80, PV_DRONE, N(PV_DRONE), LV_DRONE, N(LV_DRONE), 0, 0},
    {"BRASS", 110, PV_BRASS, N(PV_BRASS), LV_BRASS, N(LV_BRASS), 0, 0},
    {"STEPSTM", 122, PV_STEP, N(PV_STEP), LV_STEP, N(LV_STEP), MS_STEP, 0},
    {"CRUSHED", 130, PV_CRUSH, N(PV_CRUSH), LV_CRUSH, N(LV_CRUSH), 0, 0},
    {"EYESTRM", 84, PV_EYE, N(PV_EYE), LV_EYE, N(LV_EYE), MS_EYE, 2},
};

const char *mn_preset_name(int i) { return i >= 0 && i < MN_NPRESETS ? PRESETS[i].name : ""; }

void mn_preset(mn_patch *pt, int idx)
{
    const preset_t *pr;
    int i;
    if (idx < 0 || idx >= MN_NPRESETS)
        return;
    pr = &PRESETS[idx];
    mn_patch_init(pt);
    for (i = 0; i < MN_NAMELEN; i++)
        pt->name[i] = 0;
    for (i = 0; i < MN_NAMELEN - 1 && pr->name[i]; i++)
        pt->name[i] = pr->name[i];
    pt->bpm = pr->bpm;
    for (i = 0; i < pr->npv; i++)
        pt->p[pr->pv[i].id] = pr->pv[i].v;
    for (i = 0; i < pr->nlv; i++)
        pt->lvl[pr->lv[i].m][pr->lv[i].dest] = pr->lv[i].v;
    if (pr->mstep)
        for (i = 0; i < MN_MSTEPS; i++)
            pt->mstep[pr->mstep_m][i] = pr->mstep[i];
}
