/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define SUB_XFB 4u
static uint32_t sub_ph[NLIVE][NVOICE] __attribute__((section(".pool")));
static uint32_t sub_pk(uint32_t st)
{
    uint32_t e = 31u - (uint32_t)__builtin_clz(st | 128u);
    return e << 7 | ((st | (st < 128u ? 128u : 0u)) >> (e - 7u) & 127u);
}
static uint32_t sub_unpk(uint32_t k)
{
    uint32_t e = k >> 7 & 31u;
    return e < 7u ? 128u : (128u | (k & 127u)) << (e - 7u);
}
static uint16_t sub_g[NLIVE][NVOICE] __attribute__((section(".pool")));
static uint16_t sub_gs[NLIVE][NVOICE] __attribute__((section(".pool")));
static uint16_t sub_cfg[NLIVE][NVOICE] __attribute__((section(".pool")));
static const uint16_t SUB_CURVE[18] = {0, 388, 1176, 2250, 3566, 5096, 6822, 8730, 10809, 13051, 15447, 17992, 20680, 23505, 26464, 29553, 32768, 32768};

__attribute__((noinline)) int chain_sub_on(track_t *t, voice_t *v, const int16_t *p)
{
    return p[XW_BASE + X_SUBLVL] > 0 && (!UNI_STACKED(t->p) || v == t->v);
}
static __attribute__((noinline)) int32_t layer_gain(const track_t *t, const voice_t *v, int32_t lvl)
{
    int32_t x = lvl + (lvl >> 6), i = x >> 3, y, g;
    y = SUB_CURVE[i] + (((SUB_CURVE[i + 1] - SUB_CURVE[i]) * (x & 7)) >> 3);
    g = (y * VOICE_FS) >> 15;
    if (UNI_STACKED(t->p) && v->vel)
        g = g * v->mvel / v->vel;
    return g < 2 ? 2 : g > 65535 ? 65535 : g;
}
static uint32_t sub_step(const track_t *t, const voice_t *v, const vmod_t *m)
{
    uint32_t inc = m->inc;
    if (UNI_STACKED(t->p)) {
        int32_t f = m->fine - v->fine;
        inc = pitch_inc((uint32_t)clamp(m->pitch16, 0, 2047));
        if (f)
            inc += (uint32_t)((int32_t)(inc >> 12) * f);
    }
    return inc >> 2;
}
#define SUB_LOOP(WAVE)                                                                      \
    for (i = 0; i < n; i++) {                                                               \
        int32_t s = WAVE(ph, inc);                                                          \
        if (h1)                                                                             \
            s += mulq15(WAVE(ph << 1, inc << 1), h1);                                       \
        if (h2)                                                                             \
            s += mulq15(WAVE(ph << 2, inc << 2), h2);                                       \
        gq += dg;                                                                           \
        gs += (gq - gs + 8) >> 4;                                                           \
        tmp[i] += (s * (gs >> 9)) >> 14;                                                    \
        ph += inc;                                                                          \
        inc += (uint32_t)di;                                                                \
    }
#define SUB_SIN(p, inc) sine_i(p)
#define SUB_TRI(p, inc) osc_tri((p) + 0x40000000u)
#define SUB_PLS(p, inc) ((osc_pulse(p, inc, pw) * pk) >> 14)
static __attribute__((noinline)) int32_t sub_pass(int32_t *tmp, uint32_t cfg, uint32_t ph, uint32_t st, int32_t di, int32_t gs, int32_t g0, int32_t g1, int32_t h1, int32_t h2, uint32_t n)
{
    uint32_t o = cfg >> 2 & 3u, w = cfg & 3u, inc = st << o, i, pw = w == 3u ? 0x40000000u : 0x80000000u;
    int32_t gq = g0 << 8, dg = n ? ((g1 - g0) << 8) / (int32_t)n : 0, pk = w == 3u ? 21845 : 32768;
    ph <<= o;
    gs <<= 8;
    di *= 1 << o;
    if (inc >= 0x40000000u)
        h1 = 0;
    if (inc >= 0x20000000u)
        h2 = 0;
    if (!w)
        SUB_LOOP(SUB_SIN)
    else if (w == 1u)
        SUB_LOOP(SUB_TRI)
    else
        SUB_LOOP(SUB_PLS)
    return (gs + 128) >> 8;
}

