/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (MONSUN) */
/* SPIRAL – die FX nach der Stimme, in der Reihenfolge des Typhon: Hochpass und FX1 (Verzerrung), FX2 (Chorus,
 * Ensemble, Flanger), FX3 (Delay, Ping Pong, Large / Soft Reverb). Teil von spiral_core.c */

static const int COMB_L[6] = {1116, 1188, 1277, 1356, 1422, 1491}, AP_L[4] = {556, 441, 341, 225};
#define SPREAD 23
static void geiger_build(void);          /* SPIRALED: DIRT GEIGER (below) */

void mn_fx_memory(mn_engine *e, int16_t *dl, int16_t *dr, float *cho, float *rev)
{
    mn_fx *f = &e->fx;
    int i, at = 0;
    f->ready = 0;
    if (!dl || !dr || !cho || !rev)
        return;
    for (i = 0; i < 12; i++) {           /* Kämme 0..5 links, 6..11 rechts (etwas länger: Stereo) */
        f->clen[i] = COMB_L[i % 6] + (i >= 6 ? SPREAD : 0);
        f->comb[i] = rev + at;
        at += f->clen[i];
    }
    for (i = 0; i < 8; i++) {
        f->alen[i] = AP_L[i & 3] + (i >= 4 ? SPREAD : 0);
        f->ap[i] = rev + at;
        at += f->alen[i];
    }
    if (at > MN_REV_FLOATS)
        return;
    for (i = 0; i < at; i++)
        rev[i] = 0.0f;
    for (i = 0; i < MN_DLY_FRAMES; i++)
        dl[i] = dr[i] = 0;
    for (i = 0; i < MN_CHO_FRAMES; i++)
        cho[i] = 0.0f;
    f->dl = dl;
    f->dr = dr;
    f->cho = cho;
    geiger_build();                      /* SPIRALED */
    f->ready = 1;
}

static inline float comb_run(mn_fx *f, int c, int len, float x, float fb, float damp)
{
    float y;
    if (f->cpos[c] >= len)               /* SIZE hat den Kamm gekürzt */
        f->cpos[c] = 0;
    y = f->comb[c][f->cpos[c]];
    f->cf[c] = y * (1.0f - damp) + f->cf[c] * damp + 1e-20f;   /* (+1e-20: keine Denormals) */
    f->comb[c][f->cpos[c]] = x + f->cf[c] * fb;
    if (++f->cpos[c] >= len)
        f->cpos[c] = 0;
    return y;
}

static inline float ap_run(mn_fx *f, int a, float x)
{
    float b = f->ap[a][f->apos[a]], y = b - x;
    f->ap[a][f->apos[a]] = x + b * 0.5f + 1e-20f;   /* (+1e-20: keine Denormals) */
    if (++f->apos[a] >= f->alen[a])
        f->apos[a] = 0;
    return y;
}

static inline int16_t to16(float x)
{
    x *= 8192.0f;
    return (int16_t)(x > 32767.0f ? 32767.0f : x < -32767.0f ? -32767.0f : x);
}

static inline float fold(float y)
{
    int k;
    for (k = 0; k < 8; k++) {
        if (y > 1.0f)
            y = 2.0f - y;
        else if (y < -1.0f)
            y = -2.0f - y;
        else
            break;
    }
    return mn_clamp(y, -1.0f, 1.0f);
}

/* SPIRALED: a sine for any x (mn_sin wants -pi/2 .. pi/2) */
static float wsin(float x)
{
    x -= 6.2831853f * (float)(int)(x * 0.15915494f + (x >= 0.0f ? 0.5f : -0.5f));
    if (x > 1.5707963f)
        x = 3.1415927f - x;
    else if (x < -1.5707963f)
        x = -3.1415927f - x;
    return mn_sin(x);
}

/* SPIRALED: GEIGER's shapes, 257 points each over -1 .. 1, made once */
static float GEIGER_T[MN_NGEIGER][257];
static void geiger_build(void)
{
    static const float RND[13] = {0.0f, 0.7f, -0.4f, 0.9f, -0.95f, 0.3f, -0.1f, 0.85f, -0.6f, 0.5f, -0.8f, 0.2f, 0.0f};
    int s, i;
    for (i = 0; i <= 256; i++) {
        float u = (float)i / 128.0f - 1.0f, w, q;
        GEIGER_T[0][i] = 4.0f * u * u * u - 3.0f * u;                                    /* CHEBY: 3 times */
        GEIGER_T[1][i] = u * (5.0f + u * u * (-20.0f + 16.0f * u * u));                  /* CHEBY 5 */
        GEIGER_T[2][i] = (float)(int)(u * 3.0f + (u >= 0.0f ? 0.5f : -0.5f)) / 3.0f;     /* STAIRS */
        w = u * 2.0f;                                                                   /* SAW: two teeth a side */
        GEIGER_T[3][i] = 2.0f * (w - (float)(int)(w + (w >= 0.0f ? 0.5f : -0.5f)));
        GEIGER_T[4][i] = wsin(u * 12.566371f) >= 0.0f ? 0.8f : -0.8f;                    /* PULSE */
        GEIGER_T[5][i] = 2.0f * mn_abs(wsin(u * 4.712389f)) - 1.0f;                       /* RECT (lopsided) */
        q = (u + 1.0f) * 6.0f;                                                           /* RANDOM: 12 fixed steps, joined */
        s = (int)q;
        if (s > 11)
            s = 11;
        GEIGER_T[6][i] = 1.4f * (RND[s] + (RND[s + 1] - RND[s]) * (q - (float)s));
        w = mn_abs(u) * 3.0f;                                                            /* HOLES */
        GEIGER_T[7][i] = w - (float)(int)w < 0.45f ? 1.4f * u : 0.0f;
    }
    {   /* the jagged ones (STAIRS, SAW, PULSE, HOLES) a little rounded: two passes of a 9-point average, so they buzz
         * rather than fizz */
        static const int J[4] = {2, 3, 4, 7};
        float tmp[257];
        int j, pass;
        for (j = 0; j < 4; j++)
            for (pass = 0; pass < 2; pass++) {
                for (i = 0; i <= 256; i++) {
                    float sum = 0.0f;
                    int k;
                    for (k = -4; k <= 4; k++) {
                        int q = i + k < 0 ? 0 : i + k > 256 ? 256 : i + k;
                        sum += GEIGER_T[J[j]][q];
                    }
                    tmp[i] = sum * (1.0f / 9.0f);
                }
                for (i = 0; i <= 256; i++)
                    GEIGER_T[J[j]][i] = tmp[i];
            }
    }
}

static inline float dc_block(mn_dirt *f, float x)
{
    float y = x - f->dc_x + 0.995f * f->dc_y;
    f->dc_x = x;
    f->dc_y = y + 1e-20f;
    return y;
}

/* SPIRALED: DIRT's settings for a block */
typedef struct {
    int type;
    float g, gg, gn, lv, bq, rate, crk, lpc, xoc, shape, oct, bias;
    float tb0, tb1, tb2, ta1, ta2;       /* TRI's peak */
    float hk;                            /* SHRED, GEIGER: the de-hiss filter */
    int crf;
} dirt_ctx;

/* SPIRALED: SHRED and GEIGER fold so hard they hiss: two gentle poles (SHRED from about 5 kHz, GEIGER 3 kHz) */
static inline float dehiss(mn_dirt *f, const dirt_ctx *d, float x)
{
    f->hs[0] += (x - f->hs[0]) * d->hk;
    f->hs[1] += (f->hs[0] - f->hs[1]) * d->hk + 1e-20f;
    return f->hs[1];
}

