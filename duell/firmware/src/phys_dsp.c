/* SPDX-License-Identifier: MIT
 * Copyright (c) 2020 Electrosmith, Corp, Emilie Gillet
 * Ported to fixed-point C for Felucca, 2026: Leo Kuroshita (@kurogedelic), Hügelton Instruments
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER */
/* Physical models of DaisySP (Source/PhysicalModeling, Filters, Noise, Utility; MIT) in fixed */

#define PX_NMODE 12
#define PX_LINE 512
#define PX_LMASK (PX_LINE - 1)
#define PX_SLINE 128
#define PX_SMASK (PX_SLINE - 1)
#define PX_ONE (1 << 20)

static inline int32_t px_m(int32_t a, int32_t b, int sh) { return (int32_t)(((int64_t)a * b) >> sh); }
static inline int32_t px_clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

static inline uint32_t px_rand(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}

static int32_t px_sin(uint32_t ph)
{
    uint32_t q = ph >> 30, r = ph & 0x3FFFFFFFu;
    int32_t t, t2, p;
    if (q & 1u)
        r = 0x40000000u - r;
    t = (int32_t)r;
    t2 = px_m(t, t, 30);
    p = 172272;
    p = 5026995 - px_m(t2, p, 30);
    p = 85569306 - px_m(t2, p, 30);
    p = 693598668 - px_m(t2, p, 30);
    p = 1686629713 - px_m(t2, p, 30);
    p = px_m(t, p, 30);
    return q & 2u ? -p : p;
}

static uint32_t px_exp2(int32_t x)
{
    int32_t i = x >> 16;
    int64_t f = (int64_t)(x & 0xFFFF) << 14, p = 16377;
    if (i < -16)
        return 0;
    if (i > 14)
        return 0xFFFFFFFFu;
    p = 165394 + ((f * p) >> 30);
    p = 1431680 + ((f * p) >> 30);
    p = 10327387 + ((f * p) >> 30);
    p = 59597083 + ((f * p) >> 30);
    p = 257941248 + ((f * p) >> 30);
    p = 744261118 + ((f * p) >> 30);
    p = (1 << 30) + ((f * p) >> 30);
    return i >= -14 ? (uint32_t)(p >> (14 - i)) : (uint32_t)(p >> 28) >> (-14 - i);
}

static int32_t px_fasttan(uint32_t f)
{
    int64_t x = f >> 1, x2 = (x * x) >> 31;
    int64_t p = 169584874 + ((935957068 * x2) >> 31);
    p = 52707179 + ((x2 * p) >> 31);
    return (int32_t)((x * p) >> 27);
}

static int32_t px_atan(int32_t x)
{
    int32_t x2 = px_m(x, x, 30), p = 12585543;
    p = 56536072 - px_m(x2, p, 30);
    p = 125018842 - px_m(x2, p, 30);
    p = 207815708 - px_m(x2, p, 30);
    p = 357151731 - px_m(x2, p, 30);
    p = 1073717407 - px_m(x2, p, 30);
    return px_m(x, p, 30);
}

static uint32_t px_isqrt64(uint64_t v)
{
    uint64_t r = 0, b = (uint64_t)1 << 62;
    while (b > v)
        b >>= 2;
    while (b) {
        if (v >= r + b) {
            v -= r + b;
            r = (r >> 1) + b;
        } else {
            r >>= 1;
        }
        b >>= 2;
    }
    return (uint32_t)r;
}

typedef struct { int32_t g, rpg, gh; } px_svf_t;

static void px_svf_coef(px_svf_t *c, uint32_t f, uint32_t q8)
{
    int32_t g = px_fasttan(f);
    uint32_t r = (uint32_t)((((uint64_t)1 << 36) + q8 - 1u) / q8);
    uint64_t den = ((uint64_t)1 << 28) + (((uint64_t)r * (uint32_t)g) >> 28) + (((uint64_t)g * (uint32_t)g) >> 28);
    uint32_t d24 = (uint32_t)((den + 15u) >> 4);
    uint32_t h = (uint32_t)(((uint64_t)1 << 54) / d24);
    c->g = g;
    c->rpg = (int32_t)(r + (uint32_t)g);
    c->gh = (int32_t)(((uint64_t)h * (uint32_t)g) >> 28);
}

