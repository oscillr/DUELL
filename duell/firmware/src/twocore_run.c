/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */

#define TCR_FRAME_TICKS 544u
#define TCR_BLOCK_TICKS (CTL * TCR_FRAME_TICKS)
#define TCR_HALF_TICKS (HALF_FRAMES * TCR_FRAME_TICKS)
#define TCR_BLOCKS (HALF_FRAMES / CTL)
#define TCR_SLACK_TICKS (TCR_HALF_TICKS / 20u)
#define TCR_NEED_MAX 200000u
#define TCR_ANSWER_US 100u
#define TCR_ANSWER_TICKS (TCR_ANSWER_US * TC_TICKS_PER_US)
#define TCR_LATE_RUN 4u
#define TCR_VLATE_RUN 0u
#define TCR_VWIN_K 0u
#define TCR_VWIN_MS 2000u
#define TCR_VWIN_TICKS (TCR_VWIN_MS * TC_TICKS_PER_US * 1000u)
#define TCR_VWIN_MAX 16u
#define TCR_FLOOR_BLOCKS 128u
#define TCR_CALM_MS 10000u
#define TCR_CALM_TICKS (TCR_CALM_MS * 1000u * TC_TICKS_PER_US)

#if TC_MEAS
typedef struct { uint32_t slack, calm_ticks, lrun, vrun, vwin_k, vwin_ticks, floor, nocore1; } tcm_cfg_t;
static tcm_cfg_t tcm_cfg = { TCR_SLACK_TICKS, TCR_CALM_TICKS, TCR_LATE_RUN, TCR_VLATE_RUN, TCR_VWIN_K, TCR_VWIN_TICKS, 0u, 0u };
#define TCR_SLACK_NOW tcm_cfg.slack
#define TCR_CALM_NOW tcm_cfg.calm_ticks
#define TCR_LATE_NOW tcm_cfg.lrun
#define TCR_VLATE_NOW tcm_cfg.vrun
#define TCR_VWINK_NOW tcm_cfg.vwin_k
#define TCR_VWINT_NOW tcm_cfg.vwin_ticks
#define TCR_FLOOR_NOW tcm_cfg.floor
#define TCR_NOCORE1_NOW tcm_cfg.nocore1
#define TCR_OR_NOCORE1 || tcm_cfg.nocore1
#define TCR_AND_NOT_NOCORE1 && !tcm_cfg.nocore1
#else
#define TCR_SLACK_NOW TCR_SLACK_TICKS
#define TCR_CALM_NOW TCR_CALM_TICKS
#define TCR_LATE_NOW TCR_LATE_RUN
#define TCR_VLATE_NOW TCR_VLATE_RUN
#define TCR_VWINK_NOW TCR_VWIN_K
#define TCR_VWINT_NOW TCR_VWIN_TICKS
#define TCR_FLOOR_NOW 0u
#define TCR_OR_NOCORE1
#define TCR_AND_NOT_NOCORE1
#endif
_Static_assert(TCR_VWIN_K <= TCR_VWIN_MAX && (TCR_VWIN_MAX & (TCR_VWIN_MAX - 1u)) == 0, "twocore_run.c: the window's ring");

_Static_assert(HALF_FRAMES % CTL == 0 && TCR_BLOCKS >= 1, "twocore_run.c: a half is whole blocks");
_Static_assert(NLIVE == 2, "twocore_run.c: the runner deals the voices of two parts");
_Static_assert(sizeof(blockstate_t) % 4u == 0, "twocore_run.c: the snapshot's hash reads whole words");

#include "budget.h"

typedef struct {
    uint32_t blocks;
    uint32_t in_time;
    uint32_t late;
    uint32_t vlate;
    uint32_t silent;
    uint32_t wait;
    uint32_t own;
    uint32_t refused;
    uint32_t noanswer;
    uint32_t pauses, resumes;
    uint32_t trims;
    uint32_t vlate_ok;
    uint32_t sh_posts;
    uint32_t sh_done;
    uint32_t sh_late;
    uint32_t sh_freeze;
    uint32_t sh_drop;
    uint32_t sh_skip;
    uint32_t sh_none;
    uint32_t sh_fault;
    uint32_t sh_hold;
    uint32_t pause_fault, pause_run, pause_win, pause_late;
} tc_stat_t;
static tc_stat_t tcs TC_BSS;

typedef struct {
    uint32_t t0;
    uint32_t dl;
    uint32_t h0;
    uint8_t over;
    uint32_t lim;
    uint32_t job;
    uint32_t open;
    uint32_t pause_t;
    uint32_t c1f, c1v, c2f, c2v, g;
    uint32_t t1f, t1v, t2f, t2v, tg;
    uint32_t f0, f1, f0t, f1t;
    uint8_t blk;
    uint8_t t0_ok, cost_ok;
    uint8_t skip;
    uint8_t paused;
    uint16_t late_run, vlate_run;
    uint8_t vw_i, vw_n;
    uint32_t vw_t[TCR_VWIN_MAX];
    uint8_t fade;
    uint8_t trim;
    uint8_t trim_on;
    uint8_t two;
    uint8_t nott;
    uint8_t c0v;
    uint8_t ph;
    uint32_t pj;
    int32_t *out;
    int32_t mg;
    int perf;
    uint32_t t0r;
    uint8_t own0;
    int32_t bias;
#if TC_MEAS
    uint32_t vm_t[3];
#endif
#if TC_MEAS
    uint8_t own_why;
    uint16_t fl_n;
    uint32_t cap;
    uint32_t fl_cur, fl_prev;
#endif
} tcr_t;
static tcr_t tcr TC_BSS;

