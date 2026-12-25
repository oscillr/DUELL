/* SPDX-License-Identifier: MIT
 * Copyright (c) 2015 Emilie Gillet
 * Ported to fixed-point C for Felucca, 2026: Leo Kuroshita (@kurogedelic), Hügelton Instruments
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER */
/* Sympathetic strings after Rings (Emilie Gillet, MIT; rings/dsp/part.cc RenderStringVoice and */
#define PX_YLINE 256
#define PX_YMASK (PX_YLINE - 1)
#define PX_NSYMP 3

typedef struct {
    uint32_t d[PX_NSYMP];
    int32_t h[PX_NSYMP][3];
    int16_t cin;
    uint16_t on;
} px_symp_cf_t;

typedef struct {
    px_string_t s;
    int16_t line[PX_NSYMP][PX_YLINE];
    int32_t dcx, dcy, dce;
    uint32_t wp;
    int32_t yl;
    int32_t key[6];
    px_symp_cf_t cf;
} px_symp_t;

static __attribute__((noinline)) void px_symp_block(px_symp_t *Y, const uint32_t *f, int32_t brightness, int32_t damping,
                                                    int32_t amount)
{
    px_symp_cf_t *B = &Y->cf;
    int32_t b = px_m(brightness, 131072 - brightness, 16), dd = 16384 + px_m(damping, 47186, 16), lfd, k8;
    uint32_t k;
    if (Y->key[0] == (int32_t)f[0] && Y->key[1] == (int32_t)f[1] && Y->key[2] == (int32_t)f[2] && Y->key[3] == brightness &&
        Y->key[4] == damping && Y->key[5] == amount)
        return;
    Y->key[0] = (int32_t)f[0];
    Y->key[1] = (int32_t)f[1];
    Y->key[2] = (int32_t)f[2];
    Y->key[3] = brightness;
    Y->key[4] = damping;
    Y->key[5] = amount;
    b = px_m(b, 131072 - b, 16);
    b = 32768 + (b >> 1);
    lfd = px_m(dd, 131072 - dd, 16);
    k8 = (int32_t)px_exp2(-8 * lfd);
    B->cin = (int16_t)(amount >> 4);
    B->on = 0;
    for (k = 0; k < PX_NSYMP; k++) {
        uint32_t p, e;
        int32_t c, fr;
        if (f[k] < 65536u)
            continue;
        p = f[k] >= 0x40000000u ? 0 : (uint32_t)(((uint64_t)1 << 47) / f[k]);
        while (p > (uint32_t)(PX_YLINE - 4) << 16)
            p >>= 1;
        p -= (uint32_t)(65536 - b);
        if (p < 2u << 16)
            continue;
        e = (uint32_t)(((((uint64_t)p * 27826874u) >> 32) * (uint32_t)k8) >> 16);
        c = e > 15u << 16 ? 0 : (int32_t)(px_exp2(-(int32_t)e) << 8);
        if (c > 16775500)
            c = 16775500;
        fr = (int32_t)(p & 0xFFFFu);
        B->d[k] = p >> 16;
        B->h[k][0] = px_m(c, px_m(b, 65536 - fr, 16), 16);
        B->h[k][1] = px_m(c, px_m(b, fr, 16) + px_m(65536 - b, 65536 - fr, 16), 16);
        B->h[k][2] = px_m(c, px_m(65536 - b, fr, 16), 16);
        B->on |= 1u << k;
    }
}

