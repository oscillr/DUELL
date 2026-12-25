/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
enum { PF_R8, PF_R16, PF_R32, PF_REV, PF_TAPE, PF_FRZ, PF_OUP, PF_ODN, PF_FLG, PF_PHS, PF_DRV, PF_PUMP, PF_ROLLA, PF_ROLLB,
       PF_M1, PF_M2, PF_N };
#define PF_KEYS 16u
#define PF_BIT(e) (1u << (e))
#define PF_ROLL (PF_BIT(PF_ROLLA) | PF_BIT(PF_ROLLB))
#define PF_MUTES (PF_BIT(PF_M1) | PF_BIT(PF_M2))
#define PF_WHITE 0x5AD5AD5u
#define PF_REPEAT 0x7u
#define PF_Q (PF_REPEAT | PF_BIT(PF_REV))
#define PF_HARM (PF_BIT(PF_OUP) | PF_BIT(PF_ODN))
#define PF_BUF (PF_REPEAT | PF_BIT(PF_REV) | PF_BIT(PF_TAPE) | PF_BIT(PF_FRZ) | PF_HARM)
#define PB_FRAMES 8192u
#define PB_MAX (2u * PB_FRAMES)
#define PB_TAPE 32000u
#define PB_FREC 4096u
#define PB_GRAIN 2048u
#define HB_MASK 4095u
#define HB_BASE 128u
#define HB_FB 164
#define PF_KILL 96
#define PF_FADE 32
#define PF_KOPEN 128
#define PF_ULO 20410
#define PF_ULR 51232
#define PF_UHR 52160
#ifndef PF_SH
#define PF_SH 10
#endif
#define PF_XMAX (1 << 18)
#define PF_KA 1984016189
#define PF_KB 821806413
#define FL_LEN 356u
#define FL_MIN 22u
#define FL_MAX 353u
#define FL_FB 16384
#define PH_FB 13107
#define DV_CLIP0 24000
#define DV_CLIP1 9000
#ifndef PERF_DRIVE_MODEL
#define PERF_DRIVE_MODEL 2
#endif
#define PU_TOP 622
#define PU_ATK 88u
enum { BM_NONE, BM_LOOP, BM_TAPE, BM_FRZ, BM_HARM };

static volatile uint8_t perf_keys;
static volatile uint32_t perf_fxb;
static volatile uint8_t perf_fx_hit;
static volatile uint32_t kb_perf;
static volatile uint32_t perf_held;
#define PF_BUDGET 16
#define PF_MASK_COST (PF_BUF | PF_BIT(PF_FLG) | PF_BIT(PF_PHS) | PF_BIT(PF_DRV) | PF_BIT(PF_PUMP))
static const uint8_t PF_W[PF_N] = {
    5, 5, 5, 5,
    5, 6, 8, 8,
    7, 8, 6, 3,
    0, 0, 0, 0,
};
static volatile uint32_t perf_rel;
static uint8_t perf_bw;
static volatile uint8_t perf_roll_n[2];
static volatile uint8_t perf_roll_amt[2] = {0xFFu, 0xFFu};
static volatile uint8_t perf_roll_down;
static volatile uint8_t perf_kill;
static volatile uint32_t perf_act;
static uint32_t perf_ord[PF_N], perf_seq;
static volatile uint8_t perf_beat;
static volatile int8_t perf_space, perf_filt;
static volatile int8_t perf_depth = 100;

static struct {
    uint32_t ph, P, split;
    uint32_t act, act0;
    uint8_t busy, sync, mute;
    uint8_t mode, src, next, rev;
    uint8_t state, odd, xrev;
    uint32_t len, wr, rp;
    uint32_t xrp, xlen, xn;
    uint32_t tv, dv, tpos;
    uint32_t gp[2], gs[2];
    uint32_t hph, hinc;
    int32_t hfb;
    int32_t w, tw, hl, hr;
    int32_t mg[NPART];
    int32_t fg, fk, fa, fkc;
    uint32_t fm;
    int32_t ka, kb;
    int32_t fc[6];
    int32_t fz[2][4];
    int32_t fw, pw;
    uint32_t fwp, fn;
    int32_t px[2][PH_ST], py[2][PH_ST], pfb[2];
    int32_t dw, dg;
    int32_t dhp[2], ddc[2];
    int32_t dlp[2];
    uint32_t dph;
    int32_t den, wen, dk;
    int32_t pdn;
    uint8_t pph, pbeat;
} pf = {.src = PF_N, .next = PF_N, .mg = {32768, 32768, 32768, 32768}};

static int16_t fl_buf[FL_LEN][2];

static const int32_t PF_G[81] = {
    191228, 208536, 227410, 247992, 270437, 294914, 321606, 350714, 382457, 417072, 454821, 495986, 540877, 589831, 643216, 701433, 764920, 834153,
    909652, 991985, 1081772, 1179685, 1286462, 1402905, 1529889, 1668370, 1819388, 1984079, 2163684, 2359552, 2573160, 2806116, 3060176, 3337255,
    3639444, 3969026, 4328492, 4720564, 5148213, 5614687, 6123535, 6678639, 7284244, 7945000, 8665997, 9452821, 10311597, 11249059, 12272616,
    13390432, 14611525, 15945874, 17404552, 18999885, 20745644, 22657273, 24752183, 27050104, 29573540, 32348341, 35404442, 38776831, 42506817,
    46643742, 51247289, 56390683, 62165184, 68686524, 76104364, 84616511, 94491006, 106101610, 119987295, 136957088, 158286533, 186115271, 224335710,
    280864772, 374692284, 565754023, 1195040938,
};

