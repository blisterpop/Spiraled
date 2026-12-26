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

/* A1 SPINDIZ */
static const pv_t PV_SPINDIZ[] = {
    {P_CUTOFF, 58}, {P_RESON, 98}, {P_EGLVL, 104}, {P_FTIME, 25},
    {P_ATIME, 16}, {P_FA, 81}, {P_FD, 78}, {P_FS, 33},
    {P_FR, 11}, {P_AD, 79}, {P_AS, 100}, {P_AR, 60},
    {P_VCALVL, 57}, {P_VELCUT, 72}, {P_VELVCA, 98}, {P_HPRES, 32},
    {P_X1GAIN, 36}, {P_X1LVL, 111}, {P_X1MIX, 73}, {P_X2FEED, 98},
    {P_X3TYPE, 127}, {P_X3P1, 93}, {P_X3P2, 113}, {P_X3FEED, 0},
    {P_X3DAMP, 13}, {P_X3MIX, 29}, {M(0, MO_LRATE), 3}, {M(1, MO_SYNC), 42},
    {P_SBLEND, 85}, {P_SJUICE, 2}, {P_SSPIN, 0}, {P_SWARP, 0},
    {P_FDRIVE, 16}, {P_FSLOPE, 18}, {P_FBASS, 12}, {P_M1JS, 50},
    {P_M2JS, 26}, {P_M3JS, 89}, {P_FCOLOR, 37}, {P_SUB, 40},
    {P_E1VEL, 38}, {P_X3DRFT, 6}, {P_SDET, 40}, {P_SBAL, 80},
    {P_NOISE, 67}, {P_EJITT, 48}, {P_RING, 5},
};
static const lv_t LV_SPINDIZ[] = {
    {0, D_CUT, 74}, {0, D_E2T, 17}, {0, D_DRFT, 65}, {1, D_COL, 30},
    {1, D_DET, 86}, {2, D_HPF, 83}, {3, D_CV, 70}, {3, D_CV1, 59},
    {3, D_DET, 75}, {3, D_BAL, 22}, {3, D_NOISE, 29}, {3, D_RING, 37},
    {3, D_CUT, 99}, {3, D_X1L, 103}, {3, D_M1R, 97}, {4, D_FX1, 82},
    {4, D_DRFT, 70},
};

/* A2 DRIPPLE */
static const pv_t PV_DRIPPLE[] = {
    {P_CUTOFF, 31}, {P_RESON, 76}, {P_EGLVL, 102}, {P_FTIME, 40},
    {P_FA, 24}, {P_FD, 103}, {P_FS, 91}, {P_FR, 112},
    {P_AA, 69}, {P_AD, 60}, {P_AS, 127}, {P_AR, 101},
    {P_GLIDE, 45}, {P_VCOLVL, 119}, {P_TRACK, 102}, {P_FFM, 2},
    {P_VCALVL, 126}, {P_LEGATO, 127}, {P_GMODE, 127}, {P_VELCUT, 88},
    {P_VELVCA, 80}, {P_HPCUT, 9}, {P_HPRES, 89}, {P_X1TYPE, 111},
    {P_X1GAIN, 23}, {P_X1LVL, 101}, {P_X1MIX, 50}, {P_X2TYPE, 95},
    {P_X2DEPTH, 126}, {P_X2SPD, 113}, {P_X2MIX, 92}, {M(0, MO_LRATE), 39},
    {P_SBLEND, 95}, {P_SSPIN, 47}, {P_SWARP, 39}, {P_FTYPE, 127},
    {P_FDRIVE, 100}, {P_FSLOPE, 48}, {P_FBASS, 106}, {P_M1JS, 94},
    {P_FCOLOR, 85}, {P_E1LOOP, 67}, {P_FASYM, 36}, {P_SDET, 38},
    {P_SBAL, 82}, {P_ECURVE, 94}, {P_EJITT, 3}, {P_SHAPE, 25},
    {P_WIDTH, 52}, {P_SYNC, 26},
};
static const lv_t LV_DRIPPLE[] = {
    {0, D_SYNC, 41}, {0, D_E2T, 92}, {3, D_BAL, 96}, {3, D_SUB, 97},
    {3, D_X2F, 101}, {3, D_X2S, 120}, {3, D_FX2, 21},
};