typedef struct { int32_t freq, damp, drive; } px_csvf_t;
typedef struct { int32_t low, band; } px_csvf_st_t;

static void px_csvf_coef(px_csvf_t *c, uint32_t f, int32_t res, int32_t pre_drive)
{
    uint32_t fc = f > 0x55555555u ? 0x55555555u : f;
    uint32_t a = fc >> 1 > 0x40000000u ? 0x40000000u : fc >> 1;
    int32_t fr = px_sin(a >> 1) << 1;
    int32_t r4 = 0, d1, d2;
    if (res > 0) {
        r4 = (int32_t)px_isqrt64((uint64_t)res << 16);
        r4 = (int32_t)px_isqrt64((uint64_t)r4 << 16);
    }
    d1 = (65536 - r4) << 13;
    if (fr > 0) {
        uint64_t inv = ((uint64_t)1 << 59) / (uint32_t)fr;
        d2 = inv > (1u << 30) ? 2 << 28 : (int32_t)inv - (fr >> 3);
        if (d2 > 2 << 28)
            d2 = 2 << 28;
    } else {
        d2 = 2 << 28;
    }
    c->freq = fr;
    c->damp = d1 < d2 ? d1 : d2;
    c->drive = (int32_t)(((int64_t)pre_drive * res) >> 2);
}

static inline void px_csvf_pass(const px_csvf_t *c, px_csvf_st_t *s, int32_t in)
{
    int32_t b = s->band, notch = in - px_m(c->damp, b, 28), high, b3;
    s->low += px_m(c->freq, b, 30);
    high = notch - s->low;
    b3 = (int32_t)(((int64_t)px_m(b, b, 20) * b) >> 20);
    s->band = b + px_m(c->freq, high, 30) - px_m(c->drive, b3, 30);
}

typedef struct { int32_t g, rpg, gh, a; } px_mode_t;
typedef struct {
    int32_t s[PX_NMODE][2];
    int32_t e1, e2;
    uint32_t rng;
    int32_t benv;
    uint8_t trig, on;
    uint8_t mv;
    int32_t key[4];
    px_mode_t o[PX_NMODE];
} px_modal_t;

typedef struct {
    px_mode_t m[PX_NMODE];
    uint32_t n;
    px_svf_t ex;
    int32_t strike;
    uint32_t dust_thr;
    uint32_t dust_inv;
    int32_t dust_gain;
    int32_t dust_dc;
} px_modal_blk_t;

static int32_t px_stiff(int32_t s)
{
    if (s < 16384)
        return -((16384 - s) >> 2);
    if (s < 19661)
        return 0;
    if (s < 58982)
        return (int32_t)(((int64_t)(s - 19661) * 109227) >> 16);
    s = (s - 58982) * 10;
    s = px_m(s, s, 16);
    return 98304 - (px_sin(((uint32_t)s << 15) + 0x40000000u) >> 15);
}

static __attribute__((noinline)) void px_modal_exciter(px_modal_blk_t *B, px_modal_t *M, uint32_t f0c, int32_t brightness,
                                                       int32_t b, int32_t d, int32_t accent, int32_t bow)
{
    uint32_t cut;
    uint64_t fr;
    int32_t ex;
    ex = (int32_t)(((int64_t)px_m(brightness, 131072 - brightness, 16) - 32768) * (bow ? 36 : 60) / 12);
    fr = ((uint64_t)f0c * (bow ? 4u : 2u) * px_exp2(ex)) >> 16;
    cut = fr > 2143260078u ? 2143260078u : fr < 65536u ? 65536u : (uint32_t)fr;
    px_svf_coef(&B->ex, cut, bow ? 179u : 384u);
    B->strike = 0;
    B->dust_thr = 0;
    if (bow) {
        int32_t dn = px_m(brightness, brightness, 16), df;
        M->trig = 0;
        dn = px_m(dn, dn, 16);
        df = 3 + px_m(dn, 65533, 16);
        B->dust_thr = (uint32_t)df * 19661u;
        B->dust_inv = (uint32_t)(((uint64_t)1 << 47) / B->dust_thr);
        B->dust_gain = px_m(px_m(px_m(262144 - 3 * df, accent, 16), bow, 16), (int32_t)px_exp2(-px_m(d, 217579, 16)), 16);
        B->dust_dc = (int32_t)(((uint64_t)B->dust_thr * (uint32_t)B->dust_gain) >> 29);
    } else if (M->trig) {
        int32_t amp = px_m(7864 + px_m(5243, accent, 16), 65536 - (d >> 1), 16);
        uint32_t c2 = (uint32_t)(((uint64_t)cut * cut) >> 32);
        uint64_t v = ((uint64_t)(uint32_t)amp * px_exp2((int32_t)(c2 >> 15))) << 16;
        v /= cut;
        B->strike = v > 0x7FFFFFFFu ? 0x7FFFFFFF : (int32_t)v;
        M->trig = 0;
    }
}