static int16_t pb_buf[PB_FRAMES][2] __attribute__((section(".pool")));

static const uint8_t PF_DEN[PF_REV + 1] = {2, 4, 8, 2};
static uint32_t perf_len(uint32_t e) { return e <= PF_REV ? beat_samples() / PF_DEN[e] : 0u; }
static uint32_t perf_avail(void)
{
    uint32_t e, m = ~0u, b = beat_samples();
    for (e = PF_R8; e <= PF_REV; e++)
        if (b > PB_MAX * PF_DEN[e])
            m &= ~PF_BIT(e);
    return m;
}

static uint32_t perf_pick(uint32_t a);
static inline int perf_newer(uint32_t a, uint32_t b) { return perf_ord[a] - perf_ord[b] < 0x80000000u; }

static uint32_t perf_cost(uint32_t set, uint32_t bufl)
{
    uint32_t e, c = 0, b = perf_pick(set);
    for (e = 0; e < PF_N; e++)
        if (((set & ~PF_BUF) >> e) & 1u)
            c += PF_W[e];
    if (b != PF_N && PF_W[b] > bufl)
        bufl = PF_W[b];
    return c + bufl;
}

static void perf_cap(uint32_t e)
{
    for (;;) {
        uint32_t set = perf_held & perf_avail(), v = PF_N, x, b = perf_pick(set);
        if (perf_cost(set, 0) <= PF_BUDGET)
            return;
        for (x = 0; x < PF_N; x++) {
            uint32_t y = (PF_BUF >> x) & 1u ? b : x;
            if (x == e || y == PF_N || !PF_W[y] || !((set >> x) & 1u) || ((PF_BUF >> e) & 1u && (PF_BUF >> x) & 1u))
                continue;
            if (v == PF_N || perf_newer(v, y))
                v = y;
        }
        if (v == PF_N)
            return;
        if ((PF_BUF >> v) & 1u) {
            perf_rel |= perf_held & PF_BUF;
            perf_held &= ~PF_BUF;
        } else {
            perf_rel |= PF_BIT(v);
            perf_held &= ~PF_BIT(v);
        }
    }
}

static void perf_press(uint32_t e, int down)
{
    if (e >= PF_N)
        return;
    if ((PF_ROLL >> e) & 1u) {
        if (down)
            perf_roll_n[e - PF_ROLLA]++;
        return;
    }
    if (down) {
        perf_held |= PF_BIT(e);
        perf_rel &= ~PF_BIT(e);
        perf_ord[e] = ++perf_seq;
        if (e == PF_PUMP)
            pf.pbeat = perf_beat;
        perf_cap(e);
    } else {
        perf_held &= ~PF_BIT(e);
        perf_rel &= ~PF_BIT(e);
    }
}

static void perf_start(void)
{
    pf.ph = 0;
    pf.sync = 1;
    perf_beat++;
}

static uint32_t perf_pick(uint32_t a)
{
    uint32_t e, best = PF_N;
    a &= PF_BUF;
    for (e = 0; e < PF_N; e++)
        if (((a >> e) & 1u) && (best == PF_N || perf_ord[e] - perf_ord[best] < 0x80000000u))
            best = e;
    return best;
}

static void perf_buf_start(uint32_t e)
{
    pf.src = (uint8_t)e;
    perf_bw = PF_W[e];
    pf.next = PF_N;
    pf.wr = pf.rp = 0;
    pf.odd = 0;
    pf.xn = 0;
    if (e == PF_TAPE) {
        uint32_t t = beat_samples();
        pf.mode = BM_TAPE;
        if (t > PB_TAPE)
            t = PB_TAPE;
        pf.tv = 65536;
        pf.dv = 65536u / t + 1u;
        pf.tpos = 0;
    } else if (e == PF_OUP || e == PF_ODN) {
        pf.mode = BM_HARM;
        pf.len = 0;
        pf.hph = 0;
        pf.hinc = e == PF_OUP ? 0u - (1u << 21) : 1u << 20;
        pf.hfb = 0;
    } else if (e == PF_FRZ) {
        pf.mode = BM_FRZ;
        pf.gp[0] = 0;
        pf.gp[1] = PB_GRAIN / 2u;
        pf.gs[0] = pf.gs[1] = 0;
    } else {
        pf.mode = BM_LOOP;
        pf.state = 0;
        pf.len = perf_len(e);
        pf.rev = e == PF_REV;
    }
}

static void perf_buf_select(uint32_t e)
{
    if (e == pf.src && pf.next == PF_N)
        return;
    if (e != PF_N && pf.mode == BM_LOOP && pf.state && e <= PF_REV && pf.src != PF_N &&
        perf_len(e) <= 2u * pf.wr) {
        pf.xrp = pf.rp;
        pf.xlen = pf.len;
        pf.xrev = pf.rev;
        pf.xn = SL_RAMP;
        pf.src = (uint8_t)e;
        pf.next = PF_N;
        pf.len = perf_len(e);
        pf.rev = e == PF_REV;
        pf.rp = 0;
        return;
    }
    if (pf.mode == BM_NONE || !pf.w) {
        if (e == PF_N) {
            pf.src = PF_N;
            pf.next = PF_N;
        } else {
            perf_buf_start(e);
        }
        return;
    }
    pf.src = PF_N;
    pf.next = (uint8_t)e;
}