/* A3 DROPPER */
static const pv_t PV_DROPPER[] = {
    {P_CUTOFF, 35}, {P_RESON, 78}, {P_EGLVL, 112}, {P_FTIME, 127},
    {P_ATIME, 106}, {P_FA, 21}, {P_FD, 44}, {P_FS, 33},
    {P_FR, 49}, {P_AA, 27}, {P_AD, 95}, {P_AS, 12},
    {P_AR, 105}, {P_GLIDE, 26}, {P_VCOLVL, 112}, {P_TRACK, 32},
    {P_FFM, 39}, {P_LEGATO, 127}, {P_GMODE, 127}, {P_VELCUT, 80},
    {P_HPCUT, 9}, {P_HPRES, 113}, {P_X1TYPE, 0}, {P_X1GAIN, 24},
    {P_X1LVL, 83}, {P_X1MIX, 75}, {P_X2WIDTH, 90}, {P_X3TYPE, 0},
    {P_X3P1, 98}, {P_X3FEED, 2}, {P_X3DAMP, 30}, {P_X3MIX, 33},
    {M(0, MO_LRATE), 13}, {M(0, MO_LFADE), 91}, {M(1, MO_MODE), 32}, {M(1, MO_SYNC), 85},
    {M(1, MO_EA), 64}, {M(1, MO_EDR), 86}, {M(2, MO_LWAVE), 51}, {M(2, MO_LFADE), 127},
    {P_SJUICE, 97}, {P_SSPIN, 42}, {P_FTYPE, 42}, {P_FSLOPE, 54},
    {P_FBASS, 67}, {P_FBITE, 87}, {P_M2JS, 82}, {P_M3JS, 110},
    {P_FCOLOR, 22}, {P_SUB, 26}, {P_E1VEL, 45}, {P_FWIDTH, 90},
    {P_SDET, 4}, {P_SBAL, 45}, {P_NOISE, 46}, {P_ECURVE, 67},
    {P_EJITT, 57}, {P_WIDTH, 44},
};
static const lv_t LV_DROPPER[] = {
    {0, D_SUB, 79}, {0, D_NOISE, 71}, {0, D_EGL, 95}, {0, D_X1G, 89},
    {0, D_FX1, 113}, {0, D_M2R, 46}, {0, D_M2L, 95}, {1, D_BAL, 48},
    {1, D_RES, 94}, {2, D_X1G, 106}, {2, D_FX1, 29}, {2, D_DRFT, 87},
    {3, D_CV, 65}, {3, D_COL, 18}, {3, D_WIDTH, 39}, {3, D_E2T, 104},
    {4, D_NOISE, 95},
};

