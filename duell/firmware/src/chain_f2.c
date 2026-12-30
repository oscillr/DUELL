/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define F2_DSLEW 32
#define F2_BSLEW 16
#ifndef F2_CSLEW
#define F2_CSLEW (16 << 8)
#endif
#define F2_CACC 512
#define F2_FADE 8u
#define F2_LGLIDE 32u
static const int16_t F2_MIX[4][3] = {{0, 0, 1024}, {0, 1400, 0}, {1024, 0, -1024}, {1024, 0, 0}};
typedef struct { int32_t s[6]; } f2k_t;
typedef struct {
    f2k_t k, o;
    int32_t drift, nst;
    int32_t cl, cf, dly;
    uint8_t ty, oty, fade, par, dv, lk, lg, dk;
    int8_t bv;
    uint8_t byp;
    uint16_t dcp;
} f2s_t;
static f2s_t f2s[NLIVE][NVOICE];
static inline f2s_t *f2_st(const track_t *t, const voice_t *v) { return &f2s[PART_OF(t)][VOX_IX(t, v)]; }

static inline uint32_t f2_ty(const track_t *t)
{
    uint32_t ty = (uint32_t)t->p[P_TWTYPE];
    if (ty > (uint32_t)TT_COMB)
        return TT_OFF;
    if (ty == (uint32_t)TT_COMB && (t->engine == ENGI_WAVE || t->engine == ENGI_PHYS))
        return TT_LP;
    return ty;
}
__attribute__((noinline)) int chain_f2_on(track_t *t, voice_t *v)
{
    const f2s_t *s;
    if (f2_ty(t) != TT_OFF)
        return 1;
    s = f2_st(t, v);
    return v->chn == VCH_RUN && (s->ty || s->fade);
}