static uint32_t perf_live(void)
{
    uint32_t l = pf.act & ~PF_BUF;
    if (pf.fw)
        l |= PF_BIT(PF_FLG);
    if (pf.pw)
        l |= PF_BIT(PF_PHS);
    if (pf.dw)
        l |= PF_BIT(PF_DRV);
    if (pf.pph || pf.pdn)
        l |= PF_BIT(PF_PUMP);
    return l;
}

static uint32_t perf_defer(uint32_t held)
{
    uint32_t live = perf_live(), bl = pf.mode != BM_NONE ? perf_bw : 0u;
    while (perf_cost((live | held) & PF_MASK_COST, bl) > PF_BUDGET) {
        uint32_t e, v = PF_N, b = perf_pick(held);
        for (e = 0; e < PF_N; e++) {
            uint32_t y = (PF_BUF >> e) & 1u ? b : e;
            if (y == PF_N || !PF_W[y] || !((held >> e) & 1u) || ((live >> e) & 1u) ||
                ((PF_BUF >> y) & 1u && pf.mode != BM_NONE && (pf.src == y || pf.next == y)))
                continue;
            if (v == PF_N || perf_newer(y, v))
                v = y;
        }
        if (v == PF_N)
            break;
        held &= (PF_BUF >> v) & 1u ? ~PF_BUF : ~PF_BIT(v);
    }
    return held;
}

static __attribute__((noinline)) int perf_begin(uint32_t n)
{
    uint32_t held = perf_defer((perf_kill ? 0u : perf_held) & perf_avail());
    uint32_t q, k, ph0, bnd;
    if (!held && !pf.busy && !perf_filt) {
        pf.ph += n;
        pf.sync = 0;
        perf_act = pf.act = pf.act0 = 0;
        pf.split = n;
        pf.mute = 0;
        for (k = 0; k < NSHOWN; k++)
            if (pf.mg[k] != 32768)
                pf.mute |= (uint8_t)(1u << k);
        return 0;
    }
    pf.P = beat_samples() >> 2;
    if (pf.sync) {
        pf.ph = 0;
        pf.sync = 0;
    }
    ph0 = pf.ph % pf.P;
    bnd = ph0 ? (pf.P - ph0 < n ? pf.P - ph0 : n) : 0u;
    pf.ph += n;
    pf.act &= held;
    pf.act |= held & ~PF_Q;
    pf.act0 = pf.act;
    q = held & PF_Q & ~pf.act;
    pf.split = n;
    if (q && (!song.playing || bnd < n)) {
        pf.split = song.playing ? bnd : 0u;
        pf.act |= q;
    }
    perf_act = pf.act;
    pf.mute = 0;
    for (k = 0; k < NSHOWN; k++)
        if (((held >> (PF_M1 + k)) & 1u) || pf.mg[k] != 32768)
            pf.mute |= (uint8_t)(1u << k);
    pf.busy = 1;
    return 1;
}
static inline int perf_idle(void) { return !perf_held && !pf.busy && !pf.mute && !perf_filt; }
static inline void perf_tick(uint32_t n)
{
    pf.ph += n;
    pf.sync = 0;
}

static __attribute__((noinline)) void perf_mute(uint32_t k, int32_t *b, uint32_t n, int32_t t)
{
    uint32_t i;
    int32_t g = pf.mg[k];
    for (i = 0; i < n; i++) {
        g += clamp(t - g, -SL_SLOPE, SL_SLOPE);
        b[i] = mulq16(b[i], (uint32_t)g << 1);
    }
    pf.mg[k] = g;
}
static __attribute__((noinline)) void perf_mute_sd(uint32_t k, int32_t *b, int32_t *sd, uint32_t n, int32_t t)
{
    uint32_t i;
    int32_t g = pf.mg[k];
    for (i = 0; i < n; i++) {
        g += clamp(t - g, -SL_SLOPE, SL_SLOPE);
        b[i] = mulq16(b[i], (uint32_t)g << 1);
        sd[i] = mulq16(sd[i], (uint32_t)g << 1);
    }
    pf.mg[k] = g;
}
static __attribute__((noinline)) void perf_mute_rest(uint32_t k, int32_t t)
{
    pf.mg[k] = t;
}

static inline void pb_put(uint32_t f, int32_t l, int32_t r)
{
    int16_t *p = &pb_buf[0][0] + 2u * (f & (PB_FRAMES - 1u));
    p[0] = (int16_t)clamp(l, -32768, 32767);
    p[1] = (int16_t)clamp(r, -32768, 32767);
}
static inline void pb_at(uint32_t s, uint32_t n, int32_t *l, int32_t *r)
{
    uint32_t f = s >> 1 < n ? s >> 1 : n - 1u;
    const int16_t *p = &pb_buf[0][0] + 2u * (f & (PB_FRAMES - 1u));
    const int16_t *q;
    if (s & 1u)
        q = f + 1u < n ? p + 2 : p;
    else
        q = f ? p - 2 : p;
    *l = (3 * p[0] + q[0]) >> 1;
    *r = (3 * p[1] + q[1]) >> 1;
}
static inline void pb_loop(uint32_t rp, uint32_t len, int rev, uint32_t n, int32_t *l, int32_t *r)
{
    uint32_t e = len - 1u - rp;
    pb_at(rev ? e : rp, n, l, r);
    if (rp < e)
        e = rp;
    if (e < (uint32_t)SL_RAMP) {
        *l = (*l * (int32_t)e) >> SL_RAMP_LOG2;
        *r = (*r * (int32_t)e) >> SL_RAMP_LOG2;
    }
}

