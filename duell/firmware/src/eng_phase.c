/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* * CrispyZebra (Leo Kuroshita, GPL-3.0, github.com/hugelton/CrispyZebra), the */
static const char *const N_PD_WAVE[] = {"SAW", "SQUARE", "PULSE", "DOUBLE\nSINE", "SAW\nPULSE", "RESONANT\nSAW", "RESONANT\nTRIANGLE", "RESONANT\nTRAPEZOID"};
static const char *const N_PD_WAVE2[] = {"OFF", "SAW", "SQUARE", "PULSE", "DOUBLE\nSINE", "SAW\nPULSE", "RESONANT\nSAW", "RESONANT\nTRIANGLE", "RESONANT\nTRAPEZOID"};
static const char *const N_PD_LINE[] = {"MIX", "RING"};

static inline int32_t pd_cos(uint32_t a16)
{
    uint32_t t = a16 + 0x4000u, i = (t >> 6) & 1023u;
    int32_t a = SINE[i], b = SINE[i + 1u];
    return -(a + (((b - a) * (int32_t)(t & 63u)) >> 6));
}

typedef struct {
    uint32_t st, off, k, pad;
} pds_t;
typedef struct {
    uint32_t b[3];
    uint32_t w, rez, pad;
    pds_t s[4];
} pdw_t;

static inline uint32_t pd_slope(uint32_t span, uint32_t len) { return (span << 16) / (len ? len : 1u); }
static inline void pd_seg(pdw_t *b, uint32_t i, uint32_t st, uint32_t off, uint32_t k)
{
    b->s[i].st = st;
    b->s[i].off = off;
    b->s[i].k = k;
}

#ifndef PD_MW_N
#define PD_MW_N 24
#endif
static inline uint32_t pd_mw(uint32_t inc) { return clamp((int32_t)(inc >> 16) * PD_MW_N, 64, 16384); }

static inline uint32_t pd_bend1(const pdw_t *b, uint32_t p)
{
    const pds_t *s = &b->s[p >= b->b[0]];
    return s->off + (((p - s->st) * s->k) >> 16);
}
static inline uint32_t pd_bend(const pdw_t *b, uint32_t p)
{
    const pds_t *s = &b->s[(p >= b->b[0]) + (p >= b->b[1]) + (p >= b->b[2])];
    return s->off + (((p - s->st) * s->k) >> 16);
}

static inline uint32_t pd_win(uint32_t w, uint32_t p)
{
    uint32_t a = 65535u - p, m = p < a ? p : a, c = p << 2, r;
    c = p > 49152u ? a << 2 : c < 65535u ? c : 65535u;
    r = w == 6u ? m << 1 : c;
    return w == 5u ? a : r;
}
static inline int32_t pd_rez(const pdw_t *b, uint32_t p, uint32_t win, uint32_t i)
{
    uint32_t rez = b->rez + (uint32_t)((((int32_t)b->pad + (((int32_t)b->s[0].st * (int32_t)i) >> CTL_LOG2)) * (int32_t)i) >> CTL_LOG2);
    int32_t core = (pd_cos((p + ((p * rez) >> 16) * 7u) & 0xFFFFu) * 5) >> 3;
    return (core * (int32_t)win) >> 16;
}

static inline __attribute__((always_inline)) int32_t pd_dip(const pdw_t *b, uint32_t p, int32_t c, uint32_t i)
{
    if (b->pad && p >= b->b[0]) {
        int32_t t0 = pd_cos(0);
        c = t0 + (((c - t0) * ((int32_t)(b->pad - 1u) + (((int32_t)b->s[0].pad * (int32_t)i) >> CTL_LOG2))) >> 14);
    }
    return c;
}
static inline __attribute__((always_inline)) int32_t pd_wave_i(const pdw_t *b, uint32_t p, uint32_t i)
{
    if (b->w < 5u)
        return pd_dip(b, p, pd_cos(pd_bend(b, p)), i);
    return pd_rez(b, p, pd_win(b->w, p), i);
}

