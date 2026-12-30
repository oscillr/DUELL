/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */

#ifndef SH_GRAIN_ONCE
#define SH_GRAIN_ONCE
static inline __attribute__((always_inline)) int32_t sh_grain(const int16_t *b, uint32_t w, uint32_t ph, uint32_t up)
{
    uint32_t d, di, f, p4;
    int32_t a, c, tri;
    ph &= (SH_LEN << 16) - 1u;
    d = up ? (SH_LEN << 16) - ph : ph;
    di = d >> 16, f = (d >> 8) & 255u;
    a = b[(w - di) & (SH_LEN - 1u)];
    c = b[(w - di - 1u) & (SH_LEN - 1u)];
    p4 = ph >> 12;
    tri = (int32_t)(p4 < 16384u ? p4 : 32767u - p4);
    return (a + (((c - a) * (int32_t)f) >> 8)) * tri >> 13;
}
#endif
#ifndef CHO_DSL
#define CHO_DSL 1536
#endif
#ifndef CHO_OFF
#define CHO_OFF 0x80000000u
#endif
#define CHO_BASE (75 << 8)
#define CHO_SWK 7237
#define CHO_LPK 23700
#define CHO_SAT 5461
#define CHO_TOP 46340
#define DM_STEP 128
#ifndef DE_FADE
#define DE_FADE 1024u
#define DE_OFFR ((uint32_t)(FS / 100u))
#define DE_REND (2u * DE_FADE + 512u)
enum { DE_RETRIG, DE_REVERSE, DE_UP, DE_DOWN, DE_NONE };
#endif

static __attribute__((noinline)) void spring_glide_p(const bus_t *B, const int32_t *rev_in, int32_t *out, uint32_t n, int32_t g, int32_t kl,
                                                          int32_t s0, int32_t dq, int32_t wob)
{
    fxs_t *const b_fx = B->fx;
    revu_t *const b_u = B->u;
    int16_t *const b_comb = B->comb;
    uint32_t i, k;
    int16_t *ln = b_comb;
    int32_t *ap = b_u->sp, q = s0;
    for (i = 0; i < n; i++) {
        uint32_t wp = b_fx->sp_w, j = (wp & 3u) * (SP_N + 1u), d, d2, d3;
        int32_t x = mulq15(rev_in[i], 2580), r, p, o, w, l3, f, f2, f3, a, b;
        q += dq;
        d = (uint32_t)q >> 8, f = q & 255;
        a = ln[(wp - d) & SP_MASK], b = ln[(wp - d - 1u) & SP_MASK];
        r = a + (((b - a) * f) >> 8);
        w = (q >> 1) + wob;
        d2 = (uint32_t)w >> 8, f2 = w & 255;
        l3 = (q * 3) >> 2;
        d3 = (uint32_t)l3 >> 8, f3 = l3 & 255;
        b_fx->sp_lp += mulq15(r - b_fx->sp_lp, kl);
        o = b_fx->sp_lp * g;
        x += (o + ((o >> 31) & 32767)) >> 15;
        o = x - b_fx->sp_hp + b_fx->sp_he;
        b_fx->sp_he = o & 63;
        b_fx->sp_hp += o >> 6;
        x -= b_fx->sp_hp;
        p = ap[j];
        ap[j] = x;
        for (k = 1; k <= SP_N; k++) {
            int32_t v = (x - ap[j + k]) * SP_A;
            o = ap[j + k];
            x = ((v + ((v >> 31) & 4095)) >> 12) + p;
            p = o;
            ap[j + k] = x;
        }
        ln[wp & SP_MASK] = (int16_t)clamp(x, -32768, 32767);
        b_fx->sp_w = (uint16_t)(wp + 1u);
        a = ln[(wp - d2) & SP_MASK], b = ln[(wp - d2 - 1u) & SP_MASK];
        o = ln[(wp - d3) & SP_MASK];
        out[i] += (a + (((b - a) * f2) >> 8)) * 4 + (o + (((ln[(wp - d3 - 1u) & SP_MASK] - o) * f3) >> 8)) * 2;
    }
}

static __attribute__((noinline)) void rev_spring_p(const bus_t *B, const int32_t *rev_in, int32_t *out, uint32_t n)
{
    fxs_t *const b_fx = B->fx;
    revu_t *const b_u = B->u;
    int16_t *const b_comb = B->comb;
    uint32_t i, k, s = (uint32_t)SV_RSIZE;
    int32_t g = 19661 + (int32_t)s * 85;
    if (g > 31800)
        g = 31800;
    int32_t kl = 26000 - song.g[G_RDAMP] * 160;
    int32_t len = (int32_t)(1323u + ((s * 1323u) >> 7)) << 8, L, L2, L3, f, w;
    int16_t *ln = b_comb;
    int32_t *ap = b_u->sp;
    if (!b_fx->sp_size)
        b_fx->sp_size = len;
    b_fx->sp_ph += 2u * LFO_INC[24];
    {
        int32_t s0 = b_fx->sp_size, dq = clamp(len - s0, -256, 256) / (int32_t)CTL;
        if (dq && n == CTL) {
            b_fx->sp_size = s0 + dq * (int32_t)CTL;
            spring_glide_p(B, rev_in, out, n, g, kl, s0, dq, (osc_sine(b_fx->sp_ph) * 3) >> 8);
            return;
        }
        b_fx->sp_size = len;
    }
    L = b_fx->sp_size >> 8;
    w = (b_fx->sp_size >> 1) + ((osc_sine(b_fx->sp_ph) * 3) >> 8);
    L2 = w >> 8;
    f = w & 255;
    L3 = (L * 3) >> 2;
    for (i = 0; i < n; i++) {
        uint32_t wp = b_fx->sp_w, j = (wp & 3u) * (SP_N + 1u);
        int32_t x = mulq15(rev_in[i], 2580), r = ln[(wp - (uint32_t)L) & SP_MASK], p, o;
        int32_t t0 = ln[(wp - (uint32_t)L2) & SP_MASK], t1 = ln[(wp - (uint32_t)L2 - 1u) & SP_MASK];
        b_fx->sp_lp += mulq15(r - b_fx->sp_lp, kl);
        o = b_fx->sp_lp * g;
        x += (o + ((o >> 31) & 32767)) >> 15;
        o = x - b_fx->sp_hp + b_fx->sp_he;
        b_fx->sp_he = o & 63;
        b_fx->sp_hp += o >> 6;
        x -= b_fx->sp_hp;
        p = ap[j];
        ap[j] = x;
        for (k = 1; k <= SP_N; k++) {
            int32_t v = (x - ap[j + k]) * SP_A;
            o = ap[j + k];
            x = ((v + ((v >> 31) & 4095)) >> 12) + p;
            p = o;
            ap[j + k] = x;
        }
        ln[wp & SP_MASK] = (int16_t)clamp(x, -32768, 32767);
        b_fx->sp_w = (uint16_t)(wp + 1u);
        out[i] += (t0 + (((t1 - t0) * f) >> 8)) * 4 + ln[(wp - (uint32_t)L3) & SP_MASK] * 2;
    }
}

