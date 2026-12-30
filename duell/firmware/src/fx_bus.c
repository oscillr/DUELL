/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */

static __attribute__((noinline)) void BUS_FN(rev_room)(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    uint32_t i, k;
    int32_t size = 25000 + SV_RSIZE * 50, damp = 32767 - song.g[G_RDAMP] * 200;
    if (size > 32300)
        size = 32300;
    for (i = 0; i < n; i++) {
        int32_t a = 0;
        int16_t *c = BUS_COMB;
        int32_t in = mulq15(rev_in[i], 2580);
        for (k = 0; k < 4u; k++) {
            int32_t o = c[BUS_FX.comb_i[k]];
            BUS_FX.comb_lp[k] = o + mulq15r(BUS_FX.comb_lp[k] - o, 32767 - damp);
            c[BUS_FX.comb_i[k]] = (int16_t)clamp(in + sh_tz(BUS_FX.comb_lp[k] * size, 15), -32768, 32767);
            if (++BUS_FX.comb_i[k] >= REV_COMB[k])
                BUS_FX.comb_i[k] = 0;
            a += o;
            c += REV_COMB[k];
        }
        c = BUS_U.ap;
        for (k = 0; k < 2u; k++) {
            int32_t o = c[BUS_FX.ap_i[k]];
            int32_t v = a + sh_tz(o, 1);
            c[BUS_FX.ap_i[k]] = (int16_t)clamp(v, -32768, 32767);
            a = o - a;
            if (++BUS_FX.ap_i[k] >= REV_AP[k])
                BUS_FX.ap_i[k] = 0;
            c += REV_AP[k];
        }
        out[i] += a;
    }
}

static inline void BUS_FN(rev_spring)(const int32_t *rev_in, int32_t *out, uint32_t n) { rev_spring_p(&BUS_SELF, rev_in, out, n); }

static inline void BUS_FN(rev_hall)(const int32_t *rev_in, int32_t *out, uint32_t n) { rev_hall_p(&BUS_SELF, rev_in, out, n); }

static inline int32_t BUS_FN(sh_lp)(int32_t r) { return sh_lp_p(&BUS_SELF, r); }
static inline int32_t BUS_FN(sh_rlp)(int32_t x) { return sh_rlp_p(&BUS_SELF, x); }
static inline uint32_t BUS_FN(rev_shimx)(const int32_t *t, int32_t *out, uint32_t n) { return rev_shimx_p(&BUS_SELF, t, out, n); }

static __attribute__((noinline)) void BUS_FN(rev_shim)(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    int32_t in[CTL], t[CTL];
    uint32_t i, j;
    for (i = 0; i < n; i++) {
        in[i] = rev_in[i] + mulq15(BUS_SHIM.fb[i], SH_AMT);
        t[i] = 0;
    }
    BUS_FN(rev_room)(in, t, n);
    if ((song.g[G_SHPITCH] | song.g[G_SHMOD] | BUS_FX.sh_x) && BUS_FN(rev_shimx)(t, out, n))
        return;
    for (i = 0; i < n; i++) {
        int32_t x = 0, o = t[i] - BUS_FX.sh_hp + BUS_FX.sh_he;
        BUS_FX.sh_he = o & 511;
        BUS_FX.sh_hp += o >> 9;
        t[i] -= BUS_FX.sh_hp;
        t[i] = t[i] > SH_OGATE ? t[i] - SH_OGATE : t[i] < -SH_OGATE ? t[i] + SH_OGATE : 0;
        out[i] += t[i];
        BUS_SHIM.buf[BUS_FX.sh_w & (SH_LEN - 1u)] = (int16_t)clamp(BUS_FN(sh_lp)(t[i] >> 1), -32768, 32767);
        for (j = 0; j < 2u; j++) {
            uint32_t ph = (BUS_FX.sh_ph + j * (SH_LEN / 2u)) & (SH_LEN - 1u), d = SH_LEN - 1u - ph;
            int32_t w = (int32_t)(ph < SH_LEN / 2u ? ph : SH_LEN - 1u - ph);
            x += (BUS_SHIM.buf[(BUS_FX.sh_w - d) & (SH_LEN - 1u)] * w) >> 9;
        }
        BUS_FX.sh_ph++;
        BUS_FX.sh_w++;
        x = BUS_FN(sh_rlp)(x);
        x = x > SH_GATE ? x - SH_GATE : x < -SH_GATE ? x + SH_GATE : 0;
        BUS_SHIM.fb[i] = x;
    }
}

