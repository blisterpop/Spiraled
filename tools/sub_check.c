/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 blisterpop (SPIRALED) */
/* SPIRALED – checks what SUB sounds like: the level an octave below the note, with the knob in the middle (none), full
 * left and right (loud), half way (less), and with the knob in the middle but a modulator's SUB level up. From the DEST
 * work (18 Dec 2026) SUB was stuck on at twice full and no test heard it. Exit 1 if a check fails.
 * cc -O2 -Idsp dsp/spiral_core.c tools/sub_check.c -lm -o sub_check && ./sub_check */
#include "spiral_core.h"
#include <math.h>
#include <stdio.h>

#define SR 44100
static int16_t DL[MN_DLY_FRAMES], DR[MN_DLY_FRAMES];
static float CHO[MN_CHO_FRAMES], REV[MN_REV_FLOATS];
static mn_engine E;

static double sub_db(int knob, int eg2)      /* A4 = 440 Hz held: the level at 220 Hz, dB */
{
    mn_patch p;
    double c = 0.0, s = 0.0;
    int i, j, n = 0;
    mn_patch_init(&p);
    p.p[P_SUB] = (uint8_t)knob;
    p.p[P_CUTOFF] = 127;
    p.p[P_RESON] = 0;
    p.p[P_EGLVL] = 64;
    p.p[P_AS] = 127;
    p.p[P_X1MIX] = p.p[P_X2MIX] = p.p[P_X3MIX] = 0;
    p.lvl[4][D_SUB] = (uint8_t)eg2;
    mn_init(&E, SR, &p);
    mn_fx_memory(&E, DL, DR, CHO, REV);
    mn_note_on(&E, 69, 100);
    for (i = 0; i < 3 * SR / 128; i++) {
        float l[128], r[128];
        mn_render(&E, l, r, 128);
        if (i * 128 >= SR && n < SR)
            for (j = 0; j < 128 && n < SR; j++, n++) {
                double w = 6.283185307179586 * 220.0 * n / SR;
                c += l[j] * cos(w);
                s += l[j] * sin(w);
            }
    }
    return 20.0 * log10(2.0 * sqrt(c * c + s * s) / n + 1e-9);
}

static int check(const char *what, double got, double lo, double hi)
{
    int bad = got < lo || got > hi;
    printf("%s %-28s %6.1f dB (%.0f .. %.0f)\n", bad ? "FAIL" : "  ok", what, got, lo, hi);
    return bad;
}

int main(void)
{
    double mid = sub_db(64, 64), half = sub_db(96, 64), right = sub_db(127, 64), left = sub_db(0, 64), mod = sub_db(64, 127);
    int bad = check("middle: off", mid, -200, right - 20.0);
    bad |= check("half right: less than full", half, mid + 6.0, right - 1.0);
    bad |= check("full right: the sine", right, -20, 0);
    bad |= check("full left: the square", left, -20, 0);
    bad |= check("middle, EG2 to SUB: heard", mod, mid + 12.0, 0);
    return bad;
}
