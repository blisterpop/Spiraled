/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (MONSUN) */
/* SPIRAL – die Stimme (SPIRAL: the Spiral voice in place of the two VCOs), der Ladder, die Hüllkurven. Teil von spiral_core.c */

/* ---- Oszillator: Dreieck, Säge, Rechteck, schmaler Puls (PolyBLEP); die Form stufenlos 0..3 ---- */
static inline float blep(float t, float dt)
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

static inline float osc_step(mn_osc *o, float inc)
{
    o->phase += inc;
    if (o->phase >= 1.0f)
        o->phase -= (float)(int)o->phase;
    else if (o->phase < 0.0f) {
        o->phase += 1.0f + (float)(int)(-o->phase);
        if (o->phase >= 1.0f)
            o->phase -= 1.0f;
    }
    return o->phase;
}

static inline float shape_one(float ph, float dt, int s)
{
    float y, t2, pw;
    switch (s) {
    case 0: return 1.0f - 4.0f * mn_abs(ph - 0.5f);   /* Dreieck (am 2x Oversampling sauber genug) */
    case 1: return 2.0f * ph - 1.0f - blep(ph, dt);   /* Säge */
    default:
        pw = s == 2 ? 0.5f : 0.16f;                  /* Rechteck, schmaler Puls */
        y = ph < pw ? 1.0f : -1.0f;
        y += blep(ph, dt);
        t2 = ph - pw;
        if (t2 < 0.0f)
            t2 += 1.0f;
        y -= blep(t2, dt);
        return y - (2.0f * pw - 1.0f);               /* ohne Gleichanteil */
    }
}

static inline float shape(float ph, float inc, float s)
{
    float dt = mn_clamp(mn_abs(inc), 1e-6f, 0.5f), f;
    int i = (int)s;
    if (i >= 3)
        return shape_one(ph, dt, 3);
    f = s - (float)i;
    if (f < 0.02f)
        return shape_one(ph, dt, i);
    if (f > 0.98f)
        return shape_one(ph, dt, i + 1);
    return shape_one(ph, dt, i) * (1.0f - f) + shape_one(ph, dt, i + 1) * f;
}

/* (SPIRAL: MONSUN's WAVE positions and wave_at() removed; its oscillators no longer sound) */

/* ---- der Ladder nach Huovilainen (aus RAND): vier sättigende Stufen, mit doppelter Samplerate ---- */
static inline float ladder_run(mn_ladder *f, float x, float g, float k)
{
    float u = mn_soft(x - k * f->last), t3;
    f->s0 += g * (u - f->t0);
    f->t0 = mn_soft(f->s0);
    f->s1 += g * (f->t0 - f->t1);
    f->t1 = mn_soft(f->s1);
    f->s2 += g * (f->t1 - f->t2);
    f->t2 = mn_soft(f->s2);
    t3 = mn_soft(f->s3);
    f->s3 += g * (f->t2 - t3);
    f->last = 0.5f * (f->s3 + f->p3);
    f->p3 = f->s3;
    return f->s3;
}

static inline void ladder_coefs(float fc, float res, float os_inv, float *g, float *k)
{
    float fcr, acr;
    fc *= 1.0f + 0.011f * res;
    fcr = 1.8730f * fc * fc * fc + 0.4955f * fc * fc - 0.6490f * fc + 0.9988f;
    acr = -3.9364f * fc * fc + 1.8409f * fc + 0.9968f;
    *g = 1.0f - mn_exp2(-2.0f * MN_PI * os_inv * fc * fcr * 1.44269504f);
    *k = 4.1f * res * acr;
}

/* ==== SPIRALED (phase 3): the other three filters. Written for SPIRALED by blisterpop from the methods in Vadim
 * Zavalishin, "The Art of VA Filter Design" (topology-preserving transform, zero-delay feedback); no code copied.
 * All run inside the same 2x oversampling as the ladder; coefficients every two samples, like the ladder's. ==== */

/* tan(pi * x) for 0 < x <= 0.45 (x = cutoff / sample rate): the TPT integrator gain, prewarped at the cutoff */
static inline float tpt_g(float x)
{
    float w = MN_PI * mn_clamp(x, 1e-5f, 0.45f);
    return mn_sin(w) / mn_sin(0.5f * MN_PI - w);
}

/* MS-20: its resonance comes from a feedback path that clips (diodes). BITE: from the soft tanh-like knee towards a
 * harder, lopsided clip (the negative side clips first), so the screaming resonance grows rougher harmonics. */
static inline float ms_clip(float x, float bite)
{
    float a = x < 0.0f ? 1.0f + 0.6f * bite : 1.0f, h = mn_clamp(x * a, -1.0f, 1.0f);
    return ((1.0f - bite) * mn_soft(x * a) + bite * h) / a;
}

/* a 2-pole TPT state-variable filter whose resonance is fed back through ms_clip: the damping is 2 - k * gam, where
 * gam (how much the clip gives back, 1 when quiet) is taken from the previous sample, so the zero-delay solution stays
 * a single division. k above 2 makes it oscillate, and the clip holds the oscillation (the MS-20's scream).
 * hp: 1 = the high-pass output (MS-20's HPF), 0 = the low-pass output */
static inline float ms_run(mn_svf *f, float x, float g, float k, float bite, int hp)
{
    float r2 = 2.0f - k * f->gam, h, v, bp, lp;
    h = (x - (r2 + g) * f->s1 - f->s2) / (1.0f + g * (r2 + g));
    v = g * h;
    bp = v + f->s1;
    f->s1 = bp + v;
    v = g * bp;
    lp = v + f->s2;
    f->s2 = lp + v;
    f->gam = mn_abs(bp) > 1e-4f ? ms_clip(bp, bite) / bp : 1.0f;
    return hp ? h : lp;
}

/* SVF: the clean 2-pole state-variable filter (no oscillation), MORPH fades LP -> BP -> HP. r2 = 2R (damping),
 * inv = 1 / (1 + g (2R + g)), both from svf_coefs */