static uint64_t px_modal_q(int32_t structure, int32_t b, int32_t d, int32_t *ql)
{
    int32_t bb = px_m(px_m(b, 65536 - px_m(structure, 19661, 16), 16), 65536 - px_m(d, 19661, 16), 16);
    *ql = px_m(px_m(bb, 131072 - bb, 16), 55706, 16) + 9830;
    return ((uint64_t)500 * px_exp2((int32_t)(((int64_t)d * 870537) >> 16))) >> 8;
}

static __attribute__((noinline)) void px_modal_block(px_modal_blk_t *B, px_modal_t *M, uint32_t f0, int32_t structure, int32_t brightness,
                           int32_t damping, int32_t accent, int32_t pos, int32_t bow)
{
    int32_t b = brightness + px_m(accent >> 2, 65536 - brightness, 16);
    int32_t d = damping + px_m(accent >> 2, 65536 - damping, 16);
    int32_t stiff = px_stiff(structure), st2, stretch = 65536, ql;
    uint32_t i, phs;
    uint64_t q8, harm;
    px_modal_exciter(B, M, f0 > 0x40000000u ? 0x40000000u : f0, brightness, b, d, accent, bow);
    f0 = (uint32_t)(((uint64_t)f0 * (uint32_t)(((uint64_t)1 << 32) /
                     (uint32_t)(65536 + stiff + px_m(stiff, stiff < 0 ? 60948 : 64225, 16)))) >> 16);
    q8 = px_modal_q(structure, b, d, &ql);
    st2 = stiff;
    harm = f0;
    phs = 0;
    for (i = 0; i < PX_NMODE; i++) {
        uint64_t mf = (harm * (uint32_t)stretch) >> 16;
        int32_t att, amp;
        if (mf >= 2143260078u)
            break;
        att = 65536 - (int32_t)(mf >> 15);
        amp = px_m(px_sin(phs + 0x40000000u), 16384, 16);
        {
            px_svf_t c;
            px_svf_coef(&c, (uint32_t)mf, (uint32_t)(256u + ((mf * q8) >> 32)));
            B->m[i].g = c.g;
            B->m[i].rpg = c.rpg;
            B->m[i].gh = c.gh;
            B->m[i].a = px_m(amp, att, 18);
        }
        stretch += st2;
        st2 = px_m(st2, st2 < 0 ? 60948 : 64225, 16);
        harm += f0;
        q8 = (q8 * (uint32_t)ql) >> 16;
        phs += (uint32_t)pos << 16;
    }
    B->n = i;
    for (; i < PX_NMODE; i++)
        M->s[i][0] = M->s[i][1] = 0;
    for (i = 0; i < B->n; i++) {
        M->s[i][0] = px_clamp(M->s[i][0], -(1 << 28), 1 << 28);
        M->s[i][1] = px_clamp(M->s[i][1], -(1 << 28), 1 << 28);
    }
}

#define PX_NMEMB 10
static const uint32_t PX_MEMB_IDEAL[PX_NMEMB] = {65536, 104421, 139955, 150432, 173871, 191188, 206797, 229386, 235830, 239039};
static const uint32_t PX_MEMB_LOADED[PX_NMEMB] = {65536, 131072, 196608, 197263, 262144, 261489, 327680, 328991, 326369, 393216};
static const uint8_t PX_MEMB_M[PX_NMEMB] = {0, 1, 2, 0, 3, 1, 4, 2, 0, 5};

