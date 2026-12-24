/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (MONSUN) */
/* SPIRAL – die Parameterliste (FM-1 und VST lesen dieselbe) und die Umrechnungen. Teil von spiral_core.c */

static const char *const SW_ONOFF[2] = {"OFF", "ON"};
static const char *const SW_SYNC3[2] = {"FREE", "BPM"};
static const char *const GMODE_NAME[2] = {"ON", "AUTO"};
static const char *const SYNC_NAME[4] = {"FREE", "KEY", "BPM", "BPM KEY"};
static const char *const LWAVE_NAME[MN_NLW] = {"TRI", "SQUARE", "PULSE 25", "TRAPEZ", "CHAOS SAW", "WNDR"};

const char *const MN_MODE_NAME[MN_NMODES] = {"LFO", "ENV", "RANDOM", "STEP", "FOLLOW"};
const char *const MN_X1_NAME[MN_NX1] = {"HARD CLIP", "FOLDBACK", "S-CURVE", "TRI CLIP", "SHRED", "FUZZ", "SPLIT",
                                           "GEIGER", "BIT CRUSH"};
const uint8_t MN_FXORD[MN_NFXORD][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
const char *const MN_FXORD_NAME[MN_NFXORD] = {"D>M>T", "D>T>M", "M>D>T", "M>T>D", "T>D>M", "T>M>D"};
int mn_fxord_find(const uint8_t *o)
{
    int i;
    for (i = 0; i < MN_NFXORD; i++)
        if (MN_FXORD[i][0] == o[0] && MN_FXORD[i][1] == o[1])
            return i;
    return 0;
}
const char *const MN_GEIGER_NAME[MN_NGEIGER] = {"CHEBY", "CHEBY 5", "STAIRS", "SAW", "PULSE", "RECT", "RANDOM", "HOLES"};
const char *const MN_X2_NAME[MN_NX2] = {"CHORUS", "ENSEMBLE", "FLANGER", "TREMOLO", "VIBRATO"};
const char *const MN_X3_NAME[MN_NX3] = {"DELAY", "TAPE", "PING PONG", "LARGE REV", "SOFT REV"};
const char *const MN_FT_NAME[MN_NFT] = {"LADD", "MS", "VARI", "DIODE"};   /* SPIRALED (names: Jimmy, 13 Dec 2026) */
const char *const MN_DEST_NAME[MN_NDEST] = {"PITCH", "OSC", "WAVE", "COLOR", "DETUNE", "BALANCE", "SUB", "NOISE",
                                            "SHAPE", "WIDTH", "RING", "SYNC",
                                            "CUTOFF", "RESO", "F FM", "EG LEVEL", "HP CUT",
                                            "VCA", "EG1 TIME", "EG2 TIME",
                                            "D GAIN", "D LVL", "D MIX", "MFX FD", "MFX SP", "MFX MX", "T FEED", "T DRIFT", "T MIX",
                                            "MOD1 RATE", "MOD1 LVL", "MOD2 RATE", "MOD2 LVL", "MOD3 RATE", "MOD3 LVL"};
const char *const MN_DEST_LONG[MN_NDEST] = {"PITCH", "OSC PITCH", "WAVE", "COLOR", "DETUNE", "BALANCE", "SUB", "NOISE",
                                            "SAWS SHAPE", "SAWS WIDTH", "RING", "SAWS SYNC",
                                            "CUTOFF", "RESONANCE", "FILTER FM", "EG LEVEL", "HIGH PASS",
                                            "VCA", "EG1 TIME", "EG2 TIME",
                                            "DIRT GAIN", "DIRT LEVEL", "DIRT MIX", "MOD FEED", "MOD SPEED", "MOD MIX", "TIME FEED", "TIME DRIFT", "TIME MIX",
                                            "MOD1 RATE", "MOD1 LEVEL", "MOD2 RATE", "MOD2 LEVEL", "MOD3 RATE", "MOD3 LEVEL"};
const char *const MN_DIV_NAME[MN_NDIV] = {"16 BARS", "8 BARS", "4 BARS", "2 BARS", "1 BAR", "1/2", "1/4", "1/4T",
                                          "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/64", "1/128"};
const float MN_DIV_BEATS[MN_NDIV] = {64.0f, 32.0f, 16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.6666667f, 0.5f, 0.3333333f, 0.25f,
                                     0.1666667f, 0.125f, 0.0625f, 0.03125f};

/* SPIRALED: TAPE (D: dotted) */
const char *const MN_TAPE_NAME[MN_NTAPE] = {"1/128", "1/64", "1/32", "1/16T", "1/32D", "1/16", "1/8T", "1/16D", "1/8", "1/4T",
                                            "1/8D", "1/4", "1/2T", "1/4D", "1/2", "1/2D", "1 BAR", "1.5 BARS", "2 BARS",
                                            "3 BARS", "4 BARS", "6 BARS", "8 BARS"};
const float MN_TAPE_BEATS[MN_NTAPE] = {0.03125f, 0.0625f, 0.125f, 0.1666667f, 0.1875f, 0.25f, 0.3333333f, 0.375f, 0.5f, 0.6666667f,
                                       0.75f, 1.0f, 1.3333333f, 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f, 12.0f, 16.0f, 24.0f, 32.0f};

#define MOD_PARAMS(n)                                                                    \
    {"MOD" n " Mode", "MODE", 0, MK_LIST, MN_NMODES, MN_MODE_NAME},                       \
    {"MOD" n " Sync", "SYNC", 0, MK_LIST, 4, SYNC_NAME},                                  \
    {"MOD" n " Rate", "RATE", 60, MK_UNI, 0, 0},                                      \
    {"MOD" n " LFO Wave", "WAVE", 0, MK_LIST, MN_NLW, LWAVE_NAME},                             \
    {"MOD" n " LFO Fade", "FADE", 64, MK_BIP, 0, 0},                                      \
    {"MOD" n " Env Attack", "A", 10, MK_UNI, 0, 0},                                       \
    {"MOD" n " Env Decay/Release", "D/R", 60, MK_UNI, 0, 0},                              \
    {"MOD" n " Env Sustain", "S", 0, MK_UNI, 0, 0},                                       \
    {"MOD" n " Random Rate", "RATE", 60, MK_UNI, 0, 0},                                   \
    {"MOD" n " Random Lag", "LAG", 20, MK_UNI, 0, 0},                                     \
    {"MOD" n " Random Probability", "PROB", 127, MK_UNI, 0, 0},                           \
    {"MOD" n " Steps", "#", 7, MK_LIST, MN_MSTEPS, 0}

const mn_param_info MN_PARAMS[MN_NP] = {
    {"Cutoff", "CUTOFF", 80, MK_UNI, 0, 0},
    {"Resonance", "RESON", 20, MK_UNI, 0, 0},
    {"Filter EG Level", "EG LEVEL", 90, MK_BIP, 0, 0},
    /* SPIRALED (phase 3c): FILTER EG -> EG1 (FILT), AMP EG -> EG2 (AMP) */
    {"EG1 (Filt) Time", "EG1 TIME", 64, MK_BIP, 0, 0},
    {"EG2 (Amp) Time", "EG2 TIME", 64, MK_BIP, 0, 0},
    {"EG1 (Filt) Attack", "ATTACK", 0, MK_UNI, 0, 0},
    {"EG1 (Filt) Decay", "DECAY", 50, MK_UNI, 0, 0},
    {"EG1 (Filt) Sustain", "SUSTAIN", 40, MK_UNI, 0, 0},
    {"EG1 (Filt) Release", "RELEASE", 40, MK_UNI, 0, 0},
    {"EG2 (Amp) Attack", "ATTACK", 0, MK_UNI, 0, 0},
    {"EG2 (Amp) Decay", "DECAY", 50, MK_UNI, 0, 0},
    {"EG2 (Amp) Sustain", "SUSTAIN", 110, MK_UNI, 0, 0},
    {"EG2 (Amp) Release", "RELEASE", 40, MK_UNI, 0, 0},
    {"Glide", "GLIDE", 0, MK_UNI, 0, 0},
    {"VCO Level", "VCO LVL", 100, MK_UNI, 0, 0},
    {"VCF Key Track", "VCF TRACK", 64, MK_UNI, 0, 0},
    {"VCF FM", "VCF FFM", 0, MK_UNI, 0, 0},
    {"VCA Level", "VCA LVL", 110, MK_UNI, 0, 0},
    {"Legato", "LEGATO", 0, MK_SW, 2, SW_ONOFF},
    {"Glide Mode", "GLIDE MODE", 0, MK_LIST, 2, GMODE_NAME},
    {"Velocity > Cutoff", "VEL>CUT", 30, MK_UNI, 0, 0},
    {"Velocity > VCA", "VEL>VCA", 60, MK_UNI, 0, 0},
    {"High Pass Cutoff", "HP CUT", 0, MK_UNI, 0, 0},
    {"High Pass Resonance", "HP RES", 20, MK_UNI, 0, 0},
    {"Dirt Type", "TYPE", 2, MK_LIST, MN_NX1, MN_X1_NAME},
    {"Dirt Gain", "GAIN", 40, MK_UNI, 0, 0},
    {"Dirt Level", "LVL", 100, MK_UNI, 0, 0},
    {"Dirt Mix", "MIX", 0, MK_UNI, 0, 0},
    {"Mod Type", "TYPE", 0, MK_LIST, MN_NX2, MN_X2_NAME},
    {"Mod Depth", "DEPTH", 60, MK_UNI, 0, 0},
    {"Mod Speed", "SPD", 40, MK_UNI, 0, 0},
    {"Mod Width", "WIDTH", 64, MK_UNI, 0, 0},
    {"Mod Feedback", "FEED", 64, MK_BIP, 0, 0},
    {"Mod Mix", "MIX", 0, MK_UNI, 0, 0},
    {"Time Type", "TYPE", 2, MK_LIST, MN_NX3, MN_X3_NAME},
    {"Time Parameter 1", "TIME", 60, MK_UNI, 0, 0},
    {"Time Parameter 2", "TIME R", 64, MK_UNI, 0, 0},
    {"Time Feedback", "FEED", 50, MK_UNI, 0, 0},
    {"Time Damp", "DAMP", 64, MK_BIP, 0, 0},
    {"Time Mix", "MIX", 0, MK_UNI, 0, 0},
    {"Time Sync", "SYNC", 127, MK_SW, 2, SW_SYNC3},
    MOD_PARAMS("1"), MOD_PARAMS("2"), MOD_PARAMS("3"),
    /* SPIRAL: defaults = Jimmy's saved knobs in Spiral-A.als (Blend 0.59, Spin 685 Hz, Warp 70.9 Hz -> 71.3 Hz, the nearest
     * step on the 4 .. 100 Hz knob); JUICE 0.25 (Jimmy, phase 3a; Spiral-A's 2.87 is outside the new range) */
    {"Spiral Blend", "BLEND", 75, MK_UNI, 0, 0},
    {"Spiral Juice", "JUICE", 42, MK_UNI, 0, 0},   /* 0.248 */
    {"Spiral Spin", "SPIN", 87, MK_UNI, 0, 0},
    {"Spiral Warp", "WARP", 89, MK_UNI, 0, 0},
    /* SPIRALED (phase 3): the filter switcher. Defaults keep the LADDER as it was (DRIVE x1, 24 dB, MONSUN's bass) */
    {"Filter Type", "FILTER", 0, MK_LIST, MN_NFT, MN_FT_NAME},
    {"Filter Drive", "DRIVE", 64, MK_UNI, 0, 0},
    {"Ladder Slope", "SLOPE", 0, MK_UNI, 0, 0},
    {"Filter Bass", "BASS", 64, MK_UNI, 0, 0},
    {"MS-20 Bite", "BITE", 0, MK_UNI, 0, 0},
    {"SVF Morph", "MORPH", 0, MK_UNI, 0, 0},
    /* SPIRALED (phase 3b) */
    {"MOD1 Jitter/Smooth", "JITT/SMTH", 64, MK_BIP, 0, 0},
    {"MOD2 Jitter/Smooth", "JITT/SMTH", 64, MK_BIP, 0, 0},
    {"MOD3 Jitter/Smooth", "JITT/SMTH", 64, MK_BIP, 0, 0},
    /* SPIRALED: COLOR (center flat; right: 4 kHz up, 2 kHz down; left: the reverse) */
    {"Filter Color", "COLOR", 64, MK_BIP, 0, 0},
    /* SPIRALED (controls batch) */
    {"Sub", "SUB", 64, MK_BIP, 0, 0},
    {"EG1 Loop", "LOOP", 0, MK_UNI, 0, 0},
    {"EG2 Loop", "LOOP", 0, MK_UNI, 0, 0},
    {"EG1 Velocity", "VEL", 0, MK_UNI, 0, 0},
    {"EG2 Velocity", "VEL", 0, MK_UNI, 0, 0},
    {"Diode Asym", "ASYM", 0, MK_UNI, 0, 0},
    {"MS-20 Width", "WIDTH", 0, MK_UNI, 0, 0},
    {"Time Drift", "DRFT", 0, MK_UNI, 0, 0},
    /* SPIRALED (voice and EG batch): the defaults leave every sound as it was */
    {"Saws Detune", "DETUNE", 48, MK_UNI, 0, 0},
    {"Saws Balance", "BALANCE", 0, MK_UNI, 0, 0},
    {"Noise", "NOISE", 64, MK_BIP, 0, 0},
    {"EG Curve", "CURVE", 64, MK_BIP, 0, 0},
    {"EG Jitter", "JITT", 0, MK_UNI, 0, 0},
    {"FX Order", "ORDER", 0, MK_LIST, MN_NFXORD, MN_FXORD_NAME},
    /* SPIRALED (SPIRAL 3): the defaults leave every sound as it was */
    {"Saws Shape", "SHAPE", 0, MK_UNI, 0, 0},
    {"Saws Width", "WIDTH", 0, MK_UNI, 0, 0},
    {"Ring", "RING", 0, MK_UNI, 0, 0},
    {"Saws Sync", "SYNC", 0, MK_UNI, 0, 0}
};

/* ------------------------------------------------------------- Umrechnungen --- */
float mn_cutoff_hz(int v) { return 20.0f * mn_exp2((float)v / 127.0f * 10.0f); }               /* 20 Hz .. 20 kHz */
float mn_env_ms(int v, int attack)
{
    float n = (float)v / 127.0f;
    return attack ? 1.0f * mn_exp2(n * 13.3f) : 2.0f * mn_exp2(n * 12.9f);   /* A 1 ms .. 10 s, D/R 2 ms .. 15 s */
}
float mn_lfo_hz(int v) { return 0.02f * mn_exp2((float)v / 127.0f * 11.3f); }                  /* 0.02 .. 50 Hz */
float mn_width_oct(int v) { return 5.0f * (float)(127 - v) / 126.0f; }   /* SPIRALED: 5 octaves .. 0 */
float mn_loop_ms(int v) { return v ? 50.0f * mn_exp2((float)(v - 1) / 126.0f * 7.3219f) : 0.0f; }   /* SPIRALED: 0 off, 50 ms .. 8 s */
float mn_glide_ms(int v) { return v ? 2.0f * mn_exp2((float)v / 127.0f * 10.0f) : 0.0f; }      /* bis 2 s */
int mn_list_index(int id, int v)
{
    int n = MN_PARAMS[id].n;
    int i;
    if (n < 2)
        return 0;
    i = (v * (n - 1) + 63) / 127;
    return i < 0 ? 0 : i >= n ? n - 1 : i;
}
int mn_list_value(int id, int idx)
{
    int n = MN_PARAMS[id].n;
    if (n < 2)
        return 0;
    idx = idx < 0 ? 0 : idx >= n ? n - 1 : idx;
    return (idx * 127 + (n - 1) / 2) / (n - 1);
}

void mn_patch_init(mn_patch *pt)
{
    int i, m;
    char *z = (char *)pt;
    for (i = 0; i < (int)sizeof *pt; i++)
        z[i] = 0;
    for (i = 0; i < MN_NP; i++)           /* bei Listen steht im Standardwert der Eintrag */
        pt->p[i] = MN_PARAMS[i].kind == MK_LIST ? (uint8_t)mn_list_value(i, MN_PARAMS[i].def) : MN_PARAMS[i].def;
    for (m = 0; m < MN_NSRC; m++)
        for (i = 0; i < MN_NDEST; i++)
            pt->lvl[m][i] = 64;
    for (m = 0; m < 3; m++)
        for (i = 0; i < MN_MSTEPS; i++)
            pt->mstep[m][i] = 64;
    pt->bpm = 120;
    {
        const char *n = "INIT";
        for (i = 0; n[i]; i++)
            pt->name[i] = n[i];
    }
}

/* SPIRAL: knob 0..127 -> the Max device's ranges (live.dial, linear) */
float mn_spin_hz(int v) { return (float)v * (1000.0f / 127.0f); }
/* SPIRALED phase 3a (Jimmy, 13 Dec 2026): narrowed to the sweet spots, like a Live macro: WARP 4 .. 100 Hz (was 0 .. 100),
 * JUICE 0 .. 0.75 (was 0 .. 5; Jimmy tried 0 .. 0.5 and 0 .. 1.0 first) */
float mn_warp_hz(int v) { return 4.0f + (float)v * (96.0f / 127.0f); }
float mn_juice(int v) { return (float)v * (0.75f / 127.0f); }
/* SPIRALED (SPIRAL 3): SHAPE: 0 saw, 1 square (the knob's middle, 64), 2 triangle */
float mn_shape(int v) { return v <= 64 ? (float)v * (1.0f / 64.0f) : 1.0f + (float)(v - 64) * (1.0f / 63.0f); }
/* WIDTH: where the wave's middle is in its cycle: half way .. 95 % (the pulse 5 % wide: never gone) */
float mn_width_mid(float w) { return 0.5f + 0.45f * w; }
/* SPIRALED: DRIVE 0..127 -> input gain x0.18 .. x5.6 (64 = x1, as before) */
float mn_drive(int v) { return mn_exp2(((float)v - 64.0f) * (2.5f / 64.0f)); }
/* BASS 0..127 -> how much of the low end lost to resonance is given back (64 = MONSUN's 0.12; 127 ~ all of it) */
float mn_bassf(int v) { return 0.12f * mn_exp2(((float)v - 64.0f) * (3.0f / 64.0f)); }
/* SPIRALED: PING PONG's DRFT: fine at the start, 2 semitones either way at the end */
float mn_drift_st(int v) { return (float)(v * v) * (2.0f / (127.0f * 127.0f)); }
/* SPIRALED: the MOD effect's speed: 0.01 .. 20 Hz */
float mn_mod_spd(int v) { return 0.01f * mn_exp2((float)v / 127.0f * 11.0f); }
/* SPIRALED: DIRT: SPLIT's crossover (LVL: 100 Hz .. 2 kHz); BIT CRUSH's bits (LVL: middle 16, either end 2) */
float mn_split_hz(float v) { return 100.0f * mn_exp2(v * (4.32f / 127.0f)); }
float mn_crush_bits(float v) { return 16.0f - 14.0f * mn_abs(mn_clamp((v - 64.0f) / 63.0f, -1.0f, 1.0f)); }
/* SPIRALED: DETUNE: fine over the first three quarters (0 .. 50 cents each way), then it opens to an octave each way */
float mn_detune_ct(int v)
{
    float x = (float)v;
    return v <= 96 ? 50.0f * x * x * (1.0f / 9216.0f) : 50.0f + (x - 96.0f) * (1150.0f / 31.0f);
}
/* SPIRALED: CURVE: exp(-k t) bends the attack; far left two thirds of it stay under 4 % */
float mn_curve_k(int v) { return v == 64 ? 0.0f : v < 64 ? ((float)v - 64.0f) * (10.0f / 64.0f) : ((float)v - 64.0f) * (6.0f / 63.0f); }
/* SPIRALED: TAPE's free TIME: 10 ms .. 16 s */
float mn_tape_ms(int v) { return 10.0f * mn_exp2((float)v / 127.0f * 10.64f); }
