/* SPDX-License-Identifier: GPL-3.0-only */

#include "budget.h"

#define BD_UM(i, m) ((((uint32_t)(i)) * 64u * (m) + 2099u) / 2100u)
#define BD_U(i) BD_UM(i, BUDGET_MARGIN)
#define BD_UDL(i) BD_UM(i, BUDGET_DL_MARGIN)

#if DUELL_LOADREAD
static uint16_t bd_rv[6] = {81, 120, 77, 64, 62, 33};
#define BD_ROWV(i, c) ((uint32_t)bd_rv[i])
#else
#define BD_ROWV(i, c) (c)
#endif
#define BD_F12 BD_ROWV(0, 81u)
#define BD_F24 BD_ROWV(1, 120u)
#if DUELL_LOADREAD
static struct { const engine_t *e; uint16_t c; } BD_ENG[] = {
#else
static const struct { const engine_t *e; uint16_t c; } BD_ENG[] = {
#endif
    {&ENG_FM6, 195}, {&ENG_PHASE, 126}, {&ENG_LOFI, 92}, {&ENG_FORMANT, 216},
    {&ENG_WHEEL, 178}, {&ENG_PHYS, 442}, {&ENG_NOISE, 140}, {&ENG_WAVE, 165},
};
#define BD_ENG_DEF 200u
#define BD_PART_ON 68u
#define BD_MORPH 16u
#define BD_VPCT_LOFI 101u
#define BD_SPCT_LOFI 30u
#define BD_FADE 66u
#ifndef BD_POOL_LIM
#define BD_POOL_LIM 7500u
#endif
#if TC_MEAS || DUELL_LOADREAD
static uint32_t bd_pool_lim_now = BD_POOL_LIM;
#define BD_POOL_LIM_NOW bd_pool_lim_now
#else
#define BD_POOL_LIM_NOW BD_POOL_LIM
#endif
#define BD_POOL_V 0u
#define BD_VCTL 32u
static const uint8_t BD_INS[] = {0, 72, 65, 65, 70, 52, 69, 62, 65, 75, 88};
#define BD_INS_MAX 88u
#define BD_SAT 31u
#define BD_EQ_BASE 11u
#define BD_EQ_BAND 25u
#define BD_DUCK 31u
#define BD_KTRK 1u
#define BD_MX_SLOT 11u
#define BD_LFO 5u
#define BD_ARP 18u
static const uint16_t BD_IDLE[2] = {440, 423};
static const uint16_t BD_BUS[2] = {235, 535};
static const uint16_t BD_CHO[2] = {314, 602};
#if DUELL_LOADREAD
#define BD_TAB static uint16_t
#else
#define BD_TAB static const uint16_t
#endif
BD_TAB BD_DLY[2][4] = {{295, 302, 329, 338}, {539, 545, 623, 653}};
BD_TAB BD_DMOD[2] = {5, 19};
BD_TAB BD_DEV[2] = {26, 28};
static const uint16_t BD_REV[2][6] = {{246, 272, 295, 296, 299, 312}, {463, 516, 535, 602, 555, 565}};
static const uint16_t BD_SHD[2] = {386, 752};
static const uint16_t BD_SHM[2] = {390, 758};
#define BD_SHDM 387u
#define BD_REV_BYP 121u
#define BD_COMP 46u
#define BD_WIDTH 48u
#define BD_BMONO 55u
static const uint16_t BD_WARM[2] = {80, 145};

typedef struct {
    uint32_t eng, filt, ext;
    uint32_t ins, sat, eq, misc;
    uint32_t base;
    uint32_t ecap;
    uint32_t cap;
    uint32_t need;
    uint32_t comb;
    uint32_t bus;
    uint32_t on;
    uint32_t sub;
    uint32_t vpct;
} bd_part_t;
typedef struct { uint32_t idle, fx; bd_part_t p[2]; } bd_t;
#define BD_N 2u
_Static_assert(NLIVE >= BD_N, "budget.c: two parts");
#include "budget_feat.h"

static uint32_t bd_slope(const engine_t *e, const int16_t *p)
{
    uint32_t i, mc = 0;
    for (i = 0; i < NMSLOT; i++)
        mc |= p[MSLOT_ID(i)] && p[MSLOT_ID(i) + 1] == MD_CUT && p[MSLOT_ID(i) + 2];
    if (!e->ufilt || (p[P_FREEA] >= (int16_t)UF_STEPS && p[P_FREEC] <= 0 && !p[P_KTRK] &&
                      !p[P_LD_FLT] && !p[P_E2FLT] && !p[P_ED_FLT] && !p[P_L2FLT] && !mc && e != &ENG_NOISE))
        return 0;
    return p[P_FREED] == 2 ? 2u : 1u;
}
static void bd_end(const track_t *t, const morph_part_t *mp, uint32_t e, int16_t *q)
{
    mxf_t xf;
    memcpy(q, t->p, EXT_P_LEN * sizeof q[0]);
    xf.on = 0;
    morph_apply(mp, q, e ? 32768 : 0, 0, &xf);
}

#include "budget_feat.c"
static void bd_part(const track_t *t, bd_part_t *r)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    const int16_t *p = t->p;
    uint32_t on;
    uint32_t i, sl, bands, pi = TRK_IX(t), by = pi < 2u ? byp_m[pi] : 0u;
    uint32_t uni = UNI_STACK(p), st = uni_of(p, eng_idx(t->eng_req)), comb = 0;
    uint32_t sat = p[P_DIST] != 0;
    uint32_t ec, fade = 0;
    uint32_t pnm = 0;
    bd_tw_t w = {0, 0, 0, 0, 0, 0, 0, 0};
    bd_an_t an = {{0, 0, 0}, 0, 0, 0, 0, 0, {0, 0, 0, 0}};
    bd_row_t rw = {0, 0, 0, 0, 0, 0};
    memset(r, 0, sizeof *r);
    r->ecap = e->poly && e->poly < NVOICE ? e->poly : NVOICE;
    r->cap = r->ecap;
    if (p[P_MUTE])
        return;
    comb = p[P_TWTYPE] == (int16_t)TT_COMB && e != ENGINES[ENGI_WAVE] && e != ENGINES[ENGI_PHYS];
    r->on = 1;
    r->eng = BD_ENG_DEF;
    for (i = 0; i < NELEM(BD_ENG); i++)
        if (BD_ENG[i].e == e)
            r->eng = BD_ENG[i].c;
    bd_an_of(&an, p);
    bd_rows_of(&rw, p);
    ec = bd_ec_of(e, p);
    sl = bd_slope(e, p);
    if (pi < NSHOWN && (mph[pi].nid || mph[pi].fnid) && !morph_stale(t, &mph[pi])) {
        const morph_part_t *mp = &mph[pi];
        int16_t q[EXT_P_LEN], d0 = 0, c0[8] = {0};
        uint32_t s0 = 0, s1, k;
        for (k = 0; k < 2u; k++) {
            const int16_t *v = q;
            if (!k && !memcmp(morph_cur(mp, 0), mp->base, P_COUNT) && !memcmp(morph_curx(mp, 0), mp->base + XW_BASE, NX))
                v = p;
            else
                bd_end(t, mp, k, q);
            s1 = bd_slope(e, v);
            bd_an_of(&an, v);
            bd_rows_of(&rw, v);
            ec |= bd_ec_of(e, v);
            uni = UNI_STACK(v) > uni ? UNI_STACK(v) : uni;
            comb |= v[P_TWTYPE] == (int16_t)TT_COMB && e != ENGINES[ENGI_WAVE] && e != ENGINES[ENGI_PHYS];
            sat |= v[P_DIST] != 0;
            if (v != p)
                bd_tw_of(&w, e, v), pnm |= bd_pn_of(eng_idx(t->eng_req), v);
            if (!k) {
                s0 = s1, d0 = v[P_FREED];
                memcpy(c0, &v[P_E0], sizeof c0);
                continue;
            }
            for (i = 0; i < mp->nid; i++)
                if ((mp->ent[i].kind & 0x7Fu) == MK_FADE && mp->ent[i].id >= P_E0 && mp->ent[i].id < P_E0 + 8u && q[mp->ent[i].id] != c0[mp->ent[i].id - P_E0] && e != &ENG_ANALOG)
                    fade = 1;
        }
        sl = s0 > sl ? s0 : sl;
        sl = s1 > sl ? s1 : sl;
        if (s0 && s1 && d0 != q[P_FREED])
            sl = 2;
        r->ext += (fade && e != &ENG_PHASE && e != &ENG_WAVE ? BD_FADE : 0u) + BD_MORPH;
    }
    r->eng = bd_ec(e, ec, fade, r->eng);
    if (e == &ENG_ANALOG)
        r->eng = bd_an(&an);
    r->comb = comb;
    if (comb && r->cap > NVOICE_COMB)
        r->cap = NVOICE_COMB;
    if (comb && e == &ENG_FM6 && r->cap > FM6_POLY_COMB)
        r->cap = FM6_POLY_COMB;
    if (uni && r->cap > uni)
        r->cap = uni;
    if (st == UNI_2X || st == UNI_3X) {
        r->eng *= st + 1u;
        if (r->cap > NVOICE / 2u)
            r->cap = NVOICE / 2u;
    }
    r->need = UNI_STACKED(p) ? r->cap : p[P_VOICE] == V_POLY ? 0u : 1u;
    r->filt = sl == 2u ? BD_F24 : sl ? BD_F12 : 0;
    if (mods_off & MODS_PFX)
        by |= BY_INS | BY_SAT | BY_EQ;
    r->ins = by & BY_INS ? 0u : rw.ins;
    on = rw.on;
    r->bus = (on >> 4 & 3u) | (p[P_CHOR] != 0 || (w.x & BX_CHO) ? 1u : 0u);
    r->sat = (sat || (on & 1u)) && !(by & BY_SAT) ? BD_SAT : 0;
    on |= w.x / BX_EQ % 8u << 1;
    bands = (p[P_EQLG] || (on & 2u)) + (p[P_EQMG] || (on & 4u)) + (p[P_EQHG] || (on & 8u));
    r->eq = bands && !(by & BY_EQ) ? BD_EQ_BASE + bands * BD_EQ_BAND : 0;
    r->misc = rw.dk && !(mods_off & MODS_PFX) ? BD_DUCK : 0;
    r->misc += sl && p[P_KTRK] ? BD_KTRK : 0;
    r->misc += (uint32_t)__builtin_popcount(rw.m) * BD_MX_SLOT;
    r->misc += ((rw.lf & 1u) + (rw.lf >> 1 & 1u)) * BD_LFO;
    r->misc += arp_mode(t) ? BD_ARP : 0;
    r->base = BD_PART_ON;
    r->vpct = e == &ENG_LOFI ? BD_VPCT_LOFI : 100u;
    bd_feat(t, p, r, &w, pnm, &rw);
}