static __attribute__((noinline)) void f2_svf(f2k_t *s, const int32_t *in, int32_t *out, uint32_t n, int32_t i0, int32_t idx, int32_t k, uint32_t mode)
{
    tsvf_t f, e;
    const uint32_t sh = uf_sh(i0, idx), sq = 12u + sh, sq1 = sq + 1u;
    const int32_t em = (1 << sq) - 1, ma = F2_MIX[mode][0], mb = mode >= 2u ? -(k >> 2) : F2_MIX[mode][1], mc = F2_MIX[mode][2], dmb = mb - s->s[2];
    int32_t ic1 = s->s[0], ic2 = s->s[1], e1 = (em >> 1) + 1, e2 = e1, mba = s->s[2] << 5;
    uf_coef(&f, i0, k, sh);
    uf_coef(&e, idx, k, sh);
    e.r -= f.r, e.a -= f.a, e.g -= f.g;
    f.r <<= 5, f.a <<= 5, f.g <<= 5;
    for (; n; n--) {
        int32_t x = (*in++ * 1398) >> 11, a = (f.a += e.a) >> 5, d, v, y;
        KNEE(x, 16000);
        x >>= 1;
        d = a * (x - ic2 - ((((f.r += e.r) >> 5) * ic1) >> 12)) + e1;
        e1 = d & em;
        d >>= sq;
        v = ic1 + (d >> 1);
        ic1 = uf_clip(ic1 + d, 65536);
        d = ic1 >> 9;
        ic1 -= (((d * (a * d)) >> sq1) * (ic1 >> 4) + 2048) >> 12;
        d = ((f.g += e.g) >> 5) * v + e2;
        e2 = d & em;
        d >>= sq;
        y = ic2 + (d >> 1);
        ic2 = uf_clip(ic2 + d, 150000);
        mba += dmb;
        y = (x * ma + v * (mba >> 5) + y * mc) >> 10;
        KNEE(y, 32000);
        *out++ = (y * 3000) >> 10;
    }
    s->s[0] = ic1;
    s->s[1] = ic2;
    s->s[2] = mb;
}
static inline int32_t f2_lk(uint32_t g) { return (int32_t)((g << 10) / ((65536u + (g >> 4)) >> 2)); }
#define LAD_POLE(yo, x, s) v = (int32_t)(((int64_t)((x) - s) * G + 32768) >> 16), yo = v + s, s = yo + v
static __attribute__((noinline)) void f2_lad(f2k_t *s, const int32_t *in, int32_t *out, uint32_t n, int32_t G0, int32_t G1, int32_t res)
{
    int32_t s1 = s->s[0], s2 = s->s[1], s3 = s->s[2], s4 = s->s[3], y4 = s->s[4] >> 7, kq = (s->s[4] & 127) * 142 << 5, dk = res * 142 - (kq >> 5);
    G1 -= G0, G0 <<= 5;
    for (; n; n--) {
        int32_t G = (G0 += G1) >> 5, v, y, u = softclip((*in++ >> 1) - ((((kq += dk) >> 5) * (y4 >> 6)) >> 12)) << 6;
        LAD_POLE(y, u, s1);
        LAD_POLE(y, y, s2);
        LAD_POLE(y, y, s3);
        LAD_POLE(y4, y, s4);
        if ((uint32_t)(y4 + 65536 * 64) > 2u * 65536u * 64u) {
            y4 = y4 < 0 ? -(65536 * 64) : 65536 * 64;
            s4 = y4 + v;
        }
        y = ((y4 + 32) >> 6) << 1;
        KNEE(y, UF_KNEE);
        *out++ = y;
    }
    s->s[0] = s1;
    s->s[1] = s2;
    s->s[2] = s3;
    s->s[3] = s4;
    s->s[4] = y4 * 128 | res;
}
static inline uint32_t f2_comb_ok(const track_t *t, const voice_t *v)
{
    uint32_t pi = PART_OF(t);
    return VOX_IX(t, v) < NVOICE_COMB && (eng_mem_owner[pi] != ENGI_FM6 + 1u || fm6_comb[pi]);
}
static inline __attribute__((always_inline)) int16_t *f2_line(const track_t *t, const voice_t *v, uint32_t *len)
{
    uint32_t pi = PART_OF(t), base = eng_mem_owner[pi] == ENGI_FM6 + 1u ? ((uint32_t)sizeof(fm6_note_t) * FM6_POLY_COMB + 3u) & ~3u : 0u, l = (ENG_MEM_PART - base) / (2u * NVOICE_COMB);
    if (VOX_IX(t, v) >= NVOICE_COMB) {
        *len = 0;
        return 0;
    }
    *len = l;
    return (int16_t *)((uint8_t *)ENG_MEM(pi) + base) + VOX_IX(t, v) * l;
}
static __attribute__((noinline)) void f2_comb(f2k_t *s, int16_t *line, uint32_t len, const int32_t *in, int32_t *out, uint32_t n, int32_t d0, int32_t d1, int32_t fb)
{
    int32_t lp = s->s[0], wr = s->s[1], t0 = s->s[2], dcs = s->s[3], fb0 = s->s[4], da = d0 << 5, dd = d1 - d0, dr = d1 >> 8 ? d1 >> 8 : 1, inv = 65536 / dr, tend = 131072;
    int32_t fe = fb, nm = 4096 - ((((fb < 0 ? -fb : fb) * 2867) >> 12));
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t d, rp, ix, ix1, del, y, ys;
        if (t0 < tend || fb0 != fb) {
            fe = fb0 + (((fb - fb0) * (int32_t)(i + 1u)) >> 5);
            if (t0 < tend) {
                fe = t0 > 65536 ? (fe * ((t0 - 65536) >> 8)) >> 8 : 0;
                t0 += inv;
            }
            nm = 4096 - ((((fe < 0 ? -fe : fe) * 2867) >> 12));
        }
        da += dd;
        d = da >> 5;
        rp = (wr << 8) - d;
        if (rp < 0)
            rp += (int32_t)len << 8;
        ix = rp >> 8;
        ix1 = ix + 1 == (int32_t)len ? 0 : ix + 1;
        del = (line[ix] + (((line[ix1] - line[ix]) * (rp & 255)) >> 8)) << 1;
        lp += ((del - lp) * 3) >> 2;
        dcs += ((lp << 12) - dcs) >> 11;
        y = in[i] + ((fe * (lp - ((dcs + 2048) >> 12))) >> 12);
        ys = soft_knee(y, UF_KNEE);
        line[wr] = (int16_t)((ys + 1) >> 1);
        if (++wr == (int32_t)len)
            wr = 0;
        out[i] = (ys * nm) >> 12;
    }
    s->s[0] = lp;
    s->s[1] = wr;
    s->s[2] = t0 < tend ? t0 : 1 << 20;
    s->s[3] = dcs;
    s->s[4] = fb;
}