static inline uint32_t pb_rec(uint32_t f, int32_t l, int32_t r)
{
    if (!pf.odd) {
        pf.hl = l;
        pf.hr = r;
        pf.odd = 1;
        return f;
    }
    pf.odd = 0;
    pb_put(f, (pf.hl + l) >> 2, (pf.hr + r) >> 2);
    return f + 1u;
}

static inline void perf_grain(uint32_t g, int32_t *yl, int32_t *yr)
{
    uint32_t p = pf.gp[g], tri = p < PB_GRAIN / 2u ? p : PB_GRAIN - p;
    int32_t a, b;
    if (!p)
        pf.gs[g] = ((rng() >> 16) * (pf.wr - PB_GRAIN / 2u + 1u)) >> 16;
    pb_at(2u * pf.gs[g] + p, pf.wr, &a, &b);
    *yl += a * (int32_t)tri;
    *yr += b * (int32_t)tri;
    pf.gp[g] = p + 1u < PB_GRAIN ? p + 1u : 0u;
}

static inline void hb_tap(uint32_t ph, int32_t *l, int32_t *r)
{
    uint32_t d = (HB_BASE << 16) + (ph >> 5), di = d >> 16;
    int32_t f = (int32_t)((d >> 1) & 0x7FFFu);
    const int16_t *p, *q;
    if (di + 1u > pf.len) {
        *l = *r = 0;
        return;
    }
    p = &pb_buf[0][0] + 2u * ((pf.wr - di) & HB_MASK);
    q = &pb_buf[0][0] + 2u * ((pf.wr - di - 1u) & HB_MASK);
    *l = p[0] + (((q[0] - p[0]) * f) >> 15);
    *r = p[1] + (((q[1] - p[1]) * f) >> 15);
}
static __attribute__((noinline)) void perf_harm(int32_t l, int32_t r, int32_t *yl, int32_t *yr)
{
    int32_t wa = (32768 - osc_sine(pf.hph + 0x40000000u)) >> 1, al, ar, bl, br, sl_, sr_;
    hb_tap(pf.hph, &al, &ar);
    hb_tap(pf.hph + 0x80000000u, &bl, &br);
    sl_ = (al * wa + bl * (32768 - wa)) >> 15;
    sr_ = (ar * wa + br * (32768 - wa)) >> 15;
    l >>= 1;
    r >>= 1;
    {
        int32_t xl = l, xr = r;
        if (pf.hfb) {
            xl += softclip(mulq15(sl_, pf.hfb));
            xr += softclip(mulq15(sr_, pf.hfb));
        }
        if (pf.len < (uint32_t)SL_RAMP) {
            xl = (xl * (int32_t)pf.len) >> SL_RAMP_LOG2;
            xr = (xr * (int32_t)pf.len) >> SL_RAMP_LOG2;
        }
        pb_put(pf.wr & HB_MASK, xl, xr);
    }
    pf.wr++;
    if (pf.len <= HB_MASK)
        pf.len++;
    pf.hph += pf.hinc;
    *yl = l + (l >> 3) + ((sl_ * 45875) >> 15);
    *yr = r + (r >> 3) + ((sr_ * 45875) >> 15);
}

static __attribute__((noinline)) void perf_buf_done(void)
{
    if (pf.next != PF_N)
        perf_buf_start(pf.next);
    else
        pf.mode = BM_NONE;
}

static inline int32_t perf_depth_q15(void) { return perf_depth >= 100 ? 32768 : perf_depth <= 0 ? 0 : perf_depth * 328; }

static inline void perf_buf(int32_t *pl, int32_t *pr)
{
    int32_t l = *pl, r = *pr, yl = 0, yr = 0, on = 0;
    if (pf.mode == BM_LOOP) {
        if (!pf.state) {
            pf.wr = pb_rec(pf.wr, l, r);
            if (++pf.rp >= pf.len) {
                pf.state = 1;
                pf.rp = 0;
            }
        } else {
            pb_loop(pf.rp, pf.len, pf.rev, pf.wr, &yl, &yr);
            if (pf.xn) {
                int32_t ol, orr, g = (int32_t)pf.xn;
                pb_loop(pf.xrp, pf.xlen, pf.xrev, pf.wr, &ol, &orr);
                yl += (ol * g) >> SL_RAMP_LOG2;
                yr += (orr * g) >> SL_RAMP_LOG2;
                pf.xn--;
                if (++pf.xrp >= pf.xlen)
                    pf.xrp = 0;
            }
            if (++pf.rp >= pf.len)
                pf.rp = 0;
            on = 1;
        }
    } else if (pf.mode == BM_TAPE) {
        pf.wr = pb_rec(pf.wr, l, r);
        if (pf.wr >= 2u) {
            uint32_t f = pf.tpos >> 16;
            int32_t fr = (int32_t)((pf.tpos >> 1) & 0x7FFFu), a, b, env;
            const int16_t *p = &pb_buf[0][0] + 2u * (f & (PB_FRAMES - 1u));
            const int16_t *s = &pb_buf[0][0] + 2u * ((f + 1u) & (PB_FRAMES - 1u));
            a = p[0];
            b = s[0];
            yl = (a + (((b - a) * fr) >> 15)) << 1;
            a = p[1];
            b = s[1];
            yr = (a + (((b - a) * fr) >> 15)) << 1;
            env = pf.tv >= 8192u ? 32768 : (int32_t)(pf.tv << 2);
            yl = mulq16(yl, (uint32_t)env << 1);
            yr = mulq16(yr, (uint32_t)env << 1);
            pf.tpos += pf.tv >> 1;
            pf.tv = pf.tv > pf.dv ? pf.tv - pf.dv : 0u;
            on = 1;
        }
    } else if (pf.mode == BM_FRZ) {
        if (pf.wr < PB_FREC)
            pf.wr = pb_rec(pf.wr, l, r);
        if (pf.wr >= PB_GRAIN / 2u) {
            perf_grain(0, &yl, &yr);
            perf_grain(1, &yl, &yr);
            yl >>= 10;
            yr >>= 10;
            on = 1;
        }
    } else if (pf.mode == BM_HARM) {
        perf_harm(l, r, &yl, &yr);
        on = 2;
    }
    pf.tw = on && pf.src != PF_N ? on == 2 ? 32768 : perf_depth_q15() : 0;
    pf.w += clamp(pf.tw - pf.w, -SL_SLOPE, SL_SLOPE);
    if (pf.w) {
        *pl = pf_mix(l, yl, pf.w);
        *pr = pf_mix(r, yr, pf.w);
    } else if (pf.src == PF_N) {
        perf_buf_done();
    }
}

