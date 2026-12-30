/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments; (C) 2026 OSCILL/R (DUELL) */
enum { AW_SAW, AW_SQR, AW_TRI, AW_SIN, AW_PLS, AW_FOLD, AW_ST, AW_PS, AW_NOI, AW_N };
#define AN_SYNC 1
#define AN_RING 2

static __attribute__((noinline)) int32_t mx_line(int32_t *st, uint32_t *a, uint32_t *b, int32_t *w)
{
    uint32_t o = (uint32_t)*st, oa = o >> 16 & 63u, ob = o >> 22 & 63u;
    int32_t ow = (int32_t)(o & 0xFFFFu), x = *w;
    if (!x)
        *b = *a;
    *st = (int32_t)(1u << 31 | *b << 22 | *a << 16 | (uint32_t)x);
    if (!o)
        return x;
    if (x) {
        if (oa == *a && (ob == *b || !ow))
            return ow;
        return !ow && oa == *b ? 32768 : x;
    }
    if (ow && (oa == *a || ob == *a)) {
        *w = oa == *a ? 0 : 32768;
        *a = oa, *b = ob;
        return ow;
    }
    return 0;
}
static int32_t (*volatile const mx_line_x)(int32_t *, uint32_t *, uint32_t *, int32_t *) = mx_line;

typedef struct {
    uint32_t pw, dw;
    int32_t fg, df;
    int32_t *nst;
    int32_t g, d;
    uint32_t sl;
    uint32_t j[CTL + 2];
    uint32_t n;
    uint32_t flip;
} an_blk_t;
typedef struct {
    uint32_t ph, inc;
    uint32_t a, b;
    int32_t w0, w1;
    int32_t g0, g1;
    int32_t nz;
} an_osc_t;

static inline int32_t an_frac(uint32_t past, uint32_t inc)
{
    uint32_t d = inc >> 15, x;
    if (!d)
        return 0;
    x = past / d;
    return x > 32767u ? 32767 : (int32_t)x;
}
static inline __attribute__((always_inline)) void an_put(uint32_t *j, int32_t c0, int32_t c1, uint32_t t)
{
    j[0] += (uint32_t)c0;
    j[1] += t + (uint32_t)c1 - (uint32_t)c0;
    j[2] -= (uint32_t)c1;
}
static inline __attribute__((always_inline)) void an_blep(uint32_t *j, int32_t h0, int32_t h, int32_t x, uint32_t t)
{
    int32_t y = 32767 - x;
    an_put(j, (h0 * ((x * x) >> 15)) >> 2, -((h * ((y * y) >> 15)) >> 2), t);
}
static inline int32_t an_m(uint32_t a, int32_t g) { return (int32_t)(((int64_t)(int32_t)a * g) >> 18); }
static inline int32_t an_tri16(uint32_t ph) { return (int32_t)(((ph & 0x80000000u) ? ~ph : ph) >> 15) & 0xFFFF; }
static inline int32_t an_st(uint32_t ph) { return ((int32_t)(ph >> 16) & an_tri16(ph)) - 16384; }
static inline int32_t an_ps(uint32_t ph, uint32_t pw)
{
    int32_t duty = (int32_t)(pw >> 17);
    return (ph >= pw ? (int32_t)(ph >> 16) : 0) - (32768 - ((duty * duty) >> 15));
}
static inline int32_t an_pls(uint32_t ph, uint32_t pw) { return (ph < pw ? 65535 : 0) - (int32_t)(pw >> 16); }
static inline __attribute__((always_inline)) int32_t an_abs(int32_t x) { return x < 0 ? -x : x; }
static inline __attribute__((always_inline)) int32_t an_tri(uint32_t ph) { return an_abs((int32_t)ph >> 15) - 32768; }
#define AN_FK(fg) (256 + (((fg) >> 8) * 903 >> 14))
static inline __attribute__((always_inline)) int32_t an_fold(uint32_t ph, int32_t k) { return an_tri((uint32_t)((an_tri(ph) * k >> 8) + 32768) << 15); }

