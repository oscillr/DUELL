/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define VOICE_FS 24000

static inline int32_t mulq15(int32_t a, int32_t b) { return (a * b) >> 15; }
static inline int32_t mulq15r(int32_t a, int32_t b) { return (a * b + 16384) >> 15; }
static inline int32_t mulq16(int32_t a, uint32_t k)
{
    return (int32_t)(((a >> 16) * (int32_t)k) + (int32_t)(((uint32_t)(a & 0xFFFF) * k) >> 16));
}
static inline int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

static inline int32_t sine_i(uint32_t ph)
{
    uint32_t i = ph >> 22;
    int32_t a = SINE[i], b = SINE[(i + 1u) & 1023u];
    return a + (((b - a) * (int32_t)((ph >> 7) & 0x7FFFu)) >> 15);
}
static inline int32_t osc_sine(uint32_t ph) { return sine_i(ph); }

static inline int32_t blep(uint32_t ph, uint32_t inc)
{
    uint32_t d = inc >> 15;
    int32_t x;
    if (!d)
        return 0;
    if (ph < inc) {
        x = (int32_t)(ph / d);
        return x + x - ((x * x) >> 15) - 32768;
    }
    if (ph > 0xFFFFFFFFu - inc) {
        x = -(int32_t)((0xFFFFFFFFu - ph) / d);
        return ((x * x) >> 15) + x + x + 32768;
    }
    return 0;
}

static inline int32_t osc_saw(uint32_t ph, uint32_t inc)
{
    return ((int32_t)(ph >> 16) - 32768) - blep(ph, inc);
}

static inline int32_t osc_pulse(uint32_t ph, uint32_t inc, uint32_t pw)
{
    return (osc_saw(ph, inc) - osc_saw(ph + pw, inc)) >> 1;
}

static inline int32_t osc_tri(uint32_t ph)
{
    int32_t s = (int32_t)(ph >> 15);
    return s < 65536 ? s - 32768 : 98303 - s;
}

static inline int32_t softclip(int32_t x)
{
    int32_t a = x < 0 ? -x : x, i = a >> 8, y;
    if (i >= 256)
        y = TANH_Q15[256];
    else
        y = TANH_Q15[i] + (((TANH_Q15[i + 1] - TANH_Q15[i]) * (a & 255)) >> 8);
    return x < 0 ? -y : y;
}

static inline uint32_t noise32(int32_t *st)
{
    uint32_t s = (uint32_t)*st;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    *st = (int32_t)s;
    return s;
}

#define LFO_SHARED_RNG 1u
static uint32_t part_rand(track_t *t, uint32_t *st)
{
    uint32_t s = *st ? *st : 0x9E3779B9u;
    if (TRK_IX(t) < LFO_SHARED_RNG)
        return rng();
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    *st = s;
    return s;
}

typedef struct { int32_t r, a, g; } tsvf_t;
static inline uint32_t svf_g(int32_t cut)
{
    int32_t i, g;
    cut = clamp(cut, 0, 127 << 8);
    i = cut >> 8;
    g = (int32_t)SVF_G[i];
    if (i < 127)
        g += (((int32_t)SVF_G[i + 1] - g) * (cut & 255)) >> 8;
    return (uint32_t)g;
}
static inline uint32_t svf_sh(uint32_t g)
{
    uint32_t sh = 0;
    while (sh < 7u && (g << sh) <= (1u << 18))
        sh++;
    return sh;
}
static inline void tsvf_coef_k(tsvf_t *c, int32_t cut, int32_t k, uint32_t sh)
{
    const uint32_t g = svf_g(cut), den = 65536u + (uint32_t)(((int64_t)g * ((int32_t)g + k * 256)) >> 24);
    c->r = (int32_t)((g + 128u) >> 8) + k;
    c->a = (int32_t)(((g << (9u + sh)) + (den >> 1)) / den);
    c->g = (int32_t)((g + (64u >> sh)) >> (7u - sh));
}

