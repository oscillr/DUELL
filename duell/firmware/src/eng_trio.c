/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
enum { TW_OFF, TW_TRI, TW_SAW, TW_PLS, TW_NOI, TW_ST, TW_PS };
#define TRIO_RING 1u
#define TRIO_SYNC 2u
#define TRIO_G3 11000
#define TRIO_G2 15000
#define TRIO_G1 24000

typedef struct {
    uint8_t w[3];
    uint8_t flags;
    int16_t g[3];
} trio_set_t;

static const char *const N_TRIO_WAVE[] = {"3xSAW", "3xPULSE", "2xPULSE+TRI", "2xSAW+TRI", "3xTRI", "SAW&TRI", "PULSE&SAW", "PULSE&NOISE",
                                          "NOISE", "SAW\nSYNC", "PULSE\nSYNC", "SAW+TRI\nSYNC", "TRI\nRING", "RING+2xTRI", "TRI+SAW\nRING SYNC", "TRI+PULSE\nRING SYNC"};
static const trio_set_t TRIO_SETS[16] = {
    {{TW_SAW, TW_SAW, TW_SAW}, 0, {TRIO_G3, TRIO_G3, TRIO_G3}},
    {{TW_PLS, TW_PLS, TW_PLS}, 0, {TRIO_G3, TRIO_G3, TRIO_G3}},
    {{TW_PLS, TW_PLS, TW_TRI}, 0, {TRIO_G3, TRIO_G3, TRIO_G3 + 3000}},
    {{TW_SAW, TW_SAW, TW_TRI}, 0, {TRIO_G3, TRIO_G3, TRIO_G3 + 3000}},
    {{TW_TRI, TW_TRI, TW_TRI}, 0, {TRIO_G3 + 2000, TRIO_G3 + 2000, TRIO_G3 + 2000}},
    {{TW_ST, TW_ST, TW_TRI}, 0, {TRIO_G3 + 3000, TRIO_G3 + 3000, TRIO_G3}},
    {{TW_PS, TW_PS, TW_TRI}, 0, {TRIO_G3 + 3000, TRIO_G3 + 3000, TRIO_G3}},
    {{TW_PLS, TW_OFF, TW_NOI}, 0, {TRIO_G2, 0, TRIO_G2 - 4000}},
    {{TW_NOI, TW_OFF, TW_OFF}, 0, {TRIO_G1, 0, 0}},
    {{TW_SAW, TW_SAW, TW_OFF}, TRIO_SYNC, {TRIO_G2 - 5000, TRIO_G2 + 5000, 0}},
    {{TW_PLS, TW_PLS, TW_OFF}, TRIO_SYNC, {TRIO_G2 - 5000, TRIO_G2 + 5000, 0}},
    {{TW_SAW, TW_SAW, TW_TRI}, TRIO_SYNC, {TRIO_G3 - 3000, TRIO_G3 + 4000, TRIO_G3}},
    {{TW_TRI, TW_OFF, TW_OFF}, TRIO_RING, {TRIO_G1, 0, 0}},
    {{TW_TRI, TW_OFF, TW_TRI}, TRIO_RING, {TRIO_G2 + 2000, 0, TRIO_G2 - 3000}},
    {{TW_TRI, TW_SAW, TW_OFF}, TRIO_RING | TRIO_SYNC, {TRIO_G2 + 2000, TRIO_G2, 0}},
    {{TW_TRI, TW_PLS, TW_OFF}, TRIO_RING | TRIO_SYNC, {TRIO_G2 + 2000, TRIO_G2, 0}},
};
static const char *const N_TRIO_MODE[] = {"LP", "BP", "HP", "NOT"};
static const int16_t TRIO_MIX[4][3] = {{0, 0, 1024}, {0, 1400, 0}, {1024, 0, -1024}, {1024, 0, 0}};

static inline void trio_blep(int32_t j, int32_t x, int32_t g, int32_t *cr)
{
    int32_t h = ((j >> 1) * g) >> 15, y = 32767 - x;
    cr[0] += (h * ((x * x) >> 15)) >> 15;
    cr[1] -= (h * ((y * y) >> 15)) >> 15;
}