static uint32_t part_cost(const track_t *t)
{
    bd_part_t r;
    bd_part(t, &r);
    return BD_U(r.eng + r.filt + r.ext);
}
static uint32_t part_fixed(const track_t *t)
{
    bd_part_t r;
    bd_part(t, &r);
    return BD_U(r.ins + r.sat + r.eq + r.misc + r.base);
}
static void part_dl(const track_t *t, uint32_t *fixed, uint32_t *voice)
{
    bd_part_t r;
    bd_part(t, &r);
    *fixed = BD_UDL(r.ins + r.sat + r.eq + r.misc + r.base);
    *voice = BD_UDL(r.eng + r.filt + r.ext);
}

static void bd_global(uint32_t *idle, uint32_t *fx)
{
    uint32_t m = duell_mode_req == DM_SPLIT, dm = (uint32_t)song.g[G_DMODE], rt = (uint32_t)song.g[G_RTYPE], p, cho = 0, mod;
    int32_t t = 0;
    *idle = BD_IDLE[m];
    for (p = 0; p < BD_N; p++)
        cho |= !trk[p].p[P_MUTE] && trk[p].p[P_CHOR] != 0;
    if (!(mods_off & MODS_SENDS)) {
        dm = dm < 4u ? dm : 0u;
        rt = rt < 6u ? rt : 2u;
        mod = (uint32_t)clamp(song.g[G_SHMOD], 0, 100);
        t = (int32_t)BD_BUS[m] + ((int32_t)BD_DLY[m][dm] - (int32_t)BD_BUS[m]);
        if (!m && (byp_sh & BYS_REV))
            t += (int32_t)BD_REV_BYP - (int32_t)BD_BUS[m];
        else if (rt == 3u && song.g[G_SHPITCH] == SHP_DOWN && mod && !m)
            t += (int32_t)BD_SHDM - (int32_t)BD_BUS[m];
        else if (rt == 3u && song.g[G_SHPITCH] == SHP_DOWN)
            t += (int32_t)BD_SHD[m] - (int32_t)BD_BUS[m] + (mod ? (int32_t)BD_SHM[m] - (int32_t)BD_REV[m][3] : 0);
        else if (rt == 3u && mod)
            t += (int32_t)BD_SHM[m] - (int32_t)BD_BUS[m];
        else
            t += (int32_t)BD_REV[m][rt] - (int32_t)BD_BUS[m];
        t += cho ? (int32_t)BD_CHO[m] - (int32_t)BD_BUS[m] : 0;
        t += song.g[G_DMDEP] > 0 ? (int32_t)(dm < 2u ? BD_DMOD[m] : BD_DEV[m]) : 0;
    }
    if (!m) {
        t += (cmp_cfg & 0xF00u) && !(byp_sh & BYS_CMP) ? (int32_t)BD_COMP : 0;
        t += wd_sel != 100u && !(byp_sh & BYS_MST) ? (int32_t)BD_WIDTH : 0;
        t += bm_sel && !(byp_sh & BYS_MST) ? (int32_t)BD_BMONO : 0;
    }
    t += aw_sel && !(byp_sh & BYS_MST) ? (int32_t)BD_WARM[m] : 0;
#if DUELL_VELO
    t += sense_running() ? 57 : 0;
#endif
    *fx = (uint32_t)t;
}
static uint32_t global_cost(void)
{
    uint32_t i, f;
    bd_global(&i, &f);
    return BD_U(i + f);
}
static uint32_t global_cost_dl(void)
{
    uint32_t i, f;
    bd_global(&i, &f);
    return BD_UDL(i + f);
}