static __attribute__((noinline)) int32_t res_k(int32_t r, uint32_t s24)
{
    static const int16_t T[33] = {0, 15, 43, 80, 125, 176, 234, 297, 366, 439, 517, 599, 685, 776, 870, 968, 1071, 1176, 1285, 1397, 1513, 1632, 1754, 1879, 2007, 2138, 2272, 2409, 2549, 2691, 2836, 2984, 3135};
    const int32_t d = clamp(32512 - r, 0, 32512), q = (d * 258) >> 10, i = q >> 8;
    const int32_t k = s24 ? T[i] + (((T[i + 1] - T[i]) * (q & 255)) >> 8) : (((d * d) >> 14) * 8322) >> 16;
    return d < 975 ? k - (((975 - d) * 42) >> 10) : k;
}

static inline int32_t svf_hold(int32_t s, int32_t a, uint32_t q)
{
    int32_t t;
    s = clamp(s, -65536, 65536);
    t = s >> 9;
    return s - ((((t * t * a) >> q) * (s >> 4) + 2048) >> 12);
}

#define CTL_LOG2 5
#if (1 << CTL_LOG2) != CTL
#error "CTL_LOG2 does not match CTL"
#endif
static inline int32_t amp_at(const vmod_t *m, uint32_t i)
{
    int32_t x = (m->amp1 - m->amp0) * (int32_t)i;
    return m->amp0 + ((x + ((x >> 31) & (CTL - 1))) >> CTL_LOG2);
}

#define AMP_RAMP(m) int32_t amp_x = (m)->amp0 * (int32_t)CTL + ((m)->amp1 < (m)->amp0 ? (int32_t)CTL - 1 : 0); const int32_t amp_d = (m)->amp1 - (m)->amp0
#define AMP_NEXT() (((amp_x += amp_d) - amp_d) >> CTL_LOG2)

static inline int32_t voice_amp(int32_t s, const vmod_t *m, uint32_t i)
{
    return mulq15(mulq15(s, amp_at(m, i)), VOICE_FS);
}

#define DLY_KNEE 24576
static __attribute__((noinline)) int32_t dly_top(int32_t v)
{
    int32_t a = DLY_KNEE + (softclip(((v < 0 ? -v : v) - DLY_KNEE) << 2) >> 2);
    return v < 0 ? -a : a;
}
static inline int32_t dly_lim(int32_t v) { return (uint32_t)(v + DLY_KNEE) <= 2u * DLY_KNEE ? v : dly_top(v); }

static inline int32_t soft_knee(int32_t y, int32_t k)
{
    int32_t a = y < 0 ? -y : y;
    if (a <= k)
        return y;
    a = k + (softclip((a - k) * 2) >> 1);
    return y < 0 ? -a : a;
}

static inline int32_t voice_amp_r(int32_t s, int32_t amp) { return mulq15(mulq15(s, amp), VOICE_FS); }
static __attribute__((noinline)) int32_t knee_top(int32_t y, int32_t k) { return soft_knee(y, k); }
#define KNEE(y, k) if ((uint32_t)((y) + (k)) > 2u * (k)) y = knee_top(y, k)

static inline uint32_t cents_inc(int32_t pitch16, int32_t ct, int32_t fine)
{
    int32_t d16 = ct * 16 / 100, rem = ct * 16 - d16 * 100;
    uint32_t inc = pitch_inc(clamp(pitch16 + d16, 0, 2047));
    return inc + (uint32_t)((int32_t)(inc >> 12) * (rem * 2367 / 16000 + fine));
}

static inline int32_t atg_pitch(const vmod_t *m, uint32_t b)
{
    return (m->amask >> b) & 1u ? clamp(m->pitch16 + m->adelta, 0, 2047) : m->pitch16;
}
static inline uint32_t atg_inc(const vmod_t *m)
{
    uint32_t inc = pitch_inc(clamp(m->pitch16 + m->adelta, 0, 2047));
    return m->fine ? inc + (uint32_t)((int32_t)(inc >> 12) * m->fine) : inc;
}