static inline int32_t trio_frac(uint32_t past, uint32_t inc)
{
    uint32_t d = inc >> 15, x;
    if (!d)
        return 0;
    x = past / d;
    return x > 32767u ? 32767 : (int32_t)x;
}

typedef struct {
    uint32_t pw, dw;
    int32_t pdc, psm;
} trio_pw_t;

static inline void trio_pw_at(trio_pw_t *q, uint32_t pw)
{
    int32_t duty = (int32_t)(pw >> 17);
    q->pw = pw;
    q->pdc = 2 * duty - 32768;
    q->psm = 32768 - ((duty * duty) >> 15);
}
static inline int trio_past(uint32_t r, uint32_t l) { return r < l && l - r > 0x80000000u; }

static inline int32_t trio_tri16(uint32_t ph)
{
    return (int32_t)(((ph & 0x80000000u) ? ~ph : ph) >> 15) & 0xFFFF;
}
static inline int32_t trio_st(uint32_t ph) { return ((int32_t)(ph >> 16) & trio_tri16(ph)) - 16384; }
static inline int32_t trio_ps(uint32_t ph, const trio_pw_t *q)
{
    return (ph >= q->pw ? (int32_t)(ph >> 16) : 0) - q->psm;
}

static inline __attribute__((always_inline)) int32_t trio_naive(uint32_t w, uint32_t ph, const trio_pw_t *q)
{
    switch (w) {
    case TW_TRI:
        return osc_tri(ph);
    case TW_SAW:
        return (int32_t)(ph >> 16) - 32768;
    case TW_PLS:
        return (ph < q->pw ? 32767 : -32768) - q->pdc;
    case TW_ST:
        return trio_st(ph);
    case TW_PS:
        return trio_ps(ph, q);
    default:
        return 0;
    }
}

static __attribute__((noinline)) void trio_pass(uint32_t w, uint32_t *php, uint32_t inc, int32_t g, const trio_pw_t *q, int32_t *nz,
                      int32_t *nst, int32_t *mix, int32_t *cr, int16_t *wx, uint32_t n)
{
    uint32_t ph = *php, o, i, dw = q->dw;
    int32_t z = *nz;
    trio_pw_t k = *q;
    switch (w) {
    case TW_TRI:
        for (i = 0; i < n; i++) {
            ph += inc;
            mix[i] += (osc_tri(ph) * g) >> 15;
        }
        break;
    case TW_SAW:
        for (i = 0; i < n; i++) {
            o = ph;
            ph += inc;
            if (ph < o) {
                int32_t x = trio_frac(ph, inc);
                trio_blep(-65536, x, g, cr + i);
                if (wx)
                    wx[i] = (int16_t)x;
            }
            mix[i] += (((int32_t)(ph >> 16) - 32768) * g) >> 15;
        }
        break;
    case TW_PLS:
        for (i = 0; i < n; i++) {
            o = ph;
            ph += inc;
            if (ph < o) {
                int32_t x = trio_frac(ph, inc);
                trio_blep(65535, x, g, cr + i);
                if (wx)
                    wx[i] = (int16_t)x;
            }
            o -= k.pw;
            if (dw)
                trio_pw_at(&k, k.pw + dw);
            if (trio_past(ph - k.pw, o))
                trio_blep(-65535, trio_frac(ph - k.pw, inc), g, cr + i);
            mix[i] += (((ph < k.pw ? 32767 : -32768) - k.pdc) * g) >> 15;
        }
        break;
    case TW_NOI:
        for (i = 0; i < n; i++) {
            o = ph;
            ph += inc;
            if ((o ^ ph) & 0x08000000u)
                z = (int32_t)(noise32(nst) >> 16) - 32768;
            mix[i] += (z * g) >> 15;
        }
        break;
    case TW_ST:
        for (i = 0; i < n; i++) {
            ph += inc;
            mix[i] += (trio_st(ph) * g) >> 15;
        }
        break;
    case TW_PS:
        for (i = 0; i < n; i++) {
            ph += inc;
            if (dw)
                trio_pw_at(&k, k.pw + dw);
            mix[i] += (trio_ps(ph, &k) * g) >> 15;
        }
        break;
    default:
        ph += inc * n;
        break;
    }
    *php = ph;
    *nz = z;
}