static __attribute__((noinline)) void an_steps(an_blk_t *c, uint32_t r, uint32_t inc, uint32_t dn, uint32_t i, uint32_t e, uint32_t lin, uint32_t tri)
{
    if (!(inc >> 15) || (inc < 1u << 27 && ~r >= inc * (e - i)))
        return;
    for (;; i++) {
        uint32_t m = ~r / inc, t = 0;
        int32_t g, x;
        i += m;
        if (i >= e)
            return;
        r += inc * (m + 1u);
        x = an_frac(r, inc);
        g = (c->g + c->d * (int32_t)(i + 1u)) >> CTL_LOG2;
        if (dn)
            g = -g;
        if (!tri) {
            if (lin)
                t = (uint32_t)g << 14;
            an_blep(c->j + i, i == c->flip ? -g : g, g, x, t);
        } else {
            int32_t h = ((int32_t)(inc >> 15) * g) >> 15, y = 32767 - x;
            if (lin) {
                uint32_t ds = (uint32_t)an_m(inc << 2, g), k;
                t = (uint32_t)an_m(r << 2, g);
                for (k = i + 2u; k <= c->n; k++)
                    c->j[k] += ds;
            }
            an_put(c->j + i, ((i == c->flip ? -h : h) * ((((x * x) >> 15) * x >> 15) * 5461 >> 15)) >> 1, (h * ((((y * y) >> 15) * y >> 15) * 5461 >> 15)) >> 1, t);
        }
    }
}
static __attribute__((noinline)) void an_edges(an_blk_t *c, uint32_t w, uint32_t ph, uint32_t inc, uint32_t i, uint32_t e, uint32_t lin)
{
    if (w > AW_PLS || w == AW_SIN)
        return;
    an_steps(c, ph, inc, w == AW_SAW, i, e, lin, w == AW_TRI);
    if (w == AW_PLS) {
        uint32_t r = ph - (c->pw + c->dw * i);
        int32_t v = (int32_t)(inc - c->dw);
        if (v < 0)
            an_steps(c, ~r, (uint32_t)-v, 0, i, e, lin, 0);
        else
            an_steps(c, r, (uint32_t)v, 1, i, e, lin, 0);
    } else if (w != AW_SAW) {
        an_steps(c, ph ^ 0x80000000u, inc, 1, i, e, lin, w == AW_TRI);
    }
}

static inline void an_line(an_blk_t *c, uint32_t w, uint32_t ph, uint32_t inc)
{
    const int32_t g = c->g >> CTL_LOG2;
    uint32_t y, s = 0;
    if (w == AW_SAW) {
        y = (uint32_t)an_m(ph ^ 0x80000000u, g), s = (uint32_t)an_m(inc, g);
    } else if (w == AW_TRI) {
        y = (uint32_t)an_m((ph >> 31 ? ~ph << 1 : ph << 1) ^ 0x80000000u, g), s = (uint32_t)an_m(inc << 1, g);
        if (ph >> 31)
            s = 0u - s;
    } else {
        y = (uint32_t)g << 13;
        if (ph >= (w == AW_SQR ? 0x80000000u : c->pw))
            y = 0u - y;
        if (w == AW_PLS)
            y -= (uint32_t)an_m(c->pw ^ 0x80000000u, g), s = 0u - (uint32_t)an_m(c->dw, g);
    }
    c->j[1] += y;
    c->sl += s;
    an_edges(c, w, ph, inc, 0, c->n, 1);
}

static __attribute__((noinline)) int32_t an_pass(an_blk_t *c, uint32_t w, an_osc_t *z, uint32_t ph, uint32_t i, uint32_t e, int32_t l)
{
    const uint32_t inc = z->inc;
    const int32_t d = c->d;
    int32_t g = c->g + d * (int32_t)(i + 1u), y, m = (int32_t)(e - i);
    const int32_t gs = g >> CTL_LOG2;
    uint32_t *j = c->j + i + 1, pw = c->pw + c->dw * (i + 1u), dw = c->dw;
    if (m <= 0)
        return l;
    ph += inc;
#define AN_LOOP(X, S) if (d) do { y = ((X) * (g >> CTL_LOG2)) >> 2; *j++ += (uint32_t)(y - l); l = y; ph += inc; g += d; S; } while (--m); \
                      else do { y = ((X) * gs) >> 2; *j++ += (uint32_t)(y - l); l = y; ph += inc; S; } while (--m); break
    switch (w) {
    case AW_TRI:
        AN_LOOP(an_tri(ph), );
    case AW_SIN:
        AN_LOOP(osc_sine(ph), );
    case AW_ST:
        AN_LOOP(an_st(ph), );
    case AW_FOLD: {
        int32_t dk = c->df * 903 >> 14, k = (AN_FK(c->fg) << 8) + dk * (int32_t)(i + 1u);
        AN_LOOP(an_fold(ph, k >> 8), k += dk);
    }
    case AW_SAW:
        AN_LOOP((int32_t)(ph >> 16) - 32768, );
    case AW_SQR:
        pw = 0x80000000u, dw = 0;
    case AW_PLS:
        AN_LOOP(an_pls(ph, pw), pw += dw);
    case AW_PS: {
        int32_t k = an_ps(0, c->pw), dk = (k - an_ps(0, c->pw + dw * CTL)) * (1024 / (int32_t)CTL);
        k = dk * (int32_t)(i + 1u) - k * 1024;
        AN_LOOP((ph >= pw ? (int32_t)(ph >> 16) : 0) - (k >> 10), (k += dk, pw += dw));
    }
    default:
        do {
            if (((ph - inc) ^ ph) & 0x08000000u)
                z->nz = ((int32_t)(noise32(c->nst) >> 20) - 2048) * 16;
            y = (z->nz * (g >> CTL_LOG2)) >> 2;
            *j++ += (uint32_t)(y - l);
            l = y;
            ph += inc;
            g += d;
        } while (--m);
        break;
    }
#undef AN_LOOP
    return l;
}