static void bd_build(bd_t *b)
{
    uint32_t p;
    bd_global(&b->idle, &b->fx);
    for (p = 0; p < BD_N; p++)
        bd_part(&trk[p], &b->p[p]);
    if (!(mods_off & MODS_SENDS)) {
        uint32_t m = duell_mode_req == DM_SPLIT, k = b->p[0].bus | b->p[BD_N - 1u].bus, cho = 0;
        for (p = 0; p < BD_N; p++)
            cho |= !trk[p].p[P_MUTE] && trk[p].p[P_CHOR] != 0;
        b->fx += (k & 1u) && !cho ? (uint32_t)BD_CHO[m] - BD_BUS[m] : 0u;
        b->fx += (k & 2u) && song.g[G_DMDEP] <= 0 ? (song.g[G_DMODE] != DMD_RAND && song.g[G_DMODE] != DMD_OCTUP ? BD_DMOD[m] : BD_DEV[m]) : 0u;
    }
}
static uint32_t bd_worst(const uint32_t *c, const uint32_t *n)
{
    return n[0] * c[0] + n[1] * c[1];
}
static void budget_pool(const bd_t *b, bd_pool_t *o)
{
    uint32_t c[2], fx[2], need[2], g = BD_U(b->idle + b->fx), lim = BD_POOL_LIM_NOW, p, r0, r1, cm, cl, nc;
    for (p = 0; p < 2u; p++) {
        const bd_part_t *r = &b->p[p];
        c[p] = !r->on ? 0 : r->vpct == 100u ? BD_U(r->eng + r->filt + r->ext + BD_POOL_V)
             : BD_U(r->eng + BD_POOL_V) + (BD_U(r->filt + r->ext - r->sub) * r->vpct + 99u) / 100u + (BD_U(r->sub) * BD_SPCT_LOFI + 99u) / 100u;
        fx[p] = r->on ? BD_U(r->ins + r->sat + r->eq + r->misc + r->base) : 0;
        need[p] = r->on ? r->need : 0;
    }
    r0 = lim > g ? lim - g : 0u;
    r1 = lim > fx[0] + fx[1] ? lim - fx[0] - fx[1] : 0u;
    cm = c[0] > c[1] ? c[0] : c[1];
    cl = c[0] && (!c[1] || c[0] < c[1]) ? c[0] : c[1];
    o->pool = r0 + r1 > cm ? r0 + r1 - cm : 0u;
    nc = r0 / BD_VCTL;
    if (cl && o->pool / cl > nc)
        o->pool = nc * cl;
    if (o->pool < c[0] + c[1])
        o->pool = c[0] + c[1];
    for (;;) {
        uint32_t h[2], q;
        for (p = 0; p < 2u; p++)
            h[p] = (need[p] ? need[p] : b->p[p].on) * c[p];
        if (h[0] + h[1] <= o->pool)
            break;
        q = need[1] > 1u && (need[0] <= 1u || h[1] > h[0] || (h[1] == h[0] && need[1] >= need[0])) ? 1u : 0u;
        if (need[q] <= 1u)
            break;
        need[q]--;
    }
    for (p = 0; p < 2u; p++) {
        o->c[p] = c[p];
        o->need[p] = (uint8_t)need[p];
        o->comb[p] = (uint8_t)(b->p[p].comb != 0);
    }
}
static void budget_solve2(const bd_t *b, uint32_t *out, uint32_t two)
{
    uint32_t c[2], fx[2], g = BD_U(b->idle + b->fx), lim = BUDGET_LIMIT * 100u, p;
    if (two) {
        bd_pool_t o;
        budget_pool(b, &o);
        for (p = 0; p < 2u; p++) {
            uint32_t ho = (uint32_t)o.need[!p] * o.c[!p], k = o.c[p] ? (o.pool > ho ? o.pool - ho : 0u) / o.c[p] : b->p[p].cap;
            k = k < b->p[p].cap ? k : b->p[p].cap;
            out[p] = o.need[p] ? o.need[p] : k ? k : 1u;
        }
        return;
    }
    for (p = 0; p < 2u; p++) {
        const bd_part_t *r = &b->p[p];
        c[p] = r->on ? BD_U(r->eng + r->filt + r->ext) : 0;
        fx[p] = r->on ? BD_U(r->ins + r->sat + r->eq + r->misc + r->base) : 0;
    }
    for (p = 0; p < 2u; p++) {
        uint32_t n[2], k;
        for (k = b->p[p].cap; k > 1u; k--) {
            n[p] = k;
            n[!p] = k < b->p[!p].cap ? k : b->p[!p].cap;
            if (g + fx[0] + fx[1] + bd_worst(c, n) <= lim)
                break;
        }
        out[p] = k;
    }
}
static void budget_solve(const bd_t *b, uint32_t *out) { budget_solve2(b, out, bd_two_now()); }