__attribute__((noinline)) int chain_sub(track_t *t, voice_t *v, int32_t *tmp, uint32_t n, const vmod_t *m, int32_t *cl)
{
    uint32_t ti = TRK_IX(t), vi = VOX_IX(t, v), cur, last, old, c, st, ph, i;
    int32_t di = 0, g0, g1, gs, h1, h2, w0, w1, *to = tmp;
    if (ti >= NLIVE || vi >= NVOICE)
        return 0;
    w1 = clamp(XV(t, X_SUBCLEAN), 0, 127);
    cur = ((uint32_t)XV(t, X_SUBWAVE) & 3u) | ((uint32_t)XV(t, X_SUBOCT) % 3u) << 2;
    g1 = chain_sub_on(t, v, m->p) ? layer_gain(t, v, m->p[XW_BASE + X_SUBLVL]) : 0;
    if (g1 && ENGINES[t->engine] == &ENG_FM6)
        g1 = (g1 * fm6_sub_follow(t, v)) >> 15;
    g1 &= ~1;
    if (v->chn == VCH_NEW) {
        sub_ph[ti][vi] = 0;
        sub_gs[ti][vi] = (uint16_t)g1;
        sub_g[ti][vi] = (uint16_t)(g1 | (w1 & 1));
        sub_cfg[ti][vi] = (uint16_t)(cur | cur << 4 | (uint32_t)w1 >> 1 << 10);
    }
    w0 = (sub_cfg[ti][vi] >> 10) * 2 | (sub_g[ti][vi] & 1);
    g0 = sub_g[ti][vi] & ~1;
    gs = sub_gs[ti][vi];
    last = sub_cfg[ti][vi] & 15u;
    old = sub_cfg[ti][vi] >> 4 & 15u;
    c = sub_cfg[ti][vi] >> 8 & 3u;
    if (!c && cur != last) {
        old = last;
        last = cur;
        c = g0 | gs ? SUB_XFB : 0;
    }
    if (!g0 && !g1 && !gs && !c) {
        sub_cfg[ti][vi] = (uint16_t)(last | old << 4 | (uint32_t)w1 >> 1 << 10);
        sub_g[ti][vi] = (uint16_t)(w1 & 1);
        return 0;
    }
    if (w0 | w1) {
        to = cl;
        for (i = 0; i < n; i++)
            cl[i] = 0;
    }
    st = sub_step(t, v, m);
    ph = sub_ph[ti][vi] & ~4095u;
    i = sub_ph[ti][vi] & 4095u;
    sub_ph[ti][vi] = sub_pk(st);
    if (v->chn != VCH_NEW && i && i != sub_pk(st)) {
        uint32_t s0 = sub_unpk(i);
        di = ((int32_t)st - (int32_t)s0) / (int32_t)CTL;
        st = s0 + (uint32_t)di;
    }
    h1 = h2 = 0;
    if (c) {
        i = (uint32_t)gs * c / SUB_XFB;
        gs = (int32_t)(gs - (int32_t)i);
        i = (uint32_t)sub_pass(to, old, ph, st, di, (int32_t)i, g0 * (int32_t)c / (int32_t)SUB_XFB, g1 * ((int32_t)c - 1) / (int32_t)SUB_XFB, h1, h2, n);
        gs = (int32_t)i + sub_pass(to, last, ph, st, di, gs, g0 * ((int32_t)SUB_XFB - (int32_t)c) / (int32_t)SUB_XFB, g1 * ((int32_t)SUB_XFB + 1 - (int32_t)c) / (int32_t)SUB_XFB, h1, h2, n);
        c--;
    } else {
        gs = sub_pass(to, last, ph, st, di, gs, g0, g1, h1, h2, n);
    }
    sub_ph[ti][vi] |= (ph + st * n + (uint32_t)di * (n * (n - 1u) / 2u)) & ~4095u;
    sub_gs[ti][vi] = (uint16_t)clamp(gs, 0, 65535);
    sub_g[ti][vi] = (uint16_t)(g1 | (w1 & 1));
    sub_cfg[ti][vi] = (uint16_t)(last | old << 4 | c << 8 | (uint32_t)w1 >> 1 << 10);
    if (to == tmp)
        return 0;
    {
        int32_t q = (w0 + (w0 >> 6)) << 8, dq = n ? (((w1 + (w1 >> 6)) << 8) - q) / (int32_t)n : 0;
        for (i = 0; i < n; i++) {
            int32_t s = cl[i], k;
            q += dq;
            k = ((s >> 1) * (q >> 4)) >> 10;
            tmp[i] += s - k;
            cl[i] = k;
        }
    }
    return 1;
}
