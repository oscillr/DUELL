/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#include "voice_chain.h"
#include "chain_f2.c"
#include "chain_sub.c"
#include "chain_noise.c"

static __attribute__((noinline)) void chain_f1(const engine_t *e, track_t *t, voice_t *v, int32_t *tmp, uint32_t n, int32_t uc, const vmod_t *m)
{
    const int16_t *p = m->p;
    int32_t dry[CTL];
    uint32_t i;
    if (!e->ufilt)
        return;
    if ((uc < UF_TOP || p[P_FREEC] > 0) && !BYP(t, BY_MULTI)) {
        int32_t c1 = uc;
        if (v->uft == UF_BYP) {
            for (i = 0; i < n; i++)
                dry[i] = tmp[i];
            v->uft = 0;
            uf_go_mv(v, tmp, n, uc, m, UF_TOP, UF_TOP);
            for (i = 0; i < n; i++)
                tmp[i] = dry[i] + (tmp[i] - dry[i]) * (int32_t)(i + 1u) / (int32_t)n;
        } else {
            const vsm_t *y = &vsm[PART_OF(t)][VOX_IX(t, v)];
            int32_t c0 = y->c, cb = y->b;
            c1 = v->uft ? c0 : uc;
            if (v->uft && (uc > c0 + UF_MV || uc < c0 - UF_MV || c0 > cb + UF_MV || c0 < cb - UF_MV))
                uf_go_mv(v, tmp, n, uc, m, c0, cb);
            else
                uf_go(v, tmp, n, uc, m);
        }
        vsm[PART_OF(t)][VOX_IX(t, v)].b = (int16_t)c1;
        vsm[PART_OF(t)][VOX_IX(t, v)].c = (int16_t)uc;
        return;
    }
    if (v->uft && v->uft != UF_BYP) {
        for (i = 0; i < n; i++)
            dry[i] = tmp[i];
        uf_go_mv(v, tmp, n, UF_TOP, m, vsm[PART_OF(t)][VOX_IX(t, v)].c, vsm[PART_OF(t)][VOX_IX(t, v)].b);
        for (i = 0; i < n; i++)
            tmp[i] = dry[i] + (tmp[i] - dry[i]) * (int32_t)(n - 1u - i) / (int32_t)n;
    }
    v->uft = UF_BYP;
}

static inline int32_t chain_amp(int32_t x, int32_t a)
{
    return x > 65535 || x < -65535 ? mulq16(x, (uint32_t)a << 1) : mulq15(x, a);
}

static __attribute__((noinline)) void chain_bend(const track_t *t, const voice_t *v, const int32_t *x, int32_t *dst, uint32_t n, const vmod_t *m)
{
    const vsm_t *y = &vsm[PART_OF(t)][VOX_IX(t, v)];
    int32_t e = y->e, z = m->amp1 - m->amp0 - y->s;
    uint32_t i;
    if (!(e | z))
        return;
    for (i = 0; i < n; i++) {
        int32_t k = (int32_t)i, r = (int32_t)CTL - k;
        int32_t a = (e * ((k * r * r) >> 3) + z * ((k * k * r) >> 3)) >> 12;
        dst[i] += (int32_t)(((int64_t)x[i] * a) >> 15);
    }
}

static __attribute__((noinline)) void chain_stages(const engine_t *e, track_t *t, voice_t *v, int32_t *tmp, int32_t *dst, uint32_t n, const vmod_t *m, int32_t uc)
{
    int32_t dry[CTL];
    int32_t cl[CTL];
    uint32_t i;
    int clean = chain_sub(t, v, tmp, n, m, cl);
    chain_noise(t, v, tmp, n, m);
    chain_f2_pre(t, v, tmp, dry, n, m->p);
    chain_f1(e, t, v, tmp, n, uc, m);
    chain_f2(t, v, tmp, dry, n, m, m->ucn);
    if (clean)
        for (i = 0; i < n; i++)
            tmp[i] += cl[i];
    {
        AMP_RAMP(m);
        const int32_t *x = tmp;
        int32_t *y = dst;
        for (i = n; i; i--, amp_x += amp_d)
            *y++ += (int32_t)(((int64_t)*x++ * (amp_x >> CTL_LOG2)) >> 15);
    }
    chain_bend(t, v, tmp, dst, n, m);
}