static uint32_t bd_two_now(void)
{
#if DUELL_TWOCORE
    return tc.up && !tc.failed && !tcr.paused TCR_AND_NOT_NOCORE1;
#else
    return 0;
#endif
}

static uint32_t part_notes(int part)
{
    bd_t b;
    uint32_t n[2];
    if (part < 0 || part >= (int)BD_N)
        return 0;
    bd_build(&b);
    budget_solve(&b, n);
    return n[part];
}
static uint8_t part_notes_shown(int part)
{
    return (uint8_t)part_notes(part);
}

static uint8_t part_notes_reason(int part)
{
    bd_t b, q;
    uint32_t n[2], m[2], k, best = 0, gain = 0, bcost = 0, o = part == 0;
    static const uint8_t WHY[7] = {NR_FILTER, NR_INSERT, NR_SAT, NR_EQ, NR_FX, NR_OTHER, NR_MISC};
    if (part < 0 || part >= (int)BD_N)
        return NR_NONE;
    bd_build(&b);
    budget_solve(&b, n);
    for (k = 0; k < 7u; k++) {
        uint32_t cost = 0;
        q = b;
        switch (k) {
        case 0: cost = q.p[part].filt > BD_F12 ? q.p[part].filt - BD_F12 : 0, q.p[part].filt = BD_F12 * (q.p[part].filt != 0); break;
        case 1: cost = q.p[part].ins, q.p[part].ins = 0; break;
        case 2: cost = q.p[part].sat, q.p[part].sat = 0; break;
        case 3: cost = q.p[part].eq, q.p[part].eq = 0; break;
        case 4: cost = q.fx, q.fx = 0; break;
        case 5: cost = q.p[o].eng + q.p[o].filt + q.p[o].ext, q.p[o].eng = q.p[o].filt = q.p[o].ext = 0; break;
        default: cost = q.p[part].misc + q.p[part].ext, q.p[part].misc = q.p[part].ext = 0; break;
        }
        if (!cost)
            continue;
        budget_solve(&q, m);
        if (m[part] > n[part] && (m[part] - n[part] > gain || (m[part] - n[part] == gain && cost > bcost))) {
            gain = m[part] - n[part];
            bcost = cost;
            best = WHY[k];
        }
    }
    if (best)
        return (uint8_t)best;
    if (n[part] >= b.p[part].cap)
        return b.p[part].ecap < NVOICE ? NR_ENGINE : NR_NONE;
    return NR_ENGINE;
}