static __attribute__((noinline)) void trio_ring(uint32_t *php, uint32_t inc, int32_t g, uint32_t p3, uint32_t inc3, int32_t *mix, int32_t *cr,
                      int16_t *wx, uint32_t n)
{
    uint32_t ph = *php, o, o3, i;
    for (i = 0; i < n; i++) {
        int32_t s, sg;
        o = ph;
        ph += inc;
        o3 = p3;
        p3 += inc3;
        if (wx && ph < o)
            wx[i] = (int16_t)trio_frac(ph, inc);
        s = osc_tri(ph);
        sg = (p3 & 0x80000000u) ? -g : g;
        if ((o3 ^ p3) & 0x80000000u)
            trio_blep(2 * s, trio_frac(p3 & 0x7FFFFFFFu, inc3), sg, cr + i);
        mix[i] += (s * sg) >> 15;
    }
    *php = ph;
}

static __attribute__((noinline)) void trio_sync(uint32_t w, uint32_t *php, uint32_t inc, int32_t g, const trio_pw_t *q, const int16_t *wx,
                      int32_t *mix, int32_t *cr, uint32_t n)
{
    uint32_t ph = *php, o, i, dw = q->dw, l;
    int32_t pls = w == TW_PLS;
    trio_pw_t k = *q;
    for (i = 0; i < n; i++) {
        o = ph;
        ph += inc;
        l = k.pw;
        if (dw)
            trio_pw_at(&k, k.pw + dw);
        if (wx[i] >= 0) {
            uint32_t back = (uint32_t)wx[i] * (inc >> 15);
            trio_blep(trio_naive(w, 0, &k) - trio_naive(w, ph - back, &k), wx[i], g, cr + i);
            ph = o = back;
            l = k.pw;
        }
        if (pls) {
            if (ph < o)
                trio_blep(65535, trio_frac(ph, inc), g, cr + i);
            if (trio_past(ph - k.pw, o - l))
                trio_blep(-65535, trio_frac(ph - k.pw, inc), g, cr + i);
            mix[i] += (((ph < k.pw ? 32767 : -32768) - k.pdc) * g) >> 15;
        } else {
            if (ph < o)
                trio_blep(-65536, trio_frac(ph, inc), g, cr + i);
            mix[i] += (((int32_t)(ph >> 16) - 32768) * g) >> 15;
        }
    }
    *php = ph;
}

static uint32_t trio_inc(int32_t pitch16, int32_t semi, int32_t ct, int32_t fine)
{
    return cents_inc(pitch16 + semi * 16, ct, fine);
}

static void trio_note_on(track_t *t, voice_t *v)
{
    (void)t;
    v->ph[0] = 0;
    v->ph[1] = 0x1C000000u;
    v->ph[2] = 0x38000000u;
    if (!v->s[2])
        v->s[2] = 0x2468ACE + (int32_t)v->age;
    v->s[5] = 0;
    v->s[0] = 0;
    if (!v->env && !v->env_out)
        v->s[3] = v->s[4] = 0;
}