static inline float svf_run(mn_svf *f, float x, float g, float r2, float inv, float morph)
{
    float h = (x - (r2 + g) * f->s1 - f->s2) * inv, v, bp, lp, m;
    v = g * h;
    bp = v + f->s1;
    f->s1 = bp + v;
    v = g * bp;
    lp = v + f->s2;
    f->s2 = lp + v;
    bp *= 1.0f + 0.5f * r2;              /* BP as loud as LP and HP, open or resonant */
    m = morph * 2.0f;
    return m < 1.0f ? lp + (bp - lp) * m : bp + (h - bp) * (m - 1.0f);
}

/* DIODE: the diode ladder (TB-303 style). Four stages that load each other, so the slope bends softly from 6 to
 * 24 dB/oct and the resonance is rounder than the ladder's. Linear model (unit cutoff):
 *   y1' = u - 2y1 + y2,  y2' = y1 - 2y2 + y3,  y3' = y2 - 2y3 + y4,  y4' = y3 - y4,  u = x - k y4
 * (H(s) = 1 / (s^4 + 7s^3 + 15s^2 + 10s + 1); its resonance peak is at 1.1958 x the unit and it oscillates at k = 18.4).
 * With TPT integrators y = g v + s the four equations are one linear system M y = s + g x e1; diode_coefs inverts M
 * when the cutoff or resonance changes, so each sample is a matrix product. The input saturates (DRIVE). */
#define DIODE_PEAK 1.1958f
#define DIODE_FC 1.0f                    /* where its peak sits against the CUTOFF knob */
#define FT_GAIN_MS20 0.7f              /* (measured against the ladder: CUTOFF 80/110, RESONANCE 0..80) */
#define FT_GAIN_SVF 0.7f
#define DIODE_LIFT 0.5f                  /* octaves of gain (3 dB): see outg */
#define FT_GAIN_DIODE 2.0f             /* the diode ladder passes less: its stages load each other */
static void diode_coefs(mn_diode *d, float g, float k)
{
    float a[4][8];
    int r, c, i;
    for (r = 0; r < 4; r++)
        for (c = 0; c < 8; c++)
            a[r][c] = (c == r || c == r + 4) ? 1.0f : 0.0f;
    a[0][0] += 2.0f * g; a[1][1] += 2.0f * g; a[2][2] += 2.0f * g; a[3][3] += g;
    a[0][1] = a[1][0] = a[1][2] = a[2][1] = a[2][3] = a[3][2] = -g;
    a[0][3] = g * k;                     /* the feedback: u = x - k y4 */
    for (c = 0; c < 4; c++) {            /* Gauss-Jordan; the pivots stay >= 1 (checked for g up to 20, k up to 18) */
        float p = 1.0f / a[c][c];
        for (i = 0; i < 8; i++)
            a[c][i] *= p;
        for (r = 0; r < 4; r++)
            if (r != c) {
                float f = a[r][c];
                for (i = 0; i < 8; i++)
                    a[r][i] -= f * a[c][i];
            }
    }
    for (r = 0; r < 4; r++) {
        for (c = 0; c < 4; c++)
            d->m[r * 4 + c] = a[r][c + 4];
        d->c[r] = g * a[r][4];           /* the input enters stage 1 */
    }
}
static inline float diode_run(mn_diode *d, float x)
{
    const float *m = d->m;
    float *s = d->s, y[4];
    int r;
    for (r = 0; r < 4; r++)
        y[r] = m[r * 4] * s[0] + m[r * 4 + 1] * s[1] + m[r * 4 + 2] * s[2] + m[r * 4 + 3] * s[3] + d->c[r] * x;
    for (r = 0; r < 4; r++)
        s[r] = 2.0f * y[r] - s[r];       /* the TPT integrator's state: s = y + g v */
    return y[3];
}

/* der Halbband-Dezimierer (2x Oversampling zurück), aus RAND */
#define HB_N 23
static const float HB_H[6] = {0.003001f, -0.011798f, 0.033245f, -0.084613f, 0.310479f, 0.499918f};
static inline float hb_push(mn_engine *v, float a, float b)
{
    float *h;
    int p = v->hb_pos;
    v->hb[p] = v->hb[p + HB_N] = a;
    p = p + 1 >= HB_N ? 0 : p + 1;
    v->hb[p] = v->hb[p + HB_N] = b;
    p = p + 1 >= HB_N ? 0 : p + 1;
    v->hb_pos = p;
    h = v->hb + p;
    return HB_H[5] * h[11] + HB_H[4] * (h[10] + h[12]) + HB_H[3] * (h[8] + h[14]) + HB_H[2] * (h[6] + h[16])
           + HB_H[1] * (h[4] + h[18]) + HB_H[0] * (h[2] + h[20]) - 0.000272f * (h[0] + h[22]);
}

/* ---- ADSR: linearer Anstieg, exponentielles Abfallen; Neustart vom aktuellen Pegel (kein Knacksen) ---- */
static float time_scale(float bip)       /* TIME-Regler: bis 10x langsamer (links), bis 6x schneller (rechts) */
{
    return bip < 0.0f ? mn_exp2(-bip * 3.3219f) : mn_exp2(-bip * 2.585f);
}

/* SPIRALED: the steps per sample, from the times and this pass's JITT. CURVE: (1 - exp(-k t)) / (1 - exp(-k)), as a
 * recursion that goes on from any level (no click when LOOP or a new key starts it halfway) */
static void adsr_times(mn_adsr *a)
{
    float mt = a->mt > 0.0f ? a->mt : 1.0f;   /* SPIRALED: EG1/EG2 TIME as a destination */
    a->a_inc = 1.0f / (a->ta * a->jt * mt);
    a->d_coef = mn_expf(-6.9f / (a->td * a->jt * mt));
    a->r_coef = mn_expf(-6.9f / (a->tr * a->jt * mt));
    if (a->c_k != 0.0f) {
        float x = -a->c_k * a->a_inc;    /* exp(x) - 1, exact for tiny x too */
        a->c_m = x * (1.0f + x * (0.5f + x * (1.0f / 6.0f + x * (1.0f / 24.0f))));
        a->c_b = -a->c_m / (1.0f - mn_expf(-a->c_k)) * a->pk;
    }
}