static __attribute__((noinline)) void perf_switch(uint32_t a) { perf_buf_select(perf_pick(a)); }

#define PF_STEP v3 = x - z1;                                                                    \
                v1 = (int32_t)(((int64_t)a1 * z0 + (int64_t)a2 * v3 + (1 << 29)) >> 30);        \
                v2 = z1 + (int32_t)(((int64_t)a2 * z0 + (int64_t)a3 * v3 + (1 << 29)) >> 30);   \
                z0 = 2 * v1 - z0;                                                               \
                z1 = 2 * v2 - z1
#define PF_MOVE a1 += d1, a2 += d2, a3 += d3
#define PF_HP(k) (x - v2 - (int32_t)(((int64_t)(k) * v1) >> 30))
#define PF_IN(v) (clamp(v, -PF_XMAX, PF_XMAX) << PF_SH)
#define PF_OUT(v) (((v) + (1 << (PF_SH - 1))) >> PF_SH)
#define PF_LOOPS(IN, LP, HP)                                                                        \
    uint32_t i;                                                                                   \
    int32_t a1 = c[0], a2 = c[1], a3 = c[2], z0 = z[0], z1 = z[1], d1 = d[0], d2 = d[1], d3 = d[2], x, v1, v2, v3;   \
    if (hp && (d1 | d2 | d3))                                                                     \
        for (i = 0; i < n; i++) { x = IN(b[i]); PF_MOVE; PF_STEP; b[i] = HP; }                    \
    else if (hp)                                                                                  \
        for (i = 0; i < n; i++) { x = IN(b[i]); PF_STEP; b[i] = HP; }                             \
    else if (d1 | d2 | d3)                                                                        \
        for (i = 0; i < n; i++) { x = IN(b[i]); PF_MOVE; PF_STEP; b[i] = LP; }                    \
    else                                                                                          \
        for (i = 0; i < n; i++) { x = IN(b[i]); PF_STEP; b[i] = LP; }                             \
    z[0] = z0;                                                                                    \
    z[1] = z1