static __attribute__((noinline)) void hall_gains_p(const bus_t *B, int32_t s)
{
    hall_t *const b_hl = B->hl;
    uint32_t q = exp2_neg((uint32_t)s * 65536u / 30u), k, g;
    for (k = 0; k < HL_NL; k++) {
        g = exp2_neg((HL_LEN[k] * 59u * q) >> 15);
        b_hl->g[k] = (int16_t)(((g > 32440u ? 32440u : g) * 6193u) >> 15);
    }
    b_hl->sz = (int16_t)(s + 1);
}

static __attribute__((noinline)) void rev_hall_p(const bus_t *B, const int32_t *rev_in, int32_t *out, uint32_t n)
{
    hall_t *const b_hl = B->hl;
    revu_t *const b_u = B->u;
    int16_t *const b_comb = B->comb;
    int16_t *b = b_comb, *a = b_u->ap;
    uint32_t i, k, s, m, d;
    int32_t kd = HL_KD(song.g[G_RDAMP]);
    int32_t xp = b_hl->x, hp = b_hl->hp, he = b_hl->he, mp = b_hl->m, sp = b_hl->s;
    (void)n;
    if (b_hl->sz != SV_RSIZE + 1)
        hall_gains_p(B, SV_RSIZE);
    for (i = 0; i < HL_NC; i++) {
        int32_t x = (xp + 2 * rev_in[2u * i] + rev_in[2u * i + 1u]) >> 2, v;
        xp = rev_in[2u * i + 1u];
        x = mulq15(clamp(x, -262143, 262143), 2580);
        v = x - hp + he;
        he = v & 31;
        hp += v >> 5;
        b_hl->bx[i] = x - hp;
    }
    b_hl->x = xp, b_hl->hp = hp, b_hl->he = he;
    for (k = 0; k < HL_NAP; k++) {
        d = b_hl->d[k];
        HL_RUNS(d, HL_AP[k], m, s, hall_ap(a + d, HL_APG[k], b_hl->bx + s, m));
        b_hl->d[k] = (uint16_t)d;
        a += HL_AP[k];
    }
    b_hl->ph += HL_LFO;
    for (k = 0; k < HL_NL; k++) {
        int32_t g = b_hl->g[k], f = 0;
        if ((HL_LPM >> k) & 1u)
            d = b_hl->i[k];
        else {
            uint32_t r = (uint32_t)(((HL_MOD + 2) << 8) +
                                    ((osc_sine(b_hl->ph * (1u + (k & 1u)) + k * 0x2C000000u) * HL_MOD) >> 7));
            f = (int32_t)(r & 255u);
            d = b_hl->i[k] + (r >> 8);
            d = d >= HL_LEN[k] ? d - HL_LEN[k] : d;
        }
        if ((HL_LPM >> k) & 1u) {
            HL_RUNS(d, HL_LEN[k], m, s, hall_end_lp(b + d, b_hl->y[k] + s, m, g, &b_hl->lp[k], &b_hl->le[k], kd));
        } else {
            HL_RUNS(d, HL_LEN[k], m, s, hall_end(b + d, f, b_hl->y[k] + s, m, g));
        }
        b += HL_LEN[k] + 1u;
    }
    for (i = 0; i < HL_NC; i++) {
        int32_t y0 = b_hl->y[0][i], y1 = b_hl->y[1][i], y2 = b_hl->y[2][i], y3 = b_hl->y[3][i];
        int32_t y4 = b_hl->y[4][i], y5 = b_hl->y[5][i], y6 = b_hl->y[6][i], y7 = b_hl->y[7][i], x = b_hl->bx[i];
        int32_t t, p0, p1, p2, p3, p4, p5, p6;
        b_hl->l[i] = y0 + y3 + y4 - y7;
        b_hl->r[i] = y1 + y2 + y5 + y6;
        t = y1 + y2 + y3 + y4 + y5 + y6 + y7;
        p0 = y2 + y3 + y5, p1 = y3 + y4 + y6, p2 = y4 + y5 + y7, p3 = y5 + y6 + y1;
        p4 = y6 + y7 + y2, p5 = y7 + y1 + y3, p6 = y1 + y2 + y4;
        y0 += t;
        b_hl->y[0][i] = (int16_t)clamp(t + x, -32768, 32767);
        b_hl->y[1][i] = (int16_t)clamp(2 * p0 + y1 - y0 + x, -32768, 32767);
        b_hl->y[2][i] = (int16_t)clamp(2 * p1 + y2 - y0 + x, -32768, 32767);
        b_hl->y[3][i] = (int16_t)clamp(2 * p2 + y3 - y0 + x, -32768, 32767);
        b_hl->y[4][i] = (int16_t)clamp(2 * p3 + y4 - y0 + x, -32768, 32767);
        b_hl->y[5][i] = (int16_t)clamp(2 * p4 + y5 - y0 + x, -32768, 32767);
        b_hl->y[6][i] = (int16_t)clamp(2 * p5 + y6 - y0 + x, -32768, 32767);
        b_hl->y[7][i] = (int16_t)clamp(2 * p6 + y7 - y0 - x, -32768, 32767);
    }
    b = b_comb;
    for (k = 0; k < HL_NL; k++) {
        d = b_hl->i[k];
        HL_RUNS(d, HL_LEN[k], m, s, for (i = 0; i < m; i++) b[d + i] = b_hl->y[k][s + i]; if (!d) b[HL_LEN[k]] = b[0]);
        b_hl->i[k] = (uint16_t)d;
        b += HL_LEN[k] + 1u;
    }
    for (i = 0; i < HL_NC; i++) {
        int32_t mm = (b_hl->l[i] + b_hl->r[i]) * HL_OUT, ss = (b_hl->l[i] - b_hl->r[i]) * HL_OUT;
        out[2u * i] += (mp + mm) >> 1;
        out[2u * i + 1u] += mm;
        b_hl->sd[2u * i] = (sp + ss) >> 1;
        b_hl->sd[2u * i + 1u] = ss;
        mp = mm;
        sp = ss;
    }
    b_hl->m = mp, b_hl->s = sp;
    b_hl->side = 1;
}

static inline int32_t sh_lp_p(const bus_t *B, int32_t r)
{
    fxs_t *const b_fx = B->fx;
    int32_t y = (r + 2 * b_fx->sh_z1 + b_fx->sh_z2 + 2) >> 2, y2;
    b_fx->sh_z2 = b_fx->sh_z1;
    b_fx->sh_z1 = r;
    y2 = (y + 2 * b_fx->sh_z3 + b_fx->sh_z4 + 2) >> 2;
    b_fx->sh_z4 = b_fx->sh_z3;
    b_fx->sh_z3 = y;
    return y2;
}

static inline int32_t sh_rlp_p(const bus_t *B, int32_t x)
{
    fxs_t *const b_fx = B->fx;
    int32_t y = (x + 2 * b_fx->sh_q1 + b_fx->sh_q2 + 2) >> 2, y2;
    b_fx->sh_q2 = b_fx->sh_q1;
    b_fx->sh_q1 = x;
    y2 = (y + 2 * b_fx->sh_q3 + b_fx->sh_q4 + 2) >> 2;
    b_fx->sh_q4 = b_fx->sh_q3;
    b_fx->sh_q3 = y;
    return y2;
}