#if TC_MEAS
enum { TCM_OWN_DOWN, TCM_OWN_PARK, TCM_OWN_PAUSE, TCM_OWN_DL, TCM_OWN_FL, TCM_OWN_N };
#define TCM_NB 8u
#define TCM_NEV 16u
typedef struct { uint32_t blk, at, a1, a2; int32_t sd, rt, mg; } tcm_ev_t;
typedef struct {
    uint32_t clr;
    uint32_t b0;
    uint32_t posted, own[TCM_OWN_N];
    uint32_t n, badclk;
    uint32_t sd_max, rt_max;
    int32_t mg_min;
    uint64_t sd_sum, rt_sum;
    int64_t mg_sum;
    uint32_t hsd[TCM_NB], hrt[TCM_NB], hmg[TCM_NB];
    uint32_t nv, vsd_max, vrt_max, vblk[TCR_BLOCKS];
    uint64_t vrt_sum;
    int32_t lm_min, ld_last;
    uint64_t st_sum[TCR_BLOCKS], dl_sum[TCR_BLOCKS];
    uint32_t nb[TCR_BLOCKS], st_max;
    uint32_t hacc, hpk;
    uint32_t ev_n;
    tcm_ev_t ev[TCM_NEV];
} tcm_t;
static tcm_t tcm TC_BSS;
static struct { uint32_t t_post, t0, blk, at, a1, a2; uint8_t vl; } tcj TC_BSS;
static const int32_t TCM_E_SD[TCM_NB - 1u] = { 2 * 24, 5 * 24, 10 * 24, 25 * 24, 50 * 24, 100 * 24, 250 * 24 };
static const int32_t TCM_E_RT[TCM_NB - 1u] = { 100 * 24, 150 * 24, 200 * 24, 300 * 24, 400 * 24, 600 * 24, 900 * 24 };
static const int32_t TCM_E_MG[TCM_NB - 1u] = { -500 * 24, -100 * 24, 0, 100 * 24, 250 * 24, 500 * 24, 1000 * 24 };
static uint32_t tcm_bin(int32_t v, const int32_t *e)
{
    uint32_t i = 0;
    while (i < TCM_NB - 1u && v >= e[i])
        i++;
    return i;
}
static void tcm_half(void)
{
    if (tcm.hacc > tcm.hpk)
        tcm.hpk = tcm.hacc;
    tcm.hacc = 0;
}
static void tcm_collect(uint32_t j)
{
    int32_t sd, rt, mg;
    uint32_t ts, te;
    if (TC_LD(&tc_mb.mj) != j || TC_LD(&tc_mb.bad_job) == j)
        return;
    ts = TC_LD(&tc_mb.t_seen);
    te = TC_LD(&tc_mb.t_end);
    sd = (int32_t)(ts - tcj.t_post);
    rt = (int32_t)(te - ts);
    mg = (int32_t)(tcr.dl - te);
    if (sd < 0 || rt < 0 || sd > (int32_t)(4u * TCR_HALF_TICKS) || rt > (int32_t)(4u * TCR_HALF_TICKS)) {
        tcm.badclk++;
        return;
    }
    tcm.n++;
    {
        uint32_t b = tcj.blk % TCR_BLOCKS, st = ts - tcj.t0;
        tcm.nb[b]++;
        tcm.st_sum[b] += st;
        tcm.dl_sum[b] += tcr.dl - tcj.t0;
        if (st > tcm.st_max && st < 4u * TCR_HALF_TICKS)
            tcm.st_max = st;
    }
    tcm.hsd[tcm_bin(sd, TCM_E_SD)]++;
    tcm.hrt[tcm_bin(rt, TCM_E_RT)]++;
    tcm.hmg[tcm_bin(mg, TCM_E_MG)]++;
    if ((uint32_t)sd > tcm.sd_max)
        tcm.sd_max = (uint32_t)sd;
    if ((uint32_t)rt > tcm.rt_max)
        tcm.rt_max = (uint32_t)rt;
    if (tcm.n == 1u || mg < tcm.mg_min)
        tcm.mg_min = mg;
    tcm.sd_sum += (uint32_t)sd;
    tcm.rt_sum += (uint32_t)rt;
    tcm.mg_sum += mg;
    tcm.hacc += (uint32_t)rt;
    if ((uint32_t)rt > tcr.fl_cur)
        tcr.fl_cur = (uint32_t)rt;
    if (tcj.vl) {
        tcm_ev_t *e = &tcm.ev[tcm.ev_n++ % TCM_NEV];
        tcm.nv++;
        tcm.vblk[tcj.blk % TCR_BLOCKS]++;
        {   int32_t lm = (int32_t)(tcr.lim - te);
            if (tcm.nv == 1u || lm < tcm.lm_min)
                tcm.lm_min = lm;
            tcm.ld_last = (int32_t)(tcr.lim - tcr.dl);
        }
        tcm.vrt_sum += (uint32_t)rt;
        if ((uint32_t)rt > tcm.vrt_max)
            tcm.vrt_max = (uint32_t)rt;
        if ((uint32_t)sd > tcm.vsd_max)
            tcm.vsd_max = (uint32_t)sd;
        e->blk = tcj.blk, e->at = tcj.at - tcm.b0, e->a1 = tcj.a1, e->a2 = tcj.a2, e->sd = sd, e->rt = rt, e->mg = mg;
    }
}
enum { SG_EV, SG_SNAP, SG_GATHER, SG_CTL, SG_COST, SG_POST, SG_OWN, SG_SENDS, SG_MASTER, SG_WAIT, SG_REST, SG_TAIL, SG_MORPH, SG_OPEN, SG_NS, SG_NSN, SG_EVTRK, SG_EVKEY, SG_EVMIDI, SG_EVCC, SG_EVCCN, SG_N };
typedef struct { uint32_t n[2], max[2][SG_N], sum[2][SG_N]; } tsg_t;
static tsg_t tsg TC_BSS;
static uint32_t tsg_last, tsg_blk, tsg_cur[SG_N];
static uint32_t tsg_h[4][SG_N];
#define TSG(k) do { uint32_t t_ = TC_TICKS(); tsg_cur[k] += t_ - tsg_last; tsg_last = t_; } while (0)
static void tsg_begin(void)
{
    uint32_t i;
    for (i = 0; i < SG_N; i++)
        tsg_cur[i] = 0;
    tsg_blk = tcr.blk;
    ns_ticks = ns_n = ns_mo = 0;
    memset(ev_t, 0, sizeof ev_t);
    tsg_last = TC_TICKS();
}
static void tsg_end(void)
{
    uint32_t i, b = tsg_blk ? 1u : 0u;
    TSG(SG_TAIL);
    tsg_cur[SG_NS] = ns_ticks, tsg_cur[SG_NSN] = ns_n * TC_TICKS_PER_US;
    memcpy(&tsg_cur[SG_EVTRK], ev_t, sizeof ev_t);
    for (i = 0; i < SG_N; i++) {
        tsg.sum[b][i] += tsg_cur[i];
        if (tsg_cur[i] > tsg.max[b][i])
            tsg.max[b][i] = tsg_cur[i];
    }
    tsg.n[b]++;
    if (tsg_blk < 4u)
        memcpy(tsg_h[tsg_blk], tsg_cur, sizeof tsg_cur);
}
#define TSG_BEGIN() tsg_begin()
#define TSG_END() tsg_end()
static void tcm_clear(void)
{
    uint32_t b0 = tcs.blocks - 1u;
    memset(&tcm, 0, sizeof tcm);
    memset(&tsg, 0, sizeof tsg);
    memset(&vsm, 0, sizeof vsm);
    tcm.b0 = b0;
    tcr.fl_n = 0, tcr.fl_cur = tcr.fl_prev = 0;
}
#endif