#define PF_ID(v) (v)
static void pf_a(int32_t *b, uint32_t n, const int32_t *c, const int32_t *d, int32_t *z, uint32_t hp) { PF_LOOPS(PF_IN, v2, PF_HP(PF_KA)); }
static void pf_b(int32_t *b, uint32_t n, const int32_t *c, const int32_t *d, int32_t *z, uint32_t hp) { PF_LOOPS(PF_ID, PF_OUT(v2), PF_OUT(PF_HP(PF_KB))); }
#undef PF_LOOPS
#undef PF_STEP
#undef PF_MOVE
#undef PF_HP
#undef PF_IN
#undef PF_OUT
#undef PF_ID
static void pf_stage_coefs(int32_t *c, int32_t g, int32_t k)
{
    int64_t den = (1ll << 30) + (((int64_t)g * (g + k)) >> 24), s = (int64_t)(0x80000000u / (uint32_t)(den >> 15)) << 14;
    c[0] = (int32_t)((s * ((2ll << 30) - ((den * s) >> 30))) >> 30);
    c[1] = (int32_t)(((int64_t)g * c[0]) >> 27);
    c[2] = (int32_t)(((int64_t)g * c[1]) >> 27);
}
static void pf_coefs(int32_t *c, int32_t k, uint32_t fm)
{
    int32_t u = fm ? (k * PF_UHR) >> 16 : PF_ULO - ((k * PF_ULR) >> 16), i = u >> 8;
    int32_t g = PF_G[i] + (int32_t)(((int64_t)(PF_G[i + 1] - PF_G[i]) * (u & 255)) >> 8);
    pf_stage_coefs(c, g, PF_KA >> 3);
    pf_stage_coefs(c + 3, g, PF_KB >> 3);
}
static void pf_chan(int32_t *b, uint32_t n, const int32_t *c0, const int32_t *c1, int32_t *z, uint32_t hp, uint32_t dc)
{
    uint32_t j;
    int32_t d[6] = {0, 0, 0, 0, 0, 0};
    if (dc)
        for (j = 0; j < 6u; j++)
            d[j] = n == CTL ? (c1[j] - c0[j]) >> CTL_LOG2 : (c1[j] - c0[j]) / (int32_t)n;
    pf_a(b, n, c0, d, z, hp);
    pf_b(b, n, c0 + 3, d + 3, z + 2, hp);
}
static void pf_fade(int32_t *x, const int32_t *f, uint32_t n, int32_t *fa, int32_t ta)
{
    uint32_t i;
    int32_t a = *fa;
    for (i = 0; i < n; i++) {
        a += clamp(ta - a, -PF_FADE, PF_FADE);
        x[i] = pf_mix(x[i], f[i], (((a * a) >> 15) * (49152 - a)) >> 14);
    }
    *fa = a;
}
static void pf_kill(int32_t *bl, int32_t *br, uint32_t n, int32_t kt)
{
    uint32_t i;
    int32_t d = kt - pf.kb, k = pf.ka << 8, st;
    pf.kb += d > -16 && d < 16 ? d : d >> 3;
    d = pf.kb - pf.ka;
    d = d > -16 && d < 16 ? d : d >> 3;
    st = (d << 8) / (int32_t)n;
    pf.ka += d;
    if (!k && !pf.ka)
        return;
    for (i = 0; i < n; i++) {
        k += st;
        bl[i] = pf_mix(bl[i], 0, k >> 8);
        br[i] = pf_mix(br[i], 0, k >> 8);
    }
}
static __attribute__((noinline)) void perf_filter(int32_t *bl, int32_t *br, uint32_t n)
{
    const int32_t pk = perf_filt;
    uint32_t wm = pk > 0 ? 1u : pk < 0 ? 0u : pf.fm;
    int32_t m = pk < 0 ? -pk : pk, kt = m > PF_KILL ? (m - PF_KILL) * (32768 / (100 - PF_KILL)) : 0;
    int32_t same, tk, ta, d, c[6], dc;
    if (!pf.fa && wm != pf.fm) {
        pf.fm = wm;
        pf.fk = pf.fg = 0;
    }
    same = pk && wm == pf.fm;
    tk = same ? (m < PF_KILL ? m : PF_KILL) << 8 : 0;
#define PF_GA 4
#define PF_GB 4
    d = tk - pf.fg;
    pf.fg += d > -32 && d < 32 ? d : d >> PF_GA;
    d = pf.fg - pf.fk;
    pf.fk += d > -32 && d < 32 ? d : d >> PF_GB;
    ta = same || pf.fk > PF_KOPEN ? 32768 : 0;
    if (!pf.fa && !ta) {
        pf_kill(bl, br, n, kt);
        return;
    }
    dc = !pf.fa || pf.fk != pf.fkc;
    if (dc) {
        pf_coefs(c, pf.fk, pf.fm);
        pf.fkc = pf.fk;
        if (!pf.fa)
            memcpy(pf.fc, c, sizeof c);
    } else {
        memcpy(c, pf.fc, sizeof c);
    }
    if (pf.fa == 32768 && ta == 32768) {
        pf_chan(bl, n, pf.fc, c, pf.fz[0], pf.fm, dc);
        pf_chan(br, n, pf.fc, c, pf.fz[1], pf.fm, dc);
    } else {
        int32_t f[CTL], fa = pf.fa;
        memcpy(f, bl, n * 4u);
        pf_chan(f, n, pf.fc, c, pf.fz[0], pf.fm, dc);
        pf_fade(bl, f, n, &fa, ta);
        memcpy(f, br, n * 4u);
        pf_chan(f, n, pf.fc, c, pf.fz[1], pf.fm, dc);
        pf_fade(br, f, n, &pf.fa, ta);
    }
    pf_kill(bl, br, n, kt);
    memcpy(pf.fc, c, sizeof c);
    if (!pf.fa) {
        memset(pf.fz, 0, sizeof pf.fz);
        pf.fk = pf.fg = 0;
    }
}

static uint32_t perf_lfo(uint32_t s, uint32_t n, uint32_t *inc)
{
    uint32_t per = s * pf.P;
    *inc = 0xFFFFFFFFu / per;
    return ((pf.ph - n) % per) * *inc;
}
static int32_t perf_mod_depth(void) { return (PF_HARM >> perf_pick(perf_act)) & 1u ? 32768 : perf_depth_q15(); }

static inline int32_t fl_side(uint32_t c, int32_t x, uint32_t q)
{
    uint32_t t = pf_tri(q), d = (FL_MIN << 16) + (FL_MAX - FL_MIN) * ((t * t) >> 16);
    int32_t r0 = (int32_t)pf.fwp - (int32_t)(d >> 16), r1, a, v, fr = (int32_t)((d >> 1) & 0x7FFFu);
    if (r0 < 0)
        r0 += (int32_t)FL_LEN;
    r1 = r0 ? r0 - 1 : (int32_t)FL_LEN - 1;
    a = fl_buf[r0][c];
    v = a + (((fl_buf[r1][c] - a) * fr) >> 15);
    fl_buf[pf.fwp][c] = (int16_t)clamp((x >> 1) + softclip(mulq15(v, FL_FB)), -32767, 32767);
    return pf_mix(x, mulq16((x >> 1) + v, 55706u), pf.fw);
}
static __attribute__((noinline)) void perf_flanger(int32_t *bl, int32_t *br, uint32_t n)
{
    uint32_t i, c, inc, q = perf_lfo(16u, n, &inc);
    int32_t tw = pf.act & PF_BIT(PF_FLG) ? perf_mod_depth() : 0, *const b[2] = {bl, br};
    if (!pf.fw && !(pf.act & PF_BIT(PF_FLG))) {
        pf.fn = 0;
        return;
    }
    if (!pf.fn)
        memset(fl_buf, 0, sizeof fl_buf);
    for (i = 0; i < n; i++, q += inc) {
        pf.fw += clamp((pf.fn > FL_MAX + 1u ? tw : 0) - pf.fw, -SL_SLOPE, SL_SLOPE);
        for (c = 0; c < 2u; c++)
            b[c][i] = fl_side(c, b[c][i], q - (c << 30));
        if (++pf.fwp >= FL_LEN)
            pf.fwp = 0;
        if (pf.fn <= FL_MAX + 1u)
            pf.fn++;
    }
}

