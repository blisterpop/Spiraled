/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (MONSUN) */
/* SPIRAL – die drei Modulatoren M1..M3, wie am Typhon: je eine Quelle (LFO, Hüllkurve, Zufall, Step-Sequencer)
 * und ein eigener LVL zu jedem Ziel. Sie rechnen alle 8 Samples. Teil von spiral_core.c */

static float rnd_bip(uint32_t *s)
{
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return (float)(int32_t)*s * (1.0f / 2147483648.0f);
}

/* die Rate eines LFO / Zufalls: frei in Hz, oder (BPM) eine Teilung des Tempos */
static float mod_hz(const mn_engine *e, int sync, int v)
{
    if (sync == SYNC_BPM || sync == SYNC_BPMKEY) {
        int i = (v * (MN_NDIV - 1) + 63) / 127;
        return mn_bpm(e) / 60.0f / MN_DIV_BEATS[i];
    }
    return mn_lfo_hz(v);
}

/* eine neue Note (Tastatur, MIDI): KEY-Sync, Fade, Hüllkurven */
static void mods_key(mn_engine *e)
{
    int m;
    for (m = 0; m < 3; m++) {
        mn_mod *d = &e->mod[m];
        const uint8_t *p = e->pt->p + P_MOD(m);
        int sync = mn_list_index(P_MOD(m) + MO_SYNC, p[MO_SYNC]);
        d->fade_t = 0.0f;
        d->cycles = 0;
        if (sync == SYNC_KEY || sync == SYNC_BPMKEY) {
            d->ph = 0.0f;
            if (mn_list_index(P_MOD(m) + MO_MODE, p[MO_MODE]) == MODE_RND)
                d->target = rnd_bip(&d->rs);
        }
        d->stage = 1;                    /* ENV */
    }
}

/* die Step-Modulatoren: mit jeder Note von vorn (SPIRAL: each runs at its own RATE, set in mods_run) */
static void mods_step_restart(mn_engine *e)
{
    int m;
    for (m = 0; m < 3; m++)
        if (mn_list_index(P_MOD(m) + MO_MODE, e->pt->p[P_MOD(m) + MO_MODE]) == MODE_STEP) {
            e->mod[m].step = 0;
            e->mod[m].ph = 0.0f;
        }
}

/* SPIRALED (phase 3b): written for SPIRALED by blisterpop.
 * WNDR: a slow random wander. Each LFO cycle walks three quarters of the way from where it is to a new random point
 * (so it stays inside +-1 and still remembers where it was)
 * and glides there on a cosine, so it never jumps.
 * JITT/SMTH: one knob per modulator. Left of the middle adds jitter: a random offset, new about 12x per cycle of the
 * modulator (8 .. 200 times a second), up to +-0.6 at the far left. Right of the middle smooths the output: a lag
 * from 1 ms to 2 s at the far right. The middle does neither.
 * M1..M3 RATE / LVL as destinations: RATE scales a modulator's speed by up to 4 octaves either way (ENV: its times),
 * LVL scales its output from 0 to 2x. They are read from the previous pass (8 samples earlier), so the modulators can
 * modulate each other, and themselves. LVL is smoothed (2 ms) so strong self-modulation settles instead of buzzing. */
static float wndr_step(float from, float r) { return from + (r - from) * 0.75f; }