static __attribute__((noinline)) void px_memb_block(px_modal_blk_t *B, px_modal_t *M, uint32_t f0, int32_t harm, int32_t brightness,
                                                    int32_t damping, int32_t accent, int32_t pos, int32_t bend)
{
    int32_t b = brightness + px_m(accent >> 2, 65536 - brightness, 16);
    int32_t d = damping + px_m(accent >> 2, 65536 - damping, 16);
    int32_t ql, w[6], pm = pos + (pos >> 1), inv;
    uint32_t i;
    uint64_t q8, f = f0;
    if (M->trig)
        M->benv = 65536;
    if (M->benv) {
        f = (f * px_exp2(px_m(bend, M->benv, 16) / 12)) >> 16;
        M->benv = px_m(M->benv, 64220, 16);
        if (M->benv < 64)
            M->benv = 0;
    }
    if (f > 0x40000000u)
        f = 0x40000000u;
    px_modal_exciter(B, M, (uint32_t)f, brightness, b, d, accent, 0);
    q8 = px_modal_q(0, b, d, &ql);
    w[0] = 65536 - px_m(pos, 39322, 16);
    w[1] = pm > 65536 ? 65536 : pm;
    for (i = 2; i < 6u; i++)
        w[i] = px_m(w[i - 1], w[1], 16);
    for (i = 0; i < PX_NMEMB; i++) {
        uint32_t r = PX_MEMB_IDEAL[i] + (uint32_t)px_m((int32_t)(PX_MEMB_LOADED[i] - PX_MEMB_IDEAL[i]), harm, 16);
        uint64_t mf = (f * r) >> 16;
        px_svf_t c;
        if (mf >= 2143260078u)
            break;
        px_svf_coef(&c, (uint32_t)mf, (uint32_t)(256u + ((mf * q8) >> 32)));
        B->m[i].g = c.g;
        B->m[i].rpg = c.rpg;
        B->m[i].gh = c.gh;
        inv = (int32_t)(((uint64_t)1 << 32) / r);
        B->m[i].a = px_m(px_m(w[PX_MEMB_M[i]] << 14, 65536 - (int32_t)(mf >> 15), 18),
                         px_m(inv, inv, 16), 16);
        q8 = (q8 * (uint32_t)ql) >> 16;
    }
    B->n = i;
    for (; i < PX_NMODE; i++)
        M->s[i][0] = M->s[i][1] = 0;
    for (i = 0; i < B->n; i++) {
        M->s[i][0] = px_clamp(M->s[i][0], -(1 << 28), 1 << 28);
        M->s[i][1] = px_clamp(M->s[i][1], -(1 << 28), 1 << 28);
    }
}

static __attribute__((noinline)) void px_modal_key(px_modal_t *M, int32_t a, int32_t b, int32_t c, int32_t d)
{
    M->mv = M->on && (M->key[0] != a || M->key[1] != b || M->key[2] != c || M->key[3] != d);
    M->key[0] = a, M->key[1] = b, M->key[2] = c, M->key[3] = d;
}
static __attribute__((noinline)) void px_modal_mv(const px_modal_blk_t *B, px_modal_t *M, const int32_t *x, int32_t *out, uint32_t n)
{
    uint32_t i, k;
    for (i = 0; i < n; i++)
        out[i] = 0;
    for (k = 0; k < B->n; k++) {
        const px_mode_t *e = &B->m[k], *f = k < M->on ? &M->o[k] : e;
        int32_t g = f->g, rpg = f->rpg, gh = f->gh, a = f == e ? 0 : f->a, s1 = M->s[k][0], s2 = M->s[k][1];
        int32_t dg = (e->g - g) / (int32_t)n, dr = (e->rpg - rpg) / (int32_t)n, dh = (e->gh - gh) / (int32_t)n, da = (e->a - a) / (int32_t)n;
        for (i = 0; i < n; i++) {
            int32_t t, v;
            g += dg, rpg += dr, gh += dh, a += da;
            t = px_m(gh, x[i] - px_m(rpg, s1, 28) - s2, 30);
            v = s1 + t;
            s1 = v + t;
            t = px_m(g, v, 28);
            s2 = s2 + t + t;
            out[i] += px_m(a, v, 30);
        }
        M->s[k][0] = s1;
        M->s[k][1] = s2;
    }
}
static __attribute__((noinline)) void px_modal_end(const px_modal_blk_t *B, px_modal_t *M, const int32_t *x, int32_t *out, uint32_t n)
{
    if (M->mv)
        px_modal_mv(B, M, x, out, n);
    M->on = (uint8_t)B->n;
    memcpy(M->o, B->m, B->n * sizeof(px_mode_t));
}