static int32_t ph_coef(uint32_t q)
{
    uint32_t t = pf_tri(q), i = t >> 11;
    return PH_A[i] + (((PH_A[i + 1u] - PH_A[i]) * (int32_t)(t & 2047u)) >> 11);
}
static inline int32_t ph_side(uint32_t c, int32_t x, int32_t a)
{
    int32_t xs = clamp((x + 2) >> 2, -16383, 16383), u = xs + ((pf.pfb[c] * PH_FB + 16384) >> 15), y = u;
    uint32_t s;
    for (s = 0; s < PH_ST; s++) {
        y = clamp(pf.px[c][s] + ((a * (u - pf.py[c][s]) + 8192) >> 14), -65535, 65535);
        pf.px[c][s] = u;
        pf.py[c][s] = y;
        u = y;
    }
    pf.pfb[c] = clamp(y, -32767, 32767);
    u = xs + y;
    return pf_mix(x, u + mulq16(u, 52429u), pf.pw);
}
static __attribute__((noinline)) void perf_phaser(int32_t *bl, int32_t *br, uint32_t n)
{
    uint32_t i, c, inc, q = perf_lfo(8u, n, &inc) + (n >> 1) * inc;
    int32_t tw = pf.act & PF_BIT(PF_PHS) ? perf_mod_depth() : 0, *const b[2] = {bl, br};
    int32_t a[2] = {ph_coef(q), ph_coef(q - 0x40000000u)};
    if (!pf.pw) {
        memset(pf.px, 0, sizeof pf.px);
        memset(pf.py, 0, sizeof pf.py);
        pf.pfb[0] = pf.pfb[1] = 0;
    }
    for (i = 0; i < n; i++) {
        pf.pw += clamp(tw - pf.pw, -SL_SLOPE, SL_SLOPE);
        for (c = 0; c < 2u; c++)
            b[c][i] = ph_side(c, b[c][i], a[c]);
    }
}

static __attribute__((noinline)) void perf_pump(int32_t *bl, int32_t *br, uint32_t n)
{
    uint32_t i, bs = beat_samples();
    int32_t top = perf_depth * PU_TOP, as = top / (int32_t)PU_ATK, ek = (int32_t)((3u << 20) / (bs ? bs : 1u));
    if (pf.pbeat != perf_beat) {
        pf.pbeat = perf_beat;
        if ((pf.act & PF_BIT(PF_PUMP)) && top > 0)
            pf.pph = 1;
    }
    if (as < 1)
        as = 1;
    for (i = 0; i < n; i++) {
        if (pf.pph == 1) {
            pf.pdn += as;
            if (pf.pdn >= top) {
                pf.pdn = top;
                pf.pph = 3;
            }
        } else if (pf.pph == 3) {
            pf.pdn -= ((pf.pdn * ek) >> 20) | 1;
            if (pf.pdn <= 0) {
                pf.pdn = 0;
                pf.pph = 0;
            }
        }
        if (pf.pdn) {
            int32_t g = (65536 - pf.pdn) >> 4;
            bl[i] = mul_hi(bl[i], g, 12u);
            br[i] = mul_hi(br[i], g, 12u);
        }
    }
}