static inline __attribute__((always_inline)) void px_symp_body(px_symp_t *Y, const px_symp_cf_t *o, const int32_t *in, int32_t *out, uint32_t n, uint32_t mv)
{
    const px_symp_cf_t *B = &Y->cf;
    uint32_t i, k, m;
    int32_t dcx = Y->dcx, dcy = Y->dcy, dce = Y->dce, x[16], acc[16], yl = Y->yl;
    if (n > 32u)
        n = 32u;
    m = n >> 1;
    for (i = 0; i < m; i++) {
        int32_t v = px_m(in[2 * i] + in[2 * i + 1], mv ? o->cin + (B->cin - o->cin) * (int32_t)(i + 1u) / (int32_t)m : B->cin, 16);
        int64_t a = (int64_t)1070617000 * dcy + dce;
        dcy = v - dcx + (int32_t)(a >> 30);
        dce = (int32_t)(a & 0x3FFFFFFF);
        dcx = v;
        x[i] = (dcy + 128) >> 8;
        acc[i] = 0;
    }
    for (k = 0; k < PX_NSYMP; k++) {
        int16_t *l = Y->line[k];
        uint32_t wp = Y->wp, d = B->d[k];
        int32_t h0 = B->h[k][0], h1 = B->h[k][1], h2 = B->h[k][2];
        if (mv && ((o->on | B->on) >> k & 1u)) {
            int64_t a = (o->on >> k & 1u) ? 1 : 0, c = (B->on >> k & 1u) ? 1 : 0;
            uint32_t e = o->d[k];
            for (i = 0; i < m; i++) {
                uint32_t t = wp + d, u = wp + e;
                int64_t s = (int64_t)h0 * l[t & PX_YMASK] + (int64_t)h1 * l[(t + 1u) & PX_YMASK] + (int64_t)h2 * l[(t + 2u) & PX_YMASK];
                int64_t r = (int64_t)o->h[k][0] * l[u & PX_YMASK] + (int64_t)o->h[k][1] * l[(u + 1u) & PX_YMASK] + (int64_t)o->h[k][2] * l[(u + 2u) & PX_YMASK];
                int32_t y;
                s = (s * c * (int32_t)(i + 1u) + r * a * (int32_t)(m - 1u - i)) / (int32_t)m;
                y = px_clamp((int32_t)(s / (1 << 24)) + x[i], -32767, 32767);
                l[wp] = (int16_t)y;
                acc[i] += y;
                wp = (wp - 1u) & PX_YMASK;
            }
            continue;
        }
        if (!(B->on >> k & 1u))
            continue;
        for (i = 0; i < m; i++) {
            uint32_t t = wp + d;
            int64_t s = (int64_t)h0 * l[t & PX_YMASK] + (int64_t)h1 * l[(t + 1u) & PX_YMASK] +
                        (int64_t)h2 * l[(t + 2u) & PX_YMASK];
            int32_t y = px_clamp((int32_t)((s + ((s >> 63) & 0xFFFFFF)) >> 24) + x[i], -32767, 32767);
            l[wp] = (int16_t)y;
            acc[i] += y;
            wp = (wp - 1u) & PX_YMASK;
        }
    }
    for (i = 0; i < m; i++) {
        out[2 * i] = in[2 * i] + ((yl + acc[i]) << 7);
        out[2 * i + 1] = in[2 * i + 1] + (acc[i] << 8);
        yl = acc[i];
    }
    if (n & 1u)
        out[n - 1u] = in[n - 1u] + (yl << 8);
    Y->wp = (Y->wp - m) & PX_YMASK;
    Y->yl = yl;
    Y->dcx = dcx;
    Y->dcy = dcy;
    Y->dce = dce;
}
static __attribute__((noinline)) void px_symp_mv(px_symp_t *Y, const px_symp_cf_t *o, const int32_t *in, int32_t *out, uint32_t n) { px_symp_body(Y, o, in, out, n, 1u); }
static __attribute__((noinline)) void px_symp_go(px_symp_t *Y, const px_symp_cf_t *o, const int32_t *in, int32_t *out, uint32_t n) { px_symp_mv(Y, o, in, out, n); }
static __attribute__((noinline)) void px_symp_run(px_symp_t *Y, const px_symp_cf_t *o, const int32_t *in, int32_t *out, uint32_t n)
{
    if (memcmp(o, &Y->cf, sizeof *o))
        px_symp_go(Y, o, in, out, n);
    else
        px_symp_body(Y, o, in, out, n, 0);
}