static void px_modal_run(const px_modal_blk_t *B, px_modal_t *M, int32_t *out, int32_t *aux, uint32_t n)
{
    uint32_t i, k, nm = B->n;
    int32_t x[32];
    if (n > 32u)
        n = 32u;
    for (i = 0; i < n; i++)
        aux[i] = x[i] = 0;
    if (B->dust_thr || B->strike || M->e1 || M->e2) {
        int32_t e1 = M->e1, e2 = M->e2, t, bp, big = 0;
        uint32_t rs = M->rng;
        const px_svf_t ex = B->ex;
        for (i = 0; i < n; i++) {
            int64_t in = 0;
            if (B->dust_thr) {
                uint32_t u = px_rand(&rs);
                in = -((int64_t)B->dust_dc << 4);
                if (u < B->dust_thr)
                    in += (int64_t)(((((uint64_t)u * B->dust_inv) >> 32) * (uint32_t)B->dust_gain) >> 7);
            } else if (!i && B->strike) {
                in = (int64_t)B->strike << 8;
            }
            t = (int32_t)((ex.gh * (in - px_m(ex.rpg, e1, 28) - e2)) >> 30);
            bp = e1 + t;
            e1 = bp + t;
            t = px_m(ex.g, bp, 28);
            bp = e2 + t;
            e2 = bp + t;
            aux[i] = bp >> 4;
            x[i] = bp >> 2;
            big |= (bp + 256) >> 9;
        }
        if (!big && !B->dust_thr && e1 > -256 && e1 < 256 && e2 > -256 && e2 < 256)
            e1 = e2 = 0;
        M->e1 = px_clamp(e1, -(1 << 30), 1 << 30);
        M->e2 = px_clamp(e2, -(1 << 30), 1 << 30);
        M->rng = rs;
    }
    for (i = M->mv ? n : 0; i < n; i++) {
        int64_t acc = 0;
        const px_mode_t *c = B->m;
        int32_t (*st)[2] = M->s, xi = x[i];
        for (k = 0; k < nm; k++, c++, st++) {
            int32_t s1 = st[0][0], s2 = st[0][1], t, v;
            t = px_m(c->gh, xi - px_m(c->rpg, s1, 28) - s2, 30);
            v = s1 + t;
            st[0][0] = v + t;
            t = px_m(c->g, v, 28);
            st[0][1] = s2 + t + t;
            acc += (int64_t)c->a * v;
        }
        out[i] = (int32_t)(acc >> 30);
    }
    px_modal_end(B, M, x, out, n);
}

typedef struct {
    int32_t line[PX_LINE];
    int32_t sline[PX_SLINE];
    uint32_t wp, swp;
    int32_t disp, bridge;
    int32_t dc_x, dc_y, dc_e;
    int32_t lp;
    int32_t ein;
    uint32_t src;
    px_csvf_st_t ex;
    px_csvf_t exc;
    uint32_t bk, bn, bd;
    uint32_t nz_a, nz_b;
    uint32_t rng;
    uint16_t o_ap, o_main;
    int16_t o_gain;
    uint32_t o_delay;
    uint8_t trig, o_set, o_curved;
} px_string_t;

typedef struct {
    uint32_t delay;
    int32_t src_ratio;
    int32_t comp;
    int32_t G;
    int32_t m_ap, m_main;
    int32_t ap_gain;
    int32_t noise_amt, noise_flt;
    int32_t curving;
    uint8_t curved;
    uint32_t dust_thr;
    uint32_t dust_inv;
    int32_t dust_gain;
    int32_t dust_dc;
} px_string_blk_t;

static uint32_t px_period(uint32_t f) { return (uint32_t)(((uint64_t)1 << 48) / f); }