/* A4 REPLUNK */
static const pv_t PV_REPLUNK[] = {
    {P_CUTOFF, 92}, {P_RESON, 34}, {P_EGLVL, 107}, {P_FD, 70},
    {P_FS, 36}, {P_FR, 82}, {P_AD, 68}, {P_AS, 42},
    {P_AR, 88}, {P_VCOLVL, 108}, {P_TRACK, 102}, {P_VCALVL, 117},
    {P_HPCUT, 36}, {P_HPRES, 47}, {P_X2TYPE, 127}, {P_X2DEPTH, 86},
    {P_X2SPD, 30}, {P_X2FEED, 80}, {P_X2MIX, 99}, {P_X3TYPE, 95},
    {P_X3P1, 27}, {P_X3P2, 49}, {P_X3FEED, 15}, {P_X3MIX, 5},
    {P_M1, 32}, {M(0, MO_EA), 49}, {M(0, MO_EDR), 112}, {M(0, MO_ES), 48},
    {M(1, MO_LRATE), 22}, {M(2, MO_LRATE), 89}, {M(2, MO_LWAVE), 51}, {P_SBLEND, 55},
    {P_SJUICE, 82}, {P_SSPIN, 0}, {P_SWARP, 94}, {P_FDRIVE, 79},
    {P_FSLOPE, 21}, {P_FBASS, 112}, {P_M2JS, 78}, {P_FCOLOR, 106},
    {P_SUB, 85}, {P_SDET, 7}, {P_SBAL, 23}, {P_NOISE, 52},
    {P_FXORD, 25}, {P_SHAPE, 127}, {P_WIDTH, 30}, {P_SYNC, 30},
};
static const lv_t LV_REPLUNK[] = {
    {0, D_WAVE, 46}, {0, D_RES, 49}, {1, D_COL, 37}, {1, D_E1T, 81},
    {2, D_BAL, 95}, {3, D_SUB, 43}, {3, D_NOISE, 49}, {3, D_SHAPE, 24},
    {3, D_E2T, 102}, {4, D_COL, 102}, {4, D_BAL, 29}, {4, D_NOISE, 99},
    {4, D_SHAPE, 9}, {4, D_WIDTH, 63},
};

/* A5 UGLEEED */
static const pv_t PV_UGLEEED[] = {
    {P_CUTOFF, 81}, {P_RESON, 48}, {P_FD, 66}, {P_FS, 0},
    {P_FR, 0}, {P_AA, 15}, {P_AD, 36}, {P_AR, 46},
    {P_GLIDE, 52}, {P_GMODE, 127}, {P_X1TYPE, 79}, {P_X1MIX, 15},
    {P_X3TYPE, 0}, {P_X3P1, 63}, {P_X3MIX, 17}, {M(0, MO_SYNC), 42},
    {M(0, MO_LRATE), 37}, {M(0, MO_LFADE), 100}, {M(1, MO_LRATE), 28}, {M(1, MO_LWAVE), 127},
    {P_FSLOPE, 18}, {P_FBASS, 61}, {P_SBAL, 51}, {P_FXORD, 102},
    {P_SHAPE, 30}, {P_WIDTH, 88},
};
static const lv_t LV_UGLEEED[] = {
    {0, D_CV, 72}, {0, D_E1T, 27}, {0, D_X1G, 10}, {0, D_X3F, 28},
    {0, D_DRFT, 65}, {0, D_FX3, 27}, {1, D_RES, 113}, {3, D_WAVE, 6},
    {3, D_COL, 86}, {3, D_NOISE, 20},
};

/* A6 SLOWMND */
static const pv_t PV_SLOWMND[] = {
    {P_CUTOFF, 66}, {P_RESON, 6}, {P_EGLVL, 92}, {P_FA, 80},
    {P_FD, 90}, {P_FS, 60}, {P_FR, 95}, {P_AA, 85},
    {P_AD, 80}, {P_AS, 120}, {P_AR, 98}, {P_X2TYPE, 32},
    {P_X2DEPTH, 37}, {P_X2SPD, 21}, {P_X2MIX, 75}, {P_X3TYPE, 95},
    {P_X3P2, 99}, {P_X3FEED, 100}, {P_X3MIX, 58}, {M(0, MO_LRATE), 30},
    {M(0, MO_LFADE), 120}, {M(1, MO_SYNC), 85}, {M(1, MO_LRATE), 30}, {M(1, MO_LWAVE), 127},
    {M(1, MO_LFADE), 63}, {M(2, MO_LRATE), 25}, {P_SJUICE, 82}, {P_SWARP, 40},
    {P_FSLOPE, 78}, {P_FBASS, 70}, {P_M2JS, 101}, {P_M3JS, 44},
    {P_FCOLOR, 28}, {P_SUB, 50},
};
static const lv_t LV_SLOWMND[] = {
    {0, D_WAVE, 75}, {0, D_COL, 102}, {0, D_BAL, 40}, {0, D_CUT, 52},
    {1, D_CV1, 67}, {1, D_CUT, 36}, {1, D_FFM, 83}, {1, D_M3L, 113},
    {2, D_WAVE, 103}, {3, D_COL, 49}, {3, D_X3F, 84}, {4, D_SUB, 42},
    {4, D_RES, 80},
};