static __attribute__((noinline)) uint32_t rev_shimx_p(const bus_t *B, const int32_t *t, int32_t *out, uint32_t n)
{
    fxs_t *const b_fx = B->fx;
    shim_t *const b_shim = B->shim;
    const int16_t *b = b_shim->buf;
    const uint32_t wrap = (SH_LEN << 16) - 1u, half = (SH_LEN / 2u) << 16;
    uint32_t i, pu, pd, cfg, w = b_fx->sh_w;
    int32_t g, su, sd, dev, o;
    uint32_t want = song.g[G_SHPITCH] == SHP_DOWN ? SHP_DOWN : SHP_UP, mod = (uint32_t)clamp(song.g[G_SHMOD], 0, 100);
    if (!b_fx->sh_x) {
        b_fx->sh_x = 1, b_fx->sh_cfg = SHP_UP, b_fx->sh_g = 32767;
        b_fx->sh_pu = (b_fx->sh_ph & (SH_LEN - 1u)) << 16, b_fx->sh_pd = 0;
    }
    if (want == SHP_UP && !mod && b_fx->sh_cfg == SHP_UP && b_fx->sh_g == 32767) {
        b_fx->sh_ph = ((b_fx->sh_pu + 32768u) >> 16) & (SH_LEN - 1u);
        b_fx->sh_x = 0;
        return 0;
    }
    b_fx->sh_l1 += SH_L1 * n, b_fx->sh_l2 += SH_L2 * n;
    dev = ((osc_sine(b_fx->sh_l1) + osc_sine(b_fx->sh_l2)) >> 1) * (int32_t)mod * 19 >> 16;
    su = 65536 + 2 * dev, sd = 32768 - (dev >> 1);
    pu = b_fx->sh_pu, pd = b_fx->sh_pd, cfg = b_fx->sh_cfg, g = b_fx->sh_g;
    for (i = 0; i < n; i++) {
        int32_t x = 0, ti = t[i];
        o = ti - b_fx->sh_hp + b_fx->sh_he;
        b_fx->sh_he = o & 511;
        b_fx->sh_hp += o >> 9;
        ti -= b_fx->sh_hp;
        ti = ti > SH_OGATE ? ti - SH_OGATE : ti < -SH_OGATE ? ti + SH_OGATE : 0;
        out[i] += ti;
        b_shim->buf[w & (SH_LEN - 1u)] = (int16_t)clamp(sh_lp_p(B, ti >> 1), -32768, 32767);
        if (want != cfg) {
            g -= SH_FADE;
            if (g <= 0)
                g = 0, cfg = want, pu = pd = 0;
        } else if (g < 32767) {
            g += SH_FADE;
            if (g > 32767)
                g = 32767;
        }
        if (cfg == SHP_UP) {
            x += sh_grain(b, w, pu, 1u);
            x += sh_grain(b, w, pu + half, 1u);
        } else {
            x += sh_grain(b, w, pd, 0u);
            x += sh_grain(b, w, pd + half, 0u);
        }
        x = mulq16(x, (uint32_t)g << 1);
        pu += (uint32_t)su, pd += (uint32_t)sd;
        pu &= wrap, pd &= wrap;
        w++;
        x = sh_rlp_p(B, x);
        x = x > SH_GATE ? x - SH_GATE : x < -SH_GATE ? x + SH_GATE : 0;
        b_shim->fb[i] = x;
    }
    b_fx->sh_w = w, b_fx->sh_pu = pu, b_fx->sh_pd = pd, b_fx->sh_cfg = (uint8_t)cfg, b_fx->sh_g = g;
    return 1;
}

static __attribute__((noinline)) void rev_reso_p(const bus_t *B, const int32_t *rev_in, int32_t *out, uint32_t n)
{
    fxs_t *const b_fx = B->fx;
    int16_t *const b_comb = B->comb;
    uint32_t i, k, per[4], mask, s, k0 = B->b;
    const track_t *t = &trk[k0];
    int32_t rt, sz = SV_RSIZE, dk = 32767 - song.g[G_RDAMP] * 200, note[4], deg = 0, nn;
    int32_t fb = sz <= 100 ? 26000 + sz * 52 : clamp(31200 + (sz - 100) * 58, 0, 32740);
    mask = scale_mask(t) & 0xFFFu;
    rt = root_of(t);
    if (!mask) mask = 0xFFFu;
    for (nn = 48 + rt, k = 0, s = 0; k < 4u && s < 48u; s++, nn++)
        if ((mask >> (uint32_t)((nn - rt + 120) % 12)) & 1u) {
            if (deg % 2 == 0)
                note[k++] = nn;
            deg++;
        }
    for (; k < 4u; k++) note[k] = note[k - 1] + 12;
    for (k = 0; k < 4u; k++) {
        uint32_t inc = pitch_inc((uint32_t)clamp(note[k] * 16, 0, 2047));
        per[k] = 0xFFFFFFFFu / ((inc >> 8) | 1u);
        if (per[k] > (RS_LEN - 2u) << 8) per[k] = (RS_LEN - 2u) << 8;
    }
    for (i = 0; i < n; i++) {
        int32_t in = mulq15(rev_in[i], 3600), a = 0;
        for (k = 0; k < 4u; k++) {
            int16_t *c = b_comb + k * RS_LEN;
            uint32_t d = per[k] >> 8, f = per[k] & 255u;
            int32_t x0 = c[(b_fx->rs_w - d) & (RS_LEN - 1u)], x1 = c[(b_fx->rs_w - d - 1u) & (RS_LEN - 1u)];
            int32_t o = x0 + (((x1 - x0) * (int32_t)f) >> 8);
            int32_t v;
            b_fx->rs_lp[k] = o + mulq15r(b_fx->rs_lp[k] - o, 32767 - dk);
            v = in + sh_tz(b_fx->rs_lp[k] * fb, 15);
            v = v > RS_KNEE ? RS_KNEE + ((v - RS_KNEE) >> 3) : v < -RS_KNEE ? -RS_KNEE + ((v + RS_KNEE) >> 3) : v;
            c[b_fx->rs_w & (RS_LEN - 1u)] = (int16_t)clamp(v, -32768, 32767);
            a += o;
        }
        b_fx->rs_w++;
        out[i] += a;
    }
}