#if DUELL_LOADREAD && !TC_MEAS
enum { SG_EV, SG_SNAP, SG_GATHER, SG_CTL, SG_COST, SG_POST, SG_OWN, SG_SENDS, SG_MASTER, SG_WAIT, SG_REST, SG_TAIL, SG_MORPH, SG_OPEN, SG_N };
static uint32_t tsg_last, lrt_i;
static int16_t scope_buf[512] __attribute__((aligned(4)));
#define tsg_cur ((uint32_t *)(void *)&scope_buf[256])
static uint32_t lrt_c1, lrt_c1s, lrt_p, lrt_nl;
static uint8_t lrt_go;
#define TSG(k) do { uint32_t t_ = TC_TICKS(); tsg_cur[k] += t_ - tsg_last; tsg_last = t_; } while (0)
#define TSG_BEGIN() (tsg_last = TC_TICKS())
#define TSG_END() TSG(SG_TAIL)
static void lrt_half(uint32_t us, uint32_t late)
{
    uint8_t *r = (uint8_t *)scope_buf + (lrt_i & 31u) * 16u;
    uint32_t i, x;
    if (lrt_go != 255u) {
        for (i = 0; i < SG_N; i++) {
            x = tsg_cur[i] / (16u * TC_TICKS_PER_US);
            r[i] = (uint8_t)(x > 255u ? 255u : x);
        }
        x = lrt_c1 / (16u * TC_TICKS_PER_US);
        r[SG_COST] = (uint8_t)(x > 255u ? 255u : x);
        x = lrt_c1s / (16u * TC_TICKS_PER_US);
        r[SG_POST] = (uint8_t)(x > 255u ? 255u : x);
        r[SG_REST] = (uint8_t)lrt_nl;
        r[14] = (uint8_t)(us / 16u > 255u ? 255u : us / 16u);
        r[15] = (uint8_t)(tcr.bias / 64 + 128);
        lrt_i++;
        if (!lrt_go && late)
            lrt_go = 8u;
        else if (lrt_go && --lrt_go == 1u)
            lrt_go = 255u;
    }
    for (i = 0; i < SG_N; i++)
        tsg_cur[i] = 0;
    lrt_c1 = lrt_c1s = 0;
}
#elif !TC_MEAS
#define TSG(k) ((void)0)
#define TSG_BEGIN() ((void)0)
#define TSG_END() ((void)0)
#endif

#ifndef TC_CTX_SECT
#define TC_CTX_SECT
#endif
typedef struct { blockstate_t bs; } __attribute__((aligned(64))) tc_ctx_t;
static tc_ctx_t tc_ctx TC_CTX_SECT;

static uint32_t tc_ctx_hash(const blockstate_t *bs)
{
    const uint32_t *w = (const uint32_t *)bs;
    uint32_t i, h = 0x811C9DC5u;
    for (i = 0; i < sizeof *bs / 4u; i++)
        h = (h ^ w[i]) * 0x01000193u;
    return (h ^ h >> 16) & 0xFFFFu;
}

static void tc_job_refuse(void)
{
    TC_ST(&tc_mb.bad_job, TC_LD(&tc_mb.job));
    TC_SYNC();
    TC_ST(&tc_mb.bad, TC_LD(&tc_mb.bad) + 1u);
}

typedef struct {
    mixpart_t m[NLIVE];
    vpass_t vp[NLIVE];
    uint32_t sel[NLIVE];
    uint32_t n;
    int32_t *out;
    int32_t mg;
    int perf;
    uint8_t mo[NLIVE];
} __attribute__((aligned(64))) tc_blk_t;
static tc_blk_t tc_blk TC_CTX_SECT;
static int32_t tc_outc1[2 * CTL] TC_CTX_SECT;
static part_scr_c1_t pscr_c1b TC_CTX_SECT;
_Static_assert(sizeof(tc_blk_t) % 4u == 0, "twocore_run.c: the record is hashed in whole words");
_Static_assert(sizeof(vmod_t) % 4u == 0, "twocore_run.c: vmod_t is hashed in whole words");
_Static_assert(NVOICE <= 16u, "twocore_run.c: a set is 16 bits of ranks");
_Static_assert(VR_RECS >= NVOICE && VR_RECS <= 2 * NVOICE, "twocore_run.c: the hash covers the VR_RECS records");