static inline float dist(mn_dirt *f, const dirt_ctx *d, float x)
{
    float y = x * d->g;
    switch (d->type) {
    case X1_HARD: {                      /* SPIRALED: round at low GAIN, square at the top */
        float s = mn_soft(y);
        y = s + (mn_clamp(y, -1.0f, 1.0f) - s) * d->gn;
        break;
    }
    case X1_FOLD: y = dc_block(f, fold(y + d->bias)); break;   /* SPIRALED: lopsided as GAIN rises */
    case X1_SCURVE:                      /* SPIRALED: the lows a little up before the curve, like a warm preamp */
        f->x1_lp += (y - f->x1_lp) * d->lpc;
        y = mn_soft(y + 0.6f * f->x1_lp);
        break;
    case X1_TRI: {                       /* ein periodisches Dreieck: faltet immer weiter (SPIRALED: rund, wie ein Sinus) */
        float t = y * 0.25f + 0.25f;
        t -= (float)(int)t;
        if (t < 0.0f)
            t += 1.0f;
        y = mn_sin(1.5707963f * (1.0f - 4.0f * mn_abs(t - 0.5f)));
        {   /* SPIRALED: a +6 dB peak after it that rises with GAIN, 300 Hz .. 3 kHz */
            float o = d->tb0 * y + f->tri_z[0];
            f->tri_z[0] = d->tb1 * y - d->ta1 * o + f->tri_z[1];
            f->tri_z[1] = d->tb2 * y - d->ta2 * o + 1e-20f;
            y = o;
        }
        break;
    }
    case X1_SHRED: {                     /* gleichgerichtet und gefaltet: rau, kaputt (SPIRALED: an octave up at the top) */
        float s = mn_soft(y);
        y = fold((s > 0.0f ? s : -0.7f * s) * 2.6f - 0.6f);
        if (d->oct > 0.0f)
            y += ((2.0f * mn_abs(s) - 1.0f) - y) * d->oct;
        y = dehiss(f, d, dc_block(f, y));
        break;
    }
    case X1_FUZZ: {                      /* SPIRALED: lopsided, starved: as the note dies it sputters and gates */
        float ax = mn_abs(x), st, v;
        f->fz_env = ax > f->fz_env ? ax : f->fz_env * 0.9995f;
        st = mn_clamp(1.0f - f->fz_env * 5.0f, 0.0f, 1.0f);
        v = y - 0.15f - 0.55f * st;
        v = v > 0.0f ? mn_soft(v * 1.5f) : mn_clamp(v * 0.6f, -0.35f, 0.0f);
        if (mn_abs(v) < 0.25f * st)
            v = 0.0f;
        y = dc_block(f, v) * 1.25f;
        break;
    }
    case X1_SPLIT: {                     /* SPIRALED: the lows stay clean, only the top folds; LVL: where it splits */
        float hi;
        f->xo[0] += (x - f->xo[0]) * d->xoc;
        f->xo[1] += (f->xo[0] - f->xo[1]) * d->xoc;
        hi = x - f->xo[1];
        return f->xo[1] + fold(hi * d->g) * 0.7f;
    }
    case X1_GEIGER: {                    /* SPIRALED: read through a shape (LVL picks it, between two it blends); past the
                                          * ends it folds back, so more GAIN runs through the shape again (GAIN: x1 .. x16) */
        float t = x * d->gg * 0.25f + 0.25f, u, fr, a, b;
        int k, s = (int)d->shape;
        float m = d->shape - (float)s;
        t -= (float)(int)t;
        if (t < 0.0f)
            t += 1.0f;
        u = (2.0f - 4.0f * mn_abs(t - 0.5f)) * 128.0f;
        k = (int)u;
        if (k > 255)
            k = 255;
        fr = u - (float)k;
        a = GEIGER_T[s][k] + (GEIGER_T[s][k + 1] - GEIGER_T[s][k]) * fr;
        if (s < MN_NGEIGER - 1 && m > 0.0f) {
            b = GEIGER_T[s + 1][k] + (GEIGER_T[s + 1][k + 1] - GEIGER_T[s + 1][k]) * fr;
            a += (b - a) * m;
        }
        return dehiss(f, d, dc_block(f, a)) * 1.25f;   /* (made up for the filter) */
    }
    default:                             /* BIT CRUSH: GAIN = Samplerate, LVL = Bittiefe (SPIRALED: RATE smooth; LVL
                                          * middle clean, left raw, right with a filter) */
        f->cr_ph += d->rate;
        if (f->cr_ph >= 1.0f) {
            f->cr_ph -= 1.0f;
            f->cr_v = (float)(int32_t)(x * d->bq) / d->bq;
        }
        if (!d->crf) {
            f->cr_f[0] = f->cr_f[1] = f->cr_v;   /* SPIRALED: D LVL may cross the middle: the filter follows, no click */
            return f->cr_v;
        }
        f->cr_f[0] += (f->cr_v - f->cr_f[0]) * d->crk;
        f->cr_f[1] += (f->cr_f[0] - f->cr_f[1]) * d->crk;
        return f->cr_f[1];
    }
    return y * d->lv;
}

/* die Delay-Zeit: frei 10 ms .. 1 s, oder (SYNC) eine Teilung des Tempos (1/2 .. 1/64), höchstens 1 s */
static float dly_samples(const mn_engine *e, int v, int sync)
{
    float s;
    if (sync) {
        int i = 5 + (v * (MN_NDIV - 1 - 5) + 63) / 127;   /* 1/2 .. 1/128 (1 s of memory) */
        s = e->sr * 60.0f / mn_bpm(e) * MN_DIV_BEATS[i];
    } else {
        s = e->sr * 0.01f * mn_exp2((float)v / 127.0f * 6.64f);
    }
    return mn_clamp(s, 16.0f, (float)(MN_DLY_FRAMES - 4));
}

static inline float dly_read(const int16_t *b, float rp)
{
    int p0, p1;
    float fr;
    while (rp < 0.0f)
        rp += (float)MN_DLY_FRAMES;
    p0 = (int)rp;
    fr = rp - (float)p0;
    if (p0 >= MN_DLY_FRAMES)
        p0 -= MN_DLY_FRAMES;
    p1 = p0 + 1 >= MN_DLY_FRAMES ? 0 : p0 + 1;
    return ((float)b[p0] + ((float)b[p1] - (float)b[p0]) * fr) * (1.0f / 8192.0f);
}

static inline float ring_read(const float *b, int len, int wpos, float d)
{
    float rp = (float)wpos - d;
    int p0, p1;
    float fr;
    while (rp < 0.0f)
        rp += (float)len;
    p0 = (int)rp;
    fr = rp - (float)p0;
    if (p0 >= len)
        p0 -= len;
    p1 = p0 + 1 >= len ? 0 : p0 + 1;
    return b[p0] + (b[p1] - b[p0]) * fr;
}

/* SPIRALED: FREEZE on the delays (after the Digitech PDS 1000's idea: hold the memory, turn its clock).
 * While frozen nothing is written: the last TIME's worth of echoes is a loop. Its PITCH (speed and pitch together) is a
 * value of its own, fz_st, 0 when it is caught; DRFT bends it. Let go, it fades with the amp envelope's RELEASE. The loop's end fades into what came just before its start: no click. */