static int32_t f2_dly(const vmod_t *m, int32_t tune16, uint32_t len)
{
    uint32_t inc = pitch_inc(clamp(m->pitch16 + tune16, 0, 2047)), d;
    if (m->fine)
        inc += (uint32_t)((int32_t)(inc >> 12) * m->fine);
    d = 0xFFFFFFFFu / ((inc >> 8) | 1u);
    while (d > ((len - 2u) << 8))
        d >>= 1;
    return d > 512u + 85u ? (int32_t)d - 85 : 512;
}

static void f2_start(const track_t *t, const voice_t *v, f2s_t *s, f2k_t *k, uint32_t ty, int32_t x, int32_t res)
{
    uint32_t i;
    for (i = 0; i < 6u; i++)
        k->s[i] = 0;
    if (ty >= TT_LP && ty <= TT_NOTCH) {
        k->s[1] = soft_knee((x * 1398) >> 11, 16000) >> 1;
        k->s[2] = ty >= TT_HP ? -((UF_K(clamp(res, 0, 127))) >> 2) : F2_MIX[ty - TT_LP][1];
        s->drift = 0;
        if (!s->nst)
            s->nst = 0x2468ACE + (int32_t)v->age;
    } else if (ty == TT_LADDER) {
        int32_t y = ((x >> 1) * 4096) / (4096 + clamp(res, 0, 127) * 142);
        k->s[0] = k->s[1] = k->s[2] = k->s[3] = y << 6;
        k->s[4] = (y << 6) * 128 | clamp(res, 0, 127);
    } else if (ty == TT_COMB && f2_comb_ok(t, v)) {
        uint32_t pi = PART_OF(t), len;
        int16_t *line;
        if (eng_mem_owner[pi] == ENGI_WAVE + 1u || eng_mem_owner[pi] == ENGI_PHYS + 1u) {
            memset(eng_mem[pi].b, 0, ENG_MEM_PART);
            eng_mem_owner[pi] = 0;
        }
        line = f2_line(t, v, &len);
        memset(line, 0, len * 2u);
        s->dly = s->drift = 0;
    }
}

static uint32_t ins_isqrt(uint32_t v);
static int32_t f2_comp(uint32_t d)
{
    uint32_t q, q4;
    if (!d)
        return 4096;
    q = ins_isqrt((4096u + d * d * 2u) << 16);
    q4 = ins_isqrt(q << 8);
    return (int32_t)(0x80000000u / ((q * q4) >> 6));
}
#ifdef DUELL_TWIN_COUNT
static uint32_t twin_drive_runs;
#define TWIN_COUNT_DRIVE() twin_drive_runs++
#else
#define TWIN_COUNT_DRIVE() ((void)0)
#endif
static __attribute__((noinline)) int32_t f2_drv(int32_t *b, uint32_t n, uint32_t d0, uint32_t d1, int32_t c0)
{
    int32_t g0 = 4096 + (int32_t)(d0 * d0 * 2u), g1 = 4096 + (int32_t)(d1 * d1 * 2u), c1, w0 = d0 < 12u ? (int32_t)((d0 * 5461u) >> 4) : 4096, w1 = d1 < 12u ? (int32_t)((d1 * 5461u) >> 4) : 4096;
    int32_t ga, ca, wa, dg, dc, dw;
    uint32_t i;
    TWIN_COUNT_DRIVE();
    c0 = c0 ? c0 : f2_comp(d0);
    c1 = d1 == d0 ? c0 : f2_comp(d1);
    ga = g0 << 5;
    ca = c0 << 5;
    wa = w0 << 5;
    dg = g1 - g0;
    dc = c1 - c0;
    dw = w1 - w0;
    for (i = 0; i < n; i++) {
        int32_t x = b[i], wet;
        ga += dg;
        ca += dc;
        wa += dw;
        wet = (softclip(((clamp(x, -57000, 57000) >> 1) * (ga >> 5)) >> 12) * (ca >> 5)) >> 11;
        b[i] = x + (((wet - x) * (wa >> 7)) >> 10);
    }
    return c1;
}