/* A7 BLUSTER */
static const pv_t PV_BLUSTER[] = {
    {P_CUTOFF, 92}, {P_RESON, 40}, {P_EGLVL, 70}, {P_FD, 23},
    {P_FS, 20}, {P_AA, 33}, {P_AD, 69}, {P_AS, 27},
    {P_AR, 75}, {P_X1TYPE, 111}, {P_X1GAIN, 34}, {P_X1LVL, 56},
    {P_X1MIX, 61}, {P_X3TYPE, 127}, {P_X3P2, 77}, {P_X3FEED, 95},
    {P_X3MIX, 23}, {M(1, MO_MODE), 64}, {M(1, MO_RRATE), 70}, {M(1, MO_RLAG), 40},
    {P_SBLEND, 50}, {P_SJUICE, 12}, {P_SSPIN, 17}, {P_SWARP, 72},
    {P_FBASS, 100}, {P_M1JS, 102}, {P_M3JS, 39}, {P_FCOLOR, 63},
    {P_SUB, 39}, {P_E1VEL, 121}, {P_SDET, 7}, {P_SBAL, 127},
    {P_NOISE, 63},
};
static const lv_t LV_BLUSTER[] = {
    {0, D_NOISE, 51}, {0, D_EGL, 91}, {1, D_CUT, 100}, {1, D_X1L, 92},
    {1, D_FX1, 84}, {2, D_FX1, 52}, {3, D_BAL, 50}, {3, D_X1G, 95},
};

/* A8 PYROID */
static const pv_t PV_PYROID[] = {
    {P_CUTOFF, 50}, {P_RESON, 45}, {P_EGLVL, 98}, {P_FD, 64},
    {P_FS, 0}, {P_FR, 68}, {P_AD, 78}, {P_AS, 0},
    {P_AR, 55}, {P_VCOLVL, 116}, {P_TRACK, 95}, {P_VCALVL, 122},
    {P_X2TYPE, 64}, {P_X2DEPTH, 38}, {P_X2SPD, 14}, {P_X2MIX, 79},
    {P_X3TYPE, 32}, {P_X3P1, 27}, {P_X3FEED, 60}, {P_X3MIX, 35},
    {P_M1, 64}, {M(0, MO_RRATE), 91}, {M(2, MO_LRATE), 108}, {M(2, MO_LWAVE), 51},
    {P_SJUICE, 27}, {P_SSPIN, 52}, {P_SWARP, 20}, {P_FTYPE, 85},
    {P_FDRIVE, 94}, {P_M2JS, 102}, {P_FCOLOR, 88}, {P_SUB, 88},
    {P_X3DRFT, 3}, {P_SDET, 113}, {P_SBAL, 39}, {P_NOISE, 87},
};
static const lv_t LV_PYROID[] = {
    {0, D_NOISE, 82}, {0, D_CUT, 89}, {0, D_X2S, 27}, {2, D_COL, 34},
    {3, D_RING, 109},
};