#ifndef PD_BRIDGE_MIN
#define PD_BRIDGE_MIN 0
#endif
#define PD_BRIDGE_SL 6000
static void pd_setup(pdw_t *b, uint32_t w, uint32_t dcw, uint32_t mw)
{
    uint32_t x, pk;
    b->w = w;
    b->pad = 0;
    b->b[0] = b->b[1] = b->b[2] = 65536u;
    switch (w) {
    case 0:
        x = 32768u + ((dcw * 32767u) >> 16);
        b->b[0] = x;
        pd_seg(b, 0, 0, 0, pd_slope(32768u, x));
        pd_seg(b, 1, x, 32768u, pd_slope(32767u, 65535u - x));
        break;
    case 1:
        x = 32768u - ((dcw * 31120u) >> 16);
        b->b[0] = x;
        b->b[1] = 32768u;
        b->b[2] = 32768u + x;
        pd_seg(b, 0, 0, 0, pd_slope(32768u, x));
        pd_seg(b, 1, 0, 32768u, 0);
        pd_seg(b, 2, 32768u, 32768u, pd_slope(32767u, x));
        pd_seg(b, 3, 0, 65535u, 0);
        break;
    case 2:
        x = 65535u - ((dcw * 63487u) >> 16);
        b->b[0] = x;
        pd_seg(b, 0, 0, 0, pd_slope(65535u, x));
        pd_seg(b, 1, 0, 65535u, 0);
        break;
    case 3:
        x = 65535u - ((dcw * 49151u) >> 16);
        b->b[0] = x;
        pd_seg(b, 0, 0, 0, pd_slope(65535u, x));
        pk = pd_slope(65535u, 65535u - x);
        pd_seg(b, 1, x, 0, pk);
        b->s[0].pad = 0;
        if (65535u - x < mw) {
            uint32_t wd = 65535u - x, g = (wd << 14) / mw;
            b->pad = ((g * g) >> 14) + 1u;
            b->b[1] = x + (wd >> 1);
            pd_seg(b, 2, x, 0, pk);
        }
        break;
    case 4:
        x = 65535u - ((dcw * 32767u) >> 16);
        pk = (x * (32768u + ((dcw * 29491u) >> 16))) >> 16;
        if (!pk)
            pk = 1;
        b->b[0] = pk;
        b->b[1] = x;
        pd_seg(b, 0, 0, 0, pd_slope(32768u, pk));
        pd_seg(b, 1, pk, 32768u, pd_slope(32767u, x - pk));
        pd_seg(b, 2, 0, 65535u, 0);
        break;
    default:
        b->rez = (dcw * 44000u) >> 16;
        b->s[0].st = 0;
        break;
    }
}

static int32_t pd_wave_at(const pdw_t *b, uint32_t p, uint32_t i) { return pd_wave_i(b, p, i); }

static int32_t pd_wave(const pdw_t *b, uint32_t p) { return pd_wave_at(b, p, 0); }

static __attribute__((noinline)) int32_t pd_sl(int32_t *st, int32_t tg, int32_t lim)
{
    int32_t c = *st - 1;
    if (!*st || (tg - c <= lim && c - tg <= lim))
        c = tg;
    else
        c += tg > c ? lim : -lim;
    *st = c + 1;
    return c;
}

static __attribute__((noinline)) int32_t pd_gap(const pdw_t *const *a, const pdw_t *const *b, uint32_t ph, uint32_t tg)
{
    return a[tg]->w < 5u ? pd_wave(a[tg], ph >> 16) - pd_wave(b[tg], ph >> 16) : 0;
}

static __attribute__((noinline)) void pd_pair(const pdw_t **wp, pdw_t *b1, pdw_t *b2, uint32_t w1, uint32_t w2, uint32_t dcw, uint32_t mw)
{
    uint32_t wb = w2 ? w2 - 1u : w1;
    pd_setup(b1, w1, dcw, mw);
    wp[0] = b1;
    if (wb == w1) {
        wp[1] = b1;
    } else {
        pd_setup(b2, wb, dcw, mw);
        wp[1] = b2;
    }
}