typedef struct {
    uint32_t ty, fresh, par0, par1, d0, d1;
    int32_t b0, b1, res, cab0, cab, tune, dc0, dc1;
} f2q_t;
static __attribute__((noinline)) void f2_plan(const track_t *t, const voice_t *v, const f2s_t *s, f2q_t *q, const int16_t *p)
{
    uint32_t pt;
    q->ty = f2_ty(t);
    if (q->ty == TT_COMB && !f2_comb_ok(t, v))
        q->ty = TT_LP;
    q->fresh = !s->ty && q->ty;
    pt = q->ty && (XV(t, X_ROUTE) & 1) ? F2_FADE : 0u;
    q->par0 = q->fresh ? pt : s->par;
    q->par1 = q->par0 < pt ? q->par0 + 1u : q->par0 > pt ? q->par0 - 1u : q->par0;
    q->d1 = q->ty ? (uint32_t)clamp(p[P_DRV2], 0, 127) : 0u;
    q->d0 = q->fresh ? q->d1 : s->dv;
    q->dc0 = q->fresh ? 0 : s->dcp;
    q->dc1 = q->dc0;
    q->d1 = (uint32_t)((int32_t)q->d0 + clamp((int32_t)q->d1 - (int32_t)q->d0, -F2_DSLEW, F2_DSLEW));
    if (q->d1 != q->d0)
        q->dc1 = 0;
    q->b1 = q->ty ? clamp(p[P_BLEND], -64, 63) : 0;
    q->b0 = q->fresh ? q->b1 : s->bv;
    q->b1 = q->b0 + clamp(q->b1 - q->b0, -F2_BSLEW, F2_BSLEW);
    q->res = p[P_RES2];
}
static inline int32_t f2_wp(const f2q_t *q, uint32_t i)
{
    return (int32_t)(q->par0 * 32u) + (q->par1 > q->par0 ? (int32_t)(i + 1u) : q->par1 < q->par0 ? -(int32_t)(i + 1u) : 0);
}
static inline int32_t f2_bq(const f2q_t *q, uint32_t i)
{
    int32_t x = (int32_t)(i + 1u);
    return (q->b0 << 5) + (((q->b1 - q->b0) * (x * x * (96 - 2 * x)) + 512) >> 10);
}

__attribute__((noinline)) void chain_f2_pre(track_t *t, voice_t *v, int32_t *tmp, int32_t *dry, uint32_t n, const int16_t *p)
{
    f2s_t *s = f2_st(t, v);
    f2q_t q;
    uint32_t i;
    if (v->chn == VCH_NEW) {
        s->ty = TT_OFF;
        s->fade = 0;
    }
    f2_plan(t, v, s, &q, p);
    s->dk = 0;
    if (!q.ty && !s->ty && !s->fade)
        return;
    if (q.par0 == F2_FADE && q.par1 == F2_FADE) {
        if (q.d0 | q.d1) {
            int32_t c = f2_drv(tmp, n, q.d0, q.d1, q.dc0);
            if (q.d0 == q.d1)
                s->dcp = (uint16_t)c;
        }
        for (i = 0; i < n; i++)
            dry[i] = tmp[i];
        s->dk = 2;
    } else if (q.par0 | q.par1) {
        for (i = 0; i < n; i++)
            dry[i] = tmp[i];
        s->dk = 1;
        if (q.d0 | q.d1) {
            f2_drv(tmp, n, q.d0, q.d1, q.dc0);
            for (i = 0; i < n; i++)
                tmp[i] = dry[i] + (((tmp[i] - dry[i]) * f2_wp(&q, i)) >> 8);
        }
    } else if (q.b0 > 0 || q.b1 > 0) {
        for (i = 0; i < n; i++)
            dry[i] = tmp[i];
        s->dk = 1;
    }
}