static void adsr_set(mn_adsr *a, int va, int vd, int vs, int vr, float scale, float sr)
{
    float ta = mn_env_ms(va, 1) * 0.001f * scale, td = mn_env_ms(vd, 0) * 0.001f * scale;
    float tr = mn_env_ms(vr, 0) * 0.001f * scale;
    a->ta = mn_clamp(ta, 0.0005f, 60.0f) * sr;
    a->td = mn_clamp(td, 0.001f, 90.0f) * sr;
    a->tr = mn_clamp(tr, 0.001f, 90.0f) * sr;
    a->sus = (float)vs / 127.0f;
    if (a->jt <= 0.0f)                   /* SPIRALED: no key yet */
        a->jt = a->pk = 1.0f;
    adsr_times(a);
}

/* SPIRALED: JITT: a key or a LOOP pass begins: up to an octave faster or slower, up to half as high, LOOP up to a third
 * of an octave shorter or longer. 0: nothing is drawn, all as without it */
static float adsr_rnd(mn_adsr *a)        /* -1 .. 1 */
{
    a->rs ^= a->rs << 13;
    a->rs ^= a->rs >> 17;
    a->rs ^= a->rs << 5;
    return (float)(int32_t)a->rs * (1.0f / 2147483648.0f);
}
static void adsr_pass(mn_adsr *a)
{
    a->stage = 1;
    a->loop_c = 0;
    a->loop_j = 0;
    if (a->jitt > 0.0f) {
        a->jt = mn_exp2(a->jitt * adsr_rnd(a));
        a->pk = 1.0f - a->jitt * 0.25f * (1.0f + adsr_rnd(a));
        a->loop_j = (int)((float)a->loop_n * (mn_exp2(a->jitt * 0.33f * adsr_rnd(a)) - 1.0f));
        adsr_times(a);
    } else if (a->jt != 1.0f || a->pk != 1.0f) {
        a->jt = a->pk = 1.0f;
        adsr_times(a);
    }
}

static inline float adsr_run(mn_adsr *a)
{
    if (a->loop_n && (a->stage == 1 || a->stage == 2) && ++a->loop_c >= a->loop_n + a->loop_j)
        adsr_pass(a);                    /* SPIRALED: LOOP: the attack again, from where it stands (no click) */
    switch (a->stage) {
    case 1:
        if (a->level < a->pk) {          /* (SPIRALED: a lower JITT peak than where it stands: straight to the decay) */
            a->level += a->c_k != 0.0f ? a->c_b + a->level * a->c_m : a->a_inc * a->pk;
            if (a->level >= a->pk) {
                a->level = a->pk;
                a->stage = 2;
            }
        } else
            a->stage = 2;
        break;
    case 2:
        a->level = a->sus * a->pk + (a->level - a->sus * a->pk) * a->d_coef;
        if (a->level < 1e-6f)            /* (keine Denormals, wenn S = 0) */
            a->level = 0.0f;
        break;
    case 3:
        a->level *= a->r_coef;
        if (a->level < 1e-5f) {
            a->level = 0.0f;
            a->stage = 0;
        }
        break;
    default: break;
    }
    return a->level;
}

/* ---- SPIRAL (blisterpop): Jimmy Lem's Max for Live voice, v0.4 (2025-02-16), one sample at the base rate.
 *   saws: three raw phasor~ (0..1, no band-limiting: the grit is wanted) at the note; s3 starts half a cycle on
 *   spiral: phasor~ at SPIN through cos(2 pi x) * exp(2 x) (the logarithmic spiral), times saw 1, BLEND crossfades
 *   biquad~: input = crossfade + saw 3 + JUICE; a0 = cycle~(WARP, phase pushed by a1) * saw 1; a1 = saw 2 * -1.5 JUICE;
 *            a2 / b1 / b2 = filtergraph~'s saved lowpass (3461 Hz, Q 0.707)
 *   clip~ -0.99..0.99, now before MONSUN's ladder (Jimmy's choice, 2026-12-12), not after the amp envelope ---- */
static inline float sp_cos2pi(float x)   /* cos(2 pi x), x in [0,1) */
{
    float t = 0.25f - x;
    if (t < -0.5f)
        t += 1.0f;
    if (t > 0.25f)
        t = 0.5f - t;
    else if (t < -0.25f)
        t = -0.5f - t;
    return mn_sin(2.0f * MN_PI * t);
}

static inline float sp_wrap(float p)
{
    p -= (float)(int)p;
    return p < 0.0f ? p + 1.0f : p;
}

/* SPIRALED: a copy of a saw at its phase p plus an offset that runs away from it (d per sample) or, at d = 0, eases back
 * to the nearest whole cycle. -1 .. 1 */
#define SAWS_GAIN 0.85f               /* (measured: about as loud as the Spiral) */
#define NOISE_GAIN 1.5f               /* (SPIRALED: at full about 8 dB under the Spiral; hiss darker) */
#define STEPS_GAIN 0.56f
static inline float saw_copy(float p, float *o, float d)
{
    float q = *o + d;
    if (q >= 0.5f)
        q -= 1.0f;
    else if (q < -0.5f)
        q += 1.0f;
    if (d == 0.0f)
        q = mn_abs(q) < 1e-6f ? 0.0f : q * 0.9995f;
    *o = q;
    return 2.0f * sp_wrap(p + q) - 1.0f;
}

/* SPIRALED (SPIRAL 3): a copy's phase, as saw_copy; with SYNC it is the note's cycle p run r times as fast, so it starts
 * again with each cycle (and the offset DETUNE had run up eases away: no jump when SYNC comes on) */
static inline float copy_phase(float p, float *o, float d, float r)
{
    float q = *o + d;
    if (q >= 0.5f)
        q -= 1.0f;
    else if (q < -0.5f)
        q += 1.0f;
    if (d == 0.0f)
        q = mn_abs(q) < 1e-6f ? 0.0f : q * 0.9995f;
    *o = q;
    return sp_wrap(p * r + q);
}
/* the wave at phase x: saw, square, triangle, in step with each other so that the ways between are smooth. m: WIDTH's
 * middle: the saw bends there, the square's high part starts there, the triangle's way up takes that much of the cycle.
 * raw, no band-limiting; none of the three has an average of its own (a thin pulse would lean on the filter) */