static __attribute__((noinline)) void rev_plate_p(const bus_t *B, const int32_t *rev_in, int32_t *out, uint32_t n)
{
    fxs_t *const b_fx = B->fx;
    hall_t *const b_hl = B->hl;
    revu_t *const b_u = B->u;
    int16_t *const b_comb = B->comb;
    int16_t *ca = b_comb, *cb = b_u->ap;
    int16_t *b0 = ca + PL_OFF[0], *b1 = cb + PL_OFF[1], *b2 = cb + PL_OFF[2], *b3 = cb + PL_OFF[3], *b4 = ca + PL_OFF[4];
    int16_t *b5 = ca + PL_OFF[5], *b6 = ca + PL_OFF[6], *b7 = cb + PL_OFF[7], *b8 = ca + PL_OFF[8], *b9 = ca + PL_OFF[9];
    uint32_t w0 = b_fx->pl_w[0], w1 = b_fx->pl_w[1], w2 = b_fx->pl_w[2], w3 = b_fx->pl_w[3], w4 = b_fx->pl_w[4];
    uint32_t w5 = b_fx->pl_w[5], w6 = b_fx->pl_w[6], w7 = b_fx->pl_w[7], w8 = b_fx->pl_w[8], w9 = b_fx->pl_w[9];
    uint32_t i, ph1 = b_fx->pl_ph1, ph2 = b_fx->pl_ph2;
    int32_t krt = plate_gain(SV_RSIZE), klp = plate_damp(song.g[G_RDAMP]), kap = PL_KAP;
    int32_t lp1 = b_fx->pl_lp[0], lp2 = b_fx->pl_lp[1], le1 = b_fx->pl_le[0], le2 = b_fx->pl_le[1];
    int32_t xp = b_hl->x, mp = b_hl->m, sp = b_hl->s;
    for (i = 0; i < n / 2u; i++) {
        int32_t x = sh_tz(xp + 2 * rev_in[2u * i] + rev_in[2u * i + 1u], 2), acc, ap, e, o1, o2, mm, ss;
        uint32_t q;
        xp = rev_in[2u * i + 1u];
        x = x < -262143 ? -262143 : x > 262143 ? 262143 : x;
        acc = pl_c16(sh_tz(x * PL_IN, 12));
        acc = pl_ap(b0, w0, PL_LEN[0], acc, kap, -kap);
        acc = pl_ap(b1, w1, PL_LEN[1], acc, kap, -kap);
        acc = pl_ap(b2, w2, PL_LEN[2], acc, kap, -kap);
        acc = pl_ap(b3, w3, PL_LEN[3], acc, kap, -kap);
        ap = pl_c16(acc);
        ph2 += PL_INC2;
        q = (uint32_t)(PL_BASE2 + ((osc_sine(ph2 + 0x40000000u) * PL_DEP2) >> 15));
        e = pl_tap(b9, w9, q, PL_LEN[9]);
        acc = pl_c16(ap + sh_tz(e * krt, 15));
        e = (acc - lp1) * klp + le1, le1 = e & 32767, lp1 += e >> 15;
        acc = pl_ap(b4, w4, PL_LEN[4], lp1, -kap, kap);
        acc = pl_ap(b5, w5, PL_LEN[5], acc, kap, -kap);
        acc = pl_c16(acc);
        b6[w6] = (int16_t)acc;
        o1 = acc;
        ph1 += PL_INC1;
        q = (uint32_t)(PL_BASE1 + ((osc_sine(ph1 + 0x40000000u) * PL_DEP1) >> 15));
        e = pl_tap(b6, w6, q, PL_LEN[6]);
        acc = pl_c16(ap + sh_tz(e * krt, 15));
        e = (acc - lp2) * klp + le2, le2 = e & 32767, lp2 += e >> 15;
        acc = pl_ap(b7, w7, PL_LEN[7], lp2, kap, -kap);
        acc = pl_ap(b8, w8, PL_LEN[8], acc, -kap, kap);
        acc = pl_c16(acc);
        b9[w9] = (int16_t)acc;
        o2 = acc;
        w0 = w0 >= PL_LEN[0] ? 0u : w0 + 1u;
        w1 = w1 >= PL_LEN[1] ? 0u : w1 + 1u;
        w2 = w2 >= PL_LEN[2] ? 0u : w2 + 1u;
        w3 = w3 >= PL_LEN[3] ? 0u : w3 + 1u;
        w4 = w4 >= PL_LEN[4] ? 0u : w4 + 1u;
        w5 = w5 >= PL_LEN[5] ? 0u : w5 + 1u;
        w6 = w6 >= PL_LEN[6] ? 0u : w6 + 1u;
        w7 = w7 >= PL_LEN[7] ? 0u : w7 + 1u;
        w8 = w8 >= PL_LEN[8] ? 0u : w8 + 1u;
        w9 = w9 >= PL_LEN[9] ? 0u : w9 + 1u;
        mm = o1 + o2;
        ss = o1 - o2;
        out[2u * i] += sh_tz(mp + mm, 1);
        out[2u * i + 1u] += mm;
        b_hl->sd[2u * i] = sh_tz(sp + ss, 1);
        b_hl->sd[2u * i + 1u] = ss;
        mp = mm;
        sp = ss;
    }
    b_fx->pl_w[0] = (uint16_t)w0, b_fx->pl_w[1] = (uint16_t)w1, b_fx->pl_w[2] = (uint16_t)w2, b_fx->pl_w[3] = (uint16_t)w3, b_fx->pl_w[4] = (uint16_t)w4;
    b_fx->pl_w[5] = (uint16_t)w5, b_fx->pl_w[6] = (uint16_t)w6, b_fx->pl_w[7] = (uint16_t)w7, b_fx->pl_w[8] = (uint16_t)w8, b_fx->pl_w[9] = (uint16_t)w9;
    b_fx->pl_ph1 = ph1, b_fx->pl_ph2 = ph2;
    b_fx->pl_lp[0] = lp1, b_fx->pl_lp[1] = lp2, b_fx->pl_le[0] = le1, b_fx->pl_le[1] = le2;
    b_hl->x = xp, b_hl->m = mp, b_hl->s = sp;
    b_hl->side = 1;
}

static __attribute__((noinline)) const int32_t *rev_locut_p(const bus_t *B, const int32_t *in, uint32_t n)
{
    fxs_t *const b_fx = B->fx;
    int32_t *x = lo_buf;
    int32_t v = song.g[G_RLOCUT], k = b_fx->lo_k, g = b_fx->lo_g, lp = b_fx->lo_lp, kt, gt;
    uint32_t i;
    v = v < 0 ? 0 : v > 127 ? 127 : v;
    gt = v ? 4096 : 0;
    if (!v && !g)
        return in;
    kt = v ? (int32_t)LOCUT_K[v] << 5 : k;
    if (!g)
        k = kt, lp = 0;
    if (k == kt && g == gt) {
        int32_t k15 = k >> 5;
        for (i = 0; i < n; i++) {
            int32_t t = in[i] - (lp >> 12);
            lp += (t * k15) >> 3;
            x[i] = in[i] - (lp >> 12);
        }
    } else {
        int32_t dk = kt - k, lim = (k >> 3) + 64, kst, gs = g < gt ? 4 : g > gt ? -4 : 0, k1;
        dk = dk < -lim ? -lim : dk > lim ? lim : dk;
        k1 = k + dk;
        kst = dk / (int32_t)n;
        for (i = 0; i < n; i++) {
            int32_t t = in[i] - (lp >> 12);
            k += kst;
            g += gs;
            g = g < 0 ? 0 : g > 4096 ? 4096 : g;
            lp += (t * (k >> 5)) >> 3;
            x[i] = in[i] - (((lp >> 12) * g) >> 12);
        }
        k = k1;
        if (!g && !gt)
            k = lp = 0;
    }
    b_fx->lo_k = k, b_fx->lo_g = g, b_fx->lo_lp = lp;
    return x;
}

#ifndef DX_STEP
#define DX_STEP 64
static uint32_t dly_time(fxs_t *f, uint32_t dl)
{
    if (!f->dx_g && dl != f->dx_c) {
        if (f->dx_c)
            f->dx_o = f->dx_c, f->dx_g = 32768;
        f->dx_c = dl;
    }
    return f->dx_c;
}
#endif

static inline void cho_glide_p(const bus_t *B, int32_t cdepth, int32_t *cdq, int32_t *cst)
{
    fxs_t *const b_fx = B->fx;
    int32_t t = cdepth << 8, q = b_fx->cho_on ? b_fx->cho_dq : t;
    t = q + clamp(t - q, -CHO_DSL, CHO_DSL);
    *cdq = q;
    *cst = (t - q) >> CTL_LOG2;
    b_fx->cho_dq = t;
    b_fx->cho_on = 1;
}