/* B1 SQUIRTS */
static const pv_t PV_SQUIRTS[] = {
    {P_CUTOFF, 34}, {P_RESON, 116}, {P_EGLVL, 43}, {P_FD, 80},
    {P_FS, 34}, {P_FR, 88}, {P_AD, 62}, {P_AS, 112},
    {P_AR, 67}, {P_VCOLVL, 94}, {P_TRACK, 80}, {P_FFM, 25},
    {P_HPCUT, 27}, {P_HPRES, 81}, {P_X1TYPE, 64}, {P_X1GAIN, 49},
    {P_X1LVL, 112}, {P_X1MIX, 44}, {P_X2DEPTH, 125}, {P_X2SPD, 12},
    {P_X2MIX, 67}, {P_M1, 32}, {M(0, MO_EA), 20}, {M(0, MO_EDR), 58},
    {M(0, MO_ES), 10}, {P_FTYPE, 85}, {P_FDRIVE, 25}, {P_FBASS, 112},
    {P_FMORPH, 127}, {P_SUB, 120}, {P_E1LOOP, 8},
};
static const lv_t LV_SQUIRTS[] = {
    {0, D_WAVE, 61}, {0, D_CUT, 103}, {0, D_RES, 54}, {0, D_E2T, 53},
    {3, D_COL, 91},
};

/* B2 BRAINUP */
static const pv_t PV_BRAINUP[] = {
    {P_CUTOFF, 69}, {P_RESON, 94}, {P_FS, 0}, {P_AD, 58},
    {P_AS, 0}, {P_AR, 60}, {P_VCALVL, 119}, {P_LEGATO, 127},
    {P_X1GAIN, 76}, {P_X3TYPE, 95}, {P_X3P1, 93}, {P_X3P2, 7},
    {P_X3FEED, 95}, {P_X3MIX, 31}, {P_M1, 64}, {M(0, MO_SYNC), 85},
    {M(0, MO_RRATE), 87}, {M(0, MO_RLAG), 0}, {M(0, MO_RPROB), 90}, {M(1, MO_LWAVE), 127},
    {P_FTYPE, 42}, {P_FBITE, 102}, {P_FCOLOR, 76}, {P_SUB, 102},
    {P_E1LOOP, 34}, {P_E1VEL, 76}, {P_FWIDTH, 12}, {P_SDET, 74},
    {P_SBAL, 78}, {P_NOISE, 45},
};
static const lv_t LV_BRAINUP[] = {
    {0, D_CV, 104}, {0, D_CUT, 90}, {1, D_WAVE, 102}, {1, D_CUT, 52},
    {3, D_M1L, 0},
};

/* B3 CHAINLK */
static const pv_t PV_CHAINLK[] = {
    {P_CUTOFF, 76}, {P_RESON, 49}, {P_EGLVL, 74}, {P_FTIME, 34},
    {P_ATIME, 79}, {P_AA, 40}, {P_AS, 120}, {P_AR, 80},
    {P_X1TYPE, 48}, {P_X2TYPE, 64}, {P_X2SPD, 6}, {P_X2FEED, 110},
    {P_X2MIX, 70}, {P_X3TYPE, 127}, {P_X3FEED, 80}, {P_X3MIX, 40},
    {M(0, MO_SYNC), 127}, {M(0, MO_LRATE), 21}, {M(0, MO_LWAVE), 25}, {M(0, MO_LFADE), 94},
    {M(1, MO_LRATE), 38}, {M(1, MO_LWAVE), 76}, {P_M1JS, 111}, {P_ECURVE, 10},
    {P_EJITT, 30},
};
static const lv_t LV_CHAINLK[] = {
    {0, D_COL, 86}, {0, D_CUT, 46}, {0, D_HPF, 90}, {0, D_FX1, 88},
    {0, D_X2S, 48}, {1, D_CUT, 74}, {2, D_WAVE, 84}, {3, D_BAL, 91},
    {3, D_M2R, 30}, {4, D_NOISE, 89}, {4, D_FFM, 75},
};