#define TW_OFF_G(q) ((q) < 0 ? -(((-(q) >> 4) * 49496 + 2048) >> 12) : ((((q) >> 4) * 49496 + 2048) >> 12))
static __attribute__((noinline)) void f2_cut(track_t *t, voice_t *v, const vmod_t *m, int32_t uc, f2q_t *q, f2s_t *s)
{
    const mod_win_t *mod = &MODW(t);
    int32_t c2 = DEPX(t, DX_CUT2), ed = DEPX(t, DX_F2E), ms, lf = mulq15(t->lfo_val, t->lfo_fade), c, link = XV(t, X_LINK) != 0;
    uint32_t lo = pn[PART_OF(t)].lo;
    if (mod->on && mod->vfe)
        ed = (((ed >> 8) * vel_env_q8(mod->vfe, v->mvel)) >> 8) * 256;
    ms = (E2Q(t, v) * ed) >> 15;
    if (lo)
        ms += lfn[PART_OF(t)][VOX_IX(t, v)].f2;
    if (!(lo & 1u)) {
        if (mod->on && mod->ldep < 32767)
            lf = mulq15(lf, mod->ldep);
        ms += (lf * DEPX(t, DX_F2L1)) >> 15;
    }
    if (!(lo & 2u) && DEPX(t, DX_F2L2)) {
        lf = mulq15(t->lfo2.val, t->lfo2.fade);
        if (mod->on && mod->ldep2 < 32767)
            lf = mulq15(lf, mod->ldep2);
        ms += (lf * DEPX(t, DX_F2L2)) >> 15;
    }
    if (mod->on)
        ms += mod_f2_voice(t, v, m->envq15);
    q->tune = clamp((clamp(c2, -24 * 256, 24 * 256) >> 4) + ((ms * 2711) >> 15), -768, 768);
    c = link ? uc + TW_OFF_G(clamp(c2, -TW_OFF_MAX * 256, TW_OFF_MAX * 256)) : clamp(c2, 0, UF_STEPS * 256);
    if (XV(t, X_KTRK2))
        c += UF_KT(XV(t, X_KTRK2), v->pitch_cur);
    c = clamp(c + ms, 0, UF_TOP);
    if (q->fresh) {
        s->lg = 0;
    } else if (s->lk != link && q->ty != TT_COMB) {
        s->lg = F2_LGLIDE;
        s->cf = s->cl;
    }
    s->lk = (uint8_t)link;
    if (s->lg) {
        c = s->cf + (((c - s->cf) * (int32_t)(F2_LGLIDE + 1u - s->lg)) >> 5);
        s->lg--;
    }
    q->cab0 = q->fresh ? c : s->cl;
    s->cl = c;
    q->cab = c;
}

#define F2_BG_A 1401
static __attribute__((noinline)) void f2_guard(f2k_t *k, const int32_t *in, int32_t *out, uint32_t n, int32_t a0, int32_t a1, int32_t sh0, int32_t share)
{
    int32_t b = k->s[5], aq = a0 << 5, sq = sh0 << 5;
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t d;
        aq += a1 - a0;
        sq += share - sh0;
        d = ((clamp(in[i], -200000, 200000) - out[i]) * sq) >> 5;
        b += (int32_t)(((int64_t)(d * 16 - b) * (aq >> 5) + 32768) >> 16);
        out[i] = clamp(out[i] + soft_knee(out[i] + ((b + 128) >> 8), UF_KNEE) - soft_knee(out[i], UF_KNEE), -65535, 65535);
    }
    k->s[5] = !share && b > -512 && b < 512 ? 0 : b;
}