static inline int16_t cho_put_p(const bus_t *B, int32_t in)
{
    fxs_t *const b_fx = B->fx;
    int32_t x = clamp(in >> 1, -CHO_TOP, CHO_TOP), b = b_fx->cho_bl;
    b += (int32_t)(((int64_t)(x - b) * CHO_LPK + 16384) >> 15);
    b_fx->cho_bl = b;
    x = b - ((int32_t)(((int64_t)((b * b) >> 15) * b) >> 15) * CHO_SAT >> 15);
    if ((in >> 1) && song.chs) {
        b_fx->cho_n = b_fx->cho_n * 1664525u + 1013904223u;
        x += (int32_t)b_fx->cho_n >> 28;
    }
    return (int16_t)clamp(x, -32768, 32767);
}

static __attribute__((noinline)) void cho_write_p(const bus_t *B, const int32_t *in, uint32_t n, uint32_t cw)
{
    int16_t *const b_cho = B->cho;
    uint32_t i;
    for (i = 0; i < n; i++)
        b_cho[(cw + i) & (CHO_LEN - 1u)] = cho_put_p(B, in[i]);
}

static __attribute__((noinline)) void cho_run_p(const bus_t *B, const int32_t *in, int32_t *out, uint32_t n, uint32_t st)
{
    fxs_t *const b_fx = B->fx;
    const int16_t *const b_cho = B->cho;
    uint32_t i, cw = b_fx->cho_w, cph = b_fx->cho_ph, cinc = LFO_INC[song.g[G_CRATE] & 127] / CTL;
    int32_t cdq, cst, ll = b_fx->cho_lpl, lr = b_fx->cho_lpr;
    cho_glide_p(B, SV_CDEP, &cdq, &cst);
    b_fx->cho_w = cw + n;
    b_fx->cho_ph = cph + cinc * n;
    if (b_fx->cho_zs) {
        for (i = 0; i < n; i++)
            out[i] = 0;
        return;
    }
    cho_write_p(B, in, n, cw);
    for (i = 0; i < n; i++, cw++) {
        uint32_t t, ri;
        int32_t tri, up, e, r, c0, k, y;
        cph += cinc;
        cdq += cst;
        k = cdq >> 4;
        t = cph >> 16;
        tri = (int32_t)(t < 32768u ? t : 65535u - t), up = (tri << 17) >> 31, e = tri ^ (up & 32767);
        if (e < 1024)
            tri = ((e * e + 1048576) >> 11) ^ (up & 32767);
        r = CHO_BASE + ((((tri * k) >> 11) * CHO_SWK) >> 14);
        ri = cw - ((uint32_t)r >> 8);
        c0 = b_cho[ri & (CHO_LEN - 1u)];
        ll += ((c0 + (((b_cho[(ri - 1u) & (CHO_LEN - 1u)] - c0) * (r & 255)) >> 8) - ll) * CHO_LPK + 16384) >> 15;
        y = ll << 1;
        if (st) {
            int32_t cs;
            r = CHO_BASE + (((((32767 - tri) * k) >> 11) * CHO_SWK) >> 14);
            ri = cw - ((uint32_t)r >> 8);
            c0 = b_cho[ri & (CHO_LEN - 1u)];
            lr += ((c0 + (((b_cho[(ri - 1u) & (CHO_LEN - 1u)] - c0) * (r & 255)) >> 8) - lr) * CHO_LPK + 16384) >> 15;
            cs = ll - lr;
            y = ll + lr;
            mix_l[i] += cs;
            mix_r[i] -= cs;
        }
        out[i] = y;
    }
    b_fx->cho_lpl = ll;
    b_fx->cho_lpr = lr;
}

static __attribute__((noinline)) void dm_next_p(const bus_t *B, uint32_t dmask, uint32_t dl, uint32_t pp, int32_t *o)
{
    fxs_t *const b_fx = B->fx;
    uint32_t pl = b_fx->dm_pl + (B->b ? 0x40000000u : 0u), pr = b_fx->dm_pr + 0x80000000u, inc = LFO_INC[clamp(song.g[G_DMRATE], 0, 127)];
    uint32_t ol = b_fx->dx_g && b_fx->dx_o > dl ? b_fx->dx_o : dl;
    int32_t room = (int32_t)(dmask - 2u - (pp ? ol << 1 : ol)) << 8;
    int32_t dev = clamp(song.g[G_DMDEP], 0, 100) * 1129, cap = (int32_t)(dl << 6);
    cap = cap > room ? (room > 0 ? room : 0) : cap;
    dev = dev > cap ? cap : dev;
    b_fx->dm_dev += clamp(dev - b_fx->dm_dev, -DM_STEP, DM_STEP);
    dev = b_fx->dm_dev > cap ? cap : b_fx->dm_dev;
    b_fx->dm_dev = dev;
    o[0] = ((((sine_i(pl + inc) * (dev >> 3)) >> 12) << 8) - b_fx->dm_xl) >> CTL_LOG2;
    o[1] = ((((sine_i(pr + inc + (inc >> 4)) * (dev >> 3)) >> 12) << 8) - b_fx->dm_xr) >> CTL_LOG2;
    b_fx->dm_pl += inc;
    b_fx->dm_pr += inc + (inc >> 4);
}