#define SQR_GAIN 0.7f                 /* (a square is louder than a saw of the same height) */
typedef struct { float s, q, t, m, k1, k2, up, dn; } shape_t;
static inline void shape_set(shape_t *z, float sh, float w)
{
    z->s = sh < 1.0f ? 1.0f - sh : 0.0f;
    z->t = sh > 1.0f ? sh - 1.0f : 0.0f;
    z->q = (1.0f - z->s - z->t) * SQR_GAIN;
    z->m = mn_width_mid(w);
    z->k1 = 1.0f / z->m;
    z->k2 = 1.0f / (1.0f - z->m);
    z->up = 2.0f / z->m;
    z->dn = 2.0f / (1.0f - z->m);
}
static inline float shape_run(const shape_t *z, float x)
{
    float y = 0.0f, m = z->m;
    if (z->s > 0.0f)
        y += z->s * ((x < m ? x * z->k1 - 1.0f : (x - m) * z->k2) + m - 0.5f);
    if (z->q > 0.0f)
        y += z->q * (x < m ? 2.0f * m - 2.0f : 2.0f * m);
    if (z->t > 0.0f) {
        float c = x - 0.5f, h = 0.5f * m;
        y += z->t * (mn_abs(c) < h ? c * z->up : c > 0.0f ? (0.5f - c) * z->dn : (-0.5f - c) * z->dn);
    }
    return y;
}
#define RING_GAIN 1.0f

static void spiral_coefs(mn_engine *e)   /* filtergraph~ lowpass, RBJ form, at the base rate */
{
    float w = 2.0f * MN_PI * 3461.35f / e->sr, sn, cs, alpha, n;
    if (w > 0.5f * MN_PI)
        w = 0.5f * MN_PI;
    sn = mn_sin(w);
    cs = mn_sin(0.5f * MN_PI - w);
    alpha = sn / (2.0f * 0.70710677f);
    n = 1.0f + alpha;
    e->sp_a2 = (1.0f - cs) * 0.5f / n;
    e->sp_b1 = -2.0f * cs / n;
    e->sp_b2 = (1.0f - alpha) / n;
}

static inline float spiral_step(mn_engine *e, float inc, float blend)
{
    float s1 = e->sp_p1, s2 = e->sp_p2, s3 = e->sp_p3, ps = e->sp_ps, j = e->u_sjuice;
    float spiral = sp_cos2pi(ps) * mn_exp2(2.0f * 1.44269504f * ps);
    float x = s1 * (1.0f - blend) + s1 * spiral * blend + s3 + j;
    float a1 = s2 * (-1.5f * j);
    float a0 = sp_cos2pi(sp_wrap(e->sp_pc + a1)) * s1;
    float y = a0 * x + a1 * e->sp_x1 + e->sp_a2 * e->sp_x2 - e->sp_b1 * e->sp_y1 - e->sp_b2 * e->sp_y2;
    if (y > 1e6f || y < -1e6f || y != y)  /* (cannot run away: the feedback half is a fixed lowpass; a guard anyway) */
        y = 0.0f;
    e->sp_x2 = e->sp_x1;
    e->sp_x1 = x;
    e->sp_y2 = e->sp_y1;
    e->sp_y1 = mn_abs(y) < 1e-15f ? 0.0f : y;
    e->sp_p1 = sp_wrap(s1 + inc);
    e->sp_p2 = sp_wrap(s2 + inc);
    e->sp_p3 = sp_wrap(s3 + inc);
    e->sp_ps = sp_wrap(ps + e->u_sspin / e->sr);
    e->sp_pc = sp_wrap(e->sp_pc + e->u_swarp / e->sr);
    return mn_clamp(y, -0.99f, 0.99f);
}

/* ---- umrechnen, wenn sich der Klang geändert hat ---- */
static float nrm(int v) { return (float)v * (1.0f / 127.0f); }
static float bipn(int v) { return mn_clamp(((float)v - 64.0f) / 63.0f, -1.0f, 1.0f); }

/* SPIRALED: COLOR. Two RBJ peaking filters an octave apart (Q 0.67, about two octaves wide: below 2 kHz down to
 * ~500 Hz and above 4 kHz up to ~12 kHz move too), turned opposite ways: 4 kHz gets +db, 2 kHz gets -db (±8 dB). db 0 = off, exactly flat.
 * The knob plus the COL destination (±8 dB at full LVL), worked out once per block of 8 samples. */
static void color_band(float *c, float hz, float db, float sr)
{
    float w = 6.2831853f * hz / sr, sn, cs, al, a, a0;
    if (w > 1.5707963f)
        w = 1.5707963f;
    sn = mn_sin(w);
    cs = mn_sin(1.5707963f - w);
    al = sn * (1.0f / (2.0f * 0.67f));
    a = mn_exp2(db * 0.0830482f);        /* 10^(db/40) */
    a0 = 1.0f / (1.0f + al / a);
    c[0] = (1.0f + al * a) * a0;
    c[1] = -2.0f * cs * a0;
    c[2] = (1.0f - al * a) * a0;
    c[3] = -2.0f * cs * a0;
    c[4] = (1.0f - al / a) * a0;
}
static float color_run(mn_engine *e, float x)
{
    int b;
    for (b = 0; b < 2; b++) {           /* transposed direct form II */
        float *c = e->col_c[b], *z = e->col_z[b], y = c[0] * x + z[0];
        z[0] = c[1] * x - c[3] * y + z[1];
        z[1] = c[2] * x - c[4] * y;
        if (mn_abs(z[0]) < 1e-15f)
            z[0] = 0.0f;
        if (mn_abs(z[1]) < 1e-15f)
            z[1] = 0.0f;
        x = y;
    }
    return x;
}

static void color_block(mn_engine *e, float mdc)
{
    float db = mn_clamp(e->u_coldb + mdc * 8.0f, -8.0f, 8.0f);
    int on = mn_abs(db) > 0.01f;
    if (on && db != e->col_db) {
        /* the two bands overlap and take back a little of each other: driven harder so that 2 kHz and 4 kHz
         * really land at -db / +db (measured: x1.925 at 1 dB .. x1.939 at 8 dB) */
        float k = 1.924f + 0.00023f * db * db;
        color_band(e->col_c[0], 2000.0f, -db * k, e->sr);
        color_band(e->col_c[1], 4000.0f, db * k, e->sr);
        e->col_db = db;
    }
    if (on && !e->col_on) {
        int b;
        for (b = 0; b < 2; b++)
            e->col_z[b][0] = e->col_z[b][1] = 0.0f;
    }
    e->col_on = on;
}