static void fz_catch(mn_engine *e)
{
    mn_fx *f = &e->fx;
    int s;
    if (f->gated && f->nw > 0 && f->nw < MN_DLY_FRAMES - 400)
        for (s = 1; s <= 128; s++) {     /* caught again soon after a FREEZE: round off where its end meets the new sound */
            int q = f->dpos - f->nw - s;
            if (q < 0)
                q += MN_DLY_FRAMES;
            f->dl[q] = (int16_t)((float)f->dl[q] * (float)(s - 1) * (1.0f / 128.0f));
            f->dr[q] = (int16_t)((float)f->dr[q] * (float)(s - 1) * (1.0f / 128.0f));
        }
    for (s = 0; s < 2; s++) {
        float len = mn_clamp(s ? f->dsr : f->dsl, 16.0f, (float)(MN_DLY_FRAMES - 66));
        f->fz_len[s] = len;
        f->fz_start[s] = (float)f->dpos - len;
        f->fz_x[s] = mn_clamp(len * 0.25f, 4.0f, mn_clamp((float)(MN_DLY_FRAMES - 2) - len, 4.0f, 256.0f));
        f->fz_ph[s] = 0.0f;
        f->fz_rate[s] = 1.0f;
        f->fz_swap[s] = 0;
        f->y_dc[s] = 0.0f;
    }
    f->fz_on = 2;                        /* 2: the first sample still has to meet the last one */
}

static inline float fz_play(mn_fx *f, int s, int ping, float to)
{
    const int16_t *b = (s ^ f->fz_swap[s]) ? f->dr : f->dl, *nx = ping ? (b == f->dl ? f->dr : f->dl) : b;
    float ph = f->fz_ph[s], at = f->fz_start[s] + ph, w = ph - (f->fz_len[s] - f->fz_x[s]);
    float y = dly_read(b, at);
    if (w > 0.0f)
        y += (dly_read(nx, at - f->fz_len[s]) - y) * (w / f->fz_x[s]);
    f->fz_rate[s] += (to - f->fz_rate[s]) * 0.001f;
    ph += f->fz_rate[s];
    while (ph >= f->fz_len[s]) {
        ph -= f->fz_len[s];
        if (ping)
            f->fz_swap[s] ^= 1;
    }
    f->fz_ph[s] = ph;
    return y;
}

/* SPIRALED: DRFT on the reverbs: one side of the tail, d samples ago (each side has half of dr) */
#define RD_LEN (MN_DLY_FRAMES / 2)
static inline float rd_read(const int16_t *b, int pos, float d)
{
    int n = (int)d, p0 = pos - n, p1;
    float fr = d - (float)n;
    if (p0 < 0)
        p0 += RD_LEN;
    p1 = p0 ? p0 - 1 : RD_LEN - 1;
    return ((float)b[p0] + ((float)b[p1] - (float)b[p0]) * fr) * (1.0f / 8192.0f);
}

/* SPIRALED: a slow random wander, -1 .. 1: w = {phase, from, to} */
static float wander(float *w, uint32_t *rs, uint32_t seed, float inc)
{
    if (!*rs) {
        *rs = seed;
        w[2] = wndr_step(0.0f, rnd_bip(rs));
    }
    w[0] += inc;
    if (w[0] >= 1.0f) {
        w[0] -= 1.0f;
        w[1] = w[2];
        w[2] = wndr_step(w[2], rnd_bip(rs));
    }
    return w[1] + (w[2] - w[1]) * (0.5f - 0.5f * mn_sin(MN_PI * (0.5f - w[0])));
}

/* ---- SPIRALED: TAPE ---- one mono tape over dl and dr, a slot every 6 samples, mu-law in 8 bits: dull, a little noisy,
 * long (24 s). Into it through a soft saturation; wow and flutter are built in. */
static inline int8_t tp_enc(float x)
{
    union { float f; uint32_t u; } b;
    int c;
    b.f = 1.0f + mn_clamp(mn_abs(x), 0.0f, 0.99f) * 255.0f;      /* 1 .. 256: the exponent and 4 bits of the mantissa */
    c = (int)(b.u >> 19) - (127 << 4);
    return (int8_t)(x < 0.0f ? -c : c);
}
static inline float tp_at(const mn_fx *f, int i)
{
    union { float f; uint32_t u; } b;
    int c;
    if (i < 0)
        i += MN_TAPE_SLOTS;
    else if (i >= MN_TAPE_SLOTS)
        i -= MN_TAPE_SLOTS;
    c = i < MN_TAPE_SLOTS / 2 ? ((const int8_t *)f->dl)[i] : ((const int8_t *)f->dr)[i - MN_TAPE_SLOTS / 2];
    if (!c)
        return 0.0f;
    b.u = ((uint32_t)((c < 0 ? -c : c) + (127 << 4)) << 19) + (1u << 18);   /* the middle of the step */
    return (c < 0 ? 1.0f - b.f : b.f - 1.0f) * (1.0f / 255.0f);
}
static inline float tp_read(const mn_fx *f, int i, float fr)
{
    float a = tp_at(f, i);
    return a + (tp_at(f, i + 1) - a) * fr;
}
static inline void tp_put(mn_fx *f, float x)
{
    f->tp_acc += x;
    if (++f->tp_sub < MN_TAPE_DIV)
        return;
    x = f->tp_acc * (1.0f / MN_TAPE_DIV);
    f->tp_sub = 0;
    f->tp_acc = 0.0f;
    if (f->tp_w < MN_TAPE_SLOTS / 2)
        ((int8_t *)f->dl)[f->tp_w] = tp_enc(x);
    else
        ((int8_t *)f->dr)[f->tp_w - MN_TAPE_SLOTS / 2] = tp_enc(x);
    if (++f->tp_w >= MN_TAPE_SLOTS)
        f->tp_w = 0;
}
#define TP_MAX ((float)(MN_TAPE_SLOTS - 300))
static int tape_idx(int v) { return (v * (MN_NTAPE - 1) + 63) / 127; }
int mn_tape_div(const mn_engine *e, int v)       /* too long for the tape at this tempo: the next shorter one that fits */
{
    int i = tape_idx(v);
    while (i && e->sr * 60.0f / mn_bpm(e) * MN_TAPE_BEATS[i] > TP_MAX * MN_TAPE_DIV)
        i--;
    return i;
}
static float tape_slots(const mn_engine *e, int v, int sync)
{
    float s = sync ? e->sr * 60.0f / mn_bpm(e) * MN_TAPE_BEATS[mn_tape_div(e, v)] : e->sr * 0.001f * mn_tape_ms(v);
    return mn_clamp(s * (1.0f / MN_TAPE_DIV), 8.0f, TP_MAX);
}

static float tape_play(mn_fx *f, float to)       /* FREEZE: the loop at its speed (an integer and a fraction: 24 s is long) */
{
    float y = tp_read(f, f->tp_start + f->tp_i, f->tp_f), w;
    int k;
    if (f->tp_i >= f->tp_len - f->tp_x) {        /* the end fades into what came before the start */
        w = ((float)(f->tp_i - (f->tp_len - f->tp_x)) + f->tp_f) / (float)f->tp_x;
        y += (tp_read(f, f->tp_start + f->tp_i - f->tp_len, f->tp_f) - y) * w;
    }
    f->fz_rate[0] += (to - f->fz_rate[0]) * 0.001f;
    f->tp_f += f->fz_rate[0] * (1.0f / MN_TAPE_DIV);
    k = (int)f->tp_f;
    f->tp_f -= (float)k;
    f->tp_i += k;
    while (f->tp_i >= f->tp_len)
        f->tp_i -= f->tp_len;
    return y;
}