static __attribute__((noinline)) int32_t an_wave(uint32_t w, uint32_t ph, uint32_t pw, int32_t fg)
{
    switch (w) {
    case AW_SAW:
        return (int32_t)(ph >> 16) - 32768;
    case AW_SQR:
        return ph >> 31 ? -32768 : 32767;
    case AW_PLS:
        return an_pls(ph, pw);
    case AW_TRI:
        return an_tri(ph);
    case AW_SIN:
        return osc_sine(ph);
    case AW_FOLD:
        return an_fold(ph, AN_FK(fg));
    case AW_ST:
        return an_st(ph);
    }
    return an_ps(ph, pw);
}
static int32_t (*volatile const an_wave_x)(uint32_t, uint32_t, uint32_t, int32_t) = an_wave;

static __attribute__((noinline)) void an_run(an_blk_t *c, an_osc_t *z, uint32_t pm, uint32_t im, uint32_t ring, uint32_t neg)
{
    const uint32_t n = c->n, ph0 = z->ph, inc = z->inc;
    uint32_t k, end = ph0 + inc * n;
    for (k = 0; k < 2u; k++) {
        int32_t l0 = k ? z->w0 : 32768 - z->w0, l1 = k ? z->w1 : 32768 - z->w1, y = 0;
        const uint32_t w = k ? z->b : z->a;
        c->flip = ~0u;
        uint32_t ph = ph0, r = pm, i = 0, s = 0, q = im;
        l0 = (l0 * (z->g0 >> 1)) >> 14;
        l1 = (l1 * (z->g1 >> 1)) >> 14;
        if (!(l0 | l1))
            continue;
        c->g = l0 << CTL_LOG2;
        c->d = l1 - l0;
        if (!q && !c->d && (w <= AW_TRI || w == AW_PLS) && (w != AW_TRI || inc < 1u << 27)) {
            an_line(c, w, ph, inc);
            continue;
        }
        if (!ring && w == AW_NOI)
            q = 0;
        if (neg)
            c->g = -c->g, c->d = -c->d;
        for (;;) {
            uint32_t e = n, m = 0;
            if (q) {
                m = ~r / q;
                if (m < n - i - s)
                    e = i + s + m;
            }
            if (ring || !s)
                an_edges(c, w, ph, inc, i, e, 0);
            else
                an_edges(c, w, ph + inc, inc, i + 1u, e, 0);
            y = an_pass(c, w, z, ph, i, e, y);
            ph += inc * (e - i);
            if (e == n)
                break;
            {
                const uint32_t pw = c->pw + c->dw * (e + 1u);
                const int32_t fg = c->fg + c->df * (int32_t)(e + 1u);
                int32_t v, x;
                r += q * (m + 1u);
                x = an_frac(r, q);
                if (ring) {
                    v = w == AW_NOI ? 0 : 2 * an_wave(w, ph + inc, pw, fg);
                    c->g = -c->g, c->d = -c->d, c->flip = e;
                } else {
                    uint32_t back = (uint32_t)x * (inc >> 15);
                    v = an_wave(w, 0, pw, fg) - an_wave(w, ph + inc - back, pw, fg);
                    ph = back - inc;
                }
                v = ((v >> 1) * ((c->g + c->d * (int32_t)(e + 1u)) >> CTL_LOG2)) >> 15;
                an_blep(c->j + e, v, v, x, 0);
                s = 1;
                i = e;
            }
        }
        end = ph;
    }
    z->ph = end;
}