static __attribute__((noinline)) void pd_glide(pdw_t *b, uint32_t os, uint32_t o2)
{
    if (!os)
        return;
    uint32_t od = (os & 65535u) - 1u, mw = os >> 16;
    if (b->w >= 5u) {
        int32_t o = (int32_t)((od * 44000u) >> 16), oo = o2 ? (int32_t)(((o2 - 1u) * 44000u) >> 16) : o;
        b->pad = (uint32_t)(o - oo);
        b->s[0].st = (uint32_t)(((int32_t)b->rez - 2 * o + oo) >> 1);
        b->rez = (uint32_t)(o + oo) >> 1;
    } else if (b->w == 3u) {
        uint32_t wd = (od * 49151u) >> 16, g = wd < mw ? (wd << 14) / mw : 16384u, o = ((g * g) >> 14) + 1u, nw = b->pad ? b->pad : 16385u;
        if (o != nw) {
            b->s[0].pad = nw - o;
            b->pad = o;
            if (b->b[1] == 65536u) {
                b->s[2] = b->s[1];
                b->b[1] = b->b[0] + ((65535u - b->b[0]) >> 1);
            }
        }
    }
}

static __attribute__((noinline)) void pd_seam(int32_t *c, const pdw_t *const *wp, uint32_t od, uint32_t omw, uint32_t inc, uint32_t w1, uint32_t w2, const uint32_t *ph, const uint32_t *tg, const int32_t *g, uint32_t lines)
{
    pdw_t o1, o2;
    const pdw_t *ow[2];
    uint32_t l;
    pd_pair(ow, &o1, &o2, w1, w2, od, omw);
    for (l = 0; l < lines; l++) {
        int32_t a = pd_gap(ow, wp, ph[l], tg[l]), b = clamp(a - pd_gap(ow, wp, ph[l] - inc, tg[l]), -PD_BRIDGE_SL, PD_BRIDGE_SL), k = g[tg[l]] >> 9;
        c[2u * l] += a * k;
        c[2u * l + 1u] += b * k;
    }
}
static void phase_note_on(track_t *t, voice_t *v)
{
    (void)t;
    v->s[2] = v->s[3] = v->s[4] = v->s[5] = v->s[6] = v->s[7] = 0;
    v->ph[1] = 0;
    v->ph[2] = 0;
    v->s[0] = 0;
    v->s[1] = 0;
}

#define PD_RUN(BODY)                                                                                               \
    do {                                                                                                           \
        const uint32_t p = ph >> 16, old = ph;                                                                     \
        i++;                                                                                                       \
        dst[i - 1u] = BODY;                                                                                        \
        inc += (uint32_t)di;                               \
        ph += inc;                                                                                                 \
        if (ph < old) {                                                                                            \
            tg ^= 1u;                                                                                              \
            break;                                                                                                 \
        }                                                                                                          \
    } while (i < n);
static inline __attribute__((always_inline)) int32_t pd_rez1(uint32_t p, uint32_t rez, uint32_t win) { return (((pd_cos((p + ((p * rez) >> 16) * 7u) & 0xFFFFu) * 5) >> 3) * (int32_t)win) >> 16; }
static void pd_line(const pdw_t *const *wp, uint32_t *php, uint32_t inc, int32_t di, uint32_t *tgp, int32_t *dst, uint32_t n)
{
    uint32_t ph = *php, tg = *tgp, i = 0;
    while (i < n) {
        const pdw_t *w = wp[tg];
        if (w->w < 5u) {
            if ((1u << w->w & 13u) && w->b[1] == 65536u)
                PD_RUN(pd_cos(pd_bend1(w, p)))
            else
                PD_RUN(pd_dip(w, p, pd_cos(pd_bend(w, p)), i - 1u))
        } else if (w->pad | w->s[0].st)
            PD_RUN(pd_rez(w, p, pd_win(w->w, p), i - 1u))
        else {
            const uint32_t rez = w->rez;
            if (w->w == 5u)
                PD_RUN(pd_rez1(p, rez, 65535u - p))
            else
                PD_RUN(pd_rez1(p, rez, pd_win(w->w, p)))
        }
    }
    *php = ph;
    *tgp = tg;
}

