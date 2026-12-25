/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define BD_SUB_PLS 74u
#define BD_SUB_SINE 51u
#define BD_SUB_TRI 46u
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
#define BD_TW_CHAIN_BYP 36u
#define BD_TW_SVF 63u
#define BD_TW_LADDER 55u
#define BD_TW_COMB 70u
#define BD_TW_DRIVE 18u
#define BD_TW_PAR 6u
#define BD_BG_LAD 22u
#define BD_BG_COMB 21u
#define BD_SUB_CLEAN 17u
#define BD_TW_MOD 5u
static void bd_tw_add(bd_tw_t *w, const engine_t *e, int ty, int drv, const int16_t *x, int mat)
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
    w->mod |= x[X_KTRK2] != 0 || x[X_ENV2] != 0 || x[X_LFO1] != 0 || x[X_LFO2] != 0 || mat;
}
static void bd_tw_of(bd_tw_t *w, const engine_t *e, const int16_t *q)
{
    uint32_t i;
    int mat = 0;
    for (i = 0; i < NMSLOT; i++) {
        const int16_t *s = &q[MSLOT_ID(i)];
        mat |= s[0] && s[1] == MD_CUT2 && s[2];
    }
    bd_tw_add(w, e, q[P_TWTYPE], q[P_DRV2], &q[XW_BASE], mat);
}
#define BD_PN 8u
#define BD_PN_ROUTE 6u
#define BD_PN_REND 8u
#define BD_PN_PAN 5u
#define BD_PN_SAT 58u
#define BD_PN_P 30u
#define BD_PN_PR 18u
#define BD_SPR 67u
#define BD_SPR_SAT 76u
#define BD_INS_MORE 29u
#define BD_LFN 5u
#define BD_PN_ENG(e) ((e) == &ENG_NOISE ? 12u : (e) == &ENG_FORMANT ? 6u : (e) == &ENG_LOFI || (e) == &ENG_PHYS ? 3u : 0u)
static uint32_t bd_pn_of(uint32_t ei, const int16_t *q)
{
    uint32_t k, lo, m;
    m = q[P_SPRD] > 0 && (q[P_VOICE] == V_POLY || UNI_STACKED(q)) ? 1u << 21 : 0u;
    if (q[P_VOICE] != V_POLY)
        return m;
    lo = (q[P_LTRIG] == LT_EACH ? 1u : 0u) | (q[P_L2TRIG] == LT_EACH ? 2u : 0u);
    m |= lo << 19;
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
            m |= 1u << (d == MD_PAN ? 17 : 18);
        else if (!(d == MD_VIB || d == MD_LEVEL || d == MD_DRIFT || d == MD_E2FLT || (d >= MD_AATK && d <= MD_AREL) || (d >= MD_E2ATK && d <= MD_E2REL)))
            m |= 1u << 16;
    }
    return m;
}
static void bd_feat(const track_t *t, const int16_t *p, bd_part_t *r, const bd_tw_t *wm, uint32_t pnm)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    uint32_t i, ei = eng_idx(t->eng_req);              
    bd_tw_t w = *wm;
    int sub = 0;

    bd_tw_of(&w, e, t->p);
    if (w.ty)
        r->ext += (r->filt ? BD_TW_CHAIN : BD_TW_CHAIN_BYP) + w.ty + (w.drive ? BD_TW_DRIVE : 0) + (w.par ? BD_TW_PAR : 0) + (w.mod ? BD_TW_MOD : 0);

    for (i = 0; i < NMSLOT; i++) {
        const int16_t *s = &p[MSLOT_ID(i)];
        sub |= s[0] && s[1] == MD_SUBLVL && s[2];
    }

    if (p[XW_BASE + X_SUBLVL] > 0 || sub) {
        uint32_t sw = (uint32_t)p[XW_BASE + X_SUBWAVE] & 3u, h = 0u  , q = sw >= 2u, c = sw == 0u ? BD_SUB_SINE : sw == 1u ? BD_SUB_TRI : BD_SUB_PLS;
        if (h)
            c += h > 64u ? (q ? BD_SUB_H2_Q : BD_SUB_H2_S) : (q ? BD_SUB_H1_Q : BD_SUB_H1_S);
        c += BD_SUB_BLK + (p[XW_BASE + X_SUBCLEAN] > 0 ? BD_SUB_CLEAN : 0u);
        if (UNI_STACKED(p))
            r->misc += c;
        else
            r->ext += c, r->sub = c;
    }

    for (i = 0; i < NMSLOT && !(p[MSLOT_ID(i)] && p[MSLOT_ID(i) + 1u] == MD_DRIFT && p[MSLOT_ID(i) + 2u]); i++)
        ;
    if (p[XW_BASE + X_DRIFT] > 0 || i < NMSLOT)
        r->ext += BD_DRIFT_V, r->misc += BD_DRIFT_P;

    for (i = 0; i < NMSLOT; i++) {
        const int16_t *s = &p[MSLOT_ID(i)];
        if (s[0] == MS_CYCLE && s[1] && s[2]) {
            r->ext += BD_CYCLE;
            break;
        }
    }

    pnm |= bd_pn_of(ei, t->p);
    if ((pnm >> 21 & 1u) && duell_mode_req != DM_SPLIT)
        r->misc += BD_SPR + (r->sat ? BD_SPR_SAT : 0u) + 2u * r->ins + r->eq + (r->eq >> 3);
    r->misc += r->ins ? BD_INS_MORE : 0u;
    r->ext += BD_LFN * (uint32_t)__builtin_popcount(pnm >> 19 & 3u);
    if (pnm & 0xFFFFu) {
        r->ext += BD_PN + BD_PN_ROUTE * (uint32_t)__builtin_popcount(pnm & 0xFFFFu) + BD_PN_ENG(e);
        if (duell_mode == DM_LAYER)
            r->misc += BD_PN_P + BD_PN_PR * (uint32_t)__builtin_popcount(pnm & 0xFFFFu);
        if (pnm >> 16 & 1u)
            r->ext += BD_PN_REND;
        if (pnm >> 17 & 1u)
            r->ext += BD_PN_PAN;
        if ((pnm >> 18 & 1u) && !((t - trk < 2 ? byp_m[TRK_IX(t)] : 0u) & BY_SAT) && !(mods_off & MODS_PFX))
            r->ext += BD_PN_SAT;
    }

    if (ENGINES[eng_idx(t->eng_req)] == &ENG_WAVE && p[P_E6] > 0)
        r->misc += BD_STEPS;
}