#ifndef AN_FREE
#define AN_FREE 2
#endif
static void analog_note_on(track_t *t, voice_t *v)
{
    if (!AN_FREE || (AN_FREE == 2 && t->p[P_E6]))
        v->ph[0] = 0;
    v->ph[1] = v->ph[0] + (t->p[P_E6] ? 0x1C000000u : 0x40000000u);
    v->ph[2] = v->ph[0] + 0x38000000u;
    if (!v->s[2])
        v->s[2] = 0x2468ACE + (int32_t)v->age;
    v->s[0] = v->s[1] = v->s[3] = v->s[5] = v->s[6] = v->s[7] = 0;
    if (!v->env && !v->env_out)
        v->s[4] = 0;
}

static void analog_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = m->p;
    static const uint8_t LV[3] = {P_E0, P_E4, P_E6};
    const uint32_t valid = (uint32_t)v->s[1] >> 31, sr = (uint32_t)p[XW_BASE + X_OSYNC], sync = sr & AN_SYNC, ring = sr & AN_RING, os0 = (uint32_t)v->s[0], os1 = (uint32_t)v->s[1], os3 = (uint32_t)v->s[3],
                   os6 = (uint32_t)v->s[6], os7 = (uint32_t)v->s[7];
    const int32_t det = p[P_E3], shp = m->shape - (64 << 8);
    int32_t d1 = p[XW_BASE + X_ODRV], d0 = valid ? (int32_t)(os3 >> 24) : d1, f1 = clamp((p[P_E5] << 8) + shp, 0, 127 << 8), f0 = valid ? (int32_t)(os1 >> 15 & 0x7FFFu) : f1;
    uint32_t i, k, wt = 0, ws = 0, acc;
    an_osc_t o[3];
    an_blk_t u;
    if (n > CTL)
        n = CTL;
    for (k = 0; k < 3u; k++) {
        an_osc_t *z = &o[k];
        uint32_t x = MX_OW1 + k, pr = os6 >> (8u * k);
        int32_t w = MXF(t).on ? MXF(t).w[x] : 0, st;
        const uint32_t arp = m->amask >> k & 1u;
        z->ph = v->ph[k];
        z->a = (uint32_t)p[XW_BASE + X_OW1 + k];
        z->b = w ? MXF(t).b[x] : z->a;
        z->g1 = p[LV[k]];
        if (k < 2u && (st = p[XW_BASE + X_NONE])) {
            const int32_t s = p[P_E0] + p[P_E4], hi = s < 127 ? s : 127;
            const int32_t l2 = clamp(p[P_E4] + st, s - hi, hi);
            z->g1 = k ? l2 : s - l2;
        }
        z->g1 *= 258;
        if (arp)
            z->g1 = mulq15(z->g1, m->again);
        z->g0 = !valid ? z->g1 : (int32_t)(k == 0u ? os0 & 0x7FFFu : k == 1u ? os0 >> 15 & 0x7FFFu : os1 & 0x7FFFu);
        z->nz = (int32_t)((k == 0u ? os3 << 20 : k == 1u ? os3 << 8 : os7 << 4) & 0xFFF00000u) >> 16;
        ws |= (z->b << 4 | z->a) << (8u * k);
        if (w)
            wt = (uint32_t)w;
        st = valid ? (int32_t)(1u << 31 | (pr >> 4 & 15u) << 22 | (pr & 15u) << 16 | ((pr >> 4 & 15u) != (pr & 15u) ? os7 & 0xFFFFu : 0u)) : 0;
        z->w0 = z->w1 = 0;
        if (w | (st & 0xFFFF))
            z->w1 = w, z->w0 = mx_line(&st, &z->a, &z->b, &z->w1);
        if (!(z->g0 | z->g1) && !(k ? k == 2u && ring : sync))
            z->inc = m->inc;
        else if (!k)
            z->inc = arp ? atg_inc(m) : m->inc;
        else
            z->inc = cents_inc(atg_pitch(m, k) + p[P_E0 + k] * 16 + (k == 1u && sync && (z->a < AW_PLS || z->a == AW_ST) ? (shp * 3) >> 8 : 0), k == 1u ? det : -det, m->fine);
    }
    i = (uint32_t)clamp((p[P_E7] << 8) + shp, 768, 32000) << 17;
    u.pw = valid ? (uint32_t)v->s[5] : i;
    u.dw = (uint32_t)((int32_t)(i >> CTL_LOG2) - (int32_t)(u.pw >> CTL_LOG2));
    v->s[5] = (int32_t)i;
    u.fg = f0 << 8;
    u.df = ((f1 - f0) * 256) / (int32_t)CTL;
    u.nst = &v->s[2];
    u.sl = 0;
    u.n = n;
    for (i = 0; i < n + 2u; i++)
        u.j[i] = 0;
    acc = (uint32_t)v->s[4];
    u.j[1] = 0u - acc;
    {
        const uint32_t p1 = o[0].ph, p3 = o[2].ph;
        an_run(&u, &o[0], p3 << 1, ring ? o[2].inc << 1 : 0u, 1, ring ? p3 >> 31 : 0u);
        an_run(&u, &o[1], p1, sync ? o[0].inc : 0u, 0, 0);
        an_run(&u, &o[2], 0, 0, 0, 0);
    }
    acc -= u.sl;
    {
        int32_t am = m->amp0 * VOICE_FS;
        const int32_t ad = (m->amp1 - m->amp0) * VOICE_FS / (int32_t)CTL;
        if (!(d0 | d1)) {
            for (i = 0; i < n; i++) {
                acc += u.sl + u.j[i];
                out[i] += ((int32_t)acc >> 15) * (am >> 15) >> 12;
                am += ad;
            }
        } else {
            int32_t g = (32768 + (d0 ? d0 : d1) * 512) << 5, dg = d0 && d1 ? (d1 - d0) * 512 : 0, w = d0 ? 1024 : 0, dw = ((d1 ? 1024 : 0) - w) / 32;
            for (i = 0; i < n; i++) {
                int32_t x, y;
                acc += u.sl + u.j[i];
                g += dg;
                w += dw;
                y = softclip((((int32_t)acc >> 16) * (g >> 7)) >> 10);
                if (w < 1024)
                    x = (int32_t)acc >> 13, y = x + (((y - x) >> 2) * w >> 8);
                out[i] += (y >> 2) * (am >> 15) >> 12;
                am += ad;
            }
        }
    }
    v->s[4] = (int32_t)(acc + u.sl + u.j[n]);
    for (k = 0; k < 3u; k++)
        v->ph[k] = o[k].ph;
    v->s[0] = (int32_t)((uint32_t)o[0].g1 | (uint32_t)o[1].g1 << 15);
    v->s[1] = (int32_t)(1u << 31 | (uint32_t)f1 << 15 | (uint32_t)o[2].g1);
    v->s[3] = (int32_t)((uint32_t)d1 << 24 | ((uint32_t)o[1].nz >> 4 & 0xFFFu) << 12 | ((uint32_t)o[0].nz >> 4 & 0xFFFu));
    v->s[6] = (int32_t)ws;
    v->s[7] = (int32_t)(((uint32_t)o[2].nz >> 4 & 0xFFFu) << 16 | wt);
}