/* B4 SLUGTOE */
static const pv_t PV_SLUGTOE[] = {
    {P_CUTOFF, 58}, {P_RESON, 31}, {P_EGLVL, 82}, {P_FTIME, 30},
    {P_ATIME, 127}, {P_FA, 30}, {P_AA, 90}, {P_AD, 83},
    {P_AS, 109}, {P_AR, 104}, {P_FFM, 20}, {P_VCALVL, 115},
    {P_HPCUT, 30}, {P_X1TYPE, 95}, {P_X1GAIN, 20}, {P_X1LVL, 77},
    {P_X1MIX, 44}, {P_X2TYPE, 32}, {P_X2SPD, 16}, {P_X2MIX, 50},
    {P_X3TYPE, 95}, {P_X3P1, 70}, {P_X3P2, 86}, {P_X3FEED, 110},
    {P_X3MIX, 40}, {M(0, MO_LRATE), 27}, {M(0, MO_LWAVE), 51}, {M(0, MO_LFADE), 32},
    {M(1, MO_LRATE), 44}, {M(1, MO_LFADE), 13}, {M(2, MO_MODE), 64}, {M(2, MO_RRATE), 30},
    {M(2, MO_RLAG), 97}, {M(2, MO_RPROB), 46}, {P_SJUICE, 10}, {P_SWARP, 0},
    {P_FBASS, 109}, {P_M1JS, 114}, {P_M2JS, 110}, {P_FCOLOR, 112},
    {P_SUB, 46}, {P_SBAL, 28}, {P_NOISE, 69}, {P_ECURVE, 34},
    {P_EJITT, 21}, {P_FXORD, 25},
};
static const lv_t LV_SLUGTOE[] = {
    {0, D_COL, 42}, {0, D_DET, 95}, {0, D_RES, 94}, {0, D_E1T, 75},
    {1, D_WAVE, 84}, {1, D_CUT, 35}, {1, D_EGL, 91}, {1, D_X1L, 99},
    {2, D_COL, 48}, {2, D_BAL, 72}, {2, D_FFM, 82}, {3, D_FX1, 93},
    {3, D_DRFT, 81}, {4, D_RES, 104}, {4, D_HPF, 42}, {4, D_E2T, 112},
    {4, D_X2S, 19}, {4, D_X3F, 89},
};

/* B5 FARBETA */
static const pv_t PV_FARBETA[] = {
    {P_CUTOFF, 66}, {P_RESON, 22}, {P_EGLVL, 85}, {P_FA, 46},
    {P_FD, 45}, {P_FS, 60}, {P_FR, 51}, {P_AA, 32},
    {P_AD, 14}, {P_AS, 23}, {P_AR, 103}, {P_VCALVL, 122},
    {P_LEGATO, 127}, {P_GMODE, 127}, {P_HPCUT, 21}, {P_HPRES, 101},
    {P_X1MIX, 67}, {P_X2TYPE, 127}, {P_X2DEPTH, 101}, {P_X2SPD, 15},
    {P_X2MIX, 59}, {P_X3TYPE, 127}, {P_X3MIX, 15}, {M(0, MO_LRATE), 88},
    {M(0, MO_LWAVE), 51}, {M(0, MO_LFADE), 26}, {M(1, MO_LRATE), 31}, {M(2, MO_LRATE), 19},
    {M(2, MO_LFADE), 102}, {P_FDRIVE, 94}, {P_FSLOPE, 36}, {P_FBASS, 91},
    {P_M1JS, 91}, {P_M3JS, 93}, {P_FCOLOR, 79}, {P_SUB, 90},
    {P_E2LOOP, 28}, {P_SBAL, 49}, {P_NOISE, 82}, {P_EJITT, 21},
};
static const lv_t LV_FARBETA[] = {
    {0, D_CV, 70}, {0, D_CV1, 67}, {0, D_COL, 38}, {0, D_E1T, 60},
    {1, D_HPF, 102}, {1, D_M1R, 26}, {2, D_BAL, 87}, {3, D_DRFT, 101},
};