static void f2_go(const track_t *t, const voice_t *v, const vmod_t *m, f2s_t *s, f2k_t *k, uint32_t ty, const f2q_t *q, const int32_t *in, int32_t *out, uint32_t n)
{
    if (ty == TT_COMB && !f2_comb_ok(t, v))
        ty = TT_LP;
    int32_t bg = 0, bg0 = 0, gi[CTL];
    if (ty == TT_COMB || ty == TT_LADDER) {
        if (XV(t, X_BGUARD))
            bg = clamp(ty == TT_COMB ? -q->res : q->res, 0, 16);
        if (bg | k->s[5])
            bg0 = clamp(ty == TT_COMB ? -k->s[4] / 61 : k->s[4] & 127, 0, 16);
        if (bg | k->s[5]) {
            uint32_t i;
            for (i = 0; i < n; i++)
                gi[i] = in[i];
            in = gi;
        }
    }
    if (ty == TT_COMB) {
        uint32_t len;
        int16_t *line = f2_line(t, v, &len);
        int32_t d1 = f2_dly(m, q->tune, len);
        if (s->dly)
        {
            int32_t w = d1 - s->dly;
            w = clamp((w + (w < 0 ? -7 : 7)) / 8, -F2_CSLEW, F2_CSLEW);
            s->drift = clamp(w, s->drift - F2_CACC, s->drift + F2_CACC);
            d1 = clamp(s->dly + s->drift, 256, (int32_t)(len - 2u) << 8);
        }
        f2_comb(k, line, len, in, out, n, s->dly ? s->dly : d1, d1, clamp(q->res, -64, 63) * 61);
        s->dly = d1;
        if (bg | k->s[5])
            f2_guard(k, in, out, n, F2_BG_A, F2_BG_A, bg0, bg);
    } else if (ty == TT_LADDER) {
        const uint32_t h0 = svf_g(40 + ((q->cab0 * 99) >> 6)), h = svf_g(40 + ((q->cab * 99) >> 6));
        const int32_t g0 = (int32_t)(h0 >> 8), g = (int32_t)(h >> 8);
        f2_lad(k, in, out, n, f2_lk(h0), f2_lk(h), clamp(q->res, 0, 127));
        if (bg | k->s[5])
            f2_guard(k, in, out, n, g0 << 3 < F2_BG_A ? g0 << 3 : F2_BG_A, g << 3 < F2_BG_A ? g << 3 : F2_BG_A, bg0, bg);
    } else if (ty) {
        const int32_t k0 = UF_K(clamp(q->res, 0, 127)), dw = clamp(k0, 0, 2048);
        int32_t i0 = clamp(40 + ((q->cab0 * 99) >> 6) + ((s->drift * dw) >> 11), 0, 127 << 8);
        s->drift += (((int32_t)(noise32(&s->nst) >> 22) - 512) - s->drift) >> 3;
        f2_svf(k, in, out, n, i0, clamp(40 + ((q->cab * 99) >> 6) + ((s->drift * dw) >> 11), 0, 127 << 8), k0, ty - TT_LP);
    } else if (in != out) {
        uint32_t i;
        for (i = 0; i < n; i++)
            out[i] = in[i];
    }
}
static __attribute__((noinline)) const int32_t *f2_bypsave(int32_t *a, const int32_t *tmp, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        a[i] = tmp[i];
    return a;
}
static __attribute__((noinline)) void f2_bypmix(int32_t *ob, const int32_t *dc, uint32_t n, uint32_t by, uint32_t wby)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t w = by ? (wby ? (int32_t)n : (int32_t)(i + 1u)) : (int32_t)(n - 1u - i);
        ob[i] += ((dc[i] - ob[i]) * w) / (int32_t)n;
    }
}
__attribute__((noinline)) void chain_f2(track_t *t, voice_t *v, int32_t *tmp, int32_t *dry, uint32_t n, const vmod_t *m, int32_t uc)
{
    f2s_t *s = f2_st(t, v);
    f2q_t q;
    int32_t a[CTL], b[CTL];
    const int32_t *in;
    uint32_t i, sers, para, bl, plain, by = BYP(t, BY_TWIN), wby = s->byp;
    const int32_t *dc = 0;
    if (v->chn == VCH_NEW) {
        s->ty = TT_OFF;
        s->fade = 0;
    }
    f2_plan(t, v, s, &q, m->p);
    if (!q.ty && !s->ty && !s->fade)
        return;
    if (q.fresh) {
        s->fade = 0;
        if (v->chn == VCH_RUN) {
            s->oty = TT_OFF;
            s->fade = F2_FADE;
        }
    }
    f2_cut(t, v, m, uc, &q, s);
    sers = !(q.par0 | q.par1);
    para = q.par0 == F2_FADE && q.par1 == F2_FADE;
    bl = (uint32_t)(q.b0 | q.b1);
    if (s->ty && q.ty != s->ty && !s->fade) {
        s->o = s->k;
        s->oty = s->ty;
        s->fade = F2_FADE;
    }
    plain = sers && !bl && !s->fade;
    if (plain) {
        if (q.d0 | q.d1)
            q.dc1 = f2_drv(tmp, n, q.d0, q.d1, q.dc0);
        in = tmp;
    } else if (para) {
        in = dry;
    } else {
        for (i = 0; i < n; i++) {
            int32_t bq = f2_bq(&q, i);
            a[i] = s->dk && bq > 0 ? tmp[i] + (((dry[i] - tmp[i]) * ((bq * 65) >> 7)) >> 10) : tmp[i];
        }
        if (q.d0 | q.d1)
            q.dc1 = f2_drv(a, n, q.d0, q.d1, q.dc0);
        if (!sers) {
            for (i = 0; i < n; i++)
                b[i] = dry[i];
            if (q.d0 | q.d1)
                f2_drv(b, n, q.d0, q.d1, q.dc0);
            for (i = 0; i < n; i++)
                a[i] += ((b[i] - a[i]) * f2_wp(&q, i)) >> 8;
        }
        in = a;
    }
    if (s->ty != q.ty && q.ty)
        f2_start(t, v, s, &s->k, q.ty, in[0], q.res);
    if (by | wby)
        dc = plain ? f2_bypsave(a, tmp, n) : in;
    f2_go(t, v, m, s, &s->k, q.ty, &q, in, plain ? tmp : b, n);
    if (s->fade) {
        uint32_t base = (F2_FADE - s->fade) * 32u;
        f2_go(t, v, m, s, &s->o, s->oty, &q, in, a, n);
        for (i = 0; i < n; i++)
            b[i] = a[i] + (((b[i] - a[i]) * (int32_t)(base + i + 1u)) >> 8);
        s->fade--;
    }
    if (by | wby)
        f2_bypmix(plain ? tmp : b, dc, n, by, wby);
    s->byp = (uint8_t)by;
    if (!plain) {
        if (para) {
            for (i = 0; i < n; i++)
                tmp[i] += ((b[i] - tmp[i]) * (((f2_bq(&q, i) + 2048) * 129) >> 9)) >> 10;
        } else if (sers) {
            for (i = 0; i < n; i++) {
                int32_t bq = f2_bq(&q, i);
                tmp[i] = bq < 0 ? b[i] + (((b[i] - tmp[i]) * (bq >> 1)) >> 10) : b[i];
            }
        } else {
            for (i = 0; i < n; i++) {
                int32_t y1 = tmp[i], y2 = b[i], bq = f2_bq(&q, i), os = bq < 0 ? y2 + (((y2 - y1) * (bq >> 1)) >> 10) : y2, op = y1 + (((y2 - y1) * (((bq + 2048) * 129) >> 9)) >> 10);
                tmp[i] = os + (((op - os) * f2_wp(&q, i)) >> 8);
            }
        }
    }
    s->ty = (uint8_t)q.ty;
    s->par = (uint8_t)q.par1;
    s->dv = (uint8_t)q.d1;
    s->dcp = (uint16_t)(q.d0 | q.d1 ? q.dc1 : 4096);
    s->bv = (int8_t)q.b1;
}