static float tape_live(mn_fx *f, float to)       /* the head, TIME behind: small moves glide, big ones jump */
{
    float fr;
    int d, p;
    f->dsl += (to - f->dsl) * 0.0003f;
    if (f->gated && (f->dsl + f->tp_wow + 2.0f) * MN_TAPE_DIV > (float)f->nw)
        return 0.0f;                     /* after FREEZE: only what was recorded since */
    d = (int)f->dsl;
    fr = (float)f->tp_sub * (1.0f / MN_TAPE_DIV) - (f->dsl - (float)d) - f->tp_wow;
    p = (int)fr;
    if ((float)p > fr)
        p--;
    return tp_read(f, f->tp_w - d + p, fr - (float)p);
}

/* SPIRALED: PING PONG's (and TAPE's) DRFT knob: a slow wander like WNDR's (about 2.5 s from one random point to the next),
 * in octaves */
static float ping_drift(mn_engine *e, int n)
{
    mn_fx *f = &e->fx;
    int v = e->pt->p[P_X3DRFT];
    if (!v)
        return 0.0f;
    return wander(f->wn_w, &f->wn_rs, 0x51F15EEDu, (float)n * 0.4f / e->sr) * mn_drift_st(v) / 12.0f;
}
/* ... while the delay runs: a pitch is a speed, so the head moves on and on at that speed, up to 0.7 of TIME away from it, and
 * slowly comes back. t: TIME, room: how much longer it may get (samples). Returns how far it is now */
static float drift_walk(mn_fx *f, float oct, int on, float t, float room, int n, float sr)
{
    float dx = (1.0f - mn_exp2(oct)) * (float)n, lim = 0.7f * t;
    if (dx > 0.0f && room < lim)
        lim = room;
    if (dx * f->wn_x > 0.0f || lim <= 0.0f)
        dx *= lim > 1.0f ? mn_clamp(1.0f - mn_abs(f->wn_x) / lim, 0.0f, 1.0f) : 0.0f;
    f->wn_x += dx - f->wn_x * (float)n / (sr * (on ? 8.0f : 0.4f));
    f->wn_x = mn_clamp(f->wn_x, -0.7f * t, room < 0.0f ? 0.0f : room);
    if (mn_abs(f->wn_x) < 0.01f)
        f->wn_x = 0.0f;
    return f->wn_x;
}