static inline void BUS_FN(rev_reso)(const int32_t *rev_in, int32_t *out, uint32_t n) { rev_reso_p(&BUS_SELF, rev_in, out, n); }

static inline void BUS_FN(rev_plate)(const int32_t *rev_in, int32_t *out, uint32_t n) { rev_plate_p(&BUS_SELF, rev_in, out, n); }

static inline void BUS_FN(rev_run)(uint32_t ty, const int32_t *rev_in, int32_t *out, uint32_t n)
{
    switch (ty) {
    case 1: BUS_FN(rev_spring)(rev_in, out, n); break;
    case 2: BUS_FN(rev_hall)(rev_in, out, n); break;
    case 3: BUS_FN(rev_shim)(rev_in, out, n); break;
    case 4: BUS_FN(rev_reso)(rev_in, out, n); break;
    case 5: BUS_FN(rev_plate)(rev_in, out, n); break;
    default: BUS_FN(rev_room)(rev_in, out, n); break;
    }
}

static void BUS_FN(rev_clear)(void)
{
    uint32_t i;
    memset(BUS_COMB, 0, sizeof BUS_COMB);
    memset(&BUS_U, 0, sizeof BUS_U);
    for (i = 0; i < 4u; i++)
        BUS_FX.comb_lp[i] = BUS_FX.rs_lp[i] = 0;
    BUS_FX.sh_hp = BUS_FX.sh_he = 0;
    BUS_FX.sh_pu = BUS_FX.sh_pd = BUS_FX.sh_l1 = BUS_FX.sh_l2 = 0;
    BUS_FX.sh_g = 0, BUS_FX.sh_x = BUS_FX.sh_cfg = 0;
    BUS_FX.sh_z1 = BUS_FX.sh_z2 = BUS_FX.sh_z3 = BUS_FX.sh_z4 = BUS_FX.sh_q1 = BUS_FX.sh_q2 = BUS_FX.sh_q3 = BUS_FX.sh_q4 = 0;
    memset(BUS_SHIM.buf, 0, sizeof BUS_SHIM.buf);
    memset(BUS_SHIM.fb, 0, sizeof BUS_SHIM.fb);
    for (i = 0; i < HL_NL; i++)
        BUS_HL.lp[i] = BUS_HL.le[i] = 0;
    BUS_FX.sp_lp = BUS_FX.sp_hp = BUS_FX.sp_he = 0;
    for (i = 0; i < 10u; i++)
        BUS_FX.pl_w[i] = 0;
    BUS_FX.pl_lp[0] = BUS_FX.pl_lp[1] = BUS_FX.pl_le[0] = BUS_FX.pl_le[1] = 0;
    BUS_FX.pl_ph1 = BUS_FX.pl_ph2 = 0;
    BUS_HL.x = BUS_HL.m = BUS_HL.s = BUS_HL.hp = BUS_HL.he = 0;
}

static __attribute__((noinline)) void BUS_FN(rev_switch)(const int32_t *rev_in, int32_t *wet, uint32_t n, int32_t rt)
{
    int32_t *t = REV_SCR, g = 65536, d = 65536 / (int32_t)n;
    uint32_t i;
    for (i = 0; i < n; i++)
        t[i] = 0;
    BUS_FN(rev_run)(BUS_FX.rtype, rev_in, t, n);
    for (i = 0; i < n; i++, g -= d) {
        wet[i] += mulq16(t[i], (uint32_t)g);
        BUS_HL.sd[i] = mulq16(BUS_HL.sd[i], (uint32_t)g);
    }
    BUS_FN(rev_clear)();
    BUS_FX.rtype = (uint8_t)rt;
}

static __attribute__((noinline)) uint32_t BUS_FN(rev_byp)(const int32_t *rev_in, int32_t *wet, uint32_t n)
{
    if (!(byp_blk & BYS_REV)) {
        BUS_FX.byp = 0;
        return 0;
    }
    if (!BUS_FX.byp) {
        int32_t *t = REV_SCR, g = 65536, d = 65536 / (int32_t)n;
        uint32_t i;
        for (i = 0; i < n; i++)
            t[i] = 0;
        BUS_FN(rev_run)(BUS_FX.rtype, rev_in, t, n);
        for (i = 0; i < n; i++, g -= d) {
            wet[i] += mulq16(t[i], (uint32_t)g);
            BUS_HL.sd[i] = mulq16(BUS_HL.sd[i], (uint32_t)g);
        }
        BUS_FN(rev_clear)();
        BUS_FX.byp = 1;
    }
    BUS_HL.side = 0;
    return 1;
}