static void bd_dl_publish(void)
{
    bd_dl_t *d = &bd_dl_buf[bd_dl_i ^ 1u];
    part_dl(&trk[0], &d->c1f, &d->c1v);
    part_dl(&trk[1], &d->c2f, &d->c2v);
    d->g = global_cost_dl();
    bd_dl_i = (uint8_t)(bd_dl_i ^ 1u);
    bd_dl_ok = 1;
}
static void bd_pool_publish(const bd_t *b, uint32_t two)
{
    bd_pool_t *d = &bd_pool_buf[bd_pool_i ^ 1u];
    budget_pool(b, d);
    if (duell_mode == DM_LAYER && d->c[0] && d->c[1] && !d->need[0] && !d->need[1]) {
        const uint32_t s = d->c[0] + d->c[1];
        d->pool -= d->pool % s;
    }
    d->two = (uint8_t)(two != 0);
    bd_pool_i = (uint8_t)(bd_pool_i ^ 1u);
    bd_pool_ok = 1;
}
#ifndef DUELL_VOICES_OPEN
#define DUELL_VOICES_OPEN 0      
#endif
static void budget_poll(void)
{
    bd_t b;
    uint32_t n[2], p, two;
    bd_dl_publish();
#if DUELL_BENCH
    if (bench_bopen || DUELL_VOICES_OPEN) {
#else
    if (DUELL_VOICES_OPEN || LR_OPEN) {
#endif
        for (p = 0; p < BD_N; p++)
            bnotes[p] = bnotes1[p] = 0;
        bd_pool_ok = 0;
        return;
    }
    bd_build(&b);
    budget_solve2(&b, n, 0);
    for (p = 0; p < BD_N; p++)
        bnotes1[p] = (uint8_t)n[p];
    two = bd_two_now();
    if (two)
        budget_solve2(&b, n, 1);
    for (p = 0; p < BD_N; p++)
        bnotes[p] = (uint8_t)n[p];
    bd_pool_publish(&b, two);
}
