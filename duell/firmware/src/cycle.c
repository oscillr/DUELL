/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static int32_t cy_lin[NLIVE][NVOICE];
static uint16_t cy_y[NLIVE][NVOICE];
static uint8_t cy_st[NLIVE][NVOICE];
#define CY_RPT 4u
#define CY_SLEW 6554
typedef struct { uint32_t q, kr, kf; uint8_t rv, fv; } cy_memo_t;
static cy_memo_t cy_memo[NLIVE];

static int32_t cy_curve(int32_t x, int32_t c)
{
    return x + ((c * ((x * x >> 15) - x)) >> 15);
}
static int32_t cy_inv(int32_t y, int32_t c)
{
    int64_t a = 32768 - c;
    uint32_t s, num, den;
    if (!c)
        return y;
    s = (uint32_t)wv_isqrt((uint64_t)(a * a + 4 * (int64_t)c * y));
    num = s > (uint32_t)a ? s - (uint32_t)a : (uint32_t)a - s;
    den = (uint32_t)(c < 0 ? -2 * c : 2 * c);
    return clamp((int32_t)((num << 15) / den), 0, 32768);
}
static void cy_steps(const track_t *t, uint32_t *kr, uint32_t *kf)
{
    uint32_t r = (uint32_t)XV(t, X_CYRISE) & 127u, f = (uint32_t)XV(t, X_CYFALL) & 127u;
    if (XV(t, X_CYSYNC)) {
        uint32_t q = beat_samples();
        cy_memo_t *m = &cy_memo[TRK_IX(t)];
        if (m->q != q || m->rv != (uint8_t)r || m->fv != (uint8_t)f || !m->kr) {
            m->q = q;
            m->rv = (uint8_t)r;
            m->fv = (uint8_t)f;
            m->kr = esync_one(q, (int32_t)r, 0);
            m->kf = esync_one(q, (int32_t)f, 0);
        }
        *kr = m->kr;
        *kf = m->kf;
        return;
    }
    *kr = ENV_LIN[r];
    *kf = ENV_LIN[f];
}

static __attribute__((noinline)) void cycle_tick(track_t *t, voice_t *v)
{
    uint32_t ti = TRK_IX(t), vi = VOX_IX(t, v), st = cy_st[ti][vi], kr, kf, rp = st & CY_RPT;
    int32_t lin = cy_lin[ti][vi], x, y, c = (int32_t)XV(t, X_CYCURVE) * 512;
    st &= 3u;
    if (!st) {
        cy_y[ti][vi] = 0;
        return;
    }
    cy_steps(t, &kr, &kf);
    if (st == 1u) {
        lin += (int32_t)kr;
        if (lin >= (1 << 24)) {
            lin = 1 << 24;
            st = 2;
        }
    } else {
        lin -= (int32_t)kf;
        if (lin <= 0) {
            lin = 0;
            st = XV(t, X_CYMODE) ? 0u : 1u;
            rp = st ? CY_RPT : 0u;
        }
    }
    x = lin >> 9;
    y = st == 2u ? 32768 - cy_curve(32768 - x, c) : cy_curve(x, c);
    if (st == 0u)
        y = 0;
    cy_lin[ti][vi] = lin;
    cy_st[ti][vi] = (uint8_t)(st | rp);
    y = clamp(y, 0, 32767);
    if (rp) {
        int32_t w = cy_y[ti][vi];
        y = clamp(y, w - CY_SLEW, w + CY_SLEW);
    }
    cy_y[ti][vi] = (uint16_t)y;
}
__attribute__((noinline)) int32_t cycle_value(track_t *t, voice_t *v)
{
    uint32_t ti = TRK_IX(t), vi = VOX_IX(t, v);
    return ti < NLIVE && vi < NVOICE && !BYP(t, BY_CYC) ? cy_y[ti][vi] : 0;    
}
static __attribute__((noinline)) void cycle_start(track_t *t, voice_t *v, int sounding)
{
    uint32_t ti = TRK_IX(t), vi = VOX_IX(t, v);
    if (ti >= NLIVE || vi >= NVOICE)
        return;
    cy_lin[ti][vi] = sounding && cy_st[ti][vi] ? cy_inv((int32_t)cy_y[ti][vi], (int32_t)XV(t, X_CYCURVE) * 512) << 9 : 0;
    cy_st[ti][vi] = 1;
}