static void mods_run(mn_engine *e, int n)
{
    int m, dd;
    float dt = (float)n / e->sr;
    float lk = 1.0f - mn_expf(-dt / 0.002f);   /* SPIRALED: smoothing for the LVL feedback (2 ms; stops the buzz an LFO
                                                * made on its own LVL, or two on each other's, at strong amounts) */
    for (dd = 0; dd < 3; dd++) {         /* SPIRALED: what the modulators did to each other in the last pass (mmd: the
                                          * three RATEs, then the three LVLs; the destinations go RATE, LVL per LFO) */
        e->mmd[dd] = e->md[D_M1R + 2 * dd];
        e->mmd[3 + dd] += (mn_clamp(e->md[D_M1L + 2 * dd], -1.0f, 1.0f) - e->mmd[3 + dd]) * lk;   /* SPIRALED: LVL
                                         * smoothed (~2 ms), from what it can use (-1..1: 0..2x), so it never winds up */
    }
    for (dd = 0; dd < MN_NDEST; dd++)
        e->md[dd] = 0.0f;
    for (m = 0; m < 3; m++) {
        mn_mod *d = &e->mod[m];
        const uint8_t *p = e->pt->p + P_MOD(m);
        int mode = mn_list_index(P_MOD(m) + MO_MODE, p[MO_MODE]);
        int sync = mn_list_index(P_MOD(m) + MO_SYNC, p[MO_SYNC]);
        float out = 0.0f, any = 0.0f, js = bipn(e->pt->p[P_M1JS + m]), mhz = 0.0f;
        float rmul = mn_exp2(mn_clamp(e->mmd[m], -1.0f, 1.0f) * 4.0f);   /* SPIRALED: Mx RATE */
        float lmul = mn_clamp(1.0f + e->mmd[3 + m], 0.0f, 2.0f);           /* SPIRALED: Mx LVL */
        if (!d->ws)                      /* SPIRALED: seed WNDR/JITT's generator (a big odd number, one per modulator) */
            d->ws = 0x9E3779B9u * (uint32_t)(m + 1) | 1u;
        for (dd = 0; dd < MN_NDEST; dd++)
            any += mn_abs(e->lvl[m][dd]);
        switch (mode) {
        case MODE_LFO: {
            float hz = mod_hz(e, sync, p[MO_LRATE]) * rmul, fade = bipn(p[MO_LFADE]), g = 1.0f, ph;
            int wv = mn_list_index(P_MOD(m) + MO_LWAVE, p[MO_LWAVE]);
            mhz = hz;
            if (wv == LW_WNDR && d->wprev == d->wtgt)   /* SPIRALED: WNDR's first walk starts at once */
                d->wtgt = wndr_step(d->wprev, rnd_bip(&d->ws));
            d->ph += hz * dt;
            if (d->ph >= 1.0f) {
                d->ph -= (float)(int)d->ph;
                d->cycles++;
                d->chaos = 0.25f + 0.75f * (0.5f + 0.5f * rnd_bip(&d->rs));   /* CHAOS SAW: neue Höhe je Zyklus */
                d->wprev = d->wtgt;      /* SPIRALED: WNDR walks on */
                d->wtgt = wndr_step(d->wtgt, rnd_bip(&d->ws));
            }
            ph = d->ph;
            switch (wv) {
            case LW_TRI: out = 1.0f - 4.0f * mn_abs(ph - 0.5f); break;
            case LW_SQR: out = ph < 0.5f ? 1.0f : -1.0f; break;
            case LW_PULSE: out = ph < 0.25f ? 1.0f : -1.0f; break;
            case LW_TRAP: out = mn_clamp(3.0f * (1.0f - 4.0f * mn_abs(ph - 0.5f)), -1.0f, 1.0f); break;
            case LW_WNDR:                /* SPIRALED: cosine glide from the last point to the next */
                out = d->wprev + (d->wtgt - d->wprev) * (0.5f - 0.5f * mn_sin(MN_PI * (0.5f - ph)));
                break;
            default: out = (1.0f - 2.0f * ph) * (d->chaos > 0.0f ? d->chaos : 1.0f); break;   /* fällt bei + */
            }
            /* FADE: + blendet ein, - blendet aus, ganz links: ein einziger Durchlauf */
            d->fade_t += dt;
            if (fade > 0.02f)
                g = mn_clamp(d->fade_t / (fade * 6.0f), 0.0f, 1.0f);
            else if (fade < -0.98f)
                g = d->cycles == 0 ? 1.0f : 0.0f;
            else if (fade < -0.02f)
                g = mn_clamp(1.0f - d->fade_t / ((1.0f + fade) * 6.0f + 0.05f), 0.0f, 1.0f);
            out *= g;
            break;
        }
        case MODE_ENV: {                 /* A, D/R, S: am Gate der Note */
            float a = mn_env_ms(p[MO_EA], 1) * 0.001f / rmul, dr = mn_env_ms(p[MO_EDR], 0) * 0.001f / rmul;
            float s = nrm(p[MO_ES]);
            if (d->stage == 1 && !e->gate && d->out <= 0.0f)
                d->stage = 0;
            if (!e->gate && d->stage && d->stage < 3)
                d->stage = 3;
            switch (d->stage) {
            case 1:
                d->out += dt / (a + 1e-4f);
                if (d->out >= 1.0f) {
                    d->out = 1.0f;
                    d->stage = 2;
                }
                break;
            case 2: d->out = s + (d->out - s) * mn_expf(-6.9f * dt / dr); break;
            case 3:
                d->out *= mn_expf(-6.9f * dt / dr);
                if (d->out < 1e-6f)
                    d->out = 0.0f;
                break;
            default: d->out = 0.0f; break;
            }
            out = d->out;
            break;
        }
        case MODE_RND: {                 /* RATE, LAG, PROB: Sample & Hold mit Gleiten */
            float hz = mod_hz(e, sync, p[MO_RRATE]) * rmul, lag = nrm(p[MO_RLAG]) * nrm(p[MO_RLAG]) * 2.0f;
            mhz = hz;
            d->ph += hz * dt;
            if (d->ph >= 1.0f) {
                d->ph -= (float)(int)d->ph;
                if ((0.5f + 0.5f * rnd_bip(&d->rs)) * 127.0f < (float)p[MO_RPROB])
                    d->target = rnd_bip(&d->rs);
            }
            d->out += (d->target - d->out) * (lag < 0.001f ? 1.0f : 1.0f - mn_expf(-dt / lag));
            out = d->out;
            break;
        }
        case MODE_FOLLOW: {              /* SPIRALED: the voice's level (after the filter and amp, before the FX), from the
                                          * last 8 samples: ATT and REL (ENV's A and D/R, the same times), GAIN (ENV's S:
                                          * x1 .. x16, +24 dB). 0 .. 1, like ENV; RATE as a destination scales the times */
            float a = mn_env_ms(p[MO_EA], 1) * 0.001f / rmul, r = mn_env_ms(p[MO_EDR], 0) * 0.001f / rmul;
            float in = mn_clamp(e->fol_pk * mn_exp2(nrm(p[MO_ES]) * 4.0f), 0.0f, 1.0f);
            int th = 127 - p[MO_RPROB];   /* THRESH (RANDOM's PROB upside down): 0 OFF, then -60 .. 0 dB; below it 0,
                                           * above it the rest stretched back to 0 .. 1 */
            if (th > 0) {
                float t = mn_exp2((-60.0f + (float)(th - 1) * (60.0f / 126.0f)) * 0.1660964f);
                in = t < 0.999f ? mn_clamp((in - t) / (1.0f - t), 0.0f, 1.0f) : 0.0f;
            }
            float tc = in > d->fol ? a : r;
            d->fol += (in - d->fol) * (1.0f - mn_expf(-dt / (tc + 1e-4f)));
            out = d->fol;
            break;
        }
        default: {                       /* STEP: die Werte im Takt, kurz geglättet (kein Klicken) */
            int n2 = mn_list_index(P_MOD(m) + MO_SCOUNT, p[MO_SCOUNT]) + 1;
            float t;
            mhz = mod_hz(e, sync, p[MO_RRATE]) * rmul;
            d->ph += mhz * dt;           /* SPIRAL: its own RATE (FREE: Hz, BPM: 16 BARS .. 1/128) */
            if (d->ph >= 1.0f) {
                int adv = (int)d->ph;
                d->ph -= (float)adv;
                d->step = (d->step + adv) % n2;
            }
            t = nrm(e->pt->mstep[m][d->step % n2]);
            d->out += (t - d->out) * 0.35f;
            out = d->out;
            break;
        }
        }
        /* SPIRALED: JITT (left) / SMTH (right) */
        if (js < -0.01f) {
            d->jph += mn_clamp((mhz > 0.0f ? mhz : 1.0f) * 12.0f, 8.0f, 200.0f) * dt;
            if (d->jph >= 1.0f) {
                d->jph -= (float)(int)d->jph;
                d->jit = rnd_bip(&d->ws);
            }
            out += d->jit * -js * 0.6f;
            d->sm = out;
        } else if (js > 0.01f) {
            float tau = 0.001f * mn_exp2(js * 11.0f);
            d->sm += (out - d->sm) * (1.0f - mn_expf(-dt / tau));
            out = d->sm;
        } else
            d->sm = out;
        out *= lmul;
        d->held = out;
        if (any > 0.0f)
            for (dd = 0; dd < MN_NDEST; dd++)
                e->md[dd] += out * e->lvl[m][dd];
    }
    /* SPIRALED (phase 3c): EG1 (FILT) and EG2 (AMP) as sources too, 0..1 as they stand now (besides their own jobs:
     * EG1 on the cutoff by EG LEVEL, EG2 on the volume) */
    for (m = MN_SRC_EG1; m < MN_NSRC; m++) {
        float out = m == MN_SRC_EG1 ? e->fe.level : e->ae.level;
        float vs = m == MN_SRC_EG1 ? e->u_e1vel : e->u_e2vel;
        out *= 1.0f - vs + vs * e->vel;  /* SPIRALED: VEL (EG DEST K4): how much velocity scales it, MIDI too */
        for (dd = 0; dd < MN_NDEST; dd++)
            e->md[dd] += out * e->lvl[m][dd];
    }
}

float mn_mod_out(const mn_engine *e, int m) { return m >= 0 && m < 3 ? e->mod[m].held : 0.0f; }
int mn_mod_step(const mn_engine *e, int m) { return m >= 0 && m < 3 ? e->mod[m].step : 0; }