static void voice_update(mn_engine *e)
{
    const uint8_t *p = e->pt->p;
    int m, d;
    e->u_cut = nrm(p[P_CUTOFF]) * 10.0f;               /* Oktaven über 20 Hz */
    e->u_res = nrm(p[P_RESON]);
    e->u_egl = bipn(p[P_EGLVL]);
    e->u_track = nrm(p[P_TRACK]) * 2.0f;               /* Mitte = 100 % */
    e->u_ffm = nrm(p[P_FFM]);
    e->u_vco = 0.25f + nrm(p[P_VCOLVL]) * 0.75f;
    e->u_vca = nrm(p[P_VCALVL]);
    e->u_velcut = nrm(p[P_VELCUT]) * 3.0f;
    e->u_velvca = nrm(p[P_VELVCA]);
    e->u_glide = mn_glide_ms(p[P_GLIDE]);
    e->legato = p[P_LEGATO] >= 64;
    e->auto_glide = mn_list_index(P_GMODE, p[P_GMODE]) == 1;
    e->u_sblend = nrm(p[P_SBLEND]);
    e->u_sjuice = mn_juice(p[P_SJUICE]);
    e->u_sspin = mn_spin_hz(p[P_SSPIN]);
    e->u_swarp = mn_warp_hz(p[P_SWARP]);
    spiral_coefs(e);
    {   /* SPIRALED: the filter; a newly picked filter starts from silence */
        int ft = mn_list_index(P_FTYPE, p[P_FTYPE]);
        if (ft != e->u_ftype) {
            mn_ladder z0 = {0};
            mn_svf z1 = {0, 0, 1.0f};
            mn_diode *dd = &e->dio;
            int i;
            e->vcf = z0;
            e->ms_lp = e->ms_hp = e->svf = z1;
            for (i = 0; i < 4; i++)
                dd->s[i] = 0.0f;
            e->u_ftype = ft;
        }
        e->u_drive = mn_drive(p[P_FDRIVE]);
        {    /* DRIVE's make-up gain (measured): below x1 almost all of the lost level is given back (cleaner, as loud),
             * above x1 a quarter of it (louder and rougher, not much louder) */
            float o = ((float)p[P_FDRIVE] - 64.0f) * (2.5f / 64.0f);
            e->u_dmake = mn_exp2(-o * (o < 0.0f ? 0.85f : 0.25f));
        }
        e->u_slope = nrm(p[P_FSLOPE]);
        e->u_bassf = mn_bassf(p[P_FBASS]);
        e->u_bite = nrm(p[P_FBITE]);
        e->u_morph = nrm(p[P_FMORPH]);
        {   /* SPIRALED: COLOR (the knob, in dB) */
            int v = p[P_FCOLOR];
            e->u_coldb = v > 64 ? (float)(v - 64) * (8.0f / 63.0f) : (float)(v - 64) * (8.0f / 64.0f);
            e->col_db = 99.0f;           /* coefficients again at the next block */
        }
    }
    e->u_hp = p[P_HPCUT] ? 0.01f + nrm(p[P_HPCUT]) * 10.0f : 0.0f;    /* 0: aus; sonst 20 Hz * 2^u (bis 7 kHz) */
    e->u_hpq = nrm(p[P_HPRES]);
    e->u_width = p[P_FWIDTH] ? mn_exp2(-mn_width_oct(p[P_FWIDTH])) : 0.0f;
    {   /* a narrow band is quieter: up to 9 dB given back, less with resonance (measured), in octaves of gain */
        float w = p[P_FWIDTH] ? 1.0f - mn_width_oct(p[P_FWIDTH]) * 0.2f : 0.0f;
        e->u_wmake = 1.5f * w * w * (1.0f - 0.7f * e->u_hpq);
    }
    e->fe.c_k = e->ae.c_k = mn_curve_k(p[P_ECURVE]);   /* SPIRALED: CURVE and JITT, on both EGs */
    e->fe.jitt = e->ae.jitt = nrm(p[P_EJITT]);
    adsr_set(&e->fe, p[P_FA], p[P_FD], p[P_FS], p[P_FR], time_scale(bipn(p[P_FTIME])), e->sr);
    adsr_set(&e->ae, p[P_AA], p[P_AD], p[P_AS], p[P_AR], time_scale(bipn(p[P_ATIME])), e->sr);
    e->fe.loop_n = (int)(mn_loop_ms(p[P_E1LOOP]) * 0.001f * e->sr);   /* SPIRALED: LOOP (0: off) */
    e->ae.loop_n = (int)(mn_loop_ms(p[P_E2LOOP]) * 0.001f * e->sr);
    e->u_e1vel = nrm(p[P_E1VEL]);
    e->u_e2vel = nrm(p[P_E2VEL]);
    e->u_sub = bipn(p[P_SUB]);            /* SPIRALED: SUB: + sine, - square */
    e->u_det = mn_detune_ct(p[P_SDET]) * (1.0f / 1200.0f);   /* SPIRALED: the saw copies and NOISE */
    e->u_bal = nrm(p[P_SBAL]);
    e->u_noise = bipn(p[P_NOISE]);
    e->u_shape = mn_shape(p[P_SHAPE]);   /* SPIRALED (SPIRAL 3) */
    e->u_width3 = nrm(p[P_WIDTH]);
    e->u_ring = nrm(p[P_RING]);
    e->u_sync = nrm(p[P_SYNC]);
    e->u_asym = nrm(p[P_FASYM]);          /* SPIRALED: DIODE ASYM: 0 .. a half-wave rectifier */
    for (m = 0; m < MN_NSRC; m++)        /* (SPIRALED: + EG1, EG2) */
        for (d = 0; d < MN_NDEST; d++) {
            float l = bipn(e->pt->lvl[m][d]);
            if (d <= D_CV1 || d == D_DRFT)   /* Tonhöhe: fein um 0 (Vibrato), bis ±24 Halbtöne am Rand (SPIRALED: + DRFT) */
                l = l * mn_abs(l);
            e->lvl[m][d] = l;
        }
    e->drift_w = 0.0f;                   /* SPIRALED */
    for (m = 0; m < MN_NSRC; m++)
        e->drift_w += mn_abs(e->lvl[m][D_DRFT]);
    e->dirty = 0;
}