static __attribute__((noinline)) void px_string_block(px_string_blk_t *B, px_string_t *S, uint32_t f0, int32_t structure, int32_t brightness,
                            int32_t damping, int32_t accent, int32_t bow, int32_t pos)
{
    int32_t b = brightness + px_m(accent >> 2, 65536 - brightness, 16);
    int32_t d = damping + px_m(accent >> 2, 65536 - damping, 16);
    int32_t nl, dcut, sp, sc, x;
    uint32_t f = f0 > 0x40000000u ? 0x40000000u : f0, delay, df, ratio;
    if (f < 65536u)
        f = 65536u;
    nl = structure < 15729 ? (int32_t)(((int64_t)(structure - 15729) * 273024) >> 16)
         : structure > 17039 ? (int32_t)(((int64_t)(structure - 17039) * 88562) >> 16) : 0;
    nl = px_clamp(nl, -65536, 65536);
    if (S->trig || bow || S->exc.drive > 1 << 28) {
        int32_t oct = (int32_t)(((int64_t)px_m(brightness, 131072 - brightness, 16) - 32768) * 6);
        uint64_t c = ((uint64_t)f * 4u * px_exp2(oct)) >> 16;
        px_csvf_coef(&S->exc, c > 2143260078u ? 2143260078u : (uint32_t)c, bow ? 65536 : 32768, 32768);
        if (S->trig) {
            uint32_t per = px_period(f);
            S->bk = 0;
            S->bn = per >> 16;
            S->bd = (uint32_t)(((uint64_t)per * (uint32_t)pos) >> 33);
            S->nz_a = S->nz_b = px_rand(&S->rng) | 1u;
            S->trig = 0;
        }
    }
    B->dust_thr = 0;
    if (bow) {
        int32_t dn = px_m(brightness, brightness, 16), dfx;
        dn = px_m(dn, dn, 16);
        dfx = 3 + px_m(dn, 65533, 16);
        B->dust_thr = (uint32_t)dfx * 19661u;
        B->dust_inv = (uint32_t)(((uint64_t)1 << 47) / B->dust_thr);
        B->dust_gain = px_m(px_m(px_m(524288 - 6 * dfx, accent, 16), bow, 16), (int32_t)px_exp2(-px_m(d, 217579, 16)), 16);
        B->dust_dc = (int32_t)(((uint64_t)B->dust_thr * (uint32_t)B->dust_gain) >> 29);
    }
    B->curved = nl < 0;
    if (nl < 0)
        nl = -nl;
    delay = px_period(f);
    if (delay > (uint32_t)(PX_LINE - 4) << 16)
        delay = (uint32_t)(PX_LINE - 4) << 16;
    if (delay < 4u << 16)
        delay = 4u << 16;
    ratio = (uint32_t)(((uint64_t)delay * f) >> 18);
    B->src_ratio = ratio >= 1073634406u ? 1 << 30 : (int32_t)ratio;
    if (B->src_ratio == 1 << 30)
        S->src = 1u << 30;
    B->delay = delay;
    dcut = 786432 + px_m(px_m(d, d, 16), 3932160, 16) + brightness * 24;
    if (dcut > 84 << 16)
        dcut = 84 << 16;
    {
        uint64_t x64 = ((uint64_t)f * px_exp2(dcut / 12)) >> 16;
        df = x64 > 2143260078u ? 2143260078u : (uint32_t)x64;
    }
    if (damping >= 62259) {
        int32_t ti = (damping - 62259) * 20;
        b += px_m(ti, 65536 - b, 16);
        df += (uint32_t)(((uint64_t)(2147054347u - df) * (uint32_t)ti) >> 16);
        dcut += px_m(ti, (128 << 16) - dcut, 16);
    }
    if (B->src_ratio < 1 << 30) {
        uint64_t x64 = ((uint64_t)df << 30) / (uint32_t)B->src_ratio;
        df = x64 > 2134624419u ? 2134624419u : (uint32_t)x64;
    }
    if (df > 2134624419u)
        df = 2134624419u;
    {
        int32_t s = px_sin(df >> 1), c = px_sin((df >> 1) + 0x40000000u);
        B->G = (int32_t)(((int64_t)s << 30) / (s + c));
    }
    x = (int32_t)(((uint64_t)1 << 46) / px_exp2(dcut / 12));
    B->comp = (1 << 30) - px_m(px_atan(x), 341782638, 30);
    sp = px_m(px_m(nl, 131072 - nl, 16), 14746, 16);
    sc = (int32_t)(((uint64_t)delay * 238) >> 16);
    sc = px_clamp(sc, 65536, 137626);
    B->m_ap = sp << 14;
    B->m_main = (1 << 30) - px_m(sp, px_m(26739 - px_m(sp, 20185, 16), sc, 16), 2);
    {
        int32_t na = nl > 49152 ? (nl - 49152) * 4 : 0;
        B->noise_amt = px_m(px_m(na, na, 16), 107374182, 16);
        B->noise_flt = (64424509 + px_m(px_m(b, b, 16), 1009317315, 16));
        B->curving = px_m(px_m(nl, nl, 16), 10737418, 16);
        B->ap_gain = -(int32_t)(((int64_t)663568203 * nl) / (9830 + nl));
    }
}

