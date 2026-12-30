/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define BD_CHAIN 34u
#define BD_SUB_PLS 43u
#define BD_SUB_SINE 20u
#define BD_SUB_TRI 16u
#define BD_SUB_H1_S 8u
#define BD_SUB_H2_S 18u
#define BD_SUB_H1_Q 18u
#define BD_SUB_H2_Q 36u
#define BD_SUB_BLK 1u
#define BD_DRIFT_V 34u
#define BD_DRIFT_P 35u
#define BD_CYCLE 6u
#define BD_STEPS 2u
#define BD_TW_CHAIN 0u
#define BD_TW_CHAIN_BYP BD_ROWV(5, 33u)
#define BD_TW_SVF BD_ROWV(2, 82u)
#define BD_TW_LADDER BD_ROWV(3, 65u)
#define BD_TW_COMB BD_ROWV(4, 62u)
#define BD_TW_DRIVE 26u
#define BD_TW_PAR 12u
#define BD_TW_BLEND 16u
#if DUELL_LOADREAD
static uint16_t BD_TWX[3] = {BD_TW_DRIVE, BD_TW_PAR, BD_TW_BLEND};
#define BD_TWV(i, c) ((uint32_t)BD_TWX[i])
#else
#define BD_TWV(i, c) (c)
#endif
#define BD_BG_LAD 22u
#define BD_BG_COMB 21u
#define BD_NOISE 16u
#define BD_NOISE_COL 14u
#define BD_NOISE_MOVE 15u
#define BD_SUB_CLEAN 22u
#define BD_TW_MOD 5u
static void bd_tw_add(bd_tw_t *w, const engine_t *e, int ty, int drv, int bl, const int16_t *x, int mat)
{
    uint32_t c;
    if (ty <= (int)TT_OFF || ty > (int)TT_COMB)
        return;
    if (ty == (int)TT_COMB && (e == ENGINES[ENGI_WAVE] || e == ENGINES[ENGI_PHYS]))
        ty = TT_LP;
    c = ty == (int)TT_COMB ? BD_TW_COMB : ty == (int)TT_LADDER ? BD_TW_LADDER : BD_TW_SVF;
    if (x[X_BGUARD])
        c += ty == (int)TT_COMB ? BD_BG_COMB : ty == (int)TT_LADDER ? BD_BG_LAD : 0u;
    w->ty = c > w->ty ? c : w->ty;
    w->drive |= drv != 0;
    w->par |= x[X_ROUTE] != 0;
    w->bl |= !x[X_ROUTE] && bl;
    w->mod |= x[X_KTRK2] != 0 || x[X_ENV2] != 0 || x[X_LFO1] != 0 || x[X_LFO2] != 0 || mat;
}
static void bd_tw_of(bd_tw_t *w, const engine_t *e, const int16_t *q)
{
    uint32_t i;
    int mat = 0, drv = q[P_DRV2] || q[XW_BASE + X_E2DRV], bl = q[P_BLEND] || q[XW_BASE + X_E2BLD] || q[XW_BASE + X_L2BLD];
    for (i = 0; i < NMSLOT; i++) {
        const int16_t *s = &q[MSLOT_ID(i)];
        if (s[0] && s[2])
            mat |= s[1] == MD_CUT2, drv |= s[1] == MD_DRIVE, bl |= s[1] == MD_BLEND;
    }
    bd_tw_add(w, e, q[P_TWTYPE], drv, bl, &q[XW_BASE], mat);
    w->x |= (q[XW_BASE + X_SUBLVL] > 0 ? BX_SUB : 0) | (q[XW_BASE + X_SUBCLEAN] > 0 ? BX_CLEAN : 0) | (q[XW_BASE + X_NLVL] > 0 ? BX_NOI : 0) | (q[XW_BASE + X_NCOL] ? BX_NCOL : 0) | (q[XW_BASE + X_DRIFT] > 0 ? BX_DRIFT : 0) |
            (q[P_CHOR] ? BX_CHO : 0) | (q[P_EQLG] ? BX_EQ : 0) | (q[P_EQMG] ? BX_EQ << 1 : 0) | (q[P_EQHG] ? BX_EQ << 2 : 0) | BX_SUBW << (q[XW_BASE + X_SUBWAVE] & 3);
    if (!(w->x & BX_SEEN))
        w->nl = q[XW_BASE + X_NLVL], w->nc = q[XW_BASE + X_NCOL], w->x |= BX_SEEN;
    else if (w->nl != q[XW_BASE + X_NLVL] || w->nc != q[XW_BASE + X_NCOL])
        w->x |= BX_NMOVE;
    for (i = 0; i < NMSLOT; i++) {
        const int16_t *s = &q[MSLOT_ID(i)];
        if (s[0] && s[2])
            w->x |= s[1] == MD_SUBLVL ? BX_SUB : s[1] == MD_NLEVEL ? BX_NOI | BX_NMOVE : s[1] == MD_NCOLOR ? BX_NCOL | BX_NMOVE : s[1] == MD_DRIFT ? BX_DRIFT : 0;
    }
}
#define BD_AN 69u
#define BD_AN_SYNC 14u
#define BD_AN_RING 14u
#define BD_AN_DRIVE 14u
#define BD_AN_MOVE 7u
static const uint8_t BD_AN_W[AW_N] = {5, 9, 12, 18, 7, 20, 15, 14, 19};
typedef struct { uint16_t w[3]; uint8_t on, sr, dr, mv, n; int16_t l[4]; } bd_an_t;
static void bd_an_of(bd_an_t *a, const int16_t *q)
{
    uint32_t i;
    const int16_t l[4] = {q[P_E0], q[P_E4], q[P_E6], q[XW_BASE + X_ODRV]};
    for (i = 0; i < 4u; i++) {
        if (!a->n)
            a->l[i] = l[i];
        else if (a->l[i] != l[i])
            a->mv |= (uint8_t)(1u << i);
        if (i < 3u) {
            a->w[i] |= (uint16_t)(1u << (q[XW_BASE + X_OW1 + i] & 15));
            a->on |= (uint8_t)((l[i] ? 1u : 0u) << i);
        }
    }
    a->n = 1;
    a->sr |= (uint8_t)q[XW_BASE + X_OSYNC];
    a->dr |= l[3] != 0;
    for (i = 0; i < NMSLOT; i++) {
        const int16_t *s = &q[MSLOT_ID(i)];
        if (s[0] && s[2]) {
            uint32_t b = s[1] == MD_E1 ? 1u : s[1] == MD_E1 + 4 ? 2u : s[1] == MD_E1 + 6 ? 4u : s[1] == MD_OSCMIX ? 3u : s[1] == MD_ODRIVE ? 8u : s[1] == MD_SHP || s[1] == MD_E1 + 5 || s[1] == MD_E1 + 7 ? 16u : 0u;
            a->on |= (uint8_t)(b & 7u);
            a->dr |= b == 8u;
            a->mv |= (uint8_t)b;
        }
    }
    a->mv |= q[P_ED_SHP] || q[P_LD_SHP] || q[P_E2SHP] || q[P_L2SHP] ? 16u : 0u;
}
#define BD_PH 90u
#define BD_PH_2 35u
#define BD_PH_FADE 58u
#define BD_PH_FADE2 118u
#define BD_WV 50u
#define BD_WV_LINE 36u
#define BD_WV_BS 28u
#define BD_WV_BS2 48u
#define BD_WV_FADE 54u
#define BD_WV_FADE2 24u
static const uint16_t BD_PM[] = {456, 298, 349, 298};
static uint32_t bd_ec_of(const engine_t *e, const int16_t *q)
{
    uint32_t i, f = 0;
    if (e == &ENG_PHYS)
        return 1u << (8u + ((uint32_t)q[P_E0] < NELEM(BD_PM) ? (uint32_t)q[P_E0] : 0u));
    if (e == &ENG_PHASE)
        f = q[P_E4] != 0 || q[P_E5] != 0;
    else if (e == &ENG_WAVE)
        f = (q[P_E5] ? 1u : 0u) | (q[P_E2] ? 2u : 0u) | (q[P_E3] ? 4u : 0u);
    for (i = 0; i < NMSLOT; i++) {
        const int16_t *s = &q[MSLOT_ID(i)];
        if (s[0] && s[2])
            f |= e == &ENG_PHASE ? (uint32_t)(s[1] == MD_E1 + 4) : e == &ENG_WAVE ? (s[1] == MD_E1 + 5 ? 1u : s[1] == MD_E1 + 2 ? 2u : s[1] == MD_E1 + 3 ? 4u : 0u) : 0u;
    }
    return f;
}
static uint32_t bd_ec(const engine_t *e, uint32_t f, uint32_t fade, uint32_t row)
{
    uint32_t i, c = 0;
    if (e == &ENG_PHYS) {
        for (i = 0; i < NELEM(BD_PM); i++)
            c = (f >> (8u + i) & 1u) && BD_PM[i] > c ? BD_PM[i] : c;
        return c;
    }
    if (e == &ENG_PHASE)
        return BD_PH + (f & 1u ? BD_PH_2 : 0u) + (!fade ? 0u : f & 1u ? BD_PH_FADE2 : BD_PH_FADE);
    if (e == &ENG_WAVE)
        return BD_WV + (1u + (f & 1u)) * (BD_WV_LINE + ((f & 6u) == 6u ? BD_WV_BS2 : f & 6u ? BD_WV_BS : 0u)) + (!fade ? 0u : f & 1u ? BD_WV_FADE2 : BD_WV_FADE);
    return row;
}
static uint32_t bd_an(const bd_an_t *a)
{
    uint32_t c = BD_AN, k, w;
    for (k = 0; k < 3u; k++)
        for (w = a->on >> k & 1u ? a->w[k] : 0u; w; w &= w - 1u)
            c += BD_AN_W[__builtin_ctz(w) % AW_N];
    c += BD_AN_MOVE * (uint32_t)__builtin_popcount(a->mv & (a->on | (a->dr ? 8u : 0u)));
    if ((a->mv & 16u) && ((a->w[0] | a->w[1] | a->w[2]) & (1u << AW_PLS | 1u << AW_FOLD | 1u << AW_PS)))
        c += 8u;
    return c + ((a->sr & AN_SYNC) && (a->on & 2u) ? BD_AN_SYNC : 0u) + ((a->sr & AN_RING) && (a->on & 1u) ? BD_AN_RING : 0u) + (a->dr ? BD_AN_DRIVE : 0u);
}
#define BD_PN 8u
#define BD_PN_ROUTE 6u
#define BD_PN_REND 8u
#define BD_PN_PAN 5u
#define BD_PN_SAT 58u
#define BD_PN_P 30u
#define BD_PN_PR 18u
#define BD_PN_PS 3u
#define BD_SPR 67u
#define BD_SPR_SAT 76u
#define BD_INS_MORE 29u
#define BD_LFN 5u
#define BD_PN_ENG(e) ((e) == &ENG_NOISE ? 12u : (e) == &ENG_FORMANT ? 6u : (e) == &ENG_LOFI || (e) == &ENG_PHYS ? 3u : 0u)
#define BD_PNR ((1u << (NMSLOT + 6u)) - 1u)
_Static_assert(NMSLOT + 6u <= 24u, "budget_feat.c bd_pn_of: the routes stay under the flags");
static uint32_t bd_pn_of(uint32_t ei, const int16_t *q)
{
    uint32_t k, lo, m;
    m = q[P_SPRD] > 0 && (q[P_VOICE] == V_POLY || UNI_STACKED(q)) ? 1u << 29 : 0u;
    if (q[P_VOICE] != V_POLY)
        return m;
    lo = (q[P_LTRIG] == LT_EACH ? 1u : 0u) | (q[P_L2TRIG] == LT_EACH ? 2u : 0u);
    m |= lo << 27;
    for (k = 0; k < NMSLOT + 6u; k++) {
        uint32_t s, d, mix;
        int32_t a;
        if (!mr_get(q, k < NMSLOT ? k : k < NMSLOT + 3u ? k + 2u : k + 6u, &s, &d, &a) || !MS_OWN(s, lo) || d >= MD_N || (d == MD_E2FLT && s == MS_VEL))
            continue;
        mix = k < NMSLOT && pn_mix(q, d);
        if (!pn_dest(ei, d) && !mix) {
            if (((d == MD_RATE || d == MD_DEPTH) && (lo & 1u)) || ((d == MD_RATE2 || d == MD_DEPTH2) && (lo & 2u)) || (!MS_VOICE(s) && (d <= MD_AMP || d == MD_CUT2)))
                m |= 1u << k;
            continue;
        }
        m |= 1u << k;
        if (mix)
            m |= 1u << (d == MD_PAN ? 25 : 26);
        else if (!(d == MD_VIB || d == MD_LEVEL || d == MD_DRIFT || d == MD_E2FLT || (d >= MD_AATK && d <= MD_AREL) || (d >= MD_E2ATK && d <= MD_E2REL)))
            m |= 1u << 24;
    }
    return m;
}
static void bd_rows_of(bd_row_t *w, const int16_t *p)
{
    uint32_t i, c = (uint32_t)p[P_ITYPE];
    c = c == 0 ? 0u : c < NELEM(BD_INS) ? BD_INS[c] : BD_INS_MAX;
    w->ins = c > w->ins ? (uint16_t)c : w->ins;
    w->dk |= p[P_DKDEP] > 0;
    w->stp |= p[P_E6] > 0;
    for (i = 0; i < NMSLOT; i++) {
        const int16_t *q = &p[MSLOT_ID(i)];
        if (!q[0] || !q[1] || !q[2])
            continue;
        w->m |= 1u << i;
        w->lf |= q[0] == MS_LFO ? 1u : q[0] == MS_LFO2 ? 2u : q[0] == MS_CYCLE ? 4u : 0u;
        w->on |= q[1] == MD_DIST ? 1u : q[1] == MD_EQLO ? 2u : q[1] == MD_EQMID ? 4u : q[1] == MD_EQHI ? 8u : q[1] == MD_CHO ? 16u : q[1] == MD_DMDEP ? 32u : q[1] == MD_SPACE ? 48u : 0u;
    }
}
static void bd_feat(const track_t *t, const int16_t *p, bd_part_t *r, const bd_tw_t *wm, uint32_t pnm, const bd_row_t *rw)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    uint32_t ei = eng_idx(t->eng_req);              
    bd_tw_t w = *wm;
    
    bd_tw_of(&w, e, t->p);
    if (w.ty)
        r->ext += (r->filt ? BD_TW_CHAIN : BD_TW_CHAIN_BYP) + w.ty + (w.drive ? BD_TWV(0, BD_TW_DRIVE) : 0) + (w.par || w.bl ? (w.bl && (!w.par || BD_TWV(2, BD_TW_BLEND) > BD_TWV(1, BD_TW_PAR)) ? BD_TWV(2, BD_TW_BLEND) : BD_TWV(1, BD_TW_PAR)) : 0) + (w.mod ? BD_TW_MOD : 0);

    if (w.x & BX_NOI) {
        uint32_t c = BD_NOISE + (w.x & BX_NCOL ? BD_NOISE_COL : 0u) + (w.x & BX_NMOVE ? BD_NOISE_MOVE : 0u) + ((w.x & BX_SUB) || w.ty || r->filt ? 0u : BD_CHAIN);
        if (UNI_STACKED(p))
            r->misc += c;
        else
            r->ext += c;
    }

    if (w.x & BX_SUB) {
        uint32_t sw = w.x & BX_SUBW * 12u ? 2u : w.x & BX_SUBW ? 0u : 1u  , h = 0u  , q = sw >= 2u, c = sw == 0u ? BD_SUB_SINE : sw == 1u ? BD_SUB_TRI : BD_SUB_PLS;
        if (h)
            c += h > 64u ? (q ? BD_SUB_H2_Q : BD_SUB_H2_S) : (q ? BD_SUB_H1_Q : BD_SUB_H1_S);
        c += BD_SUB_BLK + (w.ty || r->filt ? 0u : BD_CHAIN) + (w.x & BX_CLEAN ? BD_SUB_CLEAN : 0u);
        if (UNI_STACKED(p))
            r->misc += c;
        else
            r->ext += c, r->sub = c;
    }

    if (w.x & BX_DRIFT)
        r->ext += BD_DRIFT_V, r->misc += BD_DRIFT_P;

    if (rw->lf & 4u)
        r->ext += BD_CYCLE;

    pnm |= bd_pn_of(ei, t->p);
    if ((pnm >> 29 & 1u) && duell_mode_req != DM_SPLIT)
        r->misc += BD_SPR + (r->sat ? BD_SPR_SAT : 0u) + 2u * r->ins + r->eq + (r->eq >> 3);
    r->misc += r->ins ? BD_INS_MORE : 0u;
    r->ext += BD_LFN * (uint32_t)__builtin_popcount(pnm >> 27 & 3u);
    if (pnm & BD_PNR) {
        r->ext += BD_PN + BD_PN_ROUTE * (uint32_t)__builtin_popcount(pnm & BD_PNR) + BD_PN_ENG(e);
        if (duell_mode == DM_LAYER)
            r->misc += BD_PN_P + BD_PN_PR * (uint32_t)__builtin_popcount(pnm & BD_PNR);
        else
            r->misc += BD_PN_PS * (uint32_t)__builtin_popcount(pnm & BD_PNR);
        if (pnm >> 24 & 1u)
            r->ext += BD_PN_REND;
        if (pnm >> 25 & 1u)
            r->ext += BD_PN_PAN;
        if ((pnm >> 26 & 1u) && !((t - trk < 2 ? byp_m[TRK_IX(t)] : 0u) & BY_SAT) && !(mods_off & MODS_PFX))
            r->ext += BD_PN_SAT;
    }

    if (ENGINES[eng_idx(t->eng_req)] == &ENG_WAVE && rw->stp)
        r->misc += BD_STEPS;
}