static void fx_render(mn_engine *e, const float *in, float *l, float *r, int n)
{
    mn_fx *f = &e->fx;
    const uint8_t *p = e->pt->p;
    const float *md = e->md;
    float sr = e->sr;
    int i;
    /* FX1 */
    int x1 = mn_list_index(P_X1TYPE, p[P_X1TYPE]), st;
    const uint8_t *ord = MN_FXORD[mn_list_index(P_FXORD, p[P_FXORD])];   /* SPIRALED */
    float gn = mn_clamp(nrm(p[P_X1GAIN]) + md[D_X1G], 0.0f, 1.0f);   /* (SPIRALED: + D GAIN) */
    /* SPIRALED: + D LVL: the knob 0..127, whatever it does in this type (SPLIT, SHAPE, BITS, level) */
    float lvk = md[D_X1L] != 0.0f ? mn_clamp((float)p[P_X1LVL] + md[D_X1L] * 127.0f, 0.0f, 127.0f) : (float)p[P_X1LVL];
    float lv1 = lvk * (1.0f / 127.0f);
    float mix1 = mn_clamp(nrm(p[P_X1MIX]) + md[D_FX1], 0.0f, 1.0f);
    dirt_ctx dc;
    dc.type = x1;
    dc.g = 1.0f + gn * gn * 40.0f;
    dc.gg = 1.0f + gn * gn * 15.0f;                         /* GEIGER: up to x16, not x41 (less of a wash) */
    dc.gn = gn;
    dc.lv = lv1;
    dc.bias = 0.6f * gn * gn;                               /* FOLDBACK */
    dc.oct = gn > 0.5f ? (gn - 0.5f) * (gn - 0.5f) * 2.4f : 0.0f;   /* SHRED: up to 0.6 */
    dc.lpc = 1.0f - mn_expf(-6.2831853f * 250.0f / sr);     /* S-CURVE */
    dc.xoc = 1.0f - mn_expf(-6.2831853f * mn_split_hz(lvk) / sr);   /* SPLIT */
    dc.shape = lv1 * (float)(MN_NGEIGER - 1);               /* GEIGER */
    dc.bq = mn_exp2(mn_crush_bits(lvk) - 1.0f);      /* CRUSH: 2 .. 16 Bit */
    dc.rate = 1.0f / (1.0f + gn * 31.0f);                   /* CRUSH: die Samplerate bis 1/32, ohne Stufen */
    dc.crf = lvk > 64.0f;
    dc.hk = 1.0f - mn_expf(-6.2831853f * (x1 == X1_GEIGER ? 3000.0f : 5000.0f) / sr);   /* SHRED 5 kHz, GEIGER 3 kHz */
    {   /* TRI's peak (RBJ peaking EQ, Q 1.4): 300 Hz at GAIN 0, 3 kHz at the top */
        float w = 6.2831853f * 300.0f * mn_exp2(gn * 3.3219f) / sr, sn = mn_sin(w), cs = mn_sin(1.5707963f - w);
        float al = sn / 2.8f, A = 1.4125375f, a0 = 1.0f + al / A;
        dc.tb0 = (1.0f + al * A) / a0;
        dc.tb1 = dc.ta1 = -2.0f * cs / a0;
        dc.tb2 = (1.0f - al * A) / a0;
        dc.ta2 = (1.0f - al / A) / a0;
    }
    dc.crk = 1.0f - mn_expf(-6.2831853f * mn_clamp(0.45f * sr * dc.rate * mn_exp2(-2.0f * (mn_crush_bits(64) - mn_crush_bits(lvk)) / 14.0f), 20.0f, 0.45f * sr) / sr);
    /* der Hochpass (nach dem VCA, vor den FX; die Koeffizienten einmal pro Block) */
    float hp_oct = (e->u_hp > 0.0f || md[D_HPF] != 0.0f) ? mn_clamp(e->u_hp + md[D_HPF] * 5.0f, 0.0f, 10.0f) : 0.0f;
    if (e->u_ftype == FT_MS20)           /* SPIRALED: MS-20 has the high pass inside the filter (spiral_voice.c) */
        hp_oct = 0.0f;
    float hf = 0.0f, hq = 0.0f;
    /* FX2 */
    int x2 = mn_list_index(P_X2TYPE, p[P_X2TYPE]);
    float mix2 = mn_clamp(nrm(p[P_X2MIX]) + md[D_FX2], 0.0f, 1.0f);
    float spd = mn_clamp(mn_mod_spd(p[P_X2SPD]) * mn_exp2(mn_clamp(md[D_X2S], -1.0f, 1.0f) * 4.0f), 0.001f, 40.0f), dep = nrm(p[P_X2DEPTH]), wid = nrm(p[P_X2WIDTH]);
    float feed2 = mn_clamp(bipn(p[P_X2FEED]) + md[D_X2F], -1.0f, 1.0f);   /* SPIRALED: + M FEED */
    float fb2 = feed2 * (x2 == X2_FLANGER ? 0.92f : x2 >= X2_TREM ? 0.0f : 0.6f);
    /* SPIRALED: FEED doubles as lo-fi, on its own (slower) curve: left worn (dull, unsteady), right crushed */
    float lofi = feed2, worn = lofi < 0.0f ? lofi * lofi : 0.0f, crush = lofi > 0.0f ? lofi * lofi : 0.0f;
    float wcut = 1.0f, wgo = 0.0f, crq = 1.0f, tk = 1.0f, tamt = 0.0f, vbt = 0.0f, uns = 0.0f;
    int chold = 1;
    float base = x2 == X2_FLANGER ? 0.0006f : x2 == X2_ENSEMBLE ? 0.009f : 0.007f;
    float span = x2 == X2_FLANGER ? 0.004f : x2 == X2_ENSEMBLE ? 0.003f : 0.005f;
    /* FX3 */
    int x3 = mn_list_index(P_X3TYPE, p[P_X3TYPE]);
    float mix3 = mn_clamp(nrm(p[P_X3MIX]) + md[D_FX3], 0.0f, 1.0f);
    float feed3 = mn_clamp(nrm(p[P_X3FEED]) + md[D_X3F], 0.0f, 1.0f);   /* SPIRALED: + T FEED */
    float fb3 = feed3 * 0.95f, damp = bipn(p[P_X3DAMP]);
    int sync3 = p[P_X3SYNC] >= 64, rev = x3 >= X3_LARGE, tape = x3 == X3_TAPE, kind = tape ? 3 : 1 + rev;
    int nc = x3 == X3_LARGE ? 6 : 4, na = x3 == X3_LARGE ? 4 : 2;
    float tl = 0.0f, tr = 0.0f, lpc = 1.0f, hpc = 0.0f, rfb = 0.0f, cdamp = 0.2f, size = 1.0f, pre = 0.0f;
    int len[12], c;
    float fzt[2] = {1.0f, 1.0f}, dro = mn_clamp(md[D_DRFT], -1.0f, 1.0f) * 2.0f, rdt_l = 0.0f, rdt_r = 0.0f;   /* SPIRALED */
    float wowt = 0.0f, wows = 0.0f, pdo = 0.0f;
    if (!f->ready) {
        for (i = 0; i < n; i++)
            l[i] = r[i] = mn_soft(in[i]);
        return;
    }
    {   /* ausklingende Zustände auf 0 (keine Denormals: auf manchen Prozessoren sehr langsam) */
        float *z[9] = {&f->hp_l, &f->hp_b, &f->cho_fb, &f->dfl, &f->dfr, &f->dhl, &f->dhr, &f->rdh, &f->rdh2};
        for (c = 0; c < 9; c++)
            if (mn_abs(*z[c]) < 1e-15f)
                *z[c] = 0.0f;
    }
    if (hp_oct > 0.0f) {
        /* ein TPT-SVF (Zavalishin): stabil bis an die Nyquist-Grenze */
        float fc = mn_clamp(20.0f * mn_exp2(hp_oct), 20.0f, 0.45f * sr), w = MN_PI * fc / sr;
        hf = mn_sin(w) / mn_sin(0.5f * MN_PI - w);   /* tan(w) */
        hq = 1.9f - 1.6f * e->u_hpq;     /* resonant, aber er schwingt nicht */
    }
    /* DAMP: - ein Tiefpass, + ein Hochpass (in den Echos, auf dem Hall) */
    if (damp < -0.02f)
        lpc = mn_clamp(1.0f + damp * 0.94f, 0.06f, 1.0f);
    if (damp > 0.02f)
        hpc = mn_clamp(2.0f * MN_PI * 20.0f * mn_exp2(damp * 7.0f) / sr, 0.0f, 0.5f);
    if (mix2 > 0.001f) {                 /* SPIRALED: MOD: lo-fi, TREMOLO, VIBRATO (once a block) */
        uns = x2 == X2_VIB ? mn_clamp(dep * 2.0f - 1.0f, 0.0f, 1.0f) : 0.0f;
        if (worn > 0.0f || uns > 0.0f)
            wgo = wander(f->mw_w, &f->mw_rs, 0x2F6E2B1Du, (float)n * 1.1f / sr);
        if (worn > 0.0f)                 /* 16 kHz down to 700 Hz */
            wcut = 1.0f - mn_exp2(-2.0f * MN_PI * 1.442695f * 16000.0f * mn_exp2(-4.5f * worn) / sr);
        if (crush > 0.0f) {              /* the sample rate down to 1/12, 14 bits down to 4 */
            chold = 1 + (int)(crush * 11.0f + 0.5f);
            crq = mn_exp2(13.0f - 10.0f * crush);
        }
        if (x2 == X2_TREM) {             /* DEPTH: to the middle deeper, from there the same depth but choppier */
            tamt = mn_clamp(dep * 2.0f, 0.0f, 1.0f);
            tk = 1.0f + mn_clamp(dep * 2.0f - 1.0f, 0.0f, 1.0f) * 11.0f;
        }
        if (x2 == X2_VIB) {              /* DEPTH: up to +-60 cents at the middle; from there deeper and unsteady */
            float d1 = mn_clamp(dep * 2.0f, 0.0f, 1.0f);
            vbt = mn_clamp((0.035f * d1 * d1 + 0.035f * uns) / (2.0f * MN_PI * spd), 0.0f, 0.008f) * (1.0f + 0.4f * uns * wgo) * 0.7f;
            spd *= 1.0f + 0.6f * uns * wgo;
        }
    }
    if (f->kind != kind) {               /* SPIRALED: from a delay to a reverb, to TAPE or back: they share memory, so it starts empty */
        if (f->kind) {
            if (e->freeze) {             /* nothing there to hold: FREEZE lets go */
                e->freeze = 0;
                e->fz_drop = 1;
            }
            if (rev)
                for (c = 0; c < MN_REV_FLOATS; c++)
                    f->comb[0][c] = 0.0f;
            for (c = 0; c < 12; c++)
                f->cf[c] = 0.0f;
            for (c = 0; c < MN_DLY_FRAMES; c++)
                f->dl[c] = f->dr[c] = 0;
            f->dfl = f->dfr = f->dhl = f->dhr = f->rdh = f->rdh2 = 0.0f;
            f->dsl = f->dsr = 0.0f;
            f->fz_on = f->gated = f->rl_wait = f->rv_rel = 0;
            f->rl_g = f->wn_x = 0.0f;
            f->y_dc[0] = f->y_last[0];   /* what sounded last fades within a few ms */
            f->y_dc[1] = f->y_last[1];
        }
        f->kind = kind;
        f->tp_w = f->tp_sub = 0;
        f->tp_acc = f->tp_wow = f->tp_lp[0] = f->tp_lp[1] = 0.0f;
    }
    if (!rev) {
        f->rd_fill = 0;                  /* SPIRALED: the delays use DRFT's memory */
        f->rd_l = f->rd_r = 0.0f;
        tl = tape ? tape_slots(e, p[P_X3P1], sync3) : dly_samples(e, p[P_X3P1], sync3);
        tr = x3 == X3_DELAY ? dly_samples(e, p[P_X3P2], sync3) : tl;
        if (x3 == X3_PING || tape)
            pdo = ping_drift(e, n) * (tape ? 0.5f : 1.0f);
        if (dro != 0.0f) {               /* SPIRALED: DRFT: the echoes' pitch bends as the time moves */
            float dm = mn_exp2(-dro), span = 0.4f * sr / MN_TAPE_DIV;
            if (tape)                    /* a share of at most 0.4 s: on 8 bars a share of it all would be seconds */
                tl = mn_clamp(tl + (tl < span ? tl : span) * (dm - 1.0f), 4.0f, TP_MAX);
            else
            tl = mn_clamp(tl * dm, 16.0f, (float)(MN_DLY_FRAMES - 4));
            tr = mn_clamp(tr * dm, 16.0f, (float)(MN_DLY_FRAMES - 4));
        }
        if (tape)
            tl += drift_walk(f, pdo, p[P_X3DRFT], tl * MN_TAPE_DIV, (TP_MAX - tl) * MN_TAPE_DIV, n, sr) / MN_TAPE_DIV;
        else if (x3 == X3_PING)
            tl = tr = tl + drift_walk(f, pdo, p[P_X3DRFT], tl, (float)(MN_DLY_FRAMES - 8) - tl, n, sr);
        dro += pdo;                      /* (from here: the frozen loop's) */
        if (f->dsl <= 0.0f) {
            f->dsl = tl;
            f->dsr = tr;
        }
        if (tape) {                      /* wow (0.55 Hz) and flutter (6.1 Hz); DRFT is the machine's state: steady .. worn out */
            float a, b, v = nrm(p[P_X3DRFT]), mw = 0.3f + 9.7f * v * v, mf = 0.3f + 7.0f * v * v;
            f->tp_ph[0] += (float)n * 0.55f * (1.0f + 6.0f * mn_clamp(pdo, -0.1f, 0.1f)) / sr;
            f->tp_ph[1] += (float)n * 6.1f / sr;
            for (c = 0; c < 2; c++)
                f->tp_ph[c] -= (float)(int)f->tp_ph[c];
            a = mn_sin(MN_PI * 0.5f * (1.0f - 4.0f * mn_abs(f->tp_ph[0] - 0.5f)));
            b = mn_sin(MN_PI * 0.5f * (1.0f - 4.0f * mn_abs(f->tp_ph[1] - 0.5f)));
            wowt = (0.0007f * mw * (1.0f + a) + 0.00006f * mf * (1.0f + b)) * sr / MN_TAPE_DIV;
            wows = (wowt - f->tp_wow) / (float)n;
            dro += 0.004f * mw * a + 0.003f * mf * b;      /* (frozen: the same in speed) */
            if (mn_abs(tl - f->dsl) > 0.5f * sr / MN_TAPE_DIV) {
                f->dsl = tl;
                f->tp_jump = 1;
            }
        }
        {   /* SPIRALED: FREEZE: catch the loop, set its speed, let it go */
            int s;
            if (e->freeze && !f->fz_on) {
                f->fz_st[0] = f->fz_st[1] = 0;
                f->rl_g = 0.0f;
                if (tape) {
                    f->tp_len = (int)f->dsl;
                    f->tp_start = f->tp_w - f->tp_len;
                    if (f->tp_start < 0)
                        f->tp_start += MN_TAPE_SLOTS;
                    f->tp_x = f->tp_len / 4 < 64 ? f->tp_len / 4 : 64;
                    f->tp_i = 0;
                    f->tp_f = 0.0f;
                    f->fz_rate[0] = 1.0f;
                    f->fz_on = 2;
                } else
                    fz_catch(e);
            } else if (!e->freeze && f->fz_on) {
                /* let go: the loop plays on and fades with the amp envelope's RELEASE; the delay starts afresh beside it. The
                 * two share the memory: if the fade is longer than the way to the loop's start, the delay starts later */
                float rs = 6.9f / (1.0f - mn_clamp(e->ae.r_coef, 0.0f, 0.9999999f));
                float way = tape ? (float)(MN_TAPE_SLOTS - f->tp_len - 100) * MN_TAPE_DIV
                                 : (float)MN_DLY_FRAMES - 300.0f - (f->fz_len[0] > f->fz_len[1] ? f->fz_len[0] : f->fz_len[1]);
                rs = mn_clamp(rs, 0.005f * sr, 90.0f * sr);
                if (way < 0.0f)
                    way = 0.0f;
                f->rl_k = mn_expf(-6.9f / rs);
                f->rl_g = 1.0f;
                f->rl_wait = rs > way ? (int)(rs - way) : 0;
                f->fz_on = 0;
                f->gated = 1;
                f->nw = 0;
                f->dsl = tl;
                f->dsr = tr;
                f->dfl = f->dfr = f->dhl = f->dhr = 0.0f;
                f->tp_lq[0] = f->tp_lp[0];
                f->tp_lq[1] = f->tp_lp[1];
                f->tp_lp[0] = f->tp_lp[1] = 0.0f;
                f->tp_sub = 0;
                f->tp_acc = 0.0f;
            }
            for (s = 0; s < 2; s++)
                fzt[s] = mn_clamp(mn_exp2((float)f->fz_st[s] / 24.0f + dro), 0.004f, 64.0f);
        }
    } else {
        f->fz_on = 0;                    /* SPIRALED: the reverbs use the delay's memory: no loop there */
        if (e->drift_w > 0.0f) {         /* DRFT: up to 50 ms; LARGE: left and right against each other, SOFT: together */
            float w = mn_clamp(e->drift_w, 0.0f, 2.0f), m = mn_clamp(md[D_DRFT], -w, w), k = 0.05f * sr;
            rdt_l = (w - m) * k;
            rdt_r = (x3 == X3_LARGE ? w + m : w - m) * k;
        }
        rfb = x3 == X3_LARGE ? 0.72f + 0.27f * feed3 : 0.70f + 0.28f * feed3;   /* (SPIRALED: SOFT up to ~3 s, was ~0.5 s) */
        cdamp = x3 == X3_LARGE ? 0.2f : 0.4f;
        if (damp < -0.02f)
            cdamp += -damp * 0.5f;
        size = 0.4f + 0.6f * nrm(p[P_X3P2]);
        pre = nrm(p[P_X3P1]) * 0.1f * sr;   /* PRE: bis 100 ms */
        for (c = 0; c < 12; c++)
            len[c] = (int)((float)f->clen[c] * size);
        if (e->freeze)                   /* let go: the held tail fades with the amp envelope's RELEASE too (or sooner) */
            f->rv_rel = -1;
        else if (f->rv_rel < 0)
            f->rv_rel = (int)mn_clamp(6.9f / (1.0f - mn_clamp(e->ae.r_coef, 0.0f, 0.9999999f)), 0.005f * sr, 90.0f * sr), f->rv_len = (float)f->rv_rel;
        if (f->rv_rel > 0) {
            float k = mn_expf(-6.9f * 1300.0f * size / f->rv_len);
            rfb = k < rfb ? k : rfb;
            f->rv_rel = f->rv_rel > n ? f->rv_rel - n : 0;
        }
    }
    if (tape) {                          /* SPIRALED: FEED past nine tenths feeds itself; no DC round the loop */
        fb3 = feed3 * 1.12f;
        if (hpc < 0.005f)
            hpc = 0.005f;
    }
    if (e->freeze) {                     /* SPIRALED: FREEZE: no new input, no loss, no damping */
        fb3 = 1.0f;
        lpc = 1.0f;
        hpc = 0.0f;
        rfb = 1.0f;                      /* (was 0.998: the tail faded within a minute) */
        cdamp = 0.0f;
    }
    for (i = 0; i < n; i++) {
        float x = in[i], L, R;
        /* ---- Hochpass ---- */
        if (hp_oct > 0.0f) {
            float a1 = 1.0f / (1.0f + hf * (hf + hq)), a2 = hf * a1, a3 = hf * a2;
            float v3 = x - f->hp_l, v1 = a1 * f->hp_b + a2 * v3, v2 = f->hp_l + a2 * f->hp_b + a3 * v3;
            f->hp_b = 2.0f * v1 - f->hp_b;   /* (hp_b, hp_l: die zwei Integratoren) */
            f->hp_l = 2.0f * v2 - f->hp_l;
            x = x - hq * v1 - v2;
        }
        /* ---- SPIRALED: DIRT, MOD, TIME in the patch's order (ORDER: hold FX, turn SELECT) ---- */
        L = R = x;
        for (st = 0; st < 3; st++)
            switch (ord[st]) {
            case 0:                      /* ---- FX1: DIRT (first: one for both sides, as before; later: each side) ---- */
                if (mix1 > 0.001f) {
                    L += (dist(&f->ds[0], &dc, L) - L) * mix1;
                    if (st == 0)
                        R = L;
                    else
                        R += (dist(&f->ds[1], &dc, R) - R) * mix1;
                }
                break;
            case 1:                      /* ---- FX2: MOD ---- */
                if (mix2 > 0.001f) {
                    float dL = L, dR = R, mx = 0.5f * (L + R);   /* (SPIRALED: stereo in, when it comes after TIME) */
                    float wl, wr, ph = f->cho_ph, phr = ph + wid * 0.5f;
                    if (phr >= 1.0f)
                        phr -= 1.0f;
                    f->cho[f->cho_pos] = mn_soft(mx + f->cho_fb * fb2) + 1e-20f;
                    if (x2 == X2_ENSEMBLE) {     /* drei Stimmen je Seite, um ein Drittel versetzt, und ein schnelles Flimmern */
                        float fl = ph * 7.0f, shim;
                        int t;
                        fl -= (float)(int)fl;
                        shim = 0.0003f * (1.0f - 4.0f * mn_abs(fl - 0.5f));
                        wl = wr = 0.0f;
                        for (t = 0; t < 3; t++) {
                            float a = ph + (float)t * 0.3333333f, b = phr + (float)t * 0.3333333f;
                            a -= (float)(int)a;
                            b -= (float)(int)b;
                            wl += ring_read(f->cho, MN_CHO_FRAMES, f->cho_pos, (base + span * dep * (1.0f - 2.0f * mn_abs(a - 0.5f)) + shim) * sr);
                            wr += ring_read(f->cho, MN_CHO_FRAMES, f->cho_pos, (base + span * dep * (1.0f - 2.0f * mn_abs(b - 0.5f)) - shim) * sr);
                        }
                        wl *= 0.4f;
                        wr *= 0.4f;
                    } else if (x2 == X2_TREM) {  /* SPIRALED: the level goes up and down; WIDTH sets left against right: auto-pan */
                        float a = 1.0f - 4.0f * mn_abs(ph - 0.5f), b = 1.0f - 4.0f * mn_abs(phr - 0.5f);
                        a = mn_clamp(a * (1.5f - 0.5f * a * a) * tk, -1.0f, 1.0f);
                        b = mn_clamp(b * (1.5f - 0.5f * b * b) * tk, -1.0f, 1.0f);
                        wl = dL * (1.0f - tamt * (0.5f - 0.5f * a));
                        wr = dR * (1.0f - tamt * (0.5f - 0.5f * b));
                    } else if (x2 == X2_VIB) {   /* SPIRALED: only the moved sound (MIX full: vibrato; half: a chorus) */
                        float a, b;
                        phr = ph + wid * 0.25f;
                        if (phr >= 1.0f)
                            phr -= 1.0f;
                        a = 1.0f - 4.0f * mn_abs(ph - 0.5f);
                        b = 1.0f - 4.0f * mn_abs(phr - 0.5f);
                        f->vb_a += (vbt - f->vb_a) * 0.001f;
                        wl = ring_read(f->cho, MN_CHO_FRAMES, f->cho_pos, (0.009f + f->vb_a * a * (1.5f - 0.5f * a * a)) * sr + f->mw);
                        wr = ring_read(f->cho, MN_CHO_FRAMES, f->cho_pos, (0.009f + f->vb_a * b * (1.5f - 0.5f * b * b)) * sr + f->mw);
                    } else {
                        wl = ring_read(f->cho, MN_CHO_FRAMES, f->cho_pos, (base + span * dep * (1.0f - 2.0f * mn_abs(ph - 0.5f))) * sr + 1.0f + f->mw);
                        wr = ring_read(f->cho, MN_CHO_FRAMES, f->cho_pos, (base + span * dep * (1.0f - 2.0f * mn_abs(phr - 0.5f))) * sr + 1.0f + f->mw);
                    }
                    if (worn > 0.0f || f->mw > 0.01f) {      /* SPIRALED: worn: dull, a wandering delay, the level of TREMOLO too */
                        f->mw += (worn * (0.5f + 0.5f * wgo) * 0.0015f * sr - f->mw) * 0.0005f;
                        if (x2 == X2_TREM) {
                            float g = 1.0f - f->mw * (0.6f / 66.0f);
                            wl *= g;
                            wr *= g;
                        }
                        f->ml[0] += wcut * (wl - f->ml[0]);
                        f->ml[1] += wcut * (wr - f->ml[1]);
                        wl = f->ml[0];
                        wr = f->ml[1];
                    }
                    if (crush > 0.0f) {          /* SPIRALED: crushed: a low sample rate, few bits */
                        if (++f->mh_n >= chold) {
                            f->mh_n = 0;
                            f->mh[0] = (float)(int32_t)(wl * crq + (wl < 0.0f ? -0.5f : 0.5f)) / crq;
                            f->mh[1] = (float)(int32_t)(wr * crq + (wr < 0.0f ? -0.5f : 0.5f)) / crq;
                        }
                        wl = f->mh[0];
                        wr = f->mh[1];
                    }
                    f->cho_fb = 0.5f * (wl + wr);
                    if (++f->cho_pos >= MN_CHO_FRAMES)
                        f->cho_pos = 0;
                    f->cho_ph += spd / sr;
                    if (f->cho_ph >= 1.0f)
                        f->cho_ph -= 1.0f;
                    if (x2 == X2_FLANGER) {      /* der Flanger lebt vom Kammfilter: trocken plus nass */
                        L = dL * (1.0f - 0.45f * mix2) + wl * mix2 * 0.75f;
                        R = dR * (1.0f - 0.45f * mix2) + wr * mix2 * 0.75f;
                    } else {
                        L = dL + (wl - dL) * mix2;
                        R = dR + (wr - dR) * mix2;
                    }
                }
                break;
            default:                     /* ---- FX3: TIME ---- */
                if (mix3 > 0.001f) {
                    float wl, wr;
                    if (!rev) {
                        float yl, yr, il, ir, wa, wb, fadl = 0.0f, fadr = 0.0f;
                        if (tape) {              /* SPIRALED: TAPE */
                            if (f->fz_on)
                                yl = tape_play(f, fzt[0]);
                            else if (f->rl_wait > 0)
                                yl = 0.0f;
                            else {
                                f->tp_wow += wows;
                                yl = tape_live(f, tl);
                            }
                            f->tp_lp[0] += 0.4f * (yl - f->tp_lp[0]);        /* the head: 3.5 kHz, 12 dB */
                            f->tp_lp[1] += 0.4f * (f->tp_lp[0] - f->tp_lp[1]);
                            yl = f->tp_lp[1];
                            if (!f->fz_on && f->rl_wait <= 0) {
                                float w = 0.5f * (L + R);
                                if (f->gated) {
                                    if (f->nw < 256)
                                        w *= (float)f->nw * (1.0f / 256.0f);
                                    if (++f->nw >= MN_TAPE_SLOTS * MN_TAPE_DIV)
                                        f->gated = 0;
                                }
                                f->dfl += lpc * (yl - f->dfl);
                                f->dhl += hpc * (f->dfl - f->dhl);
                                tp_put(f, mn_soft((w + (f->dfl - f->dhl) * fb3) * 1.4f) * (1.0f / 1.4f));
                            }
                            if (f->rl_g > 0.0f) {                            /* the loop, fading */
                                f->tp_lq[0] += 0.4f * (tape_play(f, fzt[0]) - f->tp_lq[0]);
                                f->tp_lq[1] += 0.4f * (f->tp_lq[0] - f->tp_lq[1]);
                                yl += f->tp_lq[1] * f->rl_g;
                                f->rl_g = f->rl_g > 0.0005f ? f->rl_g * f->rl_k : 0.0f;
                            }
                            if (f->rl_wait > 0)
                                f->rl_wait--;
                            yr = yl;
                            if (f->fz_on == 2 || f->tp_jump) {
                                if (f->fz_on)
                                    f->fz_on = 1;
                                f->tp_jump = 0;
                                f->y_dc[0] = f->y_last[0] - yl;
                                f->y_dc[1] = f->y_last[1] - yr;
                            }
                            goto dly_out;
                        }
                        if (f->fz_on) {          /* SPIRALED: FREEZE: the loop, at its speed; the memory rests */
                            yl = fz_play(f, 0, x3 == X3_PING, fzt[0]);
                            yr = fz_play(f, 1, x3 == X3_PING, fzt[1]);
                            if (f->fz_on == 2) {
                                f->fz_on = 1;
                                f->y_dc[0] = f->y_last[0] - yl;
                                f->y_dc[1] = f->y_last[1] - yr;
                            }
                            goto dly_out;
                        }
                        if (f->rl_g > 0.0f) {    /* SPIRALED: let go: the loop, fading */
                            fadl = fz_play(f, 0, x3 == X3_PING, fzt[0]) * f->rl_g;
                            fadr = fz_play(f, 1, x3 == X3_PING, fzt[1]) * f->rl_g;
                            f->rl_g = f->rl_g > 0.0005f ? f->rl_g * f->rl_k : 0.0f;
                        }
                        if (f->rl_wait > 0) {
                            f->rl_wait--;
                            yl = fadl;
                            yr = fadr;
                            goto dly_out;
                        }
                        f->dsl += (tl - f->dsl) * 0.0005f;
                        f->dsr += (tr - f->dsr) * 0.0005f;
                        yl = f->gated && f->dsl + 2.0f > (float)f->nw ? 0.0f : dly_read(f->dl, (float)f->dpos - f->dsl);
                        yr = f->gated && f->dsr + 2.0f > (float)f->nw ? 0.0f : dly_read(f->dr, (float)f->dpos - f->dsr);
                        f->dfl += lpc * (yl - f->dfl);           /* der Dämpfer im Rücklauf */
                        f->dfr += lpc * (yr - f->dfr);
                        f->dhl += hpc * (f->dfl - f->dhl);
                        f->dhr += hpc * (f->dfr - f->dhr);
                        il = f->dfl - f->dhl;
                        ir = f->dfr - f->dhr;
                        if (x3 == X3_DELAY) {
                            wa = mn_soft(L + il * fb3);
                            wb = mn_soft(R + ir * fb3);
                        } else {                 /* Ping Pong: links der Eingang und das rechte Echo, rechts das linke */
                            wa = mn_soft(0.5f * (L + R) + ir * fb3);
                            wb = il;
                        }
                        if (f->gated) {          /* SPIRALED: after FREEZE: the new sound comes in without a jump */
                            if (f->nw < 256) {
                                wa *= (float)f->nw * (1.0f / 256.0f);
                                wb *= (float)f->nw * (1.0f / 256.0f);
                            }
                            if (++f->nw >= MN_DLY_FRAMES)
                                f->gated = 0;
                        }
                        f->dl[f->dpos] = to16(wa);
                        f->dr[f->dpos] = to16(wb);
                        yl += fadl;
                        yr += fadr;
                        if (++f->dpos >= MN_DLY_FRAMES)
                            f->dpos = 0;
                    dly_out:
                        for (c = 0; c < 2; c++)      /* SPIRALED: the jumps fade within a few ms */
                            f->y_dc[c] = mn_abs(f->y_dc[c]) < 1e-5f ? 0.0f : f->y_dc[c] * 0.985f;
                        yl += f->y_dc[0];
                        yr += f->y_dc[1];
                        f->y_last[0] = yl;
                        f->y_last[1] = yr;
                        L = L * (1.0f - 0.4f * mix3) + yl * mix3;
                        R = R * (1.0f - 0.4f * mix3) + yr * mix3;
                    } else {
                        float ri, sl = 0.0f, srr = 0.0f;
                        f->dl[f->dpos] = to16(0.5f * (L + R));   /* PRE im Speicher des Delays (das ruht derweil) */
                        ri = e->freeze ? 0.0f : dly_read(f->dl, (float)f->dpos - pre - 1.0f) * 0.03f;   /* SPIRALED: FREEZE */
                        if (++f->dpos >= MN_DLY_FRAMES)
                            f->dpos = 0;
                        for (c = 0; c < nc; c++) {
                            sl += comb_run(f, c, len[c], ri, rfb, cdamp);
                            srr += comb_run(f, 6 + c, len[6 + c], ri, rfb, cdamp);
                        }
                        for (c = 0; c < na; c++) {
                            sl = ap_run(f, c, sl);
                            srr = ap_run(f, 4 + c, srr);
                        }
                        if (hpc > 0.0f) {        /* + DAMP: ein Hochpass auf dem Hall */
                            f->rdh += hpc * (sl - f->rdh);
                            f->rdh2 += hpc * (srr - f->rdh2);
                            sl -= f->rdh;
                            srr -= f->rdh2;
                        }
                        wl = sl * (x3 == X3_LARGE ? 0.9f : 2.1f);
                        wr = srr * (x3 == X3_LARGE ? 0.9f : 2.1f);
                        if (e->drift_w > 0.0f || f->rd_fill) {   /* SPIRALED: DRFT (outside the reverb's loop: a frozen tail keeps its level) */
                            float lim = (float)f->rd_fill;
                            f->dr[f->rd_pos] = to16(wl);
                            f->dr[RD_LEN + f->rd_pos] = to16(wr);
                            f->rd_l += (rdt_l - f->rd_l) * 0.001f;
                            f->rd_r += (rdt_r - f->rd_r) * 0.001f;
                            wl = rd_read(f->dr, f->rd_pos, f->rd_l < lim ? f->rd_l : lim);
                            wr = rd_read(f->dr + RD_LEN, f->rd_pos, f->rd_r < lim ? f->rd_r : lim);
                            if (++f->rd_pos >= RD_LEN)
                                f->rd_pos = 0;
                            if (f->rd_fill < RD_LEN - 2)
                                f->rd_fill++;
                            if (e->drift_w <= 0.0f && f->rd_l < 0.01f && f->rd_r < 0.01f)
                                f->rd_fill = 0;  /* back at no delay: off */
                        }
                        for (c = 0; c < 2; c++)      /* SPIRALED: the last of a delay that was here */
                            f->y_dc[c] = mn_abs(f->y_dc[c]) < 1e-5f ? 0.0f : f->y_dc[c] * 0.985f;
                        wl += f->y_dc[0];
                        wr += f->y_dc[1];
                        f->y_last[0] = wl;
                        f->y_last[1] = wr;
                        L += (wl - L) * mix3 * 0.5f + wl * mix3 * 0.5f;
                        R += (wr - R) * mix3 * 0.5f + wr * mix3 * 0.5f;
                    }
                }
                break;
            }
        l[i] = mn_soft(L);
        r[i] = mn_soft(R);
    }
}