static inline __attribute__((always_inline)) void dly_mod_body_p(const bus_t *B, uint32_t dmask, uint32_t dl, const int32_t *dly_in, int32_t *wet, uint32_t n, uint32_t pp, int32_t *dsd, uint32_t fade)
{
    fxs_t *const b_fx = B->fx;
    int16_t *const b_dly = B->dly;
    uint32_t i, w = b_fx->dly_w, ppos, qpos, pstep, qstep;
    int32_t dms, fbs, dmix = dly_glide(B->b, 0, &dms), fb = dly_glide(B->b, 1, &fbs), col = dly_col(B->b);
    int32_t xl = b_fx->dm_xl, xr = b_fx->dm_xr, o[2], sl, sr, lp = b_fx->dly_lp, xg = fade ? b_fx->dx_g : 0;
    uint32_t od = (b_fx->dx_o - dl) << 16;
    dm_next_p(B, dmask, dl, pp, o);
    sl = o[0], sr = o[1];
    ppos = (w << 16) - (dl << 16) - (uint32_t)(xl + sl);
    pstep = 65536u - (uint32_t)sl;
    qpos = (w << 16) - ((pp ? dl << 1 : dl) << 16) - (uint32_t)(xr + sr);
    qstep = 65536u - (uint32_t)sr;
    b_fx->dly_w = w + n;
    b_fx->dm_xl = xl + sl * (int32_t)n;
    b_fx->dm_xr = xr + sr * (int32_t)n;
    if (pp) {
        for (i = 0; i < n; i++, w++, ppos += pstep, qpos += qstep) {
            int32_t a = dly_tap(b_dly, dmask, ppos), b = dly_tap(b_dly, dmask, qpos), r;
            dmix += dms, fb += fbs;
            if (fade && xg) {
                a += mulq15(dly_tap(b_dly, dmask, ppos - od) - a, xg);
                b += mulq15(dly_tap(b_dly, dmask, qpos - 2u * od) - b, xg);
                xg = xg > DX_STEP ? xg - DX_STEP : 0;
            }
            lp += mulq15(b - lp, col);
            r = mulq15(lp, fb);
            b_dly[w & dmask] = (int16_t)dly_lim((dly_in[i] >> 1) + mulq15r(r, fb));
            a = mulq15(a << 1, dmix);
            r = mulq15(r << 1, dmix);
            wet[i] += (a + r) >> 1;
            dsd[i] = (a - r) >> 1;
        }
    } else if (dsd) {
        for (i = 0; i < n; i++, w++, ppos += pstep, qpos += qstep) {
            int32_t a = dly_tap(b_dly, dmask, ppos), b = dly_tap(b_dly, dmask, qpos), x;
            dmix += dms, fb += fbs;
            if (fade && xg) {
                a += mulq15(dly_tap(b_dly, dmask, ppos - od) - a, xg);
                b += mulq15(dly_tap(b_dly, dmask, qpos - od) - b, xg);
                xg = xg > DX_STEP ? xg - DX_STEP : 0;
            }
            x = (a + b) >> 1;
            lp += mulq15(x - lp, col);
            b_dly[w & dmask] = (int16_t)dly_lim((dly_in[i] >> 1) + mulq15r(lp, fb));
            wet[i] += mulq15(x << 1, dmix);
            a = mulq15(a - b, dmix);
            mix_l[i] += a;
            mix_r[i] -= a;
        }
    } else {
        for (i = 0; i < n; i++, w++, ppos += pstep) {
            int32_t x = dly_tap(b_dly, dmask, ppos);
            dmix += dms, fb += fbs;
            if (fade && xg) {
                x += mulq15(dly_tap(b_dly, dmask, ppos - od) - x, xg);
                xg = xg > DX_STEP ? xg - DX_STEP : 0;
            }
            lp += mulq15(x - lp, col);
            b_dly[w & dmask] = (int16_t)dly_lim((dly_in[i] >> 1) + mulq15r(lp, fb));
            wet[i] += mulq15(x << 1, dmix);
        }
    }
    b_fx->dly_lp = lp;
    if (fade)
        b_fx->dx_g = xg;
}
static __attribute__((noinline)) void dly_mod_p(const bus_t *B, uint32_t dmask, uint32_t dl, const int32_t *dly_in, int32_t *wet, uint32_t n, uint32_t pp, int32_t *dsd)
{
    dly_mod_body_p(B, dmask, dl, dly_in, wet, n, pp, dsd, 0);
}
static __attribute__((noinline)) void dly_modx_p(const bus_t *B, uint32_t dmask, uint32_t dl, const int32_t *dly_in, int32_t *wet, uint32_t n, uint32_t pp, int32_t *dsd)
{
    dly_mod_body_p(B, dmask, dl, dly_in, wet, n, pp, dsd, 1u);
}

static inline uint32_t dlyev_rnd_p(const bus_t *B)
{
    dlyev_t *const b_ev = B->ev;
    uint32_t r = b_ev->rng;
    r ^= r << 13;
    r ^= r >> 17;
    r ^= r << 5;
    b_ev->rng = r;
    return r >> 8;
}

static uint32_t dlyev_isqrt_p(const bus_t *B, uint32_t x)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > x)
        b >>= 2;
    while (b) {
        if (x >= r + b) {
            x -= r + b;
            r = (r >> 1) + b;
        } else
            r >>= 1;
        b >>= 2;
    }
    return r;
}

static void dlyev_in_p(const bus_t *B, dlyev_v_t *v, uint32_t w16, uint32_t dl16, uint32_t per, uint32_t dlen)
{
    int32_t p;
    if (v->fin || v->fout || v->act)
        return;
    v->act = v->fin = 1;
    v->cnt = 0;
    v->ev = v->nev;
    v->nev = DE_NONE;
    p = v->npan;
    v->npan = 0;
    v->gl = (int32_t)dlyev_isqrt_p(B, (uint32_t)(32768 - p) << 15);
    v->gr = (int32_t)dlyev_isqrt_p(B, (uint32_t)(32768 + p) << 15);
    if (v->ev == DE_UP) {
        uint32_t back = dl16 << 1, lo = (per + 2u * DE_FADE) << 16, hi = (dlen - 2048u) << 16;
        back = back < lo ? lo : back;
        v->rh = w16 - (back > hi ? hi : back);
    } else if (v->ev == DE_REVERSE) {
        uint32_t len = 2u * (per + 2u * DE_FADE) + DE_REND, room = len + 64u < dlen ? dlen - len : 64u;
        v->rh = w16 - (dl16 > room << 16 ? room << 16 : dl16);
    } else {
        v->rh = w16 - dl16;
    }
}

static inline void dlyev_tap2_p(const bus_t *B, uint32_t p, int32_t *a, int32_t *b, uint32_t m, uint32_t mono)
{
    int16_t *const b_dly = B->dly;
    uint32_t i = p >> 16, j = i - DE_OFFR, f = (p >> 8) & 255u;
    int32_t c0 = b_dly[i & m], d0 = 0;
    if (f)
        c0 += sh_tz((b_dly[(i + 1u) & m] - c0) * (int32_t)f, 8);
    if (mono) {
        *a = *b = c0;
        return;
    }
    d0 = b_dly[j & m];
    if (f)
        d0 += sh_tz((b_dly[(j + 1u) & m] - d0) * (int32_t)f, 8);
    *a = c0;
    *b = d0;
}

static inline void dlyev_read_p(const bus_t *B, dlyev_v_t *v, uint32_t w16, uint32_t dl16, int32_t *c, int32_t *l, int32_t *r, uint32_t m, uint32_t mono)
{
    int32_t env = 32768, s, t;
    uint32_t a;
    if (!v->act)
        return;
    if (v->fin) {
        if (++v->cnt >= DE_FADE) {
            v->cnt = DE_FADE;
            v->fin = 0;
        }
        a = (uint32_t)v->cnt << 5;
        env = (int32_t)((a * (65536u - a)) >> 15);
    } else if (v->fout) {
        if (--v->cnt < 1u) {
            v->cnt = 0;
            v->fout = 0;
            v->act = 0;
        }
        a = (uint32_t)v->cnt << 5;
        env = (int32_t)((a * (65536u - a)) >> 15);
    }
    switch (v->ev) {
    case DE_NONE:    v->rh = w16 - dl16; break;
    case DE_RETRIG:  v->rh = w16 - dl16 - (dl16 >> 3); break;
    case DE_REVERSE:
        v->rh -= 65536u;
        if (!v->fout && w16 - v->rh > (m + 1u - DE_REND) << 16)
            v->fin = 0, v->fout = 1;
        break;
    case DE_UP:      v->rh += 131072u; break;
    default:         v->rh += 32768u; break;
    }
    dlyev_tap2_p(B, v->rh, &s, &t, m, mono);
    if (env != 32768) {
        s = sh_tz(s * env, 15);
        t = sh_tz(t * env, 15);
    }
    *c += s;
    if (v->gl == 32768 && v->gr == 32768) {
        *l += s;
        *r += t;
    } else {
        *l += sh_tz(s * v->gl, 15);
        *r += sh_tz(t * v->gr, 15);
    }
}