static uint32_t tc_blk_hash(const blockstate_t *bs)
{
    const uint32_t *w = (const uint32_t *)bs;
    uint32_t i, p, r, h = 0x811C9DC5u;
    for (i = 0; i < sizeof *bs / 4u; i++)
        h = (h ^ w[i]) * 0x01000193u;
    w = (const uint32_t *)&tc_blk;
    for (i = 0; i < sizeof tc_blk / 4u; i++)
        h = (h ^ w[i]) * 0x01000193u;
    for (p = 0; p < NLIVE; p++) {
        const vpass_t *vp = &tc_blk.vp[p];
        for (r = 0; r < vp->nl && r < NVOICE && vp->r0 + r < VR_RECS; r++)
            if ((tc_blk.sel[p] >> r) & 1u) {
                w = (const uint32_t *)&vr_m[vp->r0 + r];
                for (i = 0; i < sizeof(vmod_t) / 4u; i++)
                    h = (h ^ w[i]) * 0x01000193u;
            }
    }
    return (h ^ h >> 16) & 0xFFFFu;
}

static void tc_set_run(const vpass_t *vp, uint32_t sel, part_scr_c1_t *c1)
{
    vrctx_t rc = vp->rc;
    uint32_t k;
    rc.out = c1->buf, rc.sbuf = c1->sbuf;
    for (k = 0; k < CTL; k++)
        c1->buf[k] = c1->sbuf[k] = 0;
    vs_render_set_c1(&rc, vp->rl, vp->nl, sel, vr_m + vp->r0);
}

#define TCR_BOTH() (tc_blk.vp[0].nl && tc_blk.vp[1].nl)
static void tc_job_run(uint32_t arg, uint32_t j)
{
    uint32_t n = arg & 0xFFFFu, p;
    if (tc_ctx_hash(&tc_ctx.bs) != arg >> 16 || n != CTL || tc_blk.n != CTL) {
        tc_job_refuse();
        return;
    }
    mix_globals(tc_outc1, CTL, tc_blk.perf, tc_blk.mg);
    TC_SYNC();
    TC_ST(&tc_mb.gdone, j);
    while (TC_LD(&tc_mb.deal) != j)
        ;
    TC_SYNC();
    if (TC_LD(&tc_mb.dealchk) != TC_CHECK(j, tc_blk_hash(&tc_ctx.bs))) {
        tc_job_refuse();
        return;
    }
    for (p = NLIVE; p--;) {
        if (tc_blk.sel[p])
            tc_set_run(&tc_blk.vp[p], tc_blk.sel[p], p ? &pscr_c1b : &pscr_c1);
        if (p) {
            TC_SYNC();
            TC_ST(&tc_mb.c1v, j);
        }
    }
    TC_ST(&tc_mb.trdy, TC_TICKS());
    while (!(TC_LD(&tc_mb.c0v) & 1u))
        ;
    TC_SYNC();
    if (tc_blk.sel[0])
        vs_merge(tc_blk.vp[0].rc.out, tc_blk.vp[0].rc.sbuf, tc_blk.vp[0].rc.spread_on, &pscr_c1);
    part_stages(&tc_blk.m[0], &tc_blk.vp[0]);
}
static void tcr_stage2(void)
{
    const vpass_t *vp = &tc_blk.vp[1];
    TC_SYNC();
    if (tc_blk.sel[1])
        vs_merge(vp->rc.out, vp->rc.sbuf, vp->rc.spread_on, &pscr_c1b);
    part_stages(&tc_blk.m[1], vp);
}