static inline int32_t px_hermite(const int32_t *l, uint32_t wp, uint32_t delay)
{
    uint32_t t = wp + (delay >> 16);
    int32_t xm1 = l[(t - 1u) & PX_LMASK], x0 = l[t & PX_LMASK], x1 = l[(t + 1u) & PX_LMASK], x2 = l[(t + 2u) & PX_LMASK];
    int64_t f = (int64_t)(delay & 0xFFFF);
    int32_t c = (x1 - xm1) >> 1, v = x0 - x1, w = c + v, a = w + v + ((x2 - x0) >> 1), bn = w + a;
    int64_t y = ((a * f) >> 16) - bn;
    y = ((y * f) >> 16) + c;
    return (int32_t)((y * f) >> 16) + x0;
}

static void px_string_excite(const px_string_blk_t *B, px_string_t *S, int32_t *aux, uint32_t n)
{
    uint32_t i, bk = S->bk, bend = S->bn + S->bd;
    px_csvf_st_t ex = S->ex;
    for (i = 0; i < n; i++) {
        int32_t in = 0, x = 0;
        if (B->dust_thr) {
            uint32_t u = px_rand(&S->rng);
            x = -B->dust_dc;
            if (u < B->dust_thr)
                x += (int32_t)(((((uint64_t)u * B->dust_inv) >> 32) * (uint32_t)B->dust_gain) >> 11);
        } else if (bk < bend) {
            if (bk < S->bn)
                x = (int32_t)(px_rand(&S->nz_a) >> (S->bd ? 12 : 11)) - (S->bd ? 1 << 19 : 1 << 20);
            if (S->bd && bk >= S->bd)
                x -= (int32_t)(px_rand(&S->nz_b) >> 12) - (1 << 19);
            bk++;
        }
        if (x || ex.low || ex.band) {
            int32_t l0;
            px_csvf_pass(&S->exc, &ex, x);
            l0 = ex.low;
            px_csvf_pass(&S->exc, &ex, x);
            in = (l0 + ex.low) >> 1;
            ex.band = px_clamp(ex.band, -(2 << 20), 2 << 20);
            ex.low = px_clamp(ex.low, -(16 << 20), 16 << 20);
            if (!x && ex.low > -16 && ex.low < 16 && ex.band > -16 && ex.band < 16)
                ex.low = ex.band = 0;
        }
        aux[i] = in;
    }
    S->bk = bk;
    S->ex = ex;
}

static inline __attribute__((always_inline)) int32_t px_string_tap(const px_string_t *S, uint32_t wp, uint32_t swp, uint32_t dl, uint32_t curved, int32_t m_ap, int32_t m_main, int32_t gain, int32_t dev, int32_t *w)
{
    dl = (uint32_t)(((uint64_t)dl * (uint32_t)((1 << 30) + (curved ? -dev : dev))) >> 30);
    if (!curved) {
        uint32_t ap = (uint32_t)(((uint64_t)dl * (uint32_t)m_ap) >> 30), mn = (uint32_t)(((uint64_t)dl * (uint32_t)m_main) >> 30);
        if (ap >= 4u << 16 && mn >= 4u << 16) {
            uint32_t t = wp + (mn >> 16);
            int32_t a = S->line[t & PX_LMASK], bb = S->line[(t + 1u) & PX_LMASK], rd, s = a + px_m(bb - a, (int32_t)(mn & 0xFFFF), 16);
            rd = S->sline[(swp + (ap >> 16)) & PX_SMASK];
            *w = s + px_m(gain, rd, 30);
            return rd - px_m(*w, gain, 30);
        }
    }
    return *w = px_hermite(S->line, wp, dl);
}