static uint32_t dlyev_span_p(const bus_t *B, const dlyev_v_t *v, uint32_t w16, uint32_t dl16, uint32_t n, uint32_t m, uint32_t off, int32_t *step, uint32_t *p0)
{
    uint32_t p, near, far, d;
    int32_t st = v->ev == DE_REVERSE ? -65536 : v->ev == DE_UP ? 131072 : v->ev == DE_DOWN ? 32768 : 65536;
    p = v->ev == DE_NONE ? w16 - dl16 : v->ev == DE_RETRIG ? w16 - dl16 - (dl16 >> 3) : v->rh + (uint32_t)st;
    *step = st;
    *p0 = p;
    d = (uint32_t)((w16 - p) >> 16);
    near = st > 0 ? 2u * n + 2u : 2u;
    far = m + 1u - off - (st < 0 ? DE_REND + 2u * n + 2u : 2u * n + 2u);
    return d > near && d < far;
}
static __attribute__((noinline)) void dlyev_run_p(const bus_t *B, dlyev_v_t *v, uint32_t p, int32_t step, int32_t *c, int32_t *l, int32_t *r, uint32_t n, uint32_t m)
{
    const int16_t *const b_dly = B->dly;
    uint32_t k, fd = v->fin ? 1u : v->fout ? 2u : 0u;
    int32_t cnt = v->cnt, gl = v->gl, gr = v->gr, dc = fd == 1u ? 1 : -1;
    for (k = 0; k < n; k++, p += (uint32_t)step) {
        uint32_t i = p >> 16, f = (p >> 8) & 255u;
        int32_t s = b_dly[i & m], t = 0;
        if (f)
            s += sh_tz((b_dly[(i + 1u) & m] - s) * (int32_t)f, 8);
        if (r) {
            i -= DE_OFFR;
            t = b_dly[i & m];
            if (f)
                t += sh_tz((b_dly[(i + 1u) & m] - t) * (int32_t)f, 8);
        }
        if (fd) {
            uint32_t a;
            int32_t env;
            cnt += dc;
            a = (uint32_t)cnt << 5;
            env = (int32_t)((a * (65536u - a)) >> 15);
            s = sh_tz(s * env, 15);
            t = sh_tz(t * env, 15);
        }
        c[k] += s;
        if (r) {
            if (l != c) {
                l[k] += sh_tz(s * gl, 15);
                t = sh_tz(t * gr, 15);
            }
            r[k] += t;
        }
    }
    v->rh = p - (uint32_t)step;
    v->cnt = cnt;
    if (fd == 1u && cnt >= (int32_t)DE_FADE)
        v->fin = 0;
    if (fd == 2u && cnt < 1)
        v->fout = 0, v->act = 0;
}

static __attribute__((noinline)) void dlyev_mix_p(const bus_t *B, const int32_t *in, const int32_t *c, const int32_t *l, int32_t *r, int32_t *wet, uint32_t n, uint32_t m, const int32_t *g)
{
    int16_t *const b_dly = B->dly;
    uint32_t k, w = B->fx->dly_w;
    int32_t dmix = g[0], dms = g[1], fb = g[2], fbs = g[3], col = g[4], lp = B->ev->lp;
    for (k = 0; k < n; k++, w++) {
        int32_t x = c[k], yl = l[k], yr;
        x = clamp(x, -32768, 32767);
        dmix += dms, fb += fbs;
        lp += sh_tz((x - lp) * col, 15);
        b_dly[w & m] = (int16_t)dly_lim((in[k] >> 1) + sh_tz(lp * fb, 15));
        yl = mulq15(yl << 1, dmix);
        if (r) {
            yr = mulq15(r[k] << 1, dmix);
            r[k] = (yl - yr) >> 1;
            yl = (yl + yr) >> 1;
        }
        wet[k] += yl;
    }
    B->fx->dly_w = w;
    B->ev->lp = lp;
}

static uint32_t dlyev_fits_p(const bus_t *B, uint32_t ev, uint32_t dl16, uint32_t per, uint32_t dlen)
{
    uint32_t d = (dl16 >> 16) + 1u, cap = dlen - 1024u;
    if (dlen >= DLY_LEN)
        return 1;
    switch (ev) {
    case DE_RETRIG:  return d + (d >> 3) + 2u < cap;
    case DE_REVERSE: return 2u * (per + 2u * DE_FADE) < cap;
    case DE_UP:      return per + 2u * DE_FADE <= dlen - 2048u;
    default:         return d + ((per + DE_FADE) >> 1) < cap;
    }
}

static void dlyev_edge_p(const bus_t *B, uint32_t mode, int32_t thr, uint32_t mono, uint32_t dl16, uint32_t per, uint32_t dlen)
{
    dlyev_t *const b_ev = B->ev;
    dlyev_t *e = b_ev;
    uint32_t ne = DE_NONE;
    int32_t pan = 0;
    e->ev0 = e->ev1;
    if ((int32_t)(dlyev_rnd_p(B) & 32767u) < thr) {
        if (mode == 1u) {
            ne = dlyev_rnd_p(B) & 3u;
        } else {
            ne = DE_UP;
            if (!mono)
                pan = (int32_t)((((int32_t)(dlyev_rnd_p(B) & 65535u) - 32768) * 19661) >> 15);
        }
        if (!dlyev_fits_p(B, ne, dl16, per, dlen))
            ne = DE_NONE;
    }
    if (ne != DE_NONE) {
        e->cur = e->nxt;
        e->nxt = (uint8_t)(e->cur ^ 1u);
        e->ev1 = (uint8_t)ne;
        e->v[e->cur].nev = e->ev1;
        e->v[e->cur].npan = (int16_t)pan;
    } else {
        e->ev1 = DE_NONE;
        if (e->ev0 != DE_NONE) {
            e->cur = e->nxt;
            e->nxt = (uint8_t)(e->cur ^ 1u);
            e->v[e->cur].nev = DE_NONE;
            e->v[e->cur].npan = 0;
        }
    }
}