#define PD_MIX(L)                                                                                                  \
    for (i = 0; i < n; i++) {                                                                                      \
        int32_t s = s1[i], amp;                                                                                    \
        if (L == 1)                                                                                                \
            s = (s + s2[i]) >> 1;                                                          \
        if (L == 2)                                                                                                \
            s = (int32_t)clamp(((int64_t)s * s2[i]) >> 15, -65535, 65535);     \
        amp = m->amp0 + ((x + ((x >> 31) & (CTL - 1))) >> CTL_LOG2);                                              \
        x = (int32_t)((uint32_t)x + (uint32_t)d);                                                                  \
        out[i] += mulq15(mulq15(s, amp), VOICE_FS) << 1;                                                           \
    }

static void pd_mix(int32_t *out, const int32_t *s1, const int32_t *s2, uint32_t n, const vmod_t *m, uint32_t line)
{
    uint32_t i;
    int32_t x = 0, d = m->amp1 - m->amp0;
    if (line == 0)
        PD_MIX(0)
    else if (line == 1)
        PD_MIX(1)
    else
        PD_MIX(2)
}

#ifndef PD_XF
#define PD_XF 2000
#endif
static inline uint32_t pd_far(uint32_t os, uint32_t dcw) { int32_t d = (int32_t)dcw + 1 - (int32_t)(os & 65535u); return os && (d > PD_XF || d < -PD_XF); }
static inline int32_t pd_xw(uint32_t i) { int32_t x = (int32_t)(i + 1u) * 993, q = (x * x) >> 15; return 32768 - 3 * q + 2 * ((q * x) >> 15); }

static void (*volatile const pd_pair_x)(const pdw_t **, pdw_t *, pdw_t *, uint32_t, uint32_t, uint32_t, uint32_t) = pd_pair;
static void (*volatile const pd_glide_x)(pdw_t *, uint32_t, uint32_t) = pd_glide;
static void (*volatile const pd_seam_x)(int32_t *, const pdw_t *const *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, const uint32_t *, const uint32_t *, const int32_t *, uint32_t) = pd_seam;
static int32_t (*volatile const pd_sl_x)(int32_t *, int32_t, int32_t) = pd_sl;
static __attribute__((noinline)) void pd_olds(const pdw_t **ow, pdw_t *o1, pdw_t *o2, const pdw_t *const *wp, uint32_t w1, uint32_t w2, uint32_t os)
{
    pd_pair_x(ow, o1, o2, w1, w2, (os & 65535u) - 1u, os >> 16);
    if (ow[0]->w >= 5u)
        ow[0] = wp[0];
    if (ow[1]->w >= 5u)
        ow[1] = wp[1];
}