static uint32_t tcr_active(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active != 0;
    return n;
}
#define TCR_TRUE(x) (((x) * 100u + BUDGET_DL_MARGIN - 1u) / BUDGET_DL_MARGIN)
static void tcr_costs(void)
{
    if (tcr.blk == 0 || !tcr.cost_ok) {
        if (bd_dl_ok) {
            const bd_dl_t *d = &bd_dl_buf[bd_dl_i];
            tcr.c1f = d->c1f, tcr.c1v = d->c1v, tcr.c2f = d->c2f, tcr.c2v = d->c2v, tcr.g = d->g;
        } else {
            part_dl(&trk[0], &tcr.c1f, &tcr.c1v);
            part_dl(&trk[1], &tcr.c2f, &tcr.c2v);
            tcr.g = global_cost_dl();
        }
        tcr.two = (uint8_t)bd_two_now();
        tcr.t1f = TCR_TRUE(tcr.c1f), tcr.t1v = TCR_TRUE(tcr.c1v), tcr.t2f = TCR_TRUE(tcr.c2f), tcr.t2v = TCR_TRUE(tcr.c2v), tcr.tg = TCR_TRUE(tcr.g);
        tcr.cost_ok = 1;
    }
}
static void tcr_deal(void)
{
    uint32_t p, r, f0 = tcr.c2f, f1 = tcr.g + tcr.c1f, f0t = tcr.t2f, f1t = tcr.tg + tcr.t1f;
    int32_t v0 = 0, v1 = tcr.bias;
    for (p = 0; p < NLIVE; p++) {
        const uint32_t cv = p ? tcr.c2v : tcr.c1v, cvt = p ? tcr.t2v : tcr.t1v;
        tc_blk.sel[p] = 0;
        for (r = 0; r < tc_blk.vp[p].nl; r++)
            if (v1 <= v0)
                tc_blk.sel[p] |= 1u << r, v1 += (int32_t)cv, f1 += cv, f1t += cvt;
            else
                v0 += (int32_t)cv, f0 += cv, f0t += cvt;
    }
    tcr.own0 = v0 != 0;
    tcr.f0 = f0, tcr.f1 = f1, tcr.f0t = f0t, tcr.f1t = f1t;
}
#define TCR_BIAS_LIM 5000
#define TCR_BIAS_STEP 1500
#define TCR_BIAS_AIM 0
static void tcr_bias(int32_t d, uint32_t last)
{
    int32_t s, b;
    const uint32_t c = tcr.c1v && (!tcr.c2v || tcr.c1v < tcr.c2v) ? tcr.c1v : tcr.c2v;
    d += TCR_BIAS_AIM;
    d = d < -(int32_t)TCR_BLOCK_TICKS ? -(int32_t)TCR_BLOCK_TICKS : d > (int32_t)TCR_BLOCK_TICKS ? (int32_t)TCR_BLOCK_TICKS : d;
    s = d * 5000 / (int32_t)TCR_BLOCK_TICKS;
    if ((uint32_t)(s < 0 ? -s : s) * 8u <= c * (!last ? 3u : s > 0 ? 2u : 7u) || !(s > 0 ? tc_blk.sel[0] | tc_blk.sel[1] : tcr.own0))
        return;
    s = s < -TCR_BIAS_STEP ? -TCR_BIAS_STEP : s > TCR_BIAS_STEP ? TCR_BIAS_STEP : s;
    b = tcr.bias + s;
    tcr.bias = b < -TCR_BIAS_LIM ? -TCR_BIAS_LIM : b > TCR_BIAS_LIM ? TCR_BIAS_LIM : b;
}
static uint32_t tcr_deadline(uint32_t now, int *nofit)
{
    const uint32_t left = TCR_BLOCKS - 1u - tcr.blk;
    uint32_t later = left * (tcr.two ? tcr.f0 : tcr.f0 + tcr.f1), need, dl, cap;
    if (later > TCR_NEED_MAX)
        later = TCR_NEED_MAX;
    need = tcr.f1 + tcr.c2f + later;
    if (need > TCR_NEED_MAX)
        need = TCR_NEED_MAX;
    cap = tcr.t0 + TCR_HALF_TICKS - need * TCR_BLOCK_TICKS / 10000u;
    dl = cap - TCR_SLACK_NOW;
    {
        uint32_t rt = left * (tcr.two ? tcr.f0t : tcr.f0t + tcr.f1t);
        int32_t lo, lt;
        rt = rt > TCR_NEED_MAX ? TCR_NEED_MAX : rt;
        const int32_t s2 = (int32_t)(tcr.t2f * TCR_BLOCK_TICKS / 10000u);
        lo = (int32_t)TCR_HALF_TICKS - s2 - (int32_t)(later * TCR_BLOCK_TICKS / 10000u);
        lt = (int32_t)TCR_HALF_TICKS - s2 - (int32_t)(rt * TCR_BLOCK_TICKS / 10000u) - (int32_t)TCR_SLACK_NOW;
        lo = lt > lo ? lt : lo;
        lo = lo < (int32_t)TCR_HALF_TICKS ? lo : (int32_t)TCR_HALF_TICKS;
        tcr.lim = tcr.t0 + (uint32_t)lo;
        rt = tcr.h0 + TCR_HALF_TICKS + tcr.blk * TCR_BLOCK_TICKS - TCR_SLACK_NOW - (uint32_t)s2;
        if ((int32_t)(rt - tcr.lim) > 0)
            tcr.lim = rt;
    }
    *nofit = 0;
#if TC_MEAS
    tcr.cap = cap;
    if (TCR_FLOOR_NOW) {
        uint32_t rm = tcr.fl_cur > tcr.fl_prev ? tcr.fl_cur : tcr.fl_prev;
        if (rm && (int32_t)(dl - now) > 0) {
            uint32_t tgt = now + rm + TCR_SLACK_NOW;
            if ((int32_t)(now + rm - cap) > 0)
                *nofit = 1;
            else if ((int32_t)(tgt - dl) > 0)
                dl = (int32_t)(tgt - cap) > 0 ? cap : tgt;
        }
    }
#else
    (void)now;
#endif
    return dl;
}

static uint32_t tcr_deadline_true(uint32_t now, uint32_t dl)
{
    uint32_t need = tcr.f1t + (TCR_BLOCKS - 1u - tcr.blk) * tcr.f0t, cap, dt;
    if (need > TCR_NEED_MAX)
        need = TCR_NEED_MAX;
    cap = tcr.t0 + TCR_HALF_TICKS - need * TCR_BLOCK_TICKS / 10000u;
    dt = cap - TCR_SLACK_NOW;
#if TC_MEAS
    if (TCR_FLOOR_NOW) {
        uint32_t rm = tcr.fl_cur > tcr.fl_prev ? tcr.fl_cur : tcr.fl_prev;
        if (rm) {
            if ((int32_t)(now + rm - cap) > 0)
                return dl;
            if ((int32_t)(now + rm + TCR_SLACK_NOW - dt) > 0)
                dt = (int32_t)(now + rm + TCR_SLACK_NOW - cap) > 0 ? cap : now + rm + TCR_SLACK_NOW;
        }
    }
#endif
    if ((int32_t)(dt - now) > 0 && (int32_t)(dt - tcr.lim) < 0)
        return dt;
    return dl;
}
static uint32_t tcr_post_deadline(uint32_t now, int *nofit)
{
    uint32_t dl = tcr_deadline(now, nofit);
    if (tcr.two && (int32_t)(dl - now) <= 0 && !*nofit)
        dl = tcr_deadline_true(now, dl);
    return dl;
}

static void tc_half_begin(uint32_t t0)
{
    tcr.h0 = tcr.over ? tcr.h0 + TCR_HALF_TICKS : t0;
    tcr.over = 0;
    tcr.t0 = t0;
    tcr.t0_ok = 1;
    tcr.blk = 0;
#if TC_MEAS
    tcm_half();
#endif
}