static __attribute__((noinline)) void dly_ev_p(const bus_t *B, uint32_t dlo, uint32_t dl, const int32_t *cho_in, const int32_t *dly_in, int32_t *wet, uint32_t n,
                                             uint32_t mode, uint32_t pp, int32_t *dsd, uint32_t dlen)
{
    fxs_t *const b_fx = B->fx;
    dlyev_t *const b_ev = B->ev;
    int16_t *const b_dly = B->dly;
    dlyev_t *e = b_ev;
    const uint32_t dmask = dlen - 1u, mono = dsd == 0;
    uint32_t slow = 0, i, w = b_fx->dly_w, per = dl, tgt16 = dl << 16, xt = mode ? 32768u : 0u;
    int32_t dms, fbs, dmix = dly_glide(B->b, 0, &dms), fb = dly_glide(B->b, 1, &fbs), col = dly_col(B->b);
    int32_t thr = clamp(song.g[G_DMDEP], 0, 100) * 328;
    if (!e->on) {
        memset(e, 0, sizeof *e);
        e->on = 1;
        e->rng = 0x2545F491u;
        e->ev0 = e->ev1 = DE_NONE;
        e->nxt = 1;
        e->dl16 = tgt16;
        e->lp = b_fx->dly_lp;
        e->v[0].act = 1;
        e->v[0].ev = e->v[0].nev = e->v[1].ev = e->v[1].nev = DE_NONE;
        e->v[0].gl = e->v[0].gr = e->v[1].gl = e->v[1].gr = 32768;
    }
    if (e->sync) {
        e->sync = 0;
        e->ecnt = 0;
    }
    if (mode)
        e->md = (uint8_t)mode;
    while (per < 2048u)
        per <<= 1;
    cho_run_p(B, cho_in, wet, n, !mono);
    for (i = 0; i < n;) {
        uint32_t k = i, solo = 0;
        if (e->x == xt && xt == 32768u && !e->pend && e->ev0 == DE_NONE && e->ev1 == DE_NONE && e->ecnt + 1u < per) {
            const dlyev_v_t *a = &e->v[e->cur], *o = &e->v[e->nxt];
            solo = a->act && !a->fin && !a->fout && a->ev == DE_NONE && a->gl == 32768 && a->gr == 32768 && !o->act;
        }
        if (solo) {
            uint32_t m = per - 1u - e->ecnt;
            m = m < n - i ? m : n - i;
            for (; k < i + m; k++) {
                int32_t c, r, yl, yr, fe;
                uint32_t p;
                dmix += dms, fb += fbs;
                if (e->dl16 != tgt16)
                    e->dl16 += (int32_t)(tgt16 - e->dl16) >> 10;
                p = (w << 16) - e->dl16;
                dlyev_tap2_p(B, p, &c, &r, dmask, mono);
                e->lp += sh_tz((c - e->lp) * col, 15);
                fe = dly_lim((dly_in[k] >> 1) + sh_tz(e->lp * fb, 15));
                yl = mulq15(c << 1, dmix);
                yr = mulq15(r << 1, dmix);
                wet[k] += (yl + yr) >> 1;
                if (!mono)
                    dsd[k] = (yl - yr) >> 1;
                b_dly[w & dmask] = (int16_t)fe;
                w++;
            }
            e->v[e->cur].rh = (w << 16) - e->dl16;
            e->ecnt += m;
            i += m;
            if (i >= n)
                break;
        }
        if (!slow && e->x == xt && xt == 32768u && !e->pend && e->ecnt + 1u < per && !((int32_t)(tgt16 - e->dl16) >> 10)) {
            uint32_t m = per - 1u - e->ecnt, j, ok = 1, p[2] = {0, 0};
            int32_t stp[2] = {0, 0}, c[CTL], l0[CTL], *l = c;
            m = m < n - i ? m : n - i;
            for (j = 0; j < 2u; j++) {
                const dlyev_v_t *v = &e->v[j];
                uint32_t q = v->fin ? DE_FADE - (uint32_t)v->cnt : v->fout ? (uint32_t)v->cnt : m;
                m = v->act && q < m ? q : m;
            }
            for (j = 0; j < 2u; j++)
                if (e->v[j].act && (e->v[j].gl != 32768 || e->v[j].gr != 32768))
                    l = l0;
            for (j = 0; j < 2u; j++)
                ok &= !e->v[j].act || ((!mono || (e->v[j].gl == 32768 && e->v[j].gr == 32768)) && dlyev_span_p(B, &e->v[j], w << 16, e->dl16, m, dmask, mono ? 0u : DE_OFFR, &stp[j], &p[j]));
            if (ok && m) {
                int32_t *r = mono ? 0 : dsd + i;
                for (k = 0; k < m; k++) {
                    c[k] = l[k] = 0;
                    if (r)
                        r[k] = 0;
                }
                for (j = 0; j < 2u; j++)
                    if (e->v[j].act)
                        dlyev_run_p(B, &e->v[j], p[j], stp[j], c, l, r, m, dmask);
                {
                    const int32_t g[5] = {dmix, dms, fb, fbs, col};
                    b_fx->dly_w = w;
                    dlyev_mix_p(B, dly_in + i, c, l, r, wet + i, m, dmask, g);
                    dmix += dms * (int32_t)m, fb += fbs * (int32_t)m;
                    w += m;
                }
                e->ecnt += m;
                i += m;
                continue;
            }
            slow = 1;
        }
        {
            int32_t c = 0, l = 0, r = 0, ye, sd, yl, yr, fe, lpe;
            uint32_t w16 = w << 16;
            dmix += dms, fb += fbs;
            if (e->dl16 != tgt16)
                e->dl16 += (int32_t)(tgt16 - e->dl16) >> 10;
            if (++e->ecnt >= per) {
                e->ecnt = 0;
                dlyev_edge_p(B, e->md, thr, mono, e->dl16, per, dlen);
                e->pend = (uint8_t)(e->ev0 != DE_NONE || e->ev1 != DE_NONE);
            }
            if (e->pend) {
                dlyev_in_p(B, &e->v[e->cur], w16, e->dl16, per, dlen);
                if (!e->v[e->nxt].fin && !e->v[e->nxt].fout && e->v[e->nxt].act) {
                    e->v[e->nxt].fout = 1;
                    e->v[e->nxt].cnt = DE_FADE;
                }
                e->pend = (uint8_t)(!e->v[e->cur].act || !(e->v[e->nxt].fout || !e->v[e->nxt].act));
            }
            dlyev_read_p(B, &e->v[0], w16, e->dl16, &c, &l, &r, dmask, mono);
            dlyev_read_p(B, &e->v[1], w16, e->dl16, &c, &l, &r, dmask, mono);
            c = clamp(c, -32768, 32767);
            e->lp += sh_tz((c - e->lp) * col, 15);
            fe = dly_lim((dly_in[i] >> 1) + sh_tz(e->lp * fb, 15));
            yl = mulq15(l << 1, dmix);
            yr = mulq15(r << 1, dmix);
            ye = (yl + yr) >> 1;
            sd = (yl - yr) >> 1;
            lpe = fe;
            if (e->x != (int32_t)xt || xt == 0u) {
                int32_t xo, yo, so, fo, a, b;
                e->x += clamp((int32_t)xt - e->x, -64, 64);
                a = (int32_t)b_dly[(w - dlo) & dmask];
                if (pp) {
                    b = b_dly[(w - 2u * dlo) & dmask];
                    b_fx->dly_lp += mulq15(b - b_fx->dly_lp, col);
                    xo = mulq15(b_fx->dly_lp, fb);
                    fo = dly_lim((dly_in[i] >> 1) + mulq15r(xo, fb));
                    yl = mulq15(a << 1, dmix);
                    yr = mulq15(xo << 1, dmix);
                    yo = (yl + yr) >> 1;
                    so = (yl - yr) >> 1;
                } else {
                    b_fx->dly_lp += mulq15(a - b_fx->dly_lp, col);
                    fo = dly_lim((dly_in[i] >> 1) + mulq15r(b_fx->dly_lp, fb));
                    yo = mulq15(a << 1, dmix);
                    so = 0;
                }
                ye = yo + mulq15(ye - yo, e->x);
                sd = so + mulq15(sd - so, e->x);
                lpe = fo + mulq15(fe - fo, e->x);
            }
            b_dly[w & dmask] = (int16_t)lpe;
            w++;
            if (!mono)
                dsd[i] = sd;
            wet[i] += ye;
            i++;
        }
    }
    b_fx->dly_w = w;
    if (!mode && e->x == 0)
        e->on = 0;
}