static inline __attribute__((always_inline)) void px_string_body(const px_string_blk_t *B, px_string_t *S, const int32_t *in, int32_t *out, uint32_t n, uint32_t slow)
{
    uint32_t i, wp = S->wp, swp = S->swp, rs = S->rng;
    uint32_t src = S->src, set = !slow || S->o_set, mv = slow && set && (S->o_ap != B->m_ap >> 14 || S->o_curved != B->curved);
    int32_t o0 = S->line[(wp + 1u) & PX_LMASK], o1 = S->line[(wp + 2u) & PX_LMASK],
         lp = S->lp, disp = S->disp, bridge = S->bridge;
    int32_t dcx = S->dc_x, dcy = S->dc_y, dce = S->dc_e, ein = S->ein;
    int32_t dd = ((int32_t)B->delay - (int32_t)S->o_delay) / (int32_t)n;
    for (i = 0; i < n; i++) {
        ein += in[i];
        src += (uint32_t)B->src_ratio;
        if (src > 1u << 30) {
            uint32_t dl = (uint32_t)(((uint64_t)(set ? (uint32_t)((int32_t)B->delay - dd * (int32_t)(n - 1u - i)) : B->delay) * (uint32_t)B->comp) >> 30);
            int32_t s, w;
            src -= 1u << 30;
            if (!B->curved) {
                int32_t nz = (int32_t)(px_rand(&rs) >> 12) - (1 << 19);
                disp += px_m(B->noise_flt, nz - disp, 30);
            }
            s = px_string_tap(S, wp, swp, dl, B->curved, B->m_ap, B->m_main, B->ap_gain, B->curved ? px_m(bridge, B->curving, 20) : px_m(disp, B->noise_amt, 20), &w);
            if (mv) {
                int32_t wo, so = px_string_tap(S, wp, swp, dl, S->o_curved, S->o_ap << 14, S->o_main << 15, S->o_gain * 32768, B->curved ? px_m(bridge, B->curving, 20) : px_m(disp, B->noise_amt, 20), &wo);
                int32_t k = (int32_t)(((i + 1u) << 16) / n);
                s = so + px_m(s - so, k, 16);
                w = wo + px_m(w - wo, k, 16);
            }
            S->sline[swp] = w;
            swp = (swp - 1u) & PX_SMASK;
            if (B->curved) {
                int32_t as = s < 0 ? -s : s, val = as - 26214;
                bridge = val > 0 ? (s > 0 ? 2 * val : -3 * val) : 0;
            }
            s = px_clamp(s + ein, -20 * PX_ONE, 20 * PX_ONE);
            ein = 0;
            {
                int64_t acc = (int64_t)1073498345 * dcy + dce;
                int32_t y = s - dcx + (int32_t)(acc >> 30);
                dce = (int32_t)(acc & 0x3FFFFFFF);
                dcx = s;
                dcy = y;
                s = y;
            }
            {
                int32_t v = px_m(B->G, s - lp, 30);
                s = lp + v;
                lp = s + v;
            }
            S->line[wp] = s;
            wp = (wp - 1u) & PX_LMASK;
            o1 = o0;
            o0 = s;
        }
        out[i] = o1 + px_m(o0 - o1, (int32_t)src, 30);
    }
    S->o_delay = B->delay;
    if (slow)
        S->o_ap = (uint16_t)(B->m_ap >> 14), S->o_main = (uint16_t)(B->m_main >> 15), S->o_gain = (int16_t)(B->ap_gain >> 15), S->o_curved = B->curved, S->o_set = 1;
    S->wp = wp;
    S->swp = swp;
    S->rng = rs;
    S->src = src;
    S->lp = lp;
    S->disp = disp;
    S->bridge = bridge;
    S->dc_x = dcx;
    S->dc_y = dcy;
    S->dc_e = dce;
    S->ein = px_clamp(ein, -20 * PX_ONE, 20 * PX_ONE);
}
static __attribute__((noinline)) void px_string_mv(const px_string_blk_t *B, px_string_t *S, const int32_t *in, int32_t *out, uint32_t n) { px_string_body(B, S, in, out, n, 1u); }
static __attribute__((noinline)) void px_string_go(const px_string_blk_t *B, px_string_t *S, const int32_t *in, int32_t *out, uint32_t n) { px_string_mv(B, S, in, out, n); }
static void px_string_run(const px_string_blk_t *B, px_string_t *S, const int32_t *in, int32_t *out, uint32_t n)
{
    if (!S->o_set || S->o_ap != B->m_ap >> 14 || S->o_curved != B->curved)
        px_string_go(B, S, in, out, n);
    else
        px_string_body(B, S, in, out, n, 0);
}