/* B6 SPACITY */
static const pv_t PV_SPACITY[] = {
    {P_CUTOFF, 37}, {P_RESON, 99}, {P_EGLVL, 95}, {P_FTIME, 58},
    {P_ATIME, 19}, {P_FA, 36}, {P_FS, 24}, {P_FR, 75},
    {P_AA, 18}, {P_AD, 70}, {P_AS, 90}, {P_AR, 79},
    {P_HPRES, 35}, {P_X1MIX, 40}, {P_X3P1, 75}, {P_X3MIX, 30},
    {P_M1, 95}, {M(0, MO_SYNC), 85}, {M(0, MO_RRATE), 104}, {M(1, MO_LRATE), 19},
    {M(1, MO_LFADE), 36}, {M(2, MO_MODE), 127}, {P_FDRIVE, 40}, {P_FBASS, 106},
    {P_E1LOOP, 2}, {P_ECURVE, 9}, {P_FXORD, 76},
};
static const lv_t LV_SPACITY[] = {
    {0, D_CV, 59}, {0, D_NOISE, 80}, {0, D_CUT, 96}, {1, D_EGL, 103},
    {2, D_DET, 109}, {2, D_SYNC, 96}, {2, D_CUT, 54}, {2, D_VCA, 19},
    {2, D_E1T, 25}, {2, D_FX3, 13}, {3, D_BAL, 79},
};
static const uint8_t MS_SPACITY[MN_MSTEPS] = {0, 2, 12, 7, 6, 3, 2, 0, 0, 40, 90, 30, 110, 60, 20, 80};

/* B7 BROKEDD */
static const pv_t PV_BROKEDD[] = {
    {P_RESON, 73}, {P_EGLVL, 93}, {P_FTIME, 10}, {P_FD, 56},
    {P_FS, 10}, {P_AD, 62}, {P_AS, 108}, {P_AR, 55},
    {P_VCALVL, 117}, {P_HPRES, 35}, {P_X1TYPE, 127}, {P_X1GAIN, 36},
    {P_X1LVL, 110}, {P_X1MIX, 17}, {P_X2TYPE, 95}, {P_X2SPD, 14},
    {P_X2WIDTH, 34}, {P_X2FEED, 87}, {P_X2MIX, 23}, {P_X3P1, 73},
    {P_X3FEED, 83}, {P_X3MIX, 45}, {P_M1, 64}, {M(0, MO_SYNC), 85},
    {M(0, MO_RRATE), 78}, {M(1, MO_LWAVE), 102}, {P_SJUICE, 107}, {P_FDRIVE, 85},
    {P_SUB, 87}, {P_E1LOOP, 106}, {P_SDET, 23}, {P_SBAL, 93},
    {P_NOISE, 101}, {P_SHAPE, 96}, {P_WIDTH, 29}, {P_RING, 4},
    {P_SYNC, 27},
};
static const lv_t LV_BROKEDD[] = {
    {0, D_COL, 27}, {0, D_SUB, 83}, {0, D_CUT, 88}, {0, D_FX1, 55},
    {0, D_X2S, 21}, {0, D_X3F, 85}, {0, D_FX3, 85}, {1, D_NOISE, 107},
    {1, D_X1L, 69}, {1, D_X3F, 41}, {2, D_DET, 81}, {3, D_BAL, 96},
    {3, D_RING, 78}, {4, D_RES, 93},
};