static inline const int32_t *BUS_FN(rev_locut)(const int32_t *in, uint32_t n) { return rev_locut_p(&BUS_SELF, in, n); }

_Static_assert(CTL < 75, "fx_bus.c cho_write: a block must be shorter than the chorus's shortest read");

#ifdef CHO_SKIP_STATS
static uint32_t BUS_FN(cho_skipped);
#endif
#ifndef CHO_ZRUN
#define CHO_ZRUN (CHO_LEN + 32u)
#endif
static __attribute__((noinline)) void BUS_FN(cho_zrun)(const int32_t *cho_in, uint32_t n)
{
    uint32_t i, nz = 0, z = BUS_FX.cho_z;
    for (i = 0; i < n && !nz; i++)
        nz = (uint32_t)(cho_in[i] >> 1);
#ifdef CHO_NOSKIP
    BUS_FX.cho_zs = 0;
#else
    BUS_FX.cho_zs = (uint8_t)(!nz && z >= CHO_ZRUN);
#endif
    z = nz ? 0u : (z + n < CHO_ZRUN ? z + n : CHO_ZRUN);
    BUS_FX.cho_z = (uint16_t)z;
}

static inline void BUS_FN(fx_buses_m)(uint32_t dmask, uint32_t dl, const int32_t *cho_in, const int32_t *dly_in,
                                      const int32_t *rev_in, int32_t *wet, uint32_t n, uint32_t pp, int32_t *dsd)
{
    const uint32_t dt = dly_time(&BUS_FX, dl), od = BUS_FX.dx_o;
    uint32_t i;
    int32_t xg = BUS_FX.dx_g;
    int32_t dms, fbs, dmix = dly_glide(BUS_SPLITB, 0, &dms), fb = dly_glide(BUS_SPLITB, 1, &fbs), col = dly_col(BUS_SPLITB);
    int32_t rt;
    dl = dt;
#ifdef CHO_SKIP_STATS
    if (BUS_FX.cho_zs)
        BUS_FN(cho_skipped)++;
#endif
    cho_run_p(&BUS_SELF, cho_in, wet, n, dsd != 0);
    for (i = 0; i < n; i++) {
        int32_t y = wet[i], x, r;
        dmix += dms, fb += fbs;
        if (pp) {
            int32_t x2 = BUS_DLY[(BUS_FX.dly_w - 2u * dl) & dmask], yl, yr;
            x = BUS_DLY[(BUS_FX.dly_w - dl) & dmask];
            if (xg) {
                x += mulq15(BUS_DLY[(BUS_FX.dly_w - od) & dmask] - x, xg);
                x2 += mulq15(BUS_DLY[(BUS_FX.dly_w - 2u * od) & dmask] - x2, xg);
                xg = xg > DX_STEP ? xg - DX_STEP : 0;
            }
            BUS_FX.dly_lp += mulq15(x2 - BUS_FX.dly_lp, col);
            r = mulq15(BUS_FX.dly_lp, fb);
            BUS_DLY[BUS_FX.dly_w & dmask] =
                (int16_t)dly_lim((dly_in[i] >> 1) + mulq15r(r, fb));
            BUS_FX.dly_w++;
            yl = mulq15(x << 1, dmix);
            yr = mulq15(r << 1, dmix);
            y += (yl + yr) >> 1;
            dsd[i] = (yl - yr) >> 1;
        } else {
            x = BUS_DLY[(BUS_FX.dly_w - dl) & dmask];
            if (xg) {
                x += mulq15(BUS_DLY[(BUS_FX.dly_w - od) & dmask] - x, xg);
                xg = xg > DX_STEP ? xg - DX_STEP : 0;
            }
            BUS_FX.dly_lp += mulq15(x - BUS_FX.dly_lp, col);
            BUS_DLY[BUS_FX.dly_w & dmask] =
                (int16_t)dly_lim((dly_in[i] >> 1) + mulq15r(BUS_FX.dly_lp, fb));
            BUS_FX.dly_w++;
            y += mulq15(x << 1, dmix);
        }
        wet[i] = y;
    }
    BUS_FX.dx_g = xg;
    BUS_FX.cho_zs = 0;
    rt = song.g[G_RTYPE];
    rt = rt >= 1 && rt <= 5 ? rt : 0;
    BUS_HL.side = 0;
    rev_in = BUS_FN(rev_locut)(rev_in, n);
    if (BUS_FN(rev_byp)(rev_in, wet, n))
        return;
    if (rt != BUS_FX.rtype)
        BUS_FN(rev_switch)(rev_in, wet, n, rt);
    else
        BUS_FN(rev_run)((uint32_t)rt, rev_in, wet, n);
}