static void (*volatile const pd_line_x)(const pdw_t *const *, uint32_t *, uint32_t, int32_t, uint32_t *, int32_t *, uint32_t) = pd_line;
static void pd_mold(int32_t *dst, const int32_t *o, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        dst[i] += ((o[i] - dst[i]) * (pd_xw(i) >> 1)) >> 14;
}
static __attribute__((noinline)) void pd_fade(int32_t *dst, const pdw_t *const *ow, uint32_t ph, uint32_t inc, int32_t di, uint32_t tg, uint32_t n)
{
    int32_t o[CTL];
    pd_line_x(ow, &ph, inc, di, &tg, o, n);
    pd_mold(dst, o, n);
}
typedef struct { int32_t h1, h2, g1, g2; } pd_wt_t;
static __attribute__((noinline)) void pd_blend(int32_t *dst, const int32_t *tmp, uint32_t ph, uint32_t inc, int32_t di, uint32_t tg, const pd_wt_t *w, uint32_t n)
{
    int32_t h1 = w->h1, h2 = w->h2;
    uint32_t i;
    for (i = 0; i < n; i++) {
        const uint32_t old = ph;
        h1 += w->g1, h2 += w->g2;
        dst[i] += ((tmp[i] - dst[i]) * ((tg ? h2 : h1) >> CTL_LOG2)) >> 15;
        inc += (uint32_t)di;
        ph += inc;
        tg ^= ph < old;
    }
}
typedef struct { const pdw_t *const *wp[2]; uint32_t w[2][2], os; int32_t di; const pd_wt_t *wt; } pd_farm_t;
static __attribute__((noinline)) void phase_far_m(const pd_farm_t *a, int32_t *d, int32_t *tmp, uint32_t ph, uint32_t inc, uint32_t tg, uint32_t n)
{
    pdw_t o1, o2;
    const pdw_t *ow[2];
    uint32_t k, i;
    for (k = 0; k < 2u; k++) {
        uint32_t p = ph, t = tg, ic = inc;
        int32_t h1 = a->wt->h1, h2 = a->wt->h2;
        pd_olds(ow, &o1, &o2, a->wp[k], a->w[k][0], a->w[k][1], a->os);
        pd_line_x(ow, &p, ic, a->di, &t, tmp, n);
        p = ph, t = tg;
        for (i = 0; i < n; i++) {
            const uint32_t old = p;
            const int32_t x = pd_xw(i) >> 1;
            int32_t h;
            h1 += a->wt->g1, h2 += a->wt->g2;
            h = (t ? h2 : h1) >> CTL_LOG2;
            d[i] += (k ? tmp[i] * ((x * h) >> 15) : tmp[i] * (x - ((x * h) >> 15)) - d[i] * x) >> 14;
            ic += (uint32_t)a->di;
            p += ic;
            t ^= p < old;
        }
    }
}