/* B8 EGGPROM */
static const pv_t PV_EGGPROM[] = {
    {P_CUTOFF, 58}, {P_RESON, 42}, {P_EGLVL, 74}, {P_FTIME, 97},
    {P_ATIME, 4}, {P_AA, 70}, {P_AD, 85}, {P_AR, 96},
    {P_HPCUT, 15}, {P_HPRES, 68}, {P_X1TYPE, 16}, {P_X1MIX, 42},
    {P_X2TYPE, 32}, {P_X2DEPTH, 32}, {P_X2SPD, 107}, {P_X2MIX, 23},
    {P_X3TYPE, 0}, {P_X3P2, 110}, {P_X3FEED, 58}, {P_X3MIX, 55},
    {M(0, MO_LRATE), 34}, {M(2, MO_MODE), 95}, {M(2, MO_SYNC), 85}, {M(2, MO_RRATE), 114},
    {M(2, MO_SCOUNT), 25}, {P_M1JS, 50}, {P_ECURVE, 73},
};
static const lv_t LV_EGGPROM[] = {
    {0, D_SUB, 100}, {0, D_X3F, 83}, {0, D_M2R, 32}, {0, D_M3R, 99},
    {1, D_BAL, 90}, {1, D_SUB, 93}, {1, D_NOISE, 74}, {1, D_HPF, 85},
    {1, D_X1G, 88}, {1, D_X2S, 30}, {2, D_WAVE, 40}, {2, D_FFM, 88},
    {2, D_VCA, 25}, {3, D_RES, 108}, {4, D_SUB, 98},
};
static const uint8_t MS_EGGPROM[MN_MSTEPS] = {64, 100, 30, 127, 64, 100, 30, 127, 64, 64, 64, 64, 64, 64, 64, 64};

static const preset_t PRESETS[MN_NPRESETS] = {
    {"SPINDIZ", 118, PV_SPINDIZ, N(PV_SPINDIZ), LV_SPINDIZ, N(LV_SPINDIZ), 0, 0},
    {"DRIPPLE", 124, PV_DRIPPLE, N(PV_DRIPPLE), LV_DRIPPLE, N(LV_DRIPPLE), 0, 0},
    {"DROPPER", 128, PV_DROPPER, N(PV_DROPPER), LV_DROPPER, N(LV_DROPPER), 0, 0},
    {"REPLUNK", 150, PV_REPLUNK, N(PV_REPLUNK), LV_REPLUNK, N(LV_REPLUNK), 0, 0},
    {"UGLEEED", 120, PV_UGLEEED, N(PV_UGLEEED), LV_UGLEEED, N(LV_UGLEEED), 0, 0},
    {"SLOWMND", 101, PV_SLOWMND, N(PV_SLOWMND), LV_SLOWMND, N(LV_SLOWMND), 0, 0},
    {"BLUSTER", 100, PV_BLUSTER, N(PV_BLUSTER), LV_BLUSTER, N(LV_BLUSTER), 0, 0},
    {"PYROID", 112, PV_PYROID, N(PV_PYROID), LV_PYROID, N(LV_PYROID), 0, 0},
    {"SQUIRTS", 126, PV_SQUIRTS, N(PV_SQUIRTS), LV_SQUIRTS, N(LV_SQUIRTS), 0, 0},
    {"BRAINUP", 96, PV_BRAINUP, N(PV_BRAINUP), LV_BRAINUP, N(LV_BRAINUP), 0, 0},
    {"CHAINLK", 110, PV_CHAINLK, N(PV_CHAINLK), LV_CHAINLK, N(LV_CHAINLK), 0, 0},
    {"SLUGTOE", 80, PV_SLUGTOE, N(PV_SLUGTOE), LV_SLUGTOE, N(LV_SLUGTOE), 0, 0},
    {"FARBETA", 110, PV_FARBETA, N(PV_FARBETA), LV_FARBETA, N(LV_FARBETA), 0, 0},
    {"SPACITY", 122, PV_SPACITY, N(PV_SPACITY), LV_SPACITY, N(LV_SPACITY), MS_SPACITY, 0},
    {"BROKEDD", 130, PV_BROKEDD, N(PV_BROKEDD), LV_BROKEDD, N(LV_BROKEDD), 0, 0},
    {"EGGPROM", 84, PV_EGGPROM, N(PV_EGGPROM), LV_EGGPROM, N(LV_EGGPROM), MS_EGGPROM, 2},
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