int twin_on(const track_t *t) { return f2_ty(t) != TT_OFF; }
void twin_link_set(track_t *t, int on)
{
    int32_t knob = clamp(t->p[P_FREEA], 0, UF_STEPS), c = t->p[P_CUT2];
    on = on != 0;
    if (on != (XV(t, X_LINK) != 0) && t->p[P_TWTYPE] != TT_COMB)
        t->p[P_CUT2] = (int16_t)(on ? clamp(TW_STEPS_OFF(c - knob), -TW_OFF_MAX, TW_OFF_MAX) : clamp(knob + TW_OFF_STEPS(clamp(c, -TW_OFF_MAX, TW_OFF_MAX)), 0, UF_STEPS));
    XV(t, X_LINK) = (int16_t)on;
}
void twin_type_set(track_t *t, int type)
{
    if (type < TT_OFF || type > TT_COMB || (type == TT_COMB && (t->eng_req == ENGI_WAVE || t->eng_req == ENGI_PHYS)))
        return;
    if ((t->p[P_TWTYPE] == TT_COMB) != (type == TT_COMB)) {
        t->p[P_RES2] = 0;
        t->p[P_CUT2] = (int16_t)(type == TT_COMB || XV(t, X_LINK) ? 0 : UF_STEPS);
    }
    t->p[P_TWTYPE] = (int16_t)type;
}