static void (*volatile const trio_pass_x)(uint32_t, uint32_t *, uint32_t, int32_t, const trio_pw_t *, int32_t *, int32_t *, int32_t *, int32_t *, int16_t *, uint32_t) = trio_pass;
static void (*volatile const trio_ring_x)(uint32_t *, uint32_t, int32_t, uint32_t, uint32_t, int32_t *, int32_t *, int16_t *, uint32_t) = trio_ring;
static void (*volatile const trio_sync_x)(uint32_t, uint32_t *, uint32_t, int32_t, const trio_pw_t *, const int16_t *, int32_t *, int32_t *, uint32_t) = trio_sync;
typedef struct { uint32_t w[3], *ph[3], inc[3]; int32_t g[3]; uint32_t p3, ring, sync, mask; int32_t ga, gd; } trio_atg_t;
static __attribute__((noinline)) void trio_gate(const trio_atg_t *a, const trio_pw_t *q, int32_t *nz, int32_t *nst, int32_t *mix, int32_t *cr, int16_t *wx, uint32_t n)
{
    static const uint8_t ORD[3] = {2, 0, 1};
    int32_t tm[CTL], tc[CTL + 1];
    uint32_t j, i;
    for (j = 0; j < 3u; j++) {
        uint32_t k = ORD[j], on = a->mask >> k & 1u;
        int32_t *x = on ? tm : mix, *c = on ? tc : cr, g = a->ga << CTL_LOG2;
        if (on)
            for (tc[i = n] = 0; i--;)
                tm[i] = tc[i] = 0;
        if (k == 0u && a->ring)
            trio_ring_x(a->ph[0], a->inc[0], a->g[0], a->p3, a->inc[2], x, c, a->sync ? wx : 0, n);
        else if (k == 1u && a->sync)
            trio_sync_x(a->w[1], a->ph[1], a->inc[1], a->g[1], q, wx, x, c, n);
        else
            trio_pass_x(a->w[k], a->ph[k], a->inc[k], a->g[k], q, nz, nst, x, c, k == 0u && a->sync ? wx : 0, n);
        if (on) {
            for (i = 0; i < n; i++) {
                cr[i] += mulq15(tc[i] >> 1, g >> CTL_LOG2) << 1;
                g += a->gd;
                mix[i] += mulq15(tm[i] >> 1, g >> CTL_LOG2) << 1;
            }
            cr[n] += mulq15(tc[n] >> 1, g >> CTL_LOG2) << 1;
        }
    }
}
static __attribute__((noinline)) void trio_gate_go(const trio_atg_t *a, const trio_pw_t *q, int32_t *nz, int32_t *nst, int32_t *mix, int32_t *cr, int16_t *wx, uint32_t n) { trio_gate(a, q, nz, nst, mix, cr, wx, n); }

static void trio_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = m->p;
    const trio_set_t *ws = &TRIO_SETS[(uint32_t)p[P_E0] & 15u];
    uint32_t w1 = ws->w[0], w2 = ws->w[1], w3 = ws->w[2], i;
    uint32_t ring = ws->flags & TRIO_RING, sync = ws->flags & TRIO_SYNC;
    int32_t g1 = ws->g[0], g2 = ws->g[1], g3 = ws->g[2];
    uint32_t base = pitch_inc(m->pitch16);
    int32_t fine = (base >> 12) ? (int32_t)(m->inc - base) / (int32_t)(base >> 12) : 0;
    uint32_t inc1 = m->inc;
    uint32_t inc2 = trio_inc(m->pitch16, p[P_E1], p[P_E3], fine);
    uint32_t inc3 = trio_inc(m->pitch16, p[P_E2], -p[P_E3], fine);
    int32_t duty = clamp((p[P_E7] << 8) + m->shape - (64 << 8), 768, 32000);
    trio_pw_t q;
    int32_t cur;
    int32_t mix[CTL], cr[CTL + 1];
    int16_t wx[CTL];
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2], ph3s = ph2;
    int32_t nst = v->s[2], nz = v->s[3], prev = v->s[4];
    if (n > CTL)
        n = CTL;
    int32_t ga = v->s[0] ? v->s[0] - 1 : m->again, gd = m->amask ? m->again - ga : 0;
    v->s[0] = m->amask ? m->again + 1 : 0;
    if (m->amask) {
        if (m->amask & 1u) {
            inc1 = atg_inc(m);
            g1 = gd ? g1 : mulq15(g1, m->again);
        }
        if (m->amask & 2u) {
            inc2 = trio_inc(atg_pitch(m, 1), p[P_E1], p[P_E3], fine);
            g2 = gd ? g2 : mulq15(g2, m->again);
        }
        if (m->amask & 4u) {
            inc3 = trio_inc(atg_pitch(m, 2), p[P_E2], -p[P_E3], fine);
            g3 = gd ? g3 : mulq15(g3, m->again);
        }
    }
    i = (uint32_t)duty << 17;
    trio_pw_at(&q, v->s[5] ? (uint32_t)v->s[5] : i);
    q.dw = (uint32_t)((int32_t)(i >> CTL_LOG2) - (int32_t)(q.pw >> CTL_LOG2));
    v->s[5] = (int32_t)i;
    for (i = 0; i < n; i++) {
        mix[i] = cr[i] = 0;
        wx[i] = -1;
    }
    cr[n] = 0;
    if (gd) {
        trio_atg_t a = {{w1, w2, w3}, {&ph0, &ph1, &ph2}, {inc1, inc2, inc3}, {g1, g2, g3}, ph3s, ring, sync, m->amask, ga, gd};
        trio_gate_go(&a, &q, &nz, &nst, mix, cr, wx, n);
    } else {
        trio_pass(w3, &ph2, inc3, g3, &q, &nz, &nst, mix, cr, 0, n);
        if (ring)
            trio_ring(&ph0, inc1, g1, ph3s, inc3, mix, cr, sync ? wx : 0, n);
        else
            trio_pass(w1, &ph0, inc1, g1, &q, &nz, &nst, mix, cr, sync ? wx : 0, n);
        if (sync)
            trio_sync(w2, &ph1, inc2, g2, &q, wx, mix, cr, n);
        else
            trio_pass(w2, &ph1, inc2, g2, &q, &nz, &nst, mix, cr, 0, n);
    }
    cur = prev;
    for (i = 0; i < n; i++) {
        int32_t x = cur + cr[i];
        cur = mix[i];
        out[i] += voice_amp(x, m, i) << 1;
    }
    prev = cur + cr[n];
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->ph[2] = ph2;
    v->s[2] = nst;
    v->s[3] = nz;
    v->s[4] = prev;
}