static __attribute__((noinline)) void chain_raw(const engine_t *e, track_t *t, voice_t *v, int32_t *raw, uint32_t n, const vmod_t *m)
{
    vmod_t mu = *m;
    uint32_t i;
    for (i = 0; i < n; i++)
        raw[i] = 0;
    mu.amp0 = mu.amp1 = 32767;
    if (STK_N(t, v) > 1u)
        stk_render(e, t, v, raw, n, &mu);
    else
        e->render(t, v, raw, n, &mu);
}

static __attribute__((noinline)) void chain_voice(const engine_t *e, track_t *t, voice_t *v, int32_t *dst, uint32_t n, const vmod_t *m, int32_t uc)
{
    int32_t tmp[CTL];
    if (n > CTL)
        n = CTL;
    chain_raw(e, t, v, tmp, n, m);
    chain_stages(e, t, v, tmp, dst, n, m, uc);
}

static int32_t chain_uc(const engine_t *e, track_t *t, voice_t *v, vmod_t *m, int32_t ucut0, uint32_t msl)
{
    const int16_t *p = t->p;
    int32_t kt, uc;
    if (!e->ufilt)
        return UF_TOP;
    v->msl = (uint16_t)msl;
    kt = p[P_KTRK] ? UF_KT(p[P_KTRK], v->pitch_cur) : 0;
    uc = clamp(ucut0 + m->cutoff + kt, 0, UF_TOP);
    m->ucn = clamp(ucut0 + m->cutoff - m->acc1 + kt, 0, UF_TOP);
    m->cutoff = 0;
    m->ucut = uc;
    return uc;
}

#ifndef CHAIN_ALL
#define CHAIN_ALL 1
#endif
static inline uint32_t chain_f1_on(const engine_t *e, const track_t *t, const voice_t *v, const vmod_t *m, int32_t ucut0)
{
    const int16_t *p = m->p;
    if (!e->ufilt || !(CHAIN_ALL || ACCENT_BOTH(e)))
        return 0;
    if (BYP(t, BY_MULTI))
        return 0;
    if (p[P_FREEC] > 0)
        return 1;
    return clamp(ucut0 + m->cutoff + (p[P_KTRK] ? UF_KT(p[P_KTRK], v->pitch_cur) : 0), 0, UF_TOP) < UF_TOP;
}

static __attribute__((noinline)) void chain_edge_mix(const engine_t *e, track_t *t, voice_t *v, int32_t *raw, int32_t *dst, uint32_t n, const vmod_t *m, int32_t uc, uint32_t on)
{
    int32_t pb[CTL], cb[CTL];
    uint32_t i;
    for (i = 0; i < n; i++) {
        pb[i] = chain_amp(raw[i], amp_at(m, i));
        cb[i] = 0;
    }
    chain_bend(t, v, raw, pb, n, m);
    if (on) {
        chain_f1(e, t, v, pb, n, uc, m);
        v->uft = 0;
        v->chn = VCH_NEW;
        chain_stages(e, t, v, raw, cb, n, m, uc);
        v->chn = VCH_RUN;
        for (i = 0; i < n; i++)
            dst[i] += pb[i] + (cb[i] - pb[i]) * (int32_t)(i + 1u) / (int32_t)n;
    } else {
        chain_stages(e, t, v, raw, cb, n, m, uc);
        v->uft = 0;
        chain_f1(e, t, v, pb, n, uc, m);
        v->chn = VCH_OFF;
        for (i = 0; i < n; i++)
            dst[i] += cb[i] + (pb[i] - cb[i]) * (int32_t)(i + 1u) / (int32_t)n;
    }
}
static __attribute__((noinline)) void chain_edge(const engine_t *e, track_t *t, voice_t *v, int32_t *dst, uint32_t n, const vmod_t *m, int32_t uc, uint32_t on)
{
    int32_t raw[CTL];
    chain_raw(e, t, v, raw, n, m);
    chain_edge_mix(e, t, v, raw, dst, n, m, uc, on);
}

static __attribute__((noinline)) void chain_block(const engine_t *e, track_t *t, voice_t *v, int32_t *dst, uint32_t n, vmod_t *m, int32_t ucut0, uint32_t msl, uint32_t on)
{
    uint32_t was = v->chn;
    int32_t uc;
    if (n > CTL)
        n = CTL;
    uc = chain_uc(e, t, v, m, ucut0, msl);
    if (on && was != VCH_OFF) {
        v->chn = was == VCH_RUN ? VCH_RUN : VCH_NEW;
        chain_voice(e, t, v, dst, n, m, uc);
        v->chn = VCH_RUN;
        return;
    }
    chain_edge(e, t, v, dst, n, m, uc, on);
}