static uint8_t tc_say;
static uint8_t tc_boot_looked;
static void tc_trim_poll(void)
{
    uint8_t on = tcr.paused || tc.failed;
    if (on && !tcr.trim_on) {
        tcr.trim = 3u;
        tc_say = 1;
    }
    tcr.trim_on = on;
    if (!tc_boot_looked) {
        tc_boot_looked = 1;
        if (TC_AUTO_ARM && !tc.up && !tc.failed)
            tc_say = 1;
    }
}

enum { TCR_PW_FAULT, TCR_PW_RUN, TCR_PW_WIN, TCR_PW_LATE };
static void tcr_pause(uint32_t now, uint32_t why)
{
    if (!tcr.paused) {
        tcr.paused = 1;
        tcr.bias = 0;
        tcr.pause_t = now;
        tcs.pauses++;
        if (why == TCR_PW_FAULT)
            tcs.pause_fault++;
        else if (why == TCR_PW_RUN)
            tcs.pause_run++;
        else if (why == TCR_PW_WIN)
            tcs.pause_win++;
        else
            tcs.pause_late++;
    }
}

static void tcr_vlate_done(uint32_t now)
{
    uint32_t k = TCR_VWINK_NOW, win = 0;
    if (k > TCR_VWIN_MAX)
        k = TCR_VWIN_MAX;
    if (k) {
        if (tcr.vw_n && (uint32_t)(now - tcr.vw_t[(tcr.vw_i - 1u) % TCR_VWIN_MAX]) > TCR_VWINT_NOW)
            tcr.vw_n = 0;
        tcr.vw_t[tcr.vw_i % TCR_VWIN_MAX] = now;
        tcr.vw_i = (uint8_t)((tcr.vw_i + 1u) % TCR_VWIN_MAX);
        if (tcr.vw_n < TCR_VWIN_MAX)
            tcr.vw_n++;
        win = tcr.vw_n >= k && (uint32_t)(now - tcr.vw_t[(tcr.vw_i - k) % TCR_VWIN_MAX]) <= TCR_VWINT_NOW;
    }
    if (TCR_VLATE_NOW && ++tcr.vlate_run >= TCR_VLATE_NOW)
        tcr_pause(now, TCR_PW_RUN);
    else if (win)
        tcr_pause(now, TCR_PW_WIN);
    else
        tcs.vlate_ok++;
}

static void tcr_close(uint32_t dead)
{
    uint32_t p;
    for (p = 0; p < NLIVE; p++) {
        if (dead) {
            knob_close(&trk[p]);
            if (MODW(&trk[p]).on)
                mod_end(&trk[p]);
            pacc_on[p] = 0;
        }
        if (tc_blk.mo[p])
            morph_end(&trk[p]);
        tc_blk.mo[p] = 0;
    }
}

static void tcr_settle(void)
{
    if (!tcr.open)
        return;
    if (!tc.up) {
        uint32_t a = tc_answer(tcr.open);
        if (a == TCA_CLAIMED || a == TCA_BAD)
            tcr.fade = 1;
    } else if (!tc_closed()) {
        return;
    } else {
#if TC_MEAS
        tcm_collect(tcr.open);
#endif
    }
    tcr.open = 0;
    tcr_close(1);
}

static void tcr_begin(void)
{
    uint32_t now = TC_TICKS();
    tcs.blocks++;
    tcr.job = 0;
#if TC_MEAS
    if (tcm.clr)
        tcm_clear();
#endif
    if (!tcr.t0_ok) {
        tcr.t0 = tcr.h0 = now;
        tcr.t0_ok = 1;
    }
#if TC_MEAS
    if (++tcr.fl_n >= TCR_FLOOR_BLOCKS)
        tcr.fl_n = 0, tcr.fl_prev = tcr.fl_cur, tcr.fl_cur = 0;
#endif
    tcr_settle();
    {
        uint8_t one = (uint8_t)(!tc.up || tc.park || tcr.paused TCR_OR_NOCORE1);
        if (one && !bd_one_now)
            tcr.trim = 3u;
        bd_one_now = one;
    }
    if (tcr.paused && (int32_t)(now - tcr.pause_t - TCR_CALM_NOW) >= 0) {
        tcr.paused = 0;
        tcr.late_run = tcr.vlate_run = 0;
        tcr.vw_n = 0;
        tcs.resumes++;
    }
}