typedef struct { const pdw_t *const *wp; uint32_t w1, w2, os, i0, inc2; int32_t di; } pd_far_t;
static __attribute__((noinline)) void phase_far(const pd_far_t *a, const voice_t *v, int32_t *s1, int32_t *s2, uint32_t n)
{
    pdw_t o1, o3;
    const pdw_t *ow[2];
    pd_olds(ow, &o1, &o3, a->wp, a->w1, a->w2, a->os);
    pd_fade(s1, ow, v->ph[0], a->i0, a->di, (uint32_t)v->s[0], n);
    if (s2)
        pd_fade(s2, ow, v->ph[1], a->inc2, a->di, (uint32_t)(v->s[1] & 1), n);
}
static __attribute__((noinline)) void phase_render_m(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = m->p;
    uint32_t w1 = (uint32_t)p[P_E0] & 7u, w2 = (uint32_t)p[P_E1], i;
    const uint32_t fw1 = MXF(t).on ? MXF(t).w[MX_E0] : 0u, fw2 = MXF(t).on ? MXF(t).w[MX_E0 + 1u] : 0u;
    uint32_t x1 = fw1 ? (uint32_t)MXF(t).b[MX_E0] & 7u : w1, x2 = fw2 ? (uint32_t)MXF(t).b[MX_E0 + 1u] : w2;
    int32_t g1 = (int32_t)fw1, g2 = fw2 ? (int32_t)fw2 : !w2 && !x2 ? g1 : 0, h1, h2;
    w2 = w2 ? w2 - 1u : w1, x2 = x2 ? x2 - 1u : x1;
    h1 = mx_line_x(&v->s[4], &w1, &x1, &g1);
    h2 = mx_line_x(&v->s[7], &w2, &x2, &g2);
    w2 = w2 == w1 ? 0u : w2 + 1u, x2 = x2 == x1 ? 0u : x2 + 1u;
    int32_t depth = pd_sl_x(&v->s[2], (p[P_E2] << 8) + m->shape - (64 << 8) + 65536, 256) - 65536 + m->cutoff + mulq15(m->envq15, pd_sl_x(&v->s[3], p[P_E3] * 256, 256));
    uint32_t dcw, inc = m->inc, inc2;
    const uint32_t i0 = v->ph[2] ? v->ph[2] : inc;
    const int32_t di = (int32_t)(inc - i0) >> CTL_LOG2;
    int32_t det = p[P_E4], ring = p[P_E5], lt = det != 0 || ring ? 256 : 0, lw = v->s[6] && !ring ? v->s[6] - 1 : lt, line2 = lt | lw;
    int32_t d16 = det * 16 / 100, rem = det * 16 - d16 * 100;
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1];
    uint32_t tg0 = (uint32_t)v->s[0], tg1 = (uint32_t)v->s[1] & 1u;
    const uint32_t o2 = (uint32_t)v->s[1] >> 1;
    pdw_t b1, b2, c1, c2;
    const pdw_t *bp[2], *cp[2];
    depth = clamp(depth, 0, 127 << 8);
    dcw = (uint32_t)depth * 65535u / (127u << 8);
    dcw = (dcw * 56000u) >> 16;
    inc2 = pitch_inc(clamp(m->pitch16 + d16, 0, 2047));
    inc2 += (uint32_t)((int32_t)(inc2 >> 12) * (rem * 2367 / 16000 + m->fine));
    const uint32_t os = (uint32_t)v->s[5], mw = pd_mw(inc);
    v->ph[2] = inc;
    inc2 += i0 - inc;
    inc = i0;
    pd_pair_x(bp, &b1, &b2, w1, w2, dcw, mw);
    pd_pair_x(cp, &c1, &c2, x1, x2, dcw, mw);
    int32_t sc[4] = {0, 0, 0, 0};
    pd_glide_x(&b1, os, o2);
    pd_glide_x(&c1, os, o2);
    if (bp[1] != &b1)
        pd_glide_x(&b2, os, o2);
    if (cp[1] != &c1)
        pd_glide_x(&c2, os, o2);
    const uint32_t far = pd_far(os, dcw);
    if (!far && os && (os & 65535u) - 1u != dcw) {
        const uint32_t sp[2] = {ph0, ph1}, st[2] = {tg0, tg1};
        const int32_t ga[2] = {32768 - h1, 32768 - h2}, gb[2] = {h1, h2};
        pd_seam_x(sc, bp, (os & 65535u) - 1u, os >> 16, inc, w1, w2, sp, st, ga, line2 ? 2u : 1u);
        pd_seam_x(sc, cp, (os & 65535u) - 1u, os >> 16, inc, x1, x2, sp, st, gb, line2 ? 2u : 1u);
    }
    v->s[5] = (int32_t)((dcw + 1u) | mw << 16);
    const pd_wt_t wt = {h1 << CTL_LOG2, h2 << CTL_LOG2, g1 - h1, g2 - h2};
    int32_t s1[CTL], s2[CTL], tmp[CTL];
    uint32_t k;
    for (k = 0; k < (line2 ? 2u : 1u); k++) {
        int32_t *d = k ? s2 : s1;
        uint32_t *ph = k ? &ph1 : &ph0, *tg = k ? &tg1 : &tg0, p0 = *ph, t0 = *tg;
        const uint32_t ic = k ? inc2 : inc;
        int32_t c = sc[2u * k], e = sc[2u * k + 1u];
        uint32_t p2 = p0, t2 = t0;
        pd_line_x(bp, ph, ic, di, tg, d, n);
        pd_line_x(cp, &p2, ic, di, &t2, tmp, n);
        pd_blend(d, tmp, p0, ic, di, t0, &wt, n);
        if (far && !(bp[0]->w >= 5u && bp[1]->w >= 5u && cp[0]->w >= 5u && cp[1]->w >= 5u)) {
            const pd_farm_t fa = {{bp, cp}, {{w1, w2}, {x1, x2}}, os, di, &wt};
            phase_far_m(&fa, d, tmp, p0, ic, t0, n);
        } else if (c | e)
            for (i = 0; i < n; i++) {
                d[i] += c >> 6;
                c += e;
                e -= (c >> 4) + (e >> 1);
            }
    }
    AMP_RAMP(m);
    for (i = 0; i < n; i++) {
        int32_t s = s1[i];
        if (line2) {
            s = ring ? (int32_t)clamp(((int64_t)s * s2[i]) >> 15, -65535, 65535) : s + (((s2[i] - s) * lw) >> 9);
            lw += lt > lw ? 1 : lt < lw ? -1 : 0;
        }
        out[i] += voice_amp_r(s, AMP_NEXT()) << 1;
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->s[0] = (int32_t)tg0;
    v->s[1] = (int32_t)(tg1 | (os & 65535u) << 1);
    v->s[6] = lw + 1;
}