static __attribute__((noinline)) void BUS_FN(rev_tail)(const int32_t *rev_in, int32_t *wet, uint32_t n)
{
    int32_t rt;
    rt = song.g[G_RTYPE];
    rt = rt >= 1 && rt <= 5 ? rt : 0;
    BUS_HL.side = 0;
    rev_in = BUS_FN(rev_locut)(rev_in, n);
    if (BUS_FN(rev_byp)(rev_in, wet, n))
        return;
    if (rt != BUS_FX.rtype)
        BUS_FN(rev_switch)(rev_in, wet, n, rt);
    else
        BUS_FN(rev_run)((uint32_t)rt, rev_in, wet, n);
}
static __attribute__((noinline)) void BUS_FN(fx_buses_mod)(uint32_t dmask, uint32_t dl, const int32_t *cho_in, const int32_t *dly_in,
                                                           const int32_t *rev_in, int32_t *wet, uint32_t n, uint32_t pp, int32_t *dsd)
{
    dl = dly_time(&BUS_FX, dl);
    cho_run_p(&BUS_SELF, cho_in, wet, n, dsd != 0);
    if (BUS_FX.dx_g)
        dly_modx_p(&BUS_SELF, dmask, dl, dly_in, wet, n, pp, dsd);
    else
        dly_mod_p(&BUS_SELF, dmask, dl, dly_in, wet, n, pp, dsd);
    BUS_FN(rev_tail)(rev_in, wet, n);
}

/* * share of the clock edges. Based on the idea of the granular delay in the TEMPO firmware of CHOMPI (CHOMPI Club, MIT, <https://github.com/CHOMPI-Club/CHOMPI>,
 * firmware/chompi-tempo): two voices read one delay line; on a random share of the clock edges one retriggers, plays reversed, an octave up or an octave
 * down, then the plain delay comes back. Written here in integer code from that idea, no line of it copied (see LICENSES/MIT-CHOMPI.txt, NOTICE.md). */
static inline void BUS_FN(dlyev_in)(dlyev_v_t *v, uint32_t w16, uint32_t dl16, uint32_t per, uint32_t dlen) { dlyev_in_p(&BUS_SELF, v, w16, dl16, per, dlen); }
static inline void BUS_FN(dlyev_read)(dlyev_v_t *v, uint32_t w16, uint32_t dl16, int32_t *c, int32_t *l, int32_t *r, uint32_t m, uint32_t mono) { dlyev_read_p(&BUS_SELF, v, w16, dl16, c, l, r, m, mono); }
static inline uint32_t BUS_FN(dlyev_fits)(uint32_t ev, uint32_t dl16, uint32_t per, uint32_t dlen) { return dlyev_fits_p(&BUS_SELF, ev, dl16, per, dlen); }
static inline void BUS_FN(dlyev_edge)(uint32_t mode, int32_t thr, uint32_t mono, uint32_t dl16, uint32_t per, uint32_t dlen) { dlyev_edge_p(&BUS_SELF, mode, thr, mono, dl16, per, dlen); }
static inline void BUS_FN(dly_ev)(uint32_t dlo, uint32_t dl, const int32_t *cho_in, const int32_t *dly_in, int32_t *wet, uint32_t n, uint32_t mode, uint32_t pp, int32_t *dsd, uint32_t dlen) { dly_ev_p(&BUS_SELF, dlo, dl, cho_in, dly_in, wet, n, mode, pp, dsd, dlen); }
static __attribute__((noinline)) void BUS_FN(fx_buses_ev)(uint32_t dlo, uint32_t dl, const int32_t *cho_in, const int32_t *dly_in, const int32_t *rev_in,
                                                  int32_t *wet, uint32_t n, uint32_t mode, uint32_t pp, int32_t *dsd, uint32_t dlen)
{
    int32_t rt;
    BUS_FN(dly_ev)(dlo, dl, cho_in, dly_in, wet, n, mode, pp, dsd, dlen);
    rt = song.g[G_RTYPE];
    rt = rt >= 1 && rt <= 5 ? rt : 0;
    BUS_HL.side = 0;
    rev_in = BUS_FN(rev_locut)(rev_in, n);
    if (BUS_FN(rev_byp)(rev_in, wet, n))
        return;
    if (rt != BUS_FX.rtype)
        BUS_FN(rev_switch)(rev_in, wet, n, rt);
    else
        BUS_FN(rev_run)((uint32_t)rt, rev_in, wet, n);
}