static const preset_t ANALOG_PRESETS[] = {
#if __has_include("an_presets_host.h")
#define AN_PRESETS_ROWS
#include "an_presets_host.h"
#undef AN_PRESETS_ROWS
#else
    {"SAW LEAD", {63, 0, 0, 12, 64, 64, 0, 64}, {4, 70, 100, 50}, 20, 1, FX(0, 10, 45, 30), PAT(4)},
#endif
};

static const uint8_t ANALOG_UIORD[8] = {1, 2, 3, 7, 5, 0, 4, 6};

static const engine_t ENG_ANALOG = {
    .name = "ANALOG",
    .keep = 0xFF,
    .page_title = {"OSC", "TONE"},
    .edit = {
        {"LVL1", F_PCT, 0, 127, 64, 0, 0},
        {"INT2", F_SEMI, -36, 36, 0, 0, 0},
        {"INT3", F_SEMI, -36, 36, -12, 0, 0},
        {"DTN", F_INT, 0, 127, 10, 0, "ct"},
        {"LVL2", F_PCT, 0, 127, 64, 0, 0},
        {"FOLD", F_PCT, 0, 127, 64, 0, 0},
        {"LVL3", F_PCT, 0, 127, 0, 0, 0},
        {"PW", F_PCT, 0, 127, 64, 0, 0},
    },
    .presets = ANALOG_PRESETS,
    .npresets = NELEM(ANALOG_PRESETS),
    .note_on = analog_note_on,
    .render = analog_render,
    .knob = {P_FREEA, P_FREEB, P_ATK, P_REL},
    .uiord = ANALOG_UIORD,
    .atgt = ATG_ANALOG,
    .ufilt = 1,
};