/* ---- Noten an die Stimme ---- */
static void mods_key(mn_engine *e);

static void voice_on(mn_engine *e, int note, float vel, int from_seq_tie)
{
    int legato_now = e->gate && (e->legato || from_seq_tie);
    int glide = e->u_glide > 0.0f && (!e->auto_glide || e->gate);
    e->pitch_to = (float)note;
    if (!glide || e->note < 0)
        e->pitch = e->pitch_to;
    e->glide_coef = glide ? mn_expf(-1.0f / (e->u_glide * 0.001f * e->sr / 8.0f + 1.0f)) : 0.0f;
    e->note = note;
    if (!legato_now) {
        e->vel = vel;
        adsr_pass(&e->fe);               /* (SPIRALED: LOOP counts from the key; JITT) */
        adsr_pass(&e->ae);
        mods_key(e);
    }
    e->gate = 1;
}

static void voice_off(mn_engine *e)
{
    e->gate = 0;
    if (e->fe.stage)
        e->fe.stage = 3;
    if (e->ae.stage)
        e->ae.stage = 3;
}

/* ---- die Stimme: n Samples, in Stücken zu 8 (die Modulatoren rechnen pro Stück) ---- */
static void mods_run(mn_engine *e, int n);

static void voice_render(mn_engine *e, float *out, int n)
{
    int i, os = e->eco ? 1 : 2;
    float fmax = mn_clamp(0.45f * e->sr, 1000.0f, 20000.0f);
    if (e->dirty)
        voice_update(e);
    for (i = 0; i < n; i += 8) {
        int j, c = n - i < 8 ? n - i : 8;
        const float *md = e->md;
        float pitch, f1, cut, res, ffm, amp_base, velg, egl, comp = 1.0f, g = 0.0f, k = 0.0f;
        float dup = 0.0f, ddn = 0.0f, balg = 1.0f, sawg = 0.0f, nzg = 0.0f, nzk = 1.0f - mn_expf(-6.2831853f * 3000.0f / e->sr);   /* SPIRALED: the saw copies, NOISE */
        float mixg, r2 = 2.0f, inv = 1.0f, gh = 0.0f, kh = 0.0f, hpf = 0.0f, drv = e->u_drive, outg;
        int ft = e->u_ftype, hp_on = 0;
        float fpk = 0.0f;                /* SPIRALED: FOLLOW's peak for this block */
        mods_run(e, c);
        color_block(e, md[D_COL]);       /* SPIRALED: COLOR, knob + COL */
        /* SPIRALED (DEST work): DETUNE, BALANCE, SUB, NOISE, EG1/EG2 TIME as destinations, once per 8 samples */
        float bal = mn_clamp(e->u_bal + md[D_BAL], 0.0f, 1.0f), noise = mn_clamp(e->u_noise + md[D_NOISE], -1.0f, 1.0f);
        float sub = mn_clamp(e->u_sub + md[D_SUB], -1.0f, 1.0f), det = e->u_det;
        /* SPIRALED (SPIRAL 3): SHAPE, WIDTH (a modulator may lean it the other way: PWM right through the square), RING,
         * SYNC. plain: only saws as before, the short way */
        float shp = mn_clamp(e->u_shape + md[D_SHAPE] * 2.0f, 0.0f, 2.0f), wid = mn_clamp(e->u_width3 + md[D_WIDTH], -1.0f, 1.0f);
        float ring = mn_clamp(e->u_ring + md[D_RING], 0.0f, 1.0f), syn = mn_clamp(e->u_sync + md[D_SYNC], 0.0f, 1.0f);
        float rup = 1.0f, rdn = 1.0f, ringd = 1.0f, ringg = 0.0f;
        int plain = shp == 0.0f && wid == 0.0f && ring == 0.0f && syn == 0.0f && e->cop_dc == 0.0f;
        shape_t shz;
        if (md[D_DET] != 0.0f)
            det = mn_detune_ct((int)mn_clamp((float)e->pt->p[P_SDET] + md[D_DET] * 127.0f, 0.0f, 127.0f)) * (1.0f / 1200.0f);
        {   /* EG TIME: + longer, - shorter, up to 3 octaves (x8) each way; the envelope's rates only redone on a change */
            float t1 = mn_exp2(mn_clamp(md[D_E1T], -1.0f, 1.0f) * 3.0f), t2 = mn_exp2(mn_clamp(md[D_E2T], -1.0f, 1.0f) * 3.0f);
            if (mn_abs(t1 - (e->fe.mt > 0.0f ? e->fe.mt : 1.0f)) > 0.002f * t1) {
                e->fe.mt = t1;
                adsr_times(&e->fe);
            }
            if (mn_abs(t2 - (e->ae.mt > 0.0f ? e->ae.mt : 1.0f)) > 0.002f * t2) {
                e->ae.mt = t2;
                adsr_times(&e->ae);
            }
        }
        {   /* SPIRALED: the new filters' states, tiny values to 0 (no denormals) */
            float *z[10] = {&e->ms_lp.s1, &e->ms_lp.s2, &e->ms_hp.s1, &e->ms_hp.s2, &e->svf.s1, &e->svf.s2,
                            e->dio.s, e->dio.s + 1, e->dio.s + 2, e->dio.s + 3};
            int q;
            for (q = 0; q < 10; q++)
                if (mn_abs(*z[q]) < 1e-15f)
                    *z[q] = 0.0f;
        }
        /* Glide, einmal pro Stück */
        e->pitch = e->pitch_to + (e->pitch - e->pitch_to) * e->glide_coef;
        pitch = e->pitch + e->bend + md[D_CV] * 24.0f;
        /* die VCOs wandern ein paar Cent (SPIRAL: one drift for its three saws, CV1 moves them all) */
        e->rs ^= e->rs << 13;
        e->rs ^= e->rs >> 17;
        e->rs ^= e->rs << 5;
        e->drift1 += 2e-4f * ((float)(int32_t)e->rs * (1.0f / 2147483648.0f)) - 2e-3f * e->drift1;
        f1 = 440.0f * mn_exp2((pitch + md[D_CV1] * 24.0f - 69.0f) * (1.0f / 12.0f) + e->drift1);
        f1 = mn_clamp(f1, 0.0f, 0.45f * e->sr);
        if (bal > 0.0f || ring > 0.0f) {   /* SPIRALED: the copies: how much faster / slower than saw 2; an even crossfade */
            float b = bal;
            dup = f1 * (mn_exp2(det) - 1.0f) / e->sr;
            ddn = f1 * (mn_exp2(-det) - 1.0f) / e->sr;
            balg = 1.0f - b * b;
            sawg = (1.0f - (1.0f - b) * (1.0f - b)) * SAWS_GAIN;
            if (syn > 0.0f) {       /* SYNC: DETUNE now sets the two sweeps apart; no beating */
                float r = mn_exp2(syn * MN_SYNC_OCT);
                rup = r * mn_exp2(det);
                rdn = r * mn_exp2(-det);
                dup = ddn = 0.0f;
            }
            ringd = 1.0f - ring * ring;
            ringg = (1.0f - (1.0f - ring) * (1.0f - ring)) * RING_GAIN;
        }
        if (!plain)
            shape_set(&shz, shp, wid);
        if (noise != 0.0f)          /* (fine at the start) */
            nzg = mn_abs(noise * noise * noise) * (noise > 0.0f ? NOISE_GAIN : STEPS_GAIN);   /* (steep: the first half only a touch) */
        mixg = e->u_vco * 0.62f;          /* (SPIRAL: VCO LEVEL = how hard the clipped Spiral drives the ladder) */
        /* der Filter: Cutoff, Key-Track, Hüllkurve, Velocity, Modulatoren */
        egl = mn_clamp(e->u_egl + md[D_EGL], -1.0f, 1.0f) * 7.0f;
        cut = e->u_cut + e->u_track * (pitch - 60.0f) * (1.0f / 12.0f) + e->u_velcut * (e->vel - 0.6f)
              + md[D_CUT] * 5.0f;
        res = mn_clamp(e->u_res + md[D_RES], 0.0f, 1.0f);
        ffm = mn_clamp(e->u_ffm + md[D_FFM], 0.0f, 1.0f) * 3.5f;
        velg = 1.0f - e->u_velvca + e->u_velvca * e->vel;
        /* SPIRALED: MS-20 takes HP CUT / HP RES into itself (its own resonant high pass before the low pass, which
         * can scream at the top of HP RES); the high pass before the FX then stays out (spiral_fx.c) */
        if (ft == FT_MS20 && (e->u_hp > 0.0f || md[D_HPF] != 0.0f)) {
            float ho = mn_clamp(e->u_hp + md[D_HPF] * 5.0f, 0.0f, 10.0f);
            if (ho > 0.0f) {
                hp_on = 1;
                hpf = mn_clamp(20.0f * mn_exp2(ho), 20.0f, fmax);
                gh = tpt_g(hpf / (e->sr * (float)os));
            }
        }
        if (ft == FT_MS20 && e->u_width > 0.0f)   /* SPIRALED: WIDTH: the high pass follows the cutoff (below) */
            hp_on = 1;
        kh = 2.15f * e->u_hpq;
        /* each filter's loudness, so that switching keeps the level (measured, see the Phase 3 log); DRIVE above x1
         * is given back halfway */
        outg = ft == FT_LADDER ? 1.0f : ft == FT_MS20 ? FT_GAIN_MS20 : ft == FT_SVF ? FT_GAIN_SVF : FT_GAIN_DIODE;
        outg *= e->u_dmake;
        if (ft == FT_DIODE)                  /* SPIRALED: its feedback takes 2 .. 3 dB off against LADD as RESONANCE comes
                                              * up: given back (nothing at 0) */
            outg *= mn_exp2(DIODE_LIFT * (1.0f - mn_expf(-6.0f * res)));
        if (ft == FT_MS20)
            outg *= mn_exp2(e->u_wmake * (1.0f - 0.6f * res));
        amp_base = e->u_vca * 1.15f;
        for (j = 0; j < c; j++) {
            float fe = adsr_run(&e->fe), ae = adsr_run(&e->ae), amp, y = 0.0f, ya = 0.0f;
            int st;                      /* the oversampled step (SPIRALED: was "sub", which hid SUB's level above) */
            float tri2 = 1.0f - 4.0f * mn_abs(e->sp_p2 - 0.5f);   /* (SPIRAL: VCF FM from saw 2's phase) */
            float spv = spiral_step(e, f1 / e->sr, mn_clamp(e->u_sblend + md[D_WAVE], 0.0f, 1.0f));
            if (!plain && (bal > 0.0f || ring > 0.0f)) {   /* SPIRALED (SPIRAL 3): the copies with SHAPE, WIDTH, SYNC, RING */
                float s = shape_run(&shz, copy_phase(e->sp_p2, &e->det_o[0], dup, rup))
                          + shape_run(&shz, copy_phase(e->sp_p2, &e->det_o[1], ddn, rdn));
                if (syn > 0.0f || e->cop_dc != 0.0f) {   /* a cut-off wave leans to one side: its average out (~7 Hz) */
                    e->cop_dc += ((syn > 0.0f ? s : 0.0f) - e->cop_dc) * 0.001f;
                    if (syn <= 0.0f && mn_abs(e->cop_dc) < 1e-5f)
                        e->cop_dc = 0.0f;
                    s -= e->cop_dc;
                }
                if (ring > 0.0f) {
                    float r = spv * s;
                    e->ring_dc += (r - e->ring_dc) * 0.001f;
                    spv = (spv * balg + s * sawg) * ringd + (r - e->ring_dc) * ringg;
                } else
                    spv = spv * balg + s * sawg;
            } else if (bal > 0.0f) {    /* SPIRALED: saw 2 twice more, one sharp, one flat, raw like the others. Saw 2
                                              * itself stays as it is (JUICE and the filter FM hang on it); DETUNE at 0
                                              * lets both slide back into step with it */
                float s = saw_copy(e->sp_p2, &e->det_o[0], dup) + saw_copy(e->sp_p2, &e->det_o[1], ddn);
                spv = spv * balg + s * sawg;
            }
            if (nzg > 0.0f) {                /* SPIRALED: NOISE: right white, left a new step 8 times per cycle of the note */
                e->nz_rs ^= e->nz_rs << 13;
                e->nz_rs ^= e->nz_rs >> 17;
                e->nz_rs ^= e->nz_rs << 5;
                if (noise < 0.0f) {
                    e->nz_ph += 8.0f * f1 / e->sr;
                    if (e->nz_ph >= 1.0f) {
                        e->nz_ph -= (float)(int)e->nz_ph;
                        e->nz_v = (float)(int32_t)e->nz_rs * (1.0f / 2147483648.0f);
                    }
                } else {                     /* (hiss: darker, rolled off from about 3 kHz) */
                    e->nz_lp += ((float)(int32_t)e->nz_rs * (1.0f / 2147483648.0f) - e->nz_lp) * nzk;
                    e->nz_v = e->nz_lp;
                }
                spv += e->nz_v * nzg;
            }
            if (sub != 0.0f) {          /* SPIRALED: SUB, an octave down, after the Spiral's clip, before the filter;
                                              * right a sine, left a raw square (gritty, like the saws) */
                float s;
                e->sub_ph += f1 * 0.5f / e->sr;
                if (e->sub_ph >= 1.0f)
                    e->sub_ph -= 1.0f;
                s = sub > 0.0f ? sp_cos2pi(e->sub_ph) : e->sub_ph < 0.5f ? 0.7f : -0.7f;
                spv += mn_abs(sub) * s;
            }
            if (!(j & 1)) {                  /* der Filter alle zwei Samples neu (22 kHz Steuerrate) */
                float fc = 20.0f * mn_exp2(cut + egl * fe + ffm * tri2);
                fc = mn_clamp(fc, 15.0f, fmax);
                switch (ft) {
                case FT_MS20:
                    g = tpt_g(fc / (e->sr * (float)os));
                    if (e->u_width > 0.0f) {   /* WIDTH: below the cutoff, with all that moves it; never under HP CUT */
                        float h = fc * e->u_width;
                        gh = tpt_g((h > hpf ? h : hpf) / (e->sr * (float)os));
                    }
                    k = 2.15f * res;     /* oscillates from about 93 % RESONANCE */
                    comp = 1.0f;
                    break;
                case FT_SVF:
                    g = tpt_g(fc / (e->sr * (float)os));
                    r2 = 2.0f * mn_clamp(1.0f - 0.94f * res, 0.06f, 1.0f);   /* Q up to ~8; it never oscillates */
                    inv = 1.0f / (1.0f + g * (r2 + g));
                    comp = 1.0f + 4.0f * res * e->u_bassf;   /* SPIRALED: BASS on VARI too (as much as on LADD) */
                    break;
                case FT_DIODE:
                    g = tpt_g(fc * DIODE_FC / (e->sr * (float)os)) * (1.0f / DIODE_PEAK);
                    k = 17.0f * res;     /* 92 % of where it would oscillate */
                    diode_coefs(&e->dio, g, k);
                    comp = 1.0f + k * e->u_bassf;
                    break;
                default:
                    ladder_coefs(fc / e->sr, res, 1.0f / (float)os, &g, &k);
                    comp = 1.0f + k * e->u_bassf;   /* (BASS 64 = MONSUN's 0.12) */
                    break;
                }
            }
            for (st = 0; st < os; st++) {
                /* SPIRAL replaces MONSUN's two VCOs, WAVE and STORM's copies: its sample, held for both
                 * oversampled steps (a zero-order hold, like the original running at the base rate) */
                float xin = spv * mixg * comp * 1.6f * drv + 1e-9f;   /* (+1e-9: keine Denormals) */
                switch (ft) {
                case FT_MS20:
                    xin = mn_soft(xin);
                    if (hp_on)
                        xin = ms_run(&e->ms_hp, xin, gh, kh, e->u_bite, 1);
                    y = ms_run(&e->ms_lp, xin, g, k, e->u_bite, 0);
                    break;
                case FT_SVF: y = svf_run(&e->svf, mn_soft(xin), g, r2, inv, e->u_morph); break;
                case FT_DIODE: { /* SPIRALED: ASYM: one half of the wave pushed up (x + a|x|: even harmonics, at full
                                  * a half-wave rectifier); the DC that makes is followed and taken off */
                    float xs = mn_soft(xin), ax = mn_abs(xs);
                    e->asym_dc += 0.0005f * (ax - e->asym_dc);
                    y = diode_run(&e->dio, xs + e->u_asym * (ax - e->asym_dc));
                    break;
                }
                default:
                    y = ladder_run(&e->vcf, xin, g, k);
                    y += (e->vcf.s1 - y) * e->u_slope;   /* SLOPE: from the 4th stage (24 dB) to the 2nd (12 dB) */
                    break;
                }
                y *= outg;
                if (!st)
                    ya = y;
            }
            if (os == 2)
                y = hb_push(e, ya, y);
            if (e->col_on)                   /* SPIRALED: COLOR, after the filter, before the amp */
                y = color_run(e, y);
            amp = mn_clamp(ae * velg + md[D_VCA], 0.0f, 1.5f) * amp_base;
            y *= amp;
            {   /* DC-Blocker */
                float d = y - e->dc_x + 0.995f * e->dc_y;
                e->dc_x = y;
                e->dc_y = mn_abs(d) < 1e-15f ? 0.0f : d;   /* (keine Denormals) */
                out[i + j] = d;
                if (mn_abs(d) > fpk)
                    fpk = mn_abs(d);
            }
        }
        e->fol_pk = fpk;
        e->level_now = e->ae.level;
        e->cut_hz = 20.0f * mn_exp2(mn_clamp(cut + egl * e->fe.level, 0.0f, 10.0f));
    }
}