static __attribute__((noinline)) void phase_go(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m) { phase_render_m(t, v, out, n, m); }
static inline uint32_t pd_rezs(const pdw_t *const *wp) { return wp[0]->w >= 5u && wp[1]->w >= 5u; }
static __attribute__((noinline)) void phase_far_go(const pd_far_t *a, const voice_t *v, int32_t *s1, int32_t *s2, uint32_t n) { phase_far(a, v, s1, s2, n); }

static __attribute__((noinline)) void phase_render_0(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = m->p;
    uint32_t w1 = (uint32_t)p[P_E0] & 7u, w2 = (uint32_t)p[P_E1];
    int32_t depth = pd_sl(&v->s[2], (p[P_E2] << 8) + m->shape - (64 << 8) + 65536, 256) - 65536 + m->cutoff + mulq15(m->envq15, pd_sl(&v->s[3], p[P_E3] * 256, 256));
    int32_t det = p[P_E4], ring = p[P_E5];
    uint32_t dcw, line = det != 0 || ring ? 1u + (uint32_t)(ring != 0) : 0u;
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], tg0 = (uint32_t)v->s[0], tg1 = (uint32_t)v->s[1] & 1u, o2 = (uint32_t)v->s[1] >> 1;
    pdw_t b1, b2;
    const pdw_t *wp[2];
    int32_t s1[CTL], s2[CTL], c1 = 0, c2 = 0, e1 = 0, e2 = 0, lt = line ? 256 : 0, lw = v->s[6] && line < 2u ? v->s[6] - 1 : lt;
    uint32_t i;
    if (lw)
        line |= !line;
    depth = clamp(depth, 0, 127 << 8);
    dcw = (uint32_t)depth * 65535u / (127u << 8);
    dcw = (dcw * 56000u) >> 16;
    const uint32_t i0 = v->ph[2] ? v->ph[2] : m->inc;
    const int32_t di = (int32_t)(m->inc - i0) >> CTL_LOG2;
    const uint32_t os = (uint32_t)v->s[5], mw = pd_mw(m->inc);
    pd_pair(wp, &b1, &b2, w1, w2, dcw, mw);
    pd_glide(&b1, os, o2);
    if (wp[1] != &b1)
        pd_glide(&b2, os, o2);
    const uint32_t far = pd_far(os, dcw);
    if (!far && os && (uint32_t)(dcw - (os & 65535u) + 1u + PD_BRIDGE_MIN) > 2u * PD_BRIDGE_MIN) {
        const uint32_t sp[2] = {ph0, ph1}, st[2] = {tg0, tg1};
        const int32_t one[2] = {32768, 32768};
        int32_t c[4] = {0, 0, 0, 0};
        pd_seam(c, wp, (os & 65535u) - 1u, os >> 16, i0, w1, w2, sp, st, one, line ? 2u : 1u);
        c1 = c[0], e1 = c[1], c2 = c[2], e2 = c[3];
    }
    v->s[5] = (int32_t)((dcw + 1u) | mw << 16);
    pd_line(wp, &ph0, i0, di, &tg0, s1, n);
    uint32_t inc2 = 0;
    if (line) {
        int32_t d16 = (det * 16 * 5243) >> 19, rem = det * 16 - d16 * 100;
        inc2 = pitch_inc(clamp(m->pitch16 + d16, 0, 2047));
        inc2 += (uint32_t)((int32_t)(inc2 >> 12) * (((rem * 155132) >> 20) + m->fine));
        inc2 += i0 - m->inc;
        pd_line(wp, &ph1, inc2, di, &tg1, s2, n);
    }
    if (far && !pd_rezs(wp)) {
        const pd_far_t a = {wp, w1, w2, os, i0, inc2, di};
        phase_far_go(&a, v, s1, line ? s2 : 0, n);
    }
    if (c1 | c2 | e1 | e2)
        for (i = 0; i < n; i++) {
            s1[i] += c1 >> 6;
            c1 += e1;
            e1 -= (c1 >> 4) + (e1 >> 1);
            if (line) {
                s2[i] += c2 >> 6;
                c2 += e2;
                e2 -= (c2 >> 4) + (e2 >> 1);
            }
        }
    if (lw != lt)
        for (i = 0; i < n; i++)
            s2[i] = s1[i] + (((s2[i] - s1[i]) * (lw + (lt - lw > 0 ? (int32_t)i : -(int32_t)i))) >> 8);
    if (lw != lt)
        lw += lt > lw ? (int32_t)CTL : -(int32_t)CTL;
    v->s[6] = lw + 1;
    pd_mix(out, s1, s2, n, m, line);
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->ph[2] = m->inc;
    v->s[0] = (int32_t)tg0;
    v->s[1] = (int32_t)(tg1 | (os & 65535u) << 1);
}