static void tcr_post(const blockstate_t *bs, int32_t *out, int perf, int32_t mg)
{
    tcr.out = out, tcr.perf = perf, tcr.mg = mg;
    tcr.skip = 0;
    tcr.ph = 0;
    tcr.pj = 0;
    if (tcr.open) {
        tcs.wait++;
        tcs.silent++;
        tcr.skip = 1;
        return;
    }
    tc_ctx.bs = *bs;
    tc_blk.n = CTL;
    tc_blk.out = out;
    tc_blk.perf = perf;
    tc_blk.mg = mg;
    if (!tc.up || tc.park || tcr.paused TCR_OR_NOCORE1) {
#if TC_MEAS
        tcr.own_why = !tc.up || TCR_NOCORE1_NOW ? TCM_OWN_DOWN : tc.park ? TCM_OWN_PARK : TCM_OWN_PAUSE;
#endif
        return;
    }
#if TC_MEAS
    if (TCR_FLOOR_NOW) {
        uint32_t rm = tcr.fl_cur > tcr.fl_prev ? tcr.fl_cur : tcr.fl_prev, left = TCR_BLOCKS - 1u - tcr.blk, need, cap;
        need = tcr.f1 + left * (tcr.two ? tcr.f0 : tcr.f0 + tcr.f1);
        need = need > TCR_NEED_MAX ? TCR_NEED_MAX : need;
        cap = tcr.t0 + TCR_HALF_TICKS - need * TCR_BLOCK_TICKS / 10000u;
        if (rm && (int32_t)(TC_TICKS() + rm - cap) > 0) {
            tcr.own_why = TCM_OWN_FL;
            return;
        }
    }
#endif
    tcr.c0v = 0;
    TC_ST(&tc_mb.c0v, 0u);
#if TC_MEAS
    tcj.t_post = TC_TICKS();
    tcj.blk = tcr.blk;
    tcj.t0 = tcr.t0;
    tcj.at = tcs.blocks;
    tcj.vl = 0;
    tcm.posted++;
#endif
    tcr.job = tc_post(CTL | (uint32_t)tc_ctx_hash(&tc_ctx.bs) << 16);
    tcr.open = tcr.job;
    tcr.pj = tcr.job;
    tcs.sh_posts++;
}
static void tcr_deal_word(void)
{
    uint32_t now, dl, p, j = tcr.pj;
    int nofit;
    for (p = 0; p < NLIVE; p++)
        tc_blk.sel[p] = 0;
    if (!j)
        return;
    now = TC_TICKS();
    tcr_costs();
    TSG(SG_COST);
    tcr_deal();
#if TC_MEAS
    tcj.a1 = tcr_active(&trk[0]);
    tcj.a2 = tcr_active(&trk[1]);
#endif
    dl = tcr_post_deadline(now, &nofit);
    tcr.nott = 0;
    if (tcr.two && ((int32_t)(dl - now) <= 0 || nofit)) {
        tcr.nott = 1;
        dl = tcr.lim;
        nofit = 0;
    }
    if ((int32_t)(dl - now) <= 0 || nofit) {
        for (p = 0; p < NLIVE; p++)
            tc_blk.sel[p] = 0;
    }
    tcr.dl = dl;
    TC_ST(&tc_mb.dealchk, TC_CHECK(j, tc_blk_hash(&tc_ctx.bs)));
    TC_SYNC();
    TC_ST(&tc_mb.deal, j);
    TC_SYNC();
}

static uint32_t tcr_join(uint32_t j)
{
    uint32_t a, lim = tcr.lim, t1;
    int vl = 0, noans = 0;
    tcr.job = 0;
    while ((a = tc_answer(j)) == TCA_NONE || a == TCA_CLAIMED)
        if ((int32_t)(TC_TICKS() - tcr.dl) >= 0)
            break;
    if (a == TCA_NONE || a == TCA_CLAIMED) {
        tc_take(j);
        t1 = TC_TICKS() + TCR_ANSWER_TICKS;
        if ((int32_t)(t1 - lim) > 0)
            t1 = lim;
        while ((a = tc_answer(j)) == TCA_NONE && (int32_t)(TC_TICKS() - t1) < 0)
            ;
        if (a == TCA_YIELD) {
            tcs.late++;
            tcs.sh_late++;
            tcr.open = 0;
            tcr.vlate_run = 0;
            return 1u;
        }
        if (a == TCA_CLAIMED || a == TCA_NONE) {
            if (a == TCA_NONE)
                tcs.noanswer++, noans = 1;
            while ((a = tc_answer(j)) == TCA_CLAIMED || a == TCA_NONE)
                if ((int32_t)(TC_TICKS() - lim) >= 0)
                    break;
            vl = 1;
            tcs.vlate++;
#if TC_MEAS
            tcj.vl = 1;
#endif
            tcr.late_run = 0;
            if (a == TCA_YIELD) {
                tcr_pause(TC_TICKS(), TCR_PW_FAULT);
                tcr.open = 0;
                return 1u;
            }
            if (a == TCA_CLAIMED || a == TCA_NONE) {
                if (a == TCA_NONE)
                    tcr_pause(TC_TICKS(), TCR_PW_FAULT);
                tcs.silent++;
                tcs.sh_freeze++;
                return 2u;
            }
            if (noans || a != TCA_DONE || TC_LD(&tc_mb.bad))
                tcr_pause(TC_TICKS(), TCR_PW_FAULT);
            else
                tcr_vlate_done(TC_TICKS());
        }
    }
    if (a == TCA_DONE && !TC_LD(&tc_mb.bad)) {
        if (!vl) {
            tcs.in_time++;
            tcr.late_run = tcr.vlate_run = 0;
        }
        tcs.sh_done++;
#if TC_MEAS
        tcm_collect(j);
#endif
        tcr.open = 0;
        return 0;
    }
    if (vl)
        tcs.vlate--;
    {
        const int ran = !(a == TCA_REFUSED || (a == TCA_DONE && TC_LD(&tc_mb.bad_job) == j));
        tc_fail(a == TCA_BAD ? TCR_BADWORD : TCR_BADJOB);
        tcs.refused++;
        tcs.sh_fault++;
        tcr.open = 0;
        if (!ran)
            return 1u;
        tcr.fade = 1;
        return 2u;
    }
}