#if PERF_DRIVE_MODEL == 1
#define DV_K 66
#define DV_BIAS 9830
#define DV_A0 23700
#define DV_A1 15500
#define DV_OG {35800, 24260, 13970, 10430, 9110}
#elif PERF_DRIVE_MODEL == 2
#define DV_K 320
#define DV_FP 14000
#define DV_A0 17500
#define DV_A1 10000
#define DV_OG {32768, 17000, 14000, 13270, 13130}
#elif PERF_DRIVE_MODEL == 3
#define DV_K 7
#define DV_OG {32768, 32950, 28320, 23610, 18960}
#endif
static __attribute__((noinline)) void perf_drive_level(uint32_t ax, uint32_t ay)
{
    int32_t dt;
    pf.den += ((int32_t)(ax << 4) - pf.den) >> 5;
    pf.wen += ((int32_t)(ay << 4) - pf.wen) >> 5;
    dt = pf.wen > 256 ? (int32_t)((int64_t)pf.den * 32768 / pf.wen) : 32768;
    pf.dk += clamp((dt > 32768 ? 32768 : dt) - pf.dk, -1024, 256);
}
static __attribute__((noinline)) void perf_drive(int32_t *bl, int32_t *br, uint32_t n)
{
    uint32_t i, c;
#if PERF_DRIVE_MODEL == 0
    int32_t tw = pf.act & PF_BIT(PF_DRV) ? 32768 : 0, gt = 4096 + perf_depth * perf_depth * 6;
    int32_t cl = DV_CLIP0 - (DV_CLIP0 - DV_CLIP1) * perf_depth / 100, og = 21845 - 5461 * perf_depth / 100, *const b[2] = {bl, br};
#else
    int32_t tw = pf.act & PF_BIT(PF_DRV) ? 32768 : 0, gt = 4096 + ((perf_depth * perf_depth * DV_K) >> 4), lim;
    static const uint16_t OG[5] = DV_OG;
    int32_t q = perf_depth / 25, og = OG[q] + (q < 4 ? (OG[q + 1] - OG[q]) * (perf_depth - 25 * q) / 25 : 0), *const b[2] = {bl, br};
#if PERF_DRIVE_MODEL == 3
    uint32_t sh = (uint32_t)perf_depth * 12u / 100u, inc, hit;
#else
    int32_t a = DV_A0 - (DV_A0 - DV_A1) * perf_depth / 100;
#endif
#endif
    uint32_t sx = 0, sy = 0;
    if (!pf.dw) {
        pf.den = pf.wen = 0;
        pf.dk = 8192;
        pf.dhp[0] = pf.dhp[1] = pf.ddc[0] = pf.ddc[1] = pf.dlp[0] = pf.dlp[1] = 0;
        pf.dph = 1u << 16;
        pf.dg = gt;
    }
    pf.dg += clamp(gt - pf.dg, -2048, 2048);
#if PERF_DRIVE_MODEL
    lim = 0x7FFFFFFF / pf.dg;
#endif
#if PERF_DRIVE_MODEL == 3
    inc = 65536u / (1u + (uint32_t)(perf_depth * perf_depth) * 23u / 10000u);
#endif
    for (i = 0; i < n; i++) {
        pf.dw += clamp(tw - pf.dw, -SL_SLOPE, SL_SLOPE);
#if PERF_DRIVE_MODEL == 3
        pf.dph += inc;
        hit = pf.dph >= (1u << 16);
        pf.dph &= 0xFFFFu;
#endif
        for (c = 0; c < 2u; c++) {
            int32_t x = b[c][i], v, y;
            pf.dhp[c] += ((x << 8) - pf.dhp[c]) >> 8;
            v = clamp(x - (pf.dhp[c] >> 8), -230000, 230000);
#if PERF_DRIVE_MODEL == 0
            y = ins_shape(IT_FOLD, ((v >> 3) * pf.dg) >> 9, 0);
            y = clamp(y, -cl, cl);
            y = (y * og) >> 15;
#else
            v = (clamp(v, -lim, lim) * pf.dg) >> 12;
#if PERF_DRIVE_MODEL == 1
            y = softclip(v + DV_BIAS) - softclip(DV_BIAS);
#elif PERF_DRIVE_MODEL == 2
            y = v > DV_FP ? DV_FP : v > 0 ? v : (softclip(v + (v >> 2) + (v >> 4)) * 3) >> 2;
#else
            if (hit)
                pf.dlp[c] = ((softclip(v) + ((1 << sh) >> 1)) >> sh) << sh;
            y = pf.dlp[c];
#endif
#if PERF_DRIVE_MODEL != 3
            pf.dlp[c] += (((y - pf.dlp[c]) >> 1) * a) >> 14;
            y = pf.dlp[c];
#endif
            y = (y * og) >> 15;
#endif
            pf.ddc[c] += ((y << 8) - pf.ddc[c]) >> 9;
            y -= pf.ddc[c] >> 8;
            sx += (uint32_t)(x < 0 ? -x : x);
            sy += (uint32_t)(y < 0 ? -y : y);
            y = (y * pf.dk) >> 15;
            b[c][i] = pf_mix(x, y, pf.dw);
        }
    }
    perf_drive_level(sx / (2u * n), sy / (2u * n));
}

static __attribute__((noinline)) void perf_block(int32_t *bl, int32_t *br, uint32_t n)
{
    uint32_t i, a = pf.act0;
    if (pf.split)
        perf_switch(a);
    pf.hfb += clamp(perf_depth * HB_FB - pf.hfb, -512, 512);
    for (i = 0; i < n; i++) {
        int32_t l = bl[i], r = br[i];
        if (i == pf.split) {
            a = pf.act;
            perf_switch(a);
        }
        if (pf.mode != BM_NONE)
            perf_buf(&l, &r);
        bl[i] = l;
        br[i] = r;
    }
    if (perf_filt || pf.fa || pf.ka || pf.kb)
        perf_filter(bl, br, n);
    if ((pf.act & PF_BIT(PF_FLG)) || pf.fw || pf.fn)
        perf_flanger(bl, br, n);
    if ((pf.act & PF_BIT(PF_PHS)) || pf.pw)
        perf_phaser(bl, br, n);
    if ((pf.act & PF_BIT(PF_PUMP)) || pf.pph)
        perf_pump(bl, br, n);
    pf.busy = pf.act || pf.mode != BM_NONE || pf.w || pf.fa || pf.ka || pf.kb || pf.fw || pf.pw || pf.fn || pf.dw || pf.pph || perf_filt;
}

static __attribute__((noinline)) void perf_lines_clear(void)
{
    pf.fn = 0;
    memset(pf.px, 0, sizeof pf.px);
    memset(pf.py, 0, sizeof pf.py);
    pf.pfb[0] = pf.pfb[1] = 0;
    memset(pf.fz, 0, sizeof pf.fz);
    pf.dhp[0] = pf.dhp[1] = pf.ddc[0] = pf.ddc[1] = pf.dlp[0] = pf.dlp[1] = 0;
    if (pf.mode != BM_NONE) {
        if (pf.src != PF_N) {
            perf_buf_start(pf.src);
        } else {
            pf.w = 0;
            perf_buf_done();
        }
    }
}
