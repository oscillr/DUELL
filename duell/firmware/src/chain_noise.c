/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL) */
static int16_t noi_b[NLIVE][NVOICE][3];
static uint16_t noi_g[NLIVE][NVOICE];
static uint8_t noi_c[NLIVE][NVOICE];
static uint32_t noi_r[NLIVE];
static inline void noi_tick(uint32_t ti) { noi_r[ti] = noi_r[ti] * 1664525u + 1013904223u; }
static __attribute__((noinline)) void noi_k(int32_t c, int32_t g, int32_t *k)
{
    int32_t x = (c + (c >> 6)) << 9, w;
    if (x <= 32768)
        w = 32768 - x, k[2] = x * 11 >> 4, k[1] = k[2];
    else
        x -= 32768, w = 0, k[2] = (32768 - x) * 11 >> 4, k[1] = k[2] + (x * 22 >> 4);
    k[0] = w + (k[2] * 757 >> 13);
    k[0] = (k[0] >> 1) * g >> 14, k[1] = (k[1] >> 1) * g >> 14, k[2] = (k[2] >> 1) * g >> 14;
}

static __attribute__((noinline)) void chain_noise(track_t *t, voice_t *v, int32_t *tmp, uint32_t n, const vmod_t *m)
{
    uint32_t ti = TRK_IX(t), vi = VOX_IX(t, v), i;
    const int16_t *p = m->p;
    int32_t g1 = 0, g0, b0, b1, b2, c1, k[3], d[3];
    uint32_t rng;
    int16_t *s = noi_b[ti][vi];
    if (chain_noise_on(t, v, p)) {
        g1 = layer_gain(t, v, p[XW_BASE + X_NLVL]);
        if (ENGINES[t->engine] == &ENG_FM6)
            g1 = (g1 * fm6_sub_follow(t, v)) >> 15;
    }
    c1 = p[XW_BASE + X_NCOL];
    if (v->chn == VCH_NEW) {
        s[0] = s[1] = s[2] = 0;
        noi_g[ti][vi] = (uint16_t)g1;
        noi_c[ti][vi] = (uint8_t)c1;
    }
    g0 = noi_g[ti][vi];
    if (!(g0 | g1))
        return;
    noi_k(noi_c[ti][vi], g0, k);
    noi_k(c1, g1, d);
    noi_g[ti][vi] = (uint16_t)g1;
    noi_c[ti][vi] = (uint8_t)c1;
    for (i = 0; i < 3u; i++)
        d[i] = (d[i] - k[i]) * 256 / (int32_t)CTL, k[i] <<= 8;
    rng = dr_hash((uint32_t)s[0] << 16 ^ (uint32_t)(uint16_t)s[1] ^ (uint32_t)s[2] * 0x9E3779B9u ^ noi_r[ti] ^ (vi * 2u + ti + v->note * 64u) * 0x85EBCA6Bu);
    {
        int32_t k0 = k[0], k1 = k[1], k2 = k[2];
        const int32_t d0 = d[0], d1 = d[1], d2 = d[2];
#define NOI_H() ((int32_t)(rng = rng * 1664525u + 1013904223u) >> 17)
        if (!(k1 | k2 | d1 | d2)) {
            for (i = 0; i < n; i++)
                k0 += d0, tmp[i] += NOI_H() * (k0 >> 10) >> 12;
            return;
        }
        b0 = s[0] * 4, b1 = s[1] * 4, b2 = s[2] * 4;
        for (i = 0; i < n; i += 2) {
            const int32_t h = NOI_H(), l = NOI_H();
            int32_t x;
            b0 += ((h + l) * 3245 - b0 * 156) >> 15;
            b1 += ((h + l) * 9716 - b1 * 2381) >> 15;
            k0 += d0 * 2, k1 += d1 * 2, k2 += d2 * 2;
            x = (b0 >> 2) * (k1 >> 9);
            b2 += (h * 34494 - b2 * 14090) >> 15;
            tmp[i] += (h * (k0 >> 10) + x + ((b1 + b2) >> 2) * (k2 >> 9)) >> 12;
            b2 += (l * 34494 - b2 * 14090) >> 15;
            tmp[i + 1] += (l * (k0 >> 10) + x + ((b1 + b2) >> 2) * (k2 >> 9)) >> 12;
        }
#undef NOI_H
    }
    s[0] = (int16_t)clamp(b0 >> 2, -32768, 32767);
    s[1] = (int16_t)clamp(b1 >> 2, -32768, 32767);
    s[2] = (int16_t)clamp(b2 >> 2, -32768, 32767);
}