static void phase_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    if ((MXF(t).on && (MXF(t).w[MX_E0] | MXF(t).w[MX_E0 + 1u])) || ((v->s[4] | v->s[7]) & 0xFFFF))
        phase_go(t, v, out, n, m);
    else
        phase_render_0(t, v, out, n, m);
}

static const preset_t PHASE_PRESETS[] = {
    {"BRASS", {0, 0, 30, 90, 0, 0, 0, 0}, {8, 70, 90, 40}, 0, 0, FX(0, 20, 20, 40), PAT(6)},
    {"ORGAN", {3, 0, 40, 0, 0, 0, 0, 0}, {0, 127, 127, 30}, 0, 0, FX(0, 40, 0, 30), PAT(6)},
    {"STRING", {0, 4, 50, 40, 12, 0, 0, 0}, {40, 90, 100, 70}, 0, 0, FX(0, 50, 20, 60), PAT(5)},
    {"RESO", {5, 0, 60, 60, 0, 0, 0, 0}, {0, 70, 30, 60}, 0, 0, FX(0, 0, 40, 40), PAT(1)},
    {"BELL", {6, 0, 80, 50, 0, 0, 0, 0}, {0, 95, 0, 90}, 0, 0, FX(0, 0, 30, 70), PAT(7)},
    {"WIRE", {4, 7, 70, 40, 7, 0, 0, 0}, {10, 80, 80, 60}, 0, 0, FX(15, 30, 30, 40), PAT(4)},
};

static const engine_t ENG_PHASE = {
    .name = "PHASE",
    .page_title = {"PHS", "LINE"},
    .edit = {
        {"WAVE 1", F_ENUM, 0, 7, 0, N_PD_WAVE, 0},
        {"WAVE 2", F_ENUM, 0, 8, 0, N_PD_WAVE2, 0},
        {"DCW", F_PCT, 0, 127, 60, 0, 0},
        {"ENV", F_PCT, 0, 127, 64, 0, 0},
        {"DTN", F_INT, 0, 127, 0, 0, "ct"},
        {"LINE", F_ENUM, 0, 1, 0, N_PD_LINE, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
    },
    .presets = PHASE_PRESETS,
    .npresets = NELEM(PHASE_PRESETS),
    .note_on = phase_note_on,
    .render = phase_render,
    .knob = {P_E2, P_E3, P_E4, P_REL},
    .keep = 0x91,                
    .ufilt = 1,
};