static void tcr_parts_a(const blockstate_t *bs, uint32_t n)
{
    uint32_t p, i, nrec = 0, j = tcr.pj;
    (void)bs;
    if (tcr.skip)
        return;
    for (p = 0; p < NLIVE; p++) {
        track_t *t = &trk[p];
        if (tcr.fade)
            for (i = 0; i < NVOICE; i++)
                if (t->v[i].active && t->v[i].stage != 4u)
                    voice_kill(&t->v[i]);
        if ((tcr.trim >> p) & 1u) {
            tcr.trim &= (uint8_t)~(1u << p);
            tcs.trims += voice_trim_now(t);
        }
    }
    tcr.fade = 0;
#if TC_MEAS
    tcr.vm_t[0] = TC_TICKS();
#endif
    for (p = 0; p < NLIVE; p++) {
        tc_blk.mo[p] = (uint8_t)(morph_begin(&trk[p], 1) != 0);
        TSG(SG_MORPH);
        part_open(&tc_blk.m[p], &trk[p], n, &tc_ctx.bs);
        TSG(SG_OPEN);
        track_ctl(&trk[p], tc_blk.m[p].b, &tc_blk.vp[p], &nrec);
    }
#if TC_MEAS
    tcr.vm_t[1] = TC_TICKS();
#endif
    TSG(SG_CTL);
    tcr_deal_word();
    TSG(SG_POST);
#if DUELL_LOADREAD && !TC_MEAS
        lrt_p = tsg_last;
#endif
    for (p = 0; p < NLIVE; p++) {
        const vpass_t *vp = &tc_blk.vp[p];
        vs_render_set(&vp->rc, vp->rl, vp->nl, ~tc_blk.sel[p] & ((1u << vp->nl) - 1u), vr_m + vp->r0);
        if (j) {
            TC_SYNC();
            tcr.c0v |= (uint8_t)(1u << p);
            TC_ST(&tc_mb.c0v, tcr.c0v);
        }
    }
    tcr.t0r = TC_TICKS();
#if TC_MEAS
    tcr.vm_t[2] = TC_TICKS();
#endif
    TSG(SG_OWN);
    tcr.pj = j;
    tcr.ph = 1;
}
static uint32_t tcr_late(void)
{
    const int32_t l = (int32_t)(TC_TICKS() - tcr.h0 - tcr.blk * TCR_BLOCK_TICKS);
    return l > (int32_t)(TCR_BLOCK_TICKS / 2u) ? 2u : 1u;
}
static void tcr_globals_c0(void)
{
    mix_globals(tcr.out, CTL, tcr.perf, tcr.mg);
    TSG(SG_SENDS);
}
static uint32_t tcr_c1_in_globals(uint32_t j)
{
    uint32_t a;
    if (!j || !tc.up || TC_LD(&tc_mb.gdone) == j)
        return 0;
    a = tc_answer(j);
    return a == TCA_CLAIMED;
}
static void tcr_out_copy(void)
{
    memcpy(tcr.out, tc_outc1, sizeof tc_outc1);
}
static void tcr_out_zero(void)
{
    memset(tcr.out, 0, sizeof tc_outc1);
}
static void tcr_parts_b(void)
{
    uint32_t p, j = tcr.pj, w, gd;
    if (!tcr.ph) {
        if (tcr.skip) {
            if (tcr_c1_in_globals(tcr.open))
                tcr_out_zero();
            else
                tcr_globals_c0();
        }
    } else {
#if TC_MEAS
        const uint32_t vm_t3 = TC_TICKS();
#endif
        uint32_t st2 = 0, a, e0 = 0;
        int32_t cw = 0;
        if (j) {
            while (!(st2 = TC_LD(&tc_mb.c1v) == j) && ((a = tc_answer(j)) == TCA_NONE || a == TCA_CLAIMED) && (int32_t)(TC_TICKS() - tcr.dl) < 0)
                ;
            cw = (int32_t)(TC_TICKS() - tcr.t0r);
            TSG(SG_SENDS);
            if (st2) {
                tcr_stage2();
                e0 = TC_TICKS();
            }
            TSG(SG_MASTER);
        }
        w = j ? tcr_join(j) : 1u;
        if (w == 0u && !st2)
            tcr_stage2();
        if (j && w == 0u)
        {
            int32_t d = (int32_t)(TC_LD(&tc_mb.trdy) - tcr.t0r), e;
#if DUELL_LOADREAD
            lrt_c1 += TC_LD(&tc_mb.trdy) - lrt_p, lrt_c1s += TC_LD(&tc_mb.tend) - TC_LD(&tc_mb.trdy);
            lrt_nl = tc_blk.vp[0].nl | (uint32_t)tc_blk.vp[1].nl << 4;
#endif
            if (d > 0 && st2 && TCR_BOTH()) {
                e = (int32_t)(TC_LD(&tc_mb.tend) - e0);
                if (cw > e && cw > (int32_t)(TCR_BLOCK_TICKS / 32u))
                    e = cw;
                d = e < d ? e : d;
            }
            tcr_bias(d, st2 && TCR_BOTH() && (int32_t)(TC_LD(&tc_mb.tend) - e0) > (int32_t)(TCR_BLOCK_TICKS / 32u));
        }
        TSG(SG_WAIT);
        gd = j && TC_LD(&tc_mb.gdone) == j;
#if TC_MEAS
        if (j) {
            vsm.n++;
            VSM_ADD(0, tcr.vm_t[1] - tcr.vm_t[0]);
            VSM_ADD(1, tcr.vm_t[2] - tcr.vm_t[1]);
            VSM_ADD(2, TC_TICKS() - vm_t3);
        } else {
            tcm.own[tcr.own_why]++;
        }
#endif
        if (gd) {
            tcr_out_copy();
        } else if (w == 1u || !tcr_c1_in_globals(j)) {
            tcr_globals_c0();
        } else {
            tcr_out_zero();
        }
        if (w == 1u) {
            if (!j)
                tcs.own++;
            for (p = 0; p < NLIVE; p++) {
                const vpass_t *vp = &tc_blk.vp[p];
                if (tc_blk.sel[p]) {
                    tc_set_run(vp, tc_blk.sel[p], &pscr_c1);
                    vs_merge(vp->rc.out, vp->rc.sbuf, vp->rc.spread_on, &pscr_c1);
                }
                part_stages(&tc_blk.m[p], vp);
            }
        }
        if (w == 2u)
            tcr.skip = 1;
        if (w != 2u || !tcr.open)
            tcr_close(w == 2u);
    }
    if (tcr.blk < TCR_BLOCKS - 1u)
        tcr.blk++;
}