static const preset_t TRIO_PRESETS[] = {
    {"FAT BASS", {0, 0, -12, 9, 0, 0, 0, 64}, {0, 62, 60, 25}, 40, 1, FX(10, 0, 10, 10), PAT(2)},
    {"ARP LEAD", {2, 12, 0, 4, 0, 0, 0, 32}, {0, 60, 90, 30}, 8, 0, FX(0, 0, 35, 20), PAT(13)},
    {"SYNC LEAD", {9, 9, 0, 0, 0, 0, 0, 64}, {2, 70, 100, 40}, 18, 1, FX(0, 10, 40, 25), PAT(4)},
    {"RING BELL", {13, 0, 18, 6, 0, 0, 0, 64}, {0, 92, 0, 80}, 0, 0, FX(0, 20, 35, 55), PAT(7)},
    {"CHIP CHOIR", {1, 0, 12, 7, 0, 0, 0, 40}, {70, 90, 110, 85}, 30, 0, FX(0, 50, 20, 65), PAT(5)},
};

static const uint8_t TRIO_UIORD[8] = {0, 1, 2, 3, 7, 4, 5, 6};

static const engine_t ENG_TRIO = {
    .name = "TRIO",
    .keep = 0x21,
    .page_title = {"OSC", "TONE"},
    .edit = {
        {"WAVE", F_ENUM, 0, 15, 0, N_TRIO_WAVE, 0},
        {"INT2", F_SEMI, -36, 36, 0, 0, 0},
        {"INT3", F_SEMI, -36, 36, -12, 0, 0},
        {"DTN", F_INT, 0, 50, 6, 0, "ct"},
        {"-", F_INT, 0, 0, 0, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
        {"PW", F_PCT, 0, 127, 64, 0, 0},
    },
    .presets = TRIO_PRESETS,
    .npresets = NELEM(TRIO_PRESETS),
    .note_on = trio_note_on,
    .render = trio_render,
    .knob = {P_FREEA, P_FREEB, P_E7, P_E1},
    .uiord = TRIO_UIORD,
    .atgt = ATG_TRIO,
    .ufilt = 1,
};
