/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define DLY_LEN 65536u
#define DLY_HALF (DLY_LEN / 2u)
#define CHO_LEN 2048u
static int16_t dly_buf[DLY_LEN] __attribute__((section(".pool")));
static int16_t cho_buf[CHO_LEN] __attribute__((section(".pool")));
static const uint16_t REV_COMB[4] = {1116, 1188, 1277, 1356};
static const uint16_t REV_AP[2] = {556, 441};
#define REV_COMB_N (1116 + 1188 + 1277 + 1356)
static int16_t rev_comb[REV_COMB_N] __attribute__((section(".pool")));
typedef union {
    int16_t ap[556 + 441];
    int32_t sp[(556 + 441) / 2];
} revu_t;
static revu_t rev_u __attribute__((section(".pool")));
#define rev_ap (rev_u.ap)
typedef struct {
    uint32_t dly_w, cho_w, cho_ph;
    int32_t dly_lp;
    uint32_t dm_pl, dm_pr;
    int32_t dm_xl, dm_xr, dm_dev;
    uint32_t dx_c, dx_o;
    int32_t dx_g;
    int32_t cho_dq;
    uint8_t cho_on;
    int32_t cho_bl, cho_lpl, cho_lpr;
    uint32_t cho_n;
    uint16_t comb_i[4], ap_i[2];
    int32_t comb_lp[4];
    int32_t lo_lp, lo_k, lo_g;
    uint8_t rtype;
    uint16_t pl_w[10];
    int32_t pl_lp[2], pl_le[2];
    uint32_t pl_ph1, pl_ph2;
    uint32_t sh_w, sh_ph;
    int32_t sh_hp, sh_he;
    uint32_t sh_pu, sh_pd;
    uint32_t sh_l1, sh_l2;
    int32_t sh_z1, sh_z2, sh_z3, sh_z4;
    int32_t sh_q1, sh_q2, sh_q3, sh_q4;
    int32_t sh_g;
    uint8_t sh_x, sh_cfg;
    int32_t rs_lp[4];
    uint16_t rs_w;
    uint16_t sp_w;
    int32_t sp_lp, sp_hp, sp_he, sp_size;
    uint32_t sp_ph;
    uint16_t cho_z;
    uint8_t byp;
    uint8_t cho_zs;
} fxs_t;
static fxs_t fx;
static int32_t lo_buf[CTL];
static struct {
    uint8_t on;
    int32_t spc;
    int32_t spc0;
    int32_t rsize;
    int32_t dfb;
    int32_t cdep;
    int32_t sg, sg0;
    int32_t ac, ad, ar;
} sv;
#define SV_ADD_C 7864
#define SV_ADD_D 11796
#define SV_ADD_R 19661
#define SV_RESO_ADD 43
#define SV_SHIM_ADD 128
static int32_t sp_fc[CTL], sp_fd[CTL], sp_fr[CTL];
static int32_t sp_fc_a[CTL], sp_fd_a[CTL], sp_fr_a[CTL];
static uint8_t sp_tap;
#define SV_KNEE 1638
static int32_t rs_x[2] = {-1, -1};
static uint8_t rs_b;
static void rs_step(uint32_t b) { rs_b = (uint8_t)b; rs_x[b] = rs_x[b] < 0 ? song.g[G_RSIZE] : rs_x[b] + clamp(song.g[G_RSIZE] - rs_x[b], -1, 1); }
#define SV_RSIZE (sv.on ? sv.rsize : rs_x[rs_b] < 0 ? song.g[G_RSIZE] : rs_x[rs_b])
static uint8_t byp_blk;
static int32_t byp_cg = 32768;
static int32_t byp_dg = 32768;
#define SV_DFB (sv.on ? sv.dfb : song.g[G_DFDBK] * 230)
#define SV_CDEP (sv.on ? sv.cdep : song.g[G_CDEPTH] * 6)
#define SV_CDEP_TOP (127 * 6)
#define RS_KNEE 20000
#define SV_RESO_TOP 100
#define SH_LEN 2048u
typedef struct { int16_t buf[SH_LEN]; int32_t fb[CTL]; } shim_t;
static shim_t shim __attribute__((section(".pool")));
static int16_t cho_buf_b[CHO_LEN] __attribute__((section(".pool")));
static int16_t rev_comb_b[REV_COMB_N] __attribute__((section(".pool")));
static revu_t rev_u_b __attribute__((section(".pool")));
static fxs_t fx_b __attribute__((section(".pool")));
static shim_t shim_b __attribute__((section(".pool")));

#define SP_LEN 4096u
#define SP_MASK (SP_LEN - 1u)
#define SP_N 10u
#define SP_A 2867
_Static_assert(sizeof rev_comb / 2u >= SP_LEN && sizeof rev_u.sp / 4u >= 4u * (SP_N + 1u), "SPRING in ROOM's buffers");

/* SHIM (G_RTYPE 3) and RESO (G_RTYPE 4): ported from JIANT (https://github.com/juanjiant-bit/JIANT, v0.6.3, firmware/src/fx.c:
 * rev_shimmer, rev_reso; GPL-3.0, a fork of Felucca by juanjiant-bit), see LICENSING.md. Changed for DUELL: both buses (fx_bus.c), */
#define SH_AMT 11000
#define SH_GATE 4
#define SH_FADE 74
#define SH_L1 28243u
#define SH_L2 45774u
#define SH_OGATE 2
#define RS_LEN 1024u
_Static_assert(sizeof rev_comb / 2u >= 4u * RS_LEN, "RESO in ROOM's buffers");
static uint32_t scale_mask(const track_t *t);

#define HL_NL 8u
#define HL_NAP 2u
#define HL_NC (CTL / 2u)
#define HL_MOD 8
#define HL_LPM 0x69u
#define HL_KD(d) (32767 - (d) * 180)
#define HL_OUT 4
static const uint16_t HL_LEN[HL_NL] = {467, 509, 547, 593, 631, 673, 709, 743};
static const uint16_t HL_AP[HL_NAP] = {131, 307};
static const int16_t HL_APG[HL_NAP] = {11469, 10240};
_Static_assert(467 + 509 + 547 + 593 + 631 + 673 + 709 + 743 + HL_NL <= sizeof rev_comb / 2u &&
               131 + 307 <= sizeof rev_u.ap / 2u, "HALL in ROOM's buffers");
_Static_assert(CTL % 2u == 0u && HL_NC + 2u * HL_MOD + 2u < 467u && HL_NC <= 131u, "HALL: one wrap a block at most");
typedef struct {
    uint16_t i[HL_NL], d[HL_NAP];
    int32_t lp[HL_NL], le[HL_NL];
    int32_t x, m, s, hp, he;
    int16_t g[HL_NL], sz;
    uint32_t ph;
    uint8_t side;
    int32_t sd[CTL];
    int32_t bx[HL_NC], l[HL_NC], r[HL_NC];
    int16_t y[HL_NL][HL_NC];
} hall_t;
static hall_t hl __attribute__((section(".pool")));
static hall_t hl_b __attribute__((section(".pool")));
#define rev_side (hl.sd)

#define HP7(e) (((e) >> 7) - (-(e) >> 31))
static void track_dist(track_t *t, int32_t *b, uint32_t n)
{
    int32_t d = t->p[P_DIST], i, g, k, mk, bias = 2400, b0, xl;
    if (!d) {
        t->dist_hp = DIST_OFF;
        return;
    }
    if (t->dist_hp == DIST_OFF && n) {
        t->dist_hp = b[0];
        t->dist_lp1 = t->dist_lp2 = 0;
    }
    g = 4096 + d * d * 2;
    k = 32000 - d * 95;
    mk = 30000 - d * 120;
    b0 = softclip(bias);
    xl = g > 9216 ? 57500 : 230000;
    int32_t hp = t->dist_hp, p1 = t->dist_lp1, p2 = t->dist_lp2;
    for (i = 0; i < (int32_t)n; i++) {
        int32_t x = b[i], dry = x, y;
        hp += HP7(x - hp);
        x = clamp(x - hp, -xl, xl);
        y = softclip(((x * g) >> 12) + bias) - b0;
        p1 += mulq15(y - p1, k);
        p2 += mulq15(p1 - p2, k);
        y = mulq15(p2, mk);
        b[i] = d < 12 ? dry + (y - dry) * d / 12 : y;
    }
    t->dist_hp = hp, t->dist_lp1 = p1, t->dist_lp2 = p2;
}

/* * the S curve is Clipper 0.9's (both by isod89, GPL-3.0, github.com/isod89/clipper-fm1). In DUEL each side has its own (a linked one would duck part 2 on part 1's peaks) */
#define LIM_T 29000
#define LIM_HOLD 48
typedef struct {
    int32_t env;
    int32_t g;
    int32_t pk;
    int32_t h;
} mlim_t;
static mlim_t mlim[2];
static int32_t mlim_d[2][CTL];
static void lim_clear(void) { memset(mlim, 0, sizeof mlim); memset(mlim_d, 0, sizeof mlim_d); }
static void lim_step(mlim_t *m, int32_t pk)
{
    int32_t p = pk > m->pk ? pk : m->pk, e = m->env;
    m->pk = pk;
    if ((uint32_t)p * 17u >= (uint32_t)e * 16u)
        m->h = LIM_HOLD;
    if (m->h)
        m->h--;
    else if (e > LIM_T)
        e -= ((e - LIM_T) >> 6) + 1;
    if (e < LIM_T)
        e = LIM_T;
    if (p > e)
        e = p, m->h = LIM_HOLD;
    m->env = e;
    m->g = e > LIM_T ? (int32_t)(((uint32_t)LIM_T << 15) / (uint32_t)e) : 32768;
}
#define LV4(g) (((g) + 2) >> 2)
#define OUT4(g) (LV4(g) * 181 >> 8)
#define LVQ(b, g) ((int32_t)(((int64_t)(b) * (g)) >> 20))
static inline __attribute__((always_inline)) int32_t mul_q12(int32_t x, int32_t g) { return (int32_t)(((int64_t)x * g) >> 12); }
#define MASTER_FULL 4096
#define MASTER_USB_REF 2048
#ifdef HOST_MIX_FOLLOWS_MASTER
int host_mix_follows_master = 1;
#define MIX_MG() (host_mix_follows_master ? (int32_t)song.master_q12 : (int32_t)MASTER_USB_REF)
#else
#define MIX_MG() ((int32_t)MASTER_USB_REF)
#endif
#define MASTER_TOP 2048u
static inline uint32_t master_of_pot(uint32_t k10)
{
    uint32_t g = (k10 * k10) >> 8;
    g = (g + (g >> 6)) >> 1;
    return g > MASTER_TOP ? MASTER_TOP : g;
}
static inline uint32_t master_of_knob16(uint32_t k16)
{
    uint32_t g = (k16 * k16) >> 12;
    g = (g + (g >> 6)) >> 1;
    return g > MASTER_TOP * 16u ? MASTER_TOP * 16u : g;
}
static volatile uint32_t master_g16;
static int32_t dc_l, dc_r, dce_l, dce_r;

static inline int32_t mul_hi(int32_t x, int32_t g, uint32_t sh) { return ((x >> 4) * g + (((x & 15) * g) >> 4)) >> (sh - 4u); }

static inline int32_t dc_block(int32_t x, int32_t *dc, int32_t *err)
{
    int32_t e = (x << 6) - *dc + *err, d = e >> 12;
    *err = e - (d << 12);
    *dc += d;
    return x - ((*dc + 32) >> 6);
}

static __attribute__((noinline)) void master_out(int32_t *out, uint32_t n, int duel)
{
    int32_t pk[2] = {0, 0};
    uint32_t i, c;
    for (i = 0; i < n; i++) {
        int32_t l = dc_block(out[2u * i], &dc_l, &dce_l), r = dc_block(out[2u * i + 1u], &dc_r, &dce_r);
        out[2u * i] = l;
        out[2u * i + 1u] = r;
        l = l < 0 ? -l : l;
        r = r < 0 ? -r : r;
        pk[0] = l > pk[0] ? l : pk[0];
        pk[1] = r > pk[1] ? r : pk[1];
    }
    if (!duel)
        pk[0] = pk[1] = pk[0] > pk[1] ? pk[0] : pk[1];
    for (c = 0; c < 2u; c++) {
        int32_t g0 = mlim[c].g, g1, *d = mlim_d[c], *o = out + c;
        lim_step(&mlim[c], pk[c]);
        g1 = mlim[c].g;
        for (i = 0; i < n; i++, o += 2) {
            int32_t x = d[i];
            d[i] = *o;
            if ((g0 & g1) != 32768) {
                int32_t t = (int32_t)i + 1, s = t * t * (3 * (int32_t)CTL - 2 * t);
                x = (int32_t)(((int64_t)x * (g0 + ((g1 - g0) * s >> 15))) >> 15);
            }
            *o = x;
        }
    }
}
_Static_assert(CTL == 32, "master_out's S curve: t^2 (3 CTL - 2 t) is Q15 at 32");

static const uint8_t DIV_DEN[6] = {1, 2, 4, 8, 3, 6};
static const uint8_t DIV48[7] = {32, 64, 4, 144, 72, 36, 18};
static uint32_t midi_beat_samples;
static uint32_t beat_samples(void)
{
    return clock_src() && midi_beat_samples ? midi_beat_samples : (uint32_t)FS * 60u / (uint32_t)song.g[G_BPM];
}
static uint32_t div_samples(uint32_t div)
{
    uint32_t quarter = beat_samples();
    return div < 6u ? quarter / DIV_DEN[div] : div < 10u ? quarter << (div - 5u) : quarter * DIV48[(div - 10u) % 7u] / 48u;
}

#define PH_ST 4u
static const int16_t PH_A[33] = {
    -16038, -15998, -15955, -15906, -15853, -15793, -15727, -15653, -15572, -15481, -15381, -15270, -15147, -15012,
    -14862, -14696, -14514, -14313, -14092, -13849, -13582, -13290, -12970, -12621, -12240, -11825, -11375, -10886,
    -10356, -9784, -9166, -8500, -7783,
};
static inline uint32_t pf_tri(uint32_t q)
{
    uint32_t t = q >> 16;
    return t < 32768u ? t << 1 : (65535u - t) << 1;
}
static inline int32_t pf_mix(int32_t x, int32_t y, int32_t w)
{
    return w == 32768 ? y : x + mulq16(y - x, (uint32_t)w << 1);
}
#include "click.c"

static uint32_t delay_samples(void)
{
    uint32_t s = div_samples((uint32_t)song.g[G_DTIME]);
    return s < 16u ? 16u : s >= DLY_LEN ? DLY_LEN - 1u : s;
}

static inline int32_t sh_tz(int32_t m, uint32_t sh) { return (m + ((m >> 31) & ((1 << sh) - 1))) >> sh; }
static uint32_t exp2_neg(uint32_t x)
{
    uint32_t i = x >> 16, u = 32768u - ((x & 0xFFFFu) >> 1), p = 2579u;
    p = ((p * u) >> 15) + 7409u;
    p = ((p * u) >> 15) + 22780u;
    p = ((p * u) >> 15) + 32768u;
    return i < 15u ? p >> (i + 1u) : 0u;
}

static inline void hall_ap(int16_t *q, int32_t g, int32_t *x, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t y = q[i], v = x[i] + sh_tz(y * g, 14);
        q[i] = (int16_t)clamp(v, -32768, 32767);
        x[i] = y - ((v * g + 8192) >> 14);
    }
}
static inline void hall_end(const int16_t *b, int32_t f, int16_t *y, uint32_t n, int32_t g)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        y[i] = (int16_t)(((b[i] + (((b[i + 1u] - b[i]) * f + 128) >> 8)) * g + 8192) >> 14);
}
static inline void hall_end_lp(const int16_t *b, int16_t *y, uint32_t n, int32_t g, int32_t *lp, int32_t *le, int32_t kd)
{
    uint32_t i;
    int32_t l = *lp, r = *le, e;
    for (i = 0; i < n; i++) {
        e = (b[i] - l) * kd + r, r = e & 32767, l += e >> 15;
        y[i] = (int16_t)((l * g + 8192) >> 14);
    }
    *lp = l;
    *le = r;
}
#define HL_RUNS(d, len, k, s, body)                                                         \
    for (s = 0; s < HL_NC; s += k) {                                                        \
        k = (len) - (d) < HL_NC - s ? (len) - (d) : HL_NC - s;                              \
        body;                                                                               \
        d = (d) + k >= (len) ? 0u : (d) + k;                                                \
    }

#define HL_LFO ((uint32_t)(0.37 * CTL / FS * 4294967296.0))

/* * (the mid on the wet bus, the difference in hl.sd). Based on the reverb of the CHOMPI firmware (MIT; CHOMPI Club,
 * <https://github.com/CHOMPI-Club/CHOMPI>, firmware/chompi-tape/code/src/reverb.h and fx_engine.h), which is Emilie Gillet's plate reverb of
 * Mutable Instruments Rings / Clouds (MIT, Copyright 2014 Emilie Gillet; the Griesinger plate of Dattorro's paper): see LICENSING.md,
 * LICENSES/MIT-CHOMPI.txt and NOTICE.md. Rewritten here as integer code for DUELL (Q15 coefficients, 16-bit lines, no float). */
#define PL_N 10u
#define PL_LEN_SUM (42 + 59 + 88 + 145 + 597 + 735 + 1230 + 690 + 601 + 1724)
static const uint16_t PL_LEN[PL_N] = {41, 58, 87, 144, 596, 734, 1229, 689, 600, 1723};
static const uint16_t PL_OFF[PL_N] = {0, 0, 59, 147, 42, 639, 1374, 292, 2604, 3205};
#define PL_ONB 0x8Eu
#define PL_KAP 13562
#define PL_IN 1548
#define PL_INC1 97397u
#define PL_INC2 58438u
#define PL_DEP1 2795
#define PL_DEP2 3494
#define PL_BASE1 ((1229 * 256) - PL_DEP1 - 256)
#define PL_BASE2 ((1723 * 256) - PL_DEP2 - 256)
_Static_assert(PL_LEN_SUM == 5911 && 42 + 597 + 735 + 1230 + 601 + 1724 <= sizeof rev_comb / 2u && 59 + 88 + 145 + 690 <= sizeof rev_u.ap / 2u,
               "PLATE in ROOM's buffers");
_Static_assert(CTL % 2u == 0u, "PLATE: half the rate");
#define PL_MQ(a, k) ((((a) * (k)) + 16384) >> 15)
static inline __attribute__((always_inline)) int32_t pl_c16(int32_t v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }
static inline __attribute__((always_inline)) int32_t pl_rd(const int16_t *b, uint32_t w, uint32_t d, uint32_t len)
{
    return b[w >= d ? w - d : w + len + 1u - d];
}
static inline __attribute__((always_inline)) int32_t pl_ap(int16_t *b, uint32_t w, uint32_t len, int32_t acc, int32_t kr, int32_t kw)
{
    int32_t t = pl_rd(b, w, len - 1u, len);
    acc = pl_c16(acc + PL_MQ(t, kr));
    b[w] = (int16_t)acc;
    return PL_MQ(acc, kw) + t;
}
static inline __attribute__((always_inline)) int32_t pl_tap(const int16_t *b, uint32_t w, uint32_t q8, uint32_t len)
{
    uint32_t d = q8 >> 8;
    int32_t a = pl_rd(b, w, d, len), c = pl_rd(b, w, d + 1u, len);
    return a + sh_tz((c - a) * (int32_t)(q8 & 255u), 8);
}
static __attribute__((noinline)) int32_t plate_gain(int32_t s)
{
    uint32_t q = exp2_neg((uint32_t)clamp(s, 0, 160) * 1743u), g = exp2_neg((q * 8519u) >> 11);
    return (int32_t)(g > 29491u ? 29491u : g);
}
static int32_t plate_damp(int32_t d)
{
    d = clamp(d, 0, 127);
    return d <= 60 ? 32767 - d * 6099 / 60 : 26668 - (d - 60) * 16838 / 67;
}

static inline int32_t dly_tap(const int16_t *b, uint32_t m, uint32_t p)
{
    uint32_t i = p >> 16;
    int32_t c0 = b[i & m], c1 = b[(i + 1u) & m];
    return c0 + (((c1 - c0) * (int32_t)((p >> 8) & 255u)) >> 8);
}
typedef struct {
    uint8_t act, fin, fout, ev, nev;
    int16_t npan;
    uint16_t cnt;
    int32_t gl, gr;
    uint32_t rh;
} dlyev_v_t;
typedef struct {
    uint32_t rng, dl16, ecnt;
    int32_t lp, x;
    uint8_t on, sync, cur, nxt, ev0, ev1, md, pend;
    dlyev_v_t v[2];
} dlyev_t;
static dlyev_t dlyev;
static dlyev_t dlyev_b __attribute__((section(".pool")));
static uint8_t ovl_lite;
static uint16_t ovl_calm;
static uint32_t ovl_count;
#ifdef OVL_NOGUARD
#define OVL_LITE 0u
#else
#define OVL_LITE ovl_lite
#endif
#define OVL_CALM_Q8 179u
#define OVL_CALM_HALVES ((3u * FS + HALF_FRAMES / 2u) / HALF_FRAMES)
static __attribute__((noinline)) void ovl_step(uint32_t over, uint32_t q8)
{
    if (over) {
        ovl_count += !ovl_lite;
        ovl_lite = 1;
        ovl_calm = 0;
        return;
    }
    if (!ovl_lite)
        return;
    ovl_calm = q8 < OVL_CALM_Q8 ? (uint16_t)(ovl_calm + 1u) : 0u;
    if (ovl_calm >= OVL_CALM_HALVES)
        ovl_lite = 0, ovl_calm = 0;
}
static void dlyev_clear(void) { memset(&dlyev, 0, sizeof dlyev); memset(&dlyev_b, 0, sizeof dlyev_b); }
static void dlyev_start(void) { dlyev.sync = 1; dlyev_b.sync = 1; }
static struct { int32_t r[CTL], l[CTL]; } mixlr HOTG_BSS;
#define mix_r (mixlr.r)
#define mix_l (mixlr.l)

static int32_t dlg_x[2][2] __attribute__((section(".pool")));
static __attribute__((noinline)) int32_t dly_glide(uint32_t bus, uint32_t k, int32_t *st)
{
    int32_t tg = mulq15(k ? SV_DFB : song.g[G_DMIX] * 258, byp_dg), x = dlg_x[bus][k], d = tg - x, s;
    if (d >= -(int32_t)CTL && d <= (int32_t)CTL) {
        *st = 0;
        return dlg_x[bus][k] = tg;
    }
    s = d >> (3 + CTL_LOG2);
    if (d < 0 ? s > -1 : s < 1)
        s = d < 0 ? -1 : 1;
    *st = s;
    dlg_x[bus][k] = x + s * (int32_t)CTL;
    return x;
}
static int32_t dlc_x[2] __attribute__((section(".pool")));
static __attribute__((noinline)) int32_t dly_col(uint32_t bus)
{
    int32_t tg = 2000 + song.g[G_DCOLOR] * 240, x = dlc_x[bus];
    return dlc_x[bus] = x ? x + clamp(tg - x, -762, 762) : tg;
}
static uint8_t dm_split;
typedef struct {
    fxs_t *fx;
    dlyev_t *ev;
    shim_t *shim;
    hall_t *hl;
    int16_t *comb;
    revu_t *u;
    int16_t *cho, *dly;
    uint32_t b;
} bus_t;
static const bus_t bus_a = {&fx, &dlyev, &shim, &hl, rev_comb, &rev_u, cho_buf, dly_buf, 0u};
static const bus_t bus_b = {&fx_b, &dlyev_b, &shim_b, &hl_b, rev_comb_b, &rev_u_b, cho_buf_b, dly_buf + DLY_HALF, 1u};
#include "fx_bus_one.c"
#define BUS_SELF bus_a
#define BUS_FX fx
#define BUS_EV dlyev
#define BUS_SHIM shim
#define BUS_SPLITB 0u
#define BUS_HL hl
#define BUS_COMB rev_comb
#define BUS_U rev_u
#define BUS_CHO cho_buf
#define BUS_DLY dly_buf
#define BUS_FN(f) f
#include "fx_bus.c"
#undef BUS_SELF
#undef BUS_FX
#undef BUS_EV
#undef BUS_SHIM
#undef BUS_SPLITB
#undef BUS_HL
#undef BUS_COMB
#undef BUS_U
#undef BUS_CHO
#undef BUS_DLY
#undef BUS_FN
#define BUS_SELF bus_b
#define BUS_FX fx_b
#define BUS_EV dlyev_b
#define BUS_SHIM shim_b
#define BUS_SPLITB 1u
#define BUS_HL hl_b
#define BUS_COMB rev_comb_b
#define BUS_U rev_u_b
#define BUS_CHO cho_buf_b
#define BUS_DLY (dly_buf + DLY_HALF)
#define BUS_FN(f) f##_b
#include "fx_bus.c"
#undef BUS_SELF
#undef BUS_FX
#undef BUS_EV
#undef BUS_SHIM
#undef BUS_SPLITB
#undef BUS_HL
#undef BUS_COMB
#undef BUS_U
#undef BUS_CHO
#undef BUS_DLY
#undef BUS_FN

static uint32_t delay_split(void);
static int32_t dly_sd[CTL];
static uint8_t dly_side;
static uint8_t dly_plain_pp;
static void fx_buses(const int32_t *cho_in, const int32_t *dly_in, const int32_t *rev_in, int32_t *wet, uint32_t n)
{
    uint32_t dm = (uint32_t)song.g[G_DMODE];
    uint32_t evm = dm == DMD_RAND || dm == DMD_OCTUP;
    uint32_t ev = evm && !OVL_LITE;
    uint32_t pp = dm == DMD_PING;
    cho_zrun(cho_in, n);
    if (!evm)
        dly_plain_pp = (uint8_t)pp;
    else
        pp = dly_plain_pp;
    if (ev || dlyev.x) {
        dly_side = 1;
        fx_buses_ev(pp ? delay_split() : delay_samples(), delay_split(), cho_in, dly_in, rev_in, wet, n,
                    ev ? dm - DMD_RAND + 1u : 0u, pp, dly_sd, DLY_LEN);
        fx.cho_zs = 0;
        return;
    }
    dly_side = (uint8_t)pp;
    uint32_t md = !evm && (song.g[G_DMDEP] > 0 || fx.dm_dev);
    if (pp) {
        if (md)
            fx_buses_mod(DLY_LEN - 1u, delay_split(), cho_in, dly_in, rev_in, wet, n, 1u, dly_sd);
        else
            fx_buses_m(DLY_LEN - 1u, delay_split(), cho_in, dly_in, rev_in, wet, n, 1u, dly_sd);
    } else if (md)
        fx_buses_mod(DLY_LEN - 1u, delay_samples(), cho_in, dly_in, rev_in, wet, n, 0u, dly_sd);
    else
        fx_buses_m(DLY_LEN - 1u, delay_samples(), cho_in, dly_in, rev_in, wet, n, 0u, dly_sd);
    fx.cho_zs = 0;
}

static __attribute__((noinline)) void rev_side_mix(int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        l[i] += rev_side[i];
        r[i] -= rev_side[i];
    }
}

static __attribute__((noinline)) void dly_side_mix(int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t i;
    static int32_t px = -1;
    int32_t k1 = clamp(song.g[G_PINGSPREAD], 0, 100) * 32768 / 100, k, st;
    k = px < 0 ? k1 : px;
    px = k + clamp(k1 - k, -2048, 2048);
    st = (px - k) / (int32_t)CTL;
    for (i = 0; i < n; i++, k += st) {
        int32_t sd = k >= 32768 ? dly_sd[i] : mul_hi(dly_sd[i], k >> 3, 12u);
        l[i] += sd;
        r[i] -= sd;
    }
}

enum { IT_OFF, IT_SOFT, IT_HARD, IT_FOLD, IT_FUZZ, IT_CRUSH, IT_PHASER, IT_FLANGER, IT_CHORUS, IT_TAPE, IT_VINYL, IT_N };
#define IL_LEN 256u
static const uint8_t INS_HOLD[16] = {64, 48, 40, 32, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1};
typedef struct {
    int32_t w;
    uint8_t type;
    uint8_t cnt;
    uint8_t wp;
    uint8_t in;
    uint32_t ph;
    int32_t hp, lp1, lp2, dc, hold;
    union {
        struct { int32_t px[PH_ST], py[PH_ST], fb; } ph;
        struct { int32_t rng, tgt, nxt, wa, wb, dep, env, ep; } lo;
    } u;
    int16_t line[IL_LEN];
} ins_t;
static ins_t ins[NLIVE] __attribute__((section(".pool")));
static ins_t ins_r[NLIVE] __attribute__((section(".pool")));

#define INS_SL 32
static inline int32_t ins_mixq(int32_t m) { return m >= 127 ? 32768 : m <= 0 ? 0 : m * 258; }
static int32_t ins_lpk(int32_t c)
{
    uint32_t g = SVF_G[clamp(c, 0, 127)] >> 8;
    return (int32_t)((g << 16) / (4096u + g));
}
static inline __attribute__((always_inline)) int32_t ins_shape(uint32_t ty, int32_t v, uint32_t sh)
{
    switch (ty) {
    case IT_SOFT:
    case IT_FUZZ: {
        int32_t c = softclip(v);
        return ty == IT_SOFT ? c : v > 0 ? (v > 20000 ? 20000 : v) : c >> 1;
    }
    case IT_HARD:
        return clamp(v, -24000, 24000);
    case IT_FOLD: {
        int32_t u = (int32_t)((uint32_t)(v + 16384) & 0xFFFFu) - 32768;
        u = 16384 - (u < 0 ? -u : u);
        return u + (u >> 1);
    }
    case IT_CRUSH: {
        int32_t h, q;
        if (sh <= 256u)
            return v;
        h = v * 256 + (int32_t)(sh >> 1);
        q = h >= 0 ? h / (int32_t)sh : -((-h + (int32_t)sh - 1) / (int32_t)sh);
        h = q * (int32_t)sh;
        return h >= 0 ? (h + 128) >> 8 : -((-h + 128) >> 8);
    }
    default:
        return v;
    }
}
static inline uint32_t ins_bits_step(int32_t a) { return INS_BITS_STEP[clamp(a, 0, 127)]; }

static int8_t ins_v[NLIVE][3], ins_o[NLIVE][3];
#define INSO(t, k) ins_o[TRK_IX(t)][k]
#define INSV(t, k) ins_v[TRK_IX(t)][k]
static __attribute__((noinline)) void ins_drive(ins_t *s, const track_t *t, int32_t *b, uint32_t n, int32_t tw)
{
    const int8_t *const iv = &INSV(t, 0), *const io = &INSO(t, 0);
    uint32_t i, ty = s->type, crush = ty == IT_CRUSH, sh = ins_bits_step(iv[0]);
    uint32_t hold = INS_HOLD[iv[1] >> 3];
    int32_t a = iv[0], g1 = 4096 + a * a * 3;
    int32_t k1 = (int32_t)ins_lpk(iv[crush ? 2 : 1]), k = (int32_t)ins_lpk(io[crush ? 2 : 1]), dk = (k1 - k) / (int32_t)CTL;
    int32_t l1 = crush ? 4096 : LEVEL_Q12[iv[2]];
    int32_t g0 = s->u.lo.wa ? s->u.lo.wa : g1, l0 = s->u.lo.wa ? s->u.lo.wb : l1;
    int32_t gq = g0 << 11, lq = l0 << 11, dg = (g1 - g0) << 6, dl = (l1 - l0) << 6;
    int32_t gs = s->u.lo.wa ? s->u.lo.dep : gq, ls = s->u.lo.wa ? s->u.lo.env : lq;
    s->u.lo.wa = g1;
    s->u.lo.wb = l1;
    int32_t w[CTL], hp = s->hp, lp1 = s->lp1, lp2 = s->lp2, dc = s->dc, mw = s->w;
    for (i = 0; i < n; i++) {
        int32_t v = b[i], g;
        if (crush) {
            if (s->cnt) {
                s->cnt--;
                w[i] = s->hold;
                continue;
            }
            v = clamp(v, -262144, 262143);
            s->cnt = (uint8_t)(hold - 1u);
        } else {
            gq += dg;
            gs += (gq - gs + 8) >> 4;
            g = (gs + 1024) >> 11;
            hp += ((v << 8) - hp) >> 8;
            v = clamp(v - (hp >> 8), -230000, 230000);
            v = ((v >> 3) * g + (((v & 7) * g) >> 3)) >> 9;
        }
        w[i] = ins_shape(ty, v, sh);
        if (crush)
            s->hold = w[i];
    }
    s->hp = hp;
    for (i = 0; i < n; i++) {
        int32_t y = w[i] << 4, v;
        k += dk;
        v = mulq16(y - lp1, (uint32_t)k);
        y = v + lp1;
        lp1 = y + v;
        v = mulq16(y - lp2, (uint32_t)k);
        y = v + lp2;
        lp2 = y + v;
        w[i] = (y + 8) >> 4;
    }
    s->lp1 = lp1, s->lp2 = lp2;
    for (i = 0; i < n; i++) {
        int32_t y = w[i], x = b[i];
        if (!crush) {
            lq += dl;
            ls += (lq - ls + 8) >> 4;
            y = (y * ((ls + 1024) >> 11)) >> 12;
            dc += ((y << 8) - dc) >> 9;
            y -= dc >> 8;
        }
        mw += clamp(tw - mw, -INS_SL, INS_SL);
        b[i] = pf_mix(x, y, mw);
    }
    s->dc = dc, s->w = mw;
    s->u.lo.dep = gs;
    s->u.lo.env = ls;
}

static inline int32_t ins_in(ins_t *s, int32_t x)
{
    return s->in < 128u ? (int32_t)(((int64_t)x * s->in++) >> 7) : x;
}
static __attribute__((noinline)) int32_t ins_pha(uint32_t ph, int32_t dep)
{
    uint32_t q = 32768u + (uint32_t)(((int32_t)pf_tri(ph) - 32768) * dep / 127);
    return PH_A[q >> 11] + (((PH_A[(q >> 11) + 1u] - PH_A[q >> 11]) * (int32_t)(q & 2047u)) >> 11);
}
static __attribute__((noinline)) void ins_swept(ins_t *s, const track_t *t, int32_t *b, uint32_t n, int32_t tw)
{
    uint32_t i, inc = LFO_INC[INSV(t, 0)] / CTL, dep = (uint32_t)INSV(t, 1);
    int32_t c = INSV(t, 2);
    if (s->type == IT_PHASER) {
        int32_t aq = ins_pha(s->ph, INSO(t, 1)) << 5, da = ins_pha(s->ph + n * inc, (int32_t)dep) - (aq >> 5);
        int32_t fbq = INSO(t, 2) * 180 * 32, df = c * 180 - (fbq >> 5);
        for (i = 0; i < n; i++) {
            int32_t x = b[i], xs = clamp((x + 4) >> 3, -16383, 16383), fbk = (fbq += df) >> 5, a = aq += da, u = xs + ((s->u.ph.fb * fbk + 16384) >> 15), y = u;
            uint32_t st;
            s->w += clamp(tw - s->w, -INS_SL, INS_SL);
            for (st = 0; st < PH_ST; st++) {
                y = clamp(s->u.ph.px[st] + (int32_t)(((int64_t)a * (u - s->u.ph.py[st]) + (8192 << 5)) >> 19), -65535, 65535);
                s->u.ph.px[st] = u;
                s->u.ph.py[st] = y;
                u = y;
            }
            s->u.ph.fb = clamp(y, -32767, 32767);
            y <<= 2;
            s->dc += ((y << 8) - s->dc) >> 9;
            b[i] = pf_mix(x, (x >> 1) + y - (s->dc >> 8), s->w);
        }
        s->ph += n * inc;
        return;
    }
    {
        int32_t chorus = s->type == IT_CHORUS, fbk = c * (chorus ? 103 : 219);
        int32_t dt = (int32_t)(dep * 516u), dq = (uint32_t)(s->u.lo.dep - 1) <= 65532u ? s->u.lo.dep - 1 : dt, df = dt - dq;
        int32_t ds = df > -2048 && df < 2048 ? df / (int32_t)n : df / (int32_t)(n * 16u);
        s->u.lo.dep = (df > -2048 && df < 2048 ? dt : dq + ds * (int32_t)n) + 1;
        for (i = 0; i < n; i++, s->ph += inc, dq += ds) {
            int32_t x = b[i], r0, r1, v, fr;
            uint32_t d;
            s->w += clamp(tw - s->w, -INS_SL, INS_SL);
            if (chorus) {
                int32_t sn = osc_sine(s->ph);
                d = (uint32_t)((140 << 16) + (df ? (((sn * (dq >> 2)) >> 12) * 6350) >> 7 : (sn * ((dq * 127 + 32768) >> 16) * 50) >> 5));
            } else {
                uint32_t tr = pf_tri(s->ph), sw = (tr * tr) >> 16;
                d = (11u << 16) + 209u * (((sw >> 1) * (uint32_t)dq) >> 15);
            }
            r0 = (int32_t)(s->wp - (d >> 16)) & (int32_t)(IL_LEN - 1u);
            r1 = (r0 - 1) & (int32_t)(IL_LEN - 1u);
            fr = (int32_t)((d >> 1) & 0x7FFFu);
            v = s->line[r0] + (((s->line[r1] - s->line[r0]) * fr) >> 15);
            s->line[s->wp] = (int16_t)clamp((ins_in(s, x) >> 2) + softclip(mulq15(v, fbk)), -32767, 32767);
            s->wp = (uint16_t)((s->wp + 1u) & (IL_LEN - 1u));
            v <<= 1;
            s->dc += ((v << 8) - s->dc) >> 9;
            b[i] = pf_mix(x, (x >> 1) + v - (s->dc >> 8), s->w);
        }
    }
}

static uint32_t ins_isqrt(uint32_t v)
{
    uint32_t r = 0, bit = 1u << 30;
    while (bit > v)
        bit >>= 2;
    while (bit) {
        if (v >= r + bit) {
            v -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
        bit >>= 2;
    }
    return r;
}
static inline int32_t ins_tape_comp(int32_t g)
{
    uint32_t q = ins_isqrt((uint32_t)g << 16), q4 = ins_isqrt(q << 8);
    return (int32_t)(0x80000000u / ((q * q4) >> 6));
}
static inline int32_t ins_tape_sat(int32_t v8, int32_t g, int32_t comp) { return (softclip((v8 * g) >> 10) * 2 * comp) >> 12; }
#define IT_WOW_K 130u
#define IT_WARP_K 141u
static __attribute__((noinline)) void ins_lofi(ins_t *s, const track_t *t, int32_t *b, uint32_t n, int32_t tw)
{
    const int8_t *const iv = &INSV(t, 0);
    const int8_t *const io = &INSO(t, 0);
    uint32_t i, tape = s->type == IT_TAPE;
    int32_t pa = iv[0], pb = iv[1], pc = iv[2];
    int32_t dep_t = (tape ? pa : pc) << 8, k = (int32_t)ins_lpk(tape ? io[2] : 107), dk = tape ? ((int32_t)ins_lpk(pc) - k) / (int32_t)CTL : 0;
    int32_t g = 4096 + pb * pb, comp = ins_tape_comp(g), namp = (pb * pb) >> 5;
    int32_t dd, dcur, ni = (int32_t)n;
    uint32_t thr = 0, prod, dt;
    if (!tape && pa) {
        uint32_t q = (16u + ((uint32_t)pa & 15u)) << ((uint32_t)pa >> 4);
        thr = q * 6087u;
    }
    s->u.lo.dep += ((dep_t - s->u.lo.dep) * ni) >> 10;
    if (tape) {
        int32_t walk, flut;
        s->u.lo.nxt -= ni;
        if (s->u.lo.nxt <= 0) {
            uint32_t r = (uint32_t)noise32(&s->u.lo.rng);
            s->u.lo.tgt = (int32_t)(r >> 16) - 32768;
            s->u.lo.nxt = 11025 + (int32_t)((r >> 1) & 0x7FFFu);
        }
        s->u.lo.wa += (((s->u.lo.tgt << 8) - s->u.lo.wa) * ni) >> 12;
        s->u.lo.wb += ((s->u.lo.wa - s->u.lo.wb) * ni) >> 12;
        walk = clamp(s->u.lo.wb >> 7, -32767, 32767);
        s->ph += (uint32_t)ni * (730454u + (uint32_t)((walk >> 5) * 146));
        flut = osc_sine(s->ph) * 3;
        prod = ((uint32_t)(32768 + walk) * (uint32_t)s->u.lo.dep) >> 8;
        dt = (4u << 16) + (uint32_t)((int32_t)((prod * IT_WOW_K) >> 8) + flut);
    } else {
        s->ph += (uint32_t)ni * 54106u;
        prod = ((uint32_t)(32768 + osc_sine(s->ph)) * (uint32_t)s->u.lo.dep) >> 8;
        dt = (4u << 16) + ((prod * IT_WARP_K) >> 8);
    }
    dcur = s->hold ? s->hold : (int32_t)dt;
    dd = ((int32_t)dt - dcur) / ni;
    s->hold = (int32_t)dt;
    for (i = 0; i < n; i++, dcur += dd) {
        int32_t x = b[i], v, y, r0, r1, fr;
        s->w += clamp(tw - s->w, -INS_SL, INS_SL);
        r0 = (int32_t)(s->wp - ((uint32_t)dcur >> 16)) & (int32_t)(IL_LEN - 1u);
        r1 = (r0 - 1) & (int32_t)(IL_LEN - 1u);
        fr = (dcur >> 1) & 0x7FFF;
        v = s->line[r0] + (((s->line[r1] - s->line[r0]) * fr) >> 15);
        s->line[s->wp] = (int16_t)clamp((ins_in(s, x) + 4) >> 3, -32767, 32767);
        s->wp = (uint16_t)((s->wp + 1u) & (IL_LEN - 1u));
        if (tape) {
            y = ins_tape_sat(v, g, comp);
            y += (((int32_t)noise32(&s->u.lo.rng) >> 24) * 3) >> 3;
            y <<= 4;
            k += dk;
            v = mulq16(y - s->lp1, (uint32_t)k);
            y = v + s->lp1;
            s->lp1 = y + v;
            y = (y + 8) >> 4;
        } else {
            uint32_t r = (uint32_t)noise32(&s->u.lo.rng);
            int32_t nz;
            y = v << 3;
            s->hp += ((y << 8) - s->hp) >> 6;
            y -= s->hp >> 8;
            y <<= 4;
            v = mulq16(y - s->lp1, (uint32_t)k);
            y = v + s->lp1;
            s->lp1 = y + v;
            y = (y + 8) >> 4;
            if (r < thr) {
                uint32_t r2 = (uint32_t)noise32(&s->u.lo.rng), u = r2 >> 24;
                int32_t amp = 100 + (int32_t)(u * u / 20u);
                s->u.lo.env = r2 & 0x100u ? -amp : amp;
                s->cnt = (uint8_t)(2u + ((r2 >> 9) & 3u));
            }
            if (s->u.lo.env | s->u.lo.ep) {
                s->u.lo.ep += ((s->u.lo.env << 4) - s->u.lo.ep) >> 3;
                y += s->u.lo.env - (s->u.lo.ep >> 4);
                if (s->u.lo.env) {
                    int32_t m = s->u.lo.env < 0 ? -s->u.lo.env : s->u.lo.env;
                    m -= (m + (1 << s->cnt) - 1) >> s->cnt;
                    s->u.lo.env = s->u.lo.env < 0 ? -m : m;
                }
            }
            nz = (((int32_t)(int16_t)r) * namp) >> 15;
            s->lp2 += ((nz << 4) - s->lp2) >> 3;
            y += nz - (s->lp2 >> 4);
        }
        s->dc += ((y << 8) - s->dc) >> 9;
        y -= s->dc >> 8;
        b[i] = pf_mix(x, y, s->w);
    }
}

static __attribute__((noinline)) void ins_rest(track_t *t)
{
    if (!TRK_HIDDEN(t))
        memset(&ins[TRK_IX(t)], 0, sizeof(ins_t));
    t->ins_run = 0;
}

static __attribute__((noinline)) void hold_rest(track_t *t)
{
    if (t->dist_hp != DIST_OFF)
        t->dist_hp = t->dist_lp1 = t->dist_lp2 = 0;
    if (t->ins_run && !TRK_HIDDEN(t)) {
        ins_t *s = &ins[TRK_IX(t)];
        s->hp = s->lp1 = s->lp2 = s->dc = s->hold = 0;
        if (s->type == IT_PHASER)
            memset(&s->u, 0, sizeof s->u);
        else if (s->type >= IT_FLANGER && dist_live[TRK_IX(t)])
            memset(s->line, 0, sizeof s->line);
        if (s->type == IT_VINYL)
            s->u.lo.env = s->u.lo.ep = 0;
    }
}

static uint8_t ins_side[NLIVE];
static __attribute__((noinline)) ins_t *ins_set(track_t *t, int32_t *twp)
{
    uint32_t k_ = TRK_IX(t), i, fresh;
    ins_t *s = (ins_side[k_] ? ins_r : ins) + k_;
    int32_t ty = clamp(t->p[P_ITYPE], 0, IT_N - 1), tw;
    if (s->type != ty && !s->w)
        s->type = (uint8_t)ty;
    tw = s->type == ty && ty ? ins_mixq(t->p[P_IMIX]) : 0;
    fresh = !s->w;
    if (fresh) {
        if (!tw)
            return 0;
        memset(s, 0, sizeof *s);
        s->type = (uint8_t)ty;
        if (ty >= IT_TAPE)
            s->u.lo.rng = (int32_t)(0x2545F491u ^ (TRK_IX(t) * 0x9E3779B9u)) | 1;
    }
    if (!ins_side[k_])
        for (i = 0; i < 3u; i++) {
            int32_t g = clamp(t->p[P_IA + i], 0, 127), x = ins_v[k_][i];
            ins_o[k_][i] = (int8_t)(fresh ? g : x);
            ins_v[k_][i] = (int8_t)(fresh ? g : x + clamp(g - x, -2, 2));
        }
    *twp = tw;
    return s;
}
static __attribute__((noinline)) void track_insert(track_t *t, int32_t *b, uint32_t n)
{
    int32_t tw;
    ins_t *s = TRK_HIDDEN(t) ? 0 : ins_set(t, &tw);
    if (!s) {
        t->ins_run = 0;
        return;
    }
    if (s->type >= IT_TAPE)
        ins_lofi(s, t, b, n, tw);
    else if (s->type >= IT_PHASER)
        ins_swept(s, t, b, n, tw);
    else
        ins_drive(s, t, b, n, tw);
    t->ins_run = s->w != 0;
}
static int32_t spr_x[NLIVE];
#define SPR_SL 512
static int32_t spr_o[NLIVE];
#define SPR_HOLD 14
typedef struct {
    int32_t w, iw, dw, di;
} sprw_t;
static int32_t spread_w(int32_t s)
{
    s = clamp(s, 256, 64 * 256);
    return s * 4096 / (32768 - s);
}
static __attribute__((noinline)) void spread_iw(const track_t *t, sprw_t *q, uint32_t n)
{
    uint32_t p = TRK_IX(t);
    int32_t a = spr_o[p], b = spr_x[p], ia, ib;
    a = a > 0 ? a : 0;
    ia = (4096 << 12) / spread_w(a ? a : b), ib = (4096 << 12) / spread_w(b ? b : a);
    a = a ? spread_w(a) : 0, b = b ? spread_w(b) : 0;
    q->w = a << 4, q->iw = ia << 3, q->dw = ((b - a) << 4) / (int32_t)n, q->di = ((ib - ia) << 3) / (int32_t)n;
    if (a == b)
        return;
    q->w = (b << 4) - q->dw * (int32_t)n, q->iw = (ib << 3) - q->di * (int32_t)n;
}
#define SPR_U 14
static uint8_t spr_u[NLIVE] __attribute__((section(".pool")));
static __attribute__((noinline)) void spread_join(uint32_t pp, sprw_t *q, int32_t *b, int32_t *d, uint32_t n, uint32_t ramp)
{
    int32_t w = q->w - q->dw * (int32_t)n, iw = q->iw, u1 = spr_u[pp] & 15, u = (spr_u[pp] >> 4) * 37449, du = (u1 * 37449 - u) / (int32_t)n;
    uint32_t i, mv = w > 31 && q->w > 0 && q->dw, half = !du && u1 == SPR_U;
    for (i = 0; i < n; i++) {
        int32_t l = b[i], r = d[i], sd;
        w += q->dw, u += du;
        if (mv)
            iw = (int32_t)(0x80000000u / (uint32_t)w);
        sd = (int32_t)(((int64_t)(l - r) * (iw >> 3)) >> 13);
        b[i] = half ? (l + r) >> 1 : l - (int32_t)(((int64_t)(l - r) * u) >> 20);
        d[i] = ramp ? (b[i] + sd) >> 1 : sd;
    }
}
static __attribute__((noinline)) void track_insert_lr(track_t *t, int32_t *b, int32_t *d, uint32_t n)
{
    uint32_t i, k = TRK_IX(t), run;
    sprw_t q;
    spread_iw(t, &q, n);
    for (i = 0; i < n; i++) {
        int32_t x = (int32_t)(((int64_t)d[i] * (q.w += q.dw)) >> 16), l = b[i] + x, r = b[i] - x;
        b[i] = l;
        d[i] = r;
    }
    for (run = 0, i = 0; i < 2u; i++) {
        ins_side[k] = (uint8_t)i;
        track_insert(t, i ? d : b, n);
        run |= t->ins_run;
    }
    ins_side[k] = 0;
    t->ins_run = (uint8_t)run;
    spread_join(k, &q, b, d, n, 0);
}

typedef struct {
    int32_t b0, b1, b2, a1, a2;
} eqc_t;
typedef struct {
    int8_t key[7];
    uint8_t on;
    uint8_t dr[3];
    eqc_t c[3], to[3], pc[3];
    int64_t s[2][3][2];
} eq_t;
static eq_t eqs[NLIVE];
#define EQ_DRAIN 64u
#define EQ_ONE (1ll << 28)
static const uint32_t EQ_A[25] = {
    134536424, 142508208, 150952350, 159896839, 169371322, 179407204, 190037749, 201298194, 213225862, 225860289,
    239243352, 253419412, 268435456, 284341257, 301189535, 319036137, 337940217, 357964434, 379175160, 401642701,
    425441527, 450650522, 477353244, 505638202, 535599149};
static const uint32_t EQ_SA[25] = {
    190037749, 195586952, 201298194, 207176207, 213225862, 219452169, 225860289, 232455528, 239243352, 246229384,
    253419412, 260819392, 268435456, 276273913, 284341257, 292644171, 301189535, 309984429, 319036137, 328352161,
    337940217, 347808249, 357964434, 368417184, 379175160};
static const uint32_t EQ_K[25] = {
    1073741824, 956595215, 852229450, 759250125, 676414963, 602617224, 536870912, 478297607, 426114725, 379625062,
    338207482, 301308612, 268435456, 239148804, 213057363, 189812531, 169103741, 150654306, 134217728, 119574402,
    106528681, 94906266, 84551870, 75327153, 67108864};
#define EQ_HK ((int64_t)(3.14159265358979 * 1073741824.0 / FS))

static __attribute__((noinline)) int32_t eq_q28(int64_t b, int64_t a0)
{
    int64_t v = (b << 28) / a0;
    return v > 2147483647ll ? 2147483647 : v < -2147483648ll ? (int32_t)-2147483648ll : (int32_t)v;
}
static const uint8_t EQ_TS[4] = {72, 42, 20, 6}, EQ_TC[4] = {56, 30, 12, 2};
static __attribute__((noinline)) int64_t eq_taylor(int64_t h2, const uint8_t *dv)
{
    int64_t t = EQ_ONE;
    uint32_t k;
    for (k = 0; k < 4u; k++)
        t = EQ_ONE - (h2 * t >> 28) / dv[k];
    return t;
}
static __attribute__((noinline)) void eq_design(eqc_t *c, uint32_t bd, int32_t g, int32_t fr, int32_t q)
{
    int64_t h = ((int64_t)eq_hz_q8(bd, fr) * EQ_HK) >> 10;
    int64_t h2 = (h * h) >> 28, sn, cs, sw, cw, a0, b0, b1, b2, a1, a2;
    int64_t A = EQ_A[g + 12], SA = EQ_SA[g + 12], AM = A - EQ_ONE, AP = A + EQ_ONE, T, P1, P2;
    sn = h * eq_taylor(h2, EQ_TS) >> 28;
    cs = eq_taylor(h2, EQ_TC);
    sw = 2 * sn * cs >> 28;
    cw = EQ_ONE - (2 * sn * sn >> 28);
    if (bd == 1u) {
        int64_t al = sw * EQ_K[q + 12] >> 29, aA = al * A >> 28, aI = al * EQ_A[12 - g] >> 28;
        b0 = EQ_ONE + aA, b1 = -2 * cw, b2 = EQ_ONE - aA;
        a0 = EQ_ONE + aI, a1 = -2 * cw, a2 = EQ_ONE - aI;
    } else {
        T = (SA * sw >> 28) * 379625062 >> 28;
        P1 = AM * cw >> 28;
        P2 = AP * cw >> 28;
        if (bd == 0u) {
            b0 = A * (AP - P1 + T) >> 28, b1 = 2 * A * (AM - P2) >> 28, b2 = A * (AP - P1 - T) >> 28;
            a0 = AP + P1 + T, a1 = -2 * (AM + P2), a2 = AP + P1 - T;
        } else {
            b0 = A * (AP + P1 + T) >> 28, b1 = -2 * A * (AM + P2) >> 28, b2 = A * (AP + P1 - T) >> 28;
            a0 = AP - P1 + T, a1 = 2 * (AM - P2), a2 = AP - P1 - T;
        }
    }
    c->b0 = eq_q28(b0, a0);
    c->b1 = eq_q28(b1, a0);
    c->b2 = eq_q28(b2, a0);
    c->a1 = eq_q28(a1, a0);
    c->a2 = eq_q28(a2, a0);
}

static __attribute__((noinline)) void eq_run(const eqc_t *c, int64_t *s, int32_t *b, uint32_t n)
{
    uint32_t i;
    int64_t s1 = s[0], s2 = s[1];
    const int32_t b0 = c->b0, b1 = c->b1, b2 = c->b2, a1 = c->a1, a2 = c->a2;
    for (i = 0; i < n; i++) {
        int32_t x = clamp(b[i], -8388608, 8388607) * 256, y, hi;
        int64_t a = s1 + (int64_t)b0 * x;
        hi = clamp((int32_t)(a >> 32), -(1 << 27), (1 << 27) - 1);
        y = (int32_t)(((uint32_t)hi << 4) | ((uint32_t)a >> 28));
        s1 = s2 + ((uint32_t)a & 0x0FFFFFFFu) + (int64_t)b1 * x - (int64_t)a1 * y;
        s2 = (int64_t)b2 * x - (int64_t)a2 * y;
        b[i] = (y >> 8) + ((y >> 7) & 1);
    }
    s[0] = s1, s[1] = s2;
}

static void eq_glide(int32_t *c, const int32_t *to, uint32_t all)
{
    uint32_t i;
    for (i = 0; i < 5u; i++) {
        int32_t d = (to[i] >> 3) - (c[i] >> 3);
        c[i] = all || (d > -8 && d < 8) ? to[i] : c[i] + d;
    }
}
static __attribute__((noinline)) void eq_run_mv(const eqc_t *c0, const eqc_t *c, int64_t *s, int32_t *b, uint32_t n)
{
    int32_t x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    int32_t b0 = c0->b0, b1 = c0->b1, b2 = c0->b2, a1 = c0->a1, a2 = c0->a2;
    const int32_t d0 = c->b0 / 30 - b0 / 30, d1 = c->b1 / 30 - b1 / 30, d2 = c->b2 / 30 - b2 / 30, e1 = c->a1 / 30 - a1 / 30, e2 = c->a2 / 30 - a2 / 30;
    int64_t s1 = s[0], s2 = s[1];
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t x = clamp(b[i], -8388608, 8388607) * 256, y, hi;
        int64_t a;
        if (i > 1u) {
            b0 += d0, b1 += d1, b2 += d2, a1 += e1, a2 += e2;
            s1 += (int64_t)d1 * x1 + (int64_t)d2 * x2 - (int64_t)e1 * y1 - (int64_t)e2 * y2;
            s2 += (int64_t)d2 * x1 - (int64_t)e2 * y1;
        }
        a = s1 + (int64_t)b0 * x;
        hi = clamp((int32_t)(a >> 32), -(1 << 27), (1 << 27) - 1);
        y = (int32_t)(((uint32_t)hi << 4) | ((uint32_t)a >> 28));
        s1 = s2 + ((uint32_t)a & 0x0FFFFFFFu) + (int64_t)b1 * x - (int64_t)a1 * y;
        s2 = (int64_t)b2 * x - (int64_t)a2 * y;
        y = (y >> 8) + ((y >> 7) & 1);
        b[i] = y;
        x2 = x1, x1 = x;
        y2 = y1, y1 = clamp(y, -8388608, 8388607) * 256;
    }
    s[0] = s1, s[1] = s2;
}
static const uint8_t EQ_GK[3] = {0u, 2u, 5u};
static const uint8_t EQ_KN[3] = {2u, 3u, 2u};
static __attribute__((noinline)) void eq_move(eq_t *e, uint32_t k, uint32_t side, uint32_t live, int32_t *b, uint32_t n)
{
    if (!side) {
        e->pc[k] = e->c[k];
        eq_glide(&e->c[k].b0, &e->to[k].b0, !live);
    }
    if (live && memcmp(&e->pc[k], &e->c[k], sizeof e->c[k]))
        eq_run_mv(&e->pc[k], &e->c[k], e->s[side][k], b, n);
    else
        eq_run(&e->c[k], e->s[side][k], b, n);
}
static __attribute__((noinline)) void track_eq(track_t *t, int32_t *b, uint32_t n, uint32_t side)
{
    uint32_t p = TRK_IX(t), k, on = 0;
    eq_t *e = &eqs[p];
    int8_t key[7];
    if (TRK_HIDDEN(t))
        return;
    key[0] = (int8_t)clamp(t->p[P_EQLG], -12, 12), key[1] = (int8_t)clamp(t->p[P_EQLF], -24, 24);
    key[2] = (int8_t)clamp(t->p[P_EQMG], -12, 12), key[3] = (int8_t)clamp(t->p[P_EQMF], -24, 24);
    key[4] = (int8_t)clamp(t->p[P_EQMQ], -12, 12);
    key[5] = (int8_t)clamp(t->p[P_EQHG], -12, 12), key[6] = (int8_t)clamp(t->p[P_EQHF], -24, 12);
    for (k = 0; k < 3u; k++) {
        uint32_t gk = EQ_GK[k], was = (e->on >> k) & 1u;
        if (key[gk]) {
            if (!was)
                memset(e->s[0][k], 0, sizeof e->s[0][k]), memset(e->s[1][k], 0, sizeof e->s[1][k]);
            if (!was || e->dr[k] || memcmp(key + gk, e->key + gk, EQ_KN[k])) {
                if (!was)
                    eq_design(&e->c[k], k, 0, key[gk + 1u], k == 1u ? key[4] : 0);
                eq_design(&e->to[k], k, key[gk], key[gk + 1u], k == 1u ? key[4] : 0);
                memcpy(e->key + gk, key + gk, EQ_KN[k]);
            }
            e->dr[k] = 0;
            on |= 1u << k;
        } else if (was && t->eqlv && e->dr[k] < EQ_DRAIN) {
            if (!e->dr[k]) {
                eq_design(&e->to[k], k, 0, e->key[gk + 1u], k == 1u ? e->key[4] : 0);
                e->key[gk] = 0;
            }
            if (!side)
                e->dr[k]++;
            on |= 1u << k;
        } else if (was) {
            memset(e->s[0][k], 0, sizeof e->s[0][k]), memset(e->s[1][k], 0, sizeof e->s[1][k]);
            e->key[gk] = 0;
            e->dr[k] = 0;
        }
    }
    e->on = (uint8_t)on;
    if (!on) {
        t->eqlv = 0;
        return;
    }
    t->eqlv = 1;
    for (k = 0; k < 3u; k++)
        if ((on >> k) & 1u) {
            if (memcmp(&e->to[k], &e->c[k], sizeof e->c[k]) || memcmp(&e->pc[k], &e->c[k], sizeof e->c[k]))
                eq_move(e, k, side, dist_live[p], b, n);
            else
                eq_run(&e->c[k], e->s[side][k], b, n);
        }
}

static __attribute__((noinline)) void eq_rest(track_t *t)
{
    uint32_t p = TRK_IX(t);
    memset(eqs[p].s, 0, sizeof eqs[p].s);
    eqs[p].on = 0;
    t->eqlv = 0;
}
#define EQ_ON(t) (((t)->p[P_DKNOTE] == 0 && ((t)->p[P_EQLG] | (t)->p[P_EQMG] | (t)->p[P_EQHG])) | (t)->eqlv)

typedef struct {
    int32_t dm_g;
    uint32_t pf_act;
    int32_t mute_tg[NLIVE];
    int32_t duck_key[NLIVE];
    uint8_t dm_cur, dm_split, dm_hold, dm_clr;
    int8_t dm_dir, perf_space, perf_filt, perf_depth;
    uint8_t snd_st, mods_off, sp_tap, pf_mute;
} blockstate_t;
#include "perform.c"

static __attribute__((noinline)) void space_vals(void)
{
    int32_t s = sv.spc, a = s < 0 ? -s : s, r0 = rs_x[rs_b] < 0 ? song.g[G_RSIZE] : rs_x[rs_b], f0 = song.g[G_DFDBK] * 230, c0 = song.g[G_CDEPTH] * 6;
    if (s < 0) {
        sv.rsize = r0 - (r0 * 3 * a) / (4 * 25600);
        sv.dfb = f0 - (int32_t)(((int64_t)f0 * 3 * a) / (4 * 25600));
        sv.cdep = c0 - (c0 * 4 * a) / (5 * 25600);
        sv.sg = 32768 - (int32_t)((27853LL * a) / 25600);
        sv.ac = sv.ad = sv.ar = 0;
    } else {
        int32_t top = song.g[G_RTYPE] == 4 ? (r0 > SV_RESO_TOP ? r0 : SV_RESO_TOP) : 150;
        sv.rsize = r0 + ((top - r0) * a) / 25600;
        sv.dfb = f0 + (int32_t)(((int64_t)(f0 > 30150 ? 0 : 30150 - f0) * a) / 25600);
        sv.cdep = c0 + (((c0 > SV_CDEP_TOP ? c0 : SV_CDEP_TOP) - c0) * a) / 25600;
        sv.sg = 32768 + (int32_t)((19661LL * a) / 25600);
        sv.ac = SV_ADD_C * a / 25600;
        sv.ad = SV_ADD_D * a / 25600;
        sv.ar = SV_ADD_R * a / 25600;
    }
    if (!sv.on)
        sv.sg = 32768, sv.ac = sv.ad = sv.ar = 0;
}
enum { SND_ON, SND_FADE, SND_OFF };
static uint8_t snd_st;
static uint8_t snd_clr;
static int32_t snd_x;
static int32_t snd_dl[CTL], snd_dr[CTL];
static uint8_t snd_panic;
static uint32_t snd_off(void) { return ((mods_off & MODS_SENDS) != 0u) || snd_panic; }
static int32_t space_goal(void) { return snd_st == SND_OFF && (mods_off & MODS_SENDS) ? 0 : clamp(perf_space + mod_space_off(), -100, 100); }    
static __attribute__((noinline)) void space_step(void)
{
    sv.spc += clamp(space_goal() * 256 - sv.spc, -64, 64);
    sv.on = sv.spc != 0;
    sv.sg0 = sv.sg;
    space_vals();
}
static __attribute__((noinline)) void space_sends(int32_t *c, int32_t *d, int32_t *r, const int32_t *fc, const int32_t *fd, const int32_t *fr,
                                                  uint32_t n)
{
    uint32_t i;
    int32_t g = sv.sg0, st = (sv.sg - sv.sg0) / (int32_t)n, rg = g, rst = st;
    if (song.g[G_RTYPE] == 4 && (sv.sg > 32768 || sv.sg0 > 32768)) {
        rg = sv.sg0 > 32768 ? 32768 : sv.sg0;
        rst = ((sv.sg > 32768 ? 32768 : sv.sg) - rg) / (int32_t)n;
    }
    if (sp_tap) {
        for (i = 0; i < n; i++) {
            g += st;
            rg += rst;
            c[i] = (((c[i] >> 2) * g) >> 13) + fc[i];
            d[i] = (((d[i] >> 2) * g) >> 13) + fd[i];
            r[i] = (((r[i] >> 2) * rg) >> 13) + fr[i];
        }
        return;
    }
    for (i = 0; i < n; i++) {
        g += st;
        rg += rst;
        c[i] = ((c[i] >> 2) * g) >> 13;
        d[i] = ((d[i] >> 2) * g) >> 13;
        r[i] = ((r[i] >> 2) * rg) >> 13;
    }
}

static __attribute__((noinline)) void events_block(uint32_t n);
static int32_t send_c[CTL], send_d[CTL], send_r[CTL], wet[CTL];
typedef struct {
    int32_t l[CTL], r[CTL];
    int32_t sc[CTL], sd[CTL], sr[CTL];
    int32_t fc[CTL], fd[CTL], fr[CTL];
} part_acc_t;
_Static_assert(sizeof(part_acc_t) == 8u * CTL * sizeof(int32_t), "part_acc_t is eight arrays of CTL (mix_gather indexes them as one)");
static part_acc_t pacc[NLIVE];
static uint8_t pacc_on[NLIVE];

#define SW_SIDE 29491
static int32_t sw_a = (4096 << 16) | 4096, sw_b;
static int32_t sw_em, sw_es;
static int32_t sw_g = 4096;
static uint8_t sw_n;
static uint32_t sw_isqrt(uint32_t x)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > x)
        b >>= 2;
    while (b) {
        if (x >= r + b) {
            x -= r + b;
            r = (r >> 1) + b;
        } else {
            r >>= 1;
        }
        b >>= 2;
    }
    return r;
}
#define SW_ONE ((4096 << 16) | 4096)
static int32_t sw_curve(int32_t *st, int32_t t2, int32_t n, int32_t *d, int32_t *c)
{
    int32_t t0 = *st >> 16, t1 = (int16_t)*st;
    *c = (t2 - 2 * t1 + t0) * 65536 / (n * n);
    *d = (t1 - t0) * 65536 / n + *c / 2;
    *st = (int32_t)(((uint32_t)t1 << 16) | (uint16_t)t2);
    return (t0 + t1) << 15;
}
static __attribute__((noinline)) void space_width(uint32_t n)
{
    uint32_t i;
    int32_t gs, g, a1, b1, da, db, ca, cb, a, b, em = 0, es = 0;
    int32_t sp = sv.spc;
    gs = sp <= 0 ? 4096 + sp * 4096 / 25600 : 4096 + (int32_t)((int64_t)sp * SW_SIDE / 25600 >> 3);
    if (sp <= 0 || sw_es <= 0)
        sw_g = 4096;
    else if (!(sw_n++ & 3u)) {
        int64_t num = (int64_t)sw_em + sw_es, den = (int64_t)sw_em + (((int64_t)sw_es * gs * gs) >> 24);
        uint32_t r = den > 0 ? (uint32_t)(num * 16777216 / den) : 16777216u;
        sw_g = (int32_t)sw_isqrt(r > 16777216u ? 16777216u : r);
    }
    g = sw_g;
    a1 = sp ? (g * (4096 + gs)) >> 13 : 4096;
    b1 = sp ? (g * (4096 - gs)) >> 13 : 0;
    a = sw_curve(&sw_a, a1, (int32_t)n, &da, &ca);
    b = sw_curve(&sw_b, b1, (int32_t)n, &db, &cb);
    for (i = 0; i < n; i += 8u) {
        int32_t l = clamp(mix_l[i] + wet[i], -524287, 524287), r = clamp(mix_r[i] + wet[i], -524287, 524287);
        int32_t m = (l + r) >> 8, d = (l - r) >> 8;
        em += m * m >> 2, es += d * d >> 2;
    }
    for (i = 0; i < n; i++) {
        int32_t l = mix_l[i] + wet[i], r = mix_r[i] + wet[i], ai, bi;
        a += da, b += db;
        da += ca, db += cb;
        ai = a >> 16, bi = b >> 16;
        l = clamp(l, -1048575, 1048575) >> 3;
        r = clamp(r, -1048575, 1048575) >> 3;
        mix_l[i] = (l * ai + r * bi) >> 9;
        mix_r[i] = (l * bi + r * ai) >> 9;
    }
    memset(wet, 0, n * sizeof wet[0]);
    sw_em += (em - sw_em) >> 3;
    sw_es += (es - sw_es) >> 3;
}
static inline int sw_on(void) { return (sv.spc | sv.spc0) || sw_a != SW_ONE || sw_b; }

#define BM_SH 10
#define BM_XMAX (1 << 18)
#define BM_K 1518500250
#define BM_FADE 32
static const int32_t BM_C[BM_N][3] = {
    {1069423538, 3047349, 8683},      {1068346683, 3805356, 13554},     {1066948392, 4788485, 21491},
    {1065122619, 6070236, 34595},     {1062978650, 7572568, 53946},     {1060304755, 9441989, 84081},
    {1056572595, 12043408, 137278},   {1052323346, 14994082, 213644},   {1047035795, 18649137, 332167},
    {1040201639, 23345989, 523971},   {1031331827, 29395934, 837869},
};
static volatile uint8_t bm_sel;
static struct { int32_t c[3], z0, z1, a; } bm;
#define BM_STEP v3 = x - z1;                                                                    \
                v1 = (int32_t)(((int64_t)a1 * z0 + (int64_t)a2 * v3 + (1 << 29)) >> 30);        \
                v2 = z1 + (int32_t)(((int64_t)a2 * z0 + (int64_t)a3 * v3 + (1 << 29)) >> 30);   \
                z0 = 2 * v1 - z0;                                                               \
                z1 = 2 * v2 - z1;                                                               \
                low = (int32_t)(((int64_t)BM_K * v1) >> 30) + v2;                               \
                low = (low + (1 << (BM_SH - 1))) >> BM_SH
static __attribute__((noinline)) void bass_mono(uint32_t n)
{
    uint32_t i, sel = bm_sel;
    int32_t a = bm.a, at = sel ? 32768 : 0, a1 = bm.c[0], a2 = bm.c[1], a3 = bm.c[2], z0 = bm.z0, z1 = bm.z1;
    int32_t d1 = 0, d2 = 0, d3 = 0, x, v1, v2, v3, low;
    if (sel) {
        const int32_t *ct = BM_C[(sel - 1u) % BM_N];
        int32_t df[3], j;
        if (!a)
            a1 = ct[0], a2 = ct[1], a3 = ct[2], z0 = z1 = 0;
        df[0] = ct[0] - a1, df[1] = ct[1] - a2, df[2] = ct[2] - a3;
        for (j = 0; j < 3; j++)
            df[j] = df[j] > -16 && df[j] < 16 ? df[j] : df[j] >> 4;
        if (df[0] > -32 && df[0] < 32 && df[1] > -32 && df[1] < 32 && df[2] > -32 && df[2] < 32) {
            a1 += df[0], a2 += df[1], a3 += df[2];
        } else {
            d1 = n == CTL ? df[0] >> CTL_LOG2 : df[0] / (int32_t)n;
            d2 = n == CTL ? df[1] >> CTL_LOG2 : df[1] / (int32_t)n;
            d3 = n == CTL ? df[2] >> CTL_LOG2 : df[2] / (int32_t)n;
        }
    }
    if (a == 32768 && at == 32768 && !(d1 | d2 | d3)) {
        for (i = 0; i < n; i++) {
            x = mix_l[i] - mix_r[i];
            x = clamp(x, -BM_XMAX, BM_XMAX) << BM_SH;
            BM_STEP;
            low >>= 1;
            mix_l[i] -= low;
            mix_r[i] += low;
        }
    } else {
        for (i = 0; i < n; i++) {
            a1 += d1, a2 += d2, a3 += d3;
            a += clamp(at - a, -BM_FADE, BM_FADE);
            x = mix_l[i] - mix_r[i];
            x = clamp(x, -BM_XMAX, BM_XMAX) << BM_SH;
            BM_STEP;
            low = mulq16(low, (uint32_t)a);
            mix_l[i] -= low;
            mix_r[i] += low;
        }
    }
    bm.c[0] = a1, bm.c[1] = a2, bm.c[2] = a3;
    bm.a = a;
    bm.z0 = a || sel ? z0 : 0;
    bm.z1 = a || sel ? z1 : 0;
}
#define WD_XO 5u
#define WD_GLIDE 32
static volatile uint8_t wd_sel = 100;
static struct { int32_t k, z0, z1; } wdn;
static __attribute__((noinline)) void width_stage(uint32_t n)
{
    uint32_t i, w = wd_sel <= 200u ? wd_sel : 100u;
    int32_t kt = ((int32_t)w - 100) * 32768 / 100, k = wdn.k, z0 = wdn.z0, z1 = wdn.z1, s, x, v1, v2, v3, low, d;
    const int32_t a1 = BM_C[WD_XO][0], a2 = BM_C[WD_XO][1], a3 = BM_C[WD_XO][2];
    if (k == kt && k < 0) {
        for (i = 0; i < n; i++) {
            d = (int32_t)(((int64_t)(mix_l[i] - mix_r[i]) * k) >> 16);
            mix_l[i] += d;
            mix_r[i] -= d;
        }
        z0 = z1 = 0;
    } else if (k == kt) {
        for (i = 0; i < n; i++) {
            s = mix_l[i] - mix_r[i];
            x = clamp(s, -BM_XMAX, BM_XMAX) << BM_SH;
            BM_STEP;
            d = (int32_t)(((int64_t)(s - low) * k) >> 16);
            mix_l[i] += d;
            mix_r[i] -= d;
        }
    } else {
        for (i = 0; i < n; i++) {
            k += clamp(kt - k, -WD_GLIDE, WD_GLIDE);
            s = mix_l[i] - mix_r[i];
            x = clamp(s, -BM_XMAX, BM_XMAX) << BM_SH;
            BM_STEP;
            d = (int32_t)(((int64_t)(k < 0 ? s : s - low) * k) >> 16);
            mix_l[i] += d;
            mix_r[i] -= d;
        }
    }
    wdn.k = k;
    wdn.z0 = k ? z0 : 0;
    wdn.z1 = k ? z1 : 0;
}
#undef BM_STEP

static volatile uint8_t aw_sel;
typedef struct { int32_t bias, s0, sh, c, k; } warm_nv_t;
typedef struct { int32_t a, pk[2], g[2], gi[2], lp[2], top[2], dx[2], dy[2]; warm_nv_t v; } warm_t;
static warm_t aw __attribute__((section(".bss.zwarm")));
static inline __attribute__((always_inline)) int32_t warm_sat(int32_t v)
{
    int32_t a = v < 0 ? -v : v, i = a >> 12, y;
    y = i >= 256 ? TANH_Q15[256] * 16 : TANH_Q15[i] * 16 + (((TANH_Q15[i + 1] - TANH_Q15[i]) * (a & 4095)) >> 8);
    return v < 0 ? -y : y;
}
#define WM_C0 8192
#define WM_C1 8192
static __attribute__((noinline)) void warm_nums(int32_t a, warm_nv_t *o)
{
    o->bias = ((a * 79 >> 8) * (4096 + a * 5734 / 25600)) >> 8;
    o->s0 = warm_sat(o->bias);
    o->sh = a * 17039 / 25600;
    o->c = 32768 - a * 7864 / 25600;
    o->k = a >= 2560 ? 32768 : a * 32768 / 2560;
}
static inline __attribute__((always_inline)) void warm_run(int32_t *b, uint32_t n, uint32_t ch, const warm_nv_t *q, int32_t g1, int32_t gi1, uint32_t mv)
{
    const warm_nv_t *p = &aw.v;
    const int32_t m = (int32_t)n;
    int32_t lp = aw.lp[ch], top = aw.top[ch], dx = aw.dx[ch], dy = aw.dy[ch];
    int32_t g8 = aw.g[ch] << 8, i8 = aw.gi[ch] << 8, dg = (g1 - aw.g[ch]) * 256 / m, di = (gi1 - aw.gi[ch]) * 256 / m;
    int32_t bias = q->bias, s0 = q->s0, sh = q->sh, c = q->c, k = q->k;
    int32_t b8 = 0, s8 = 0, h8 = 0, c8 = 0, k8 = 0, db = 0, ds = 0, dh = 0, dc = 0, dk = 0;
    int32_t *e = b + n;
    if (mv) {
        b8 = p->bias << 8, s8 = p->s0 * 256, h8 = p->sh << 8, c8 = p->c << 8, k8 = p->k << 8;
        db = (bias - p->bias) * 256 / m, ds = (s0 - p->s0) * 256 / m, dh = (sh - p->sh) * 256 / m, dc = (c - p->c) * 256 / m, dk = (k - p->k) * 256 / m;
    }
    for (; b < e; b++) {
        int32_t x = *b, u, y, d;
        g8 += dg;
        if (mv) {
            b8 += db, s8 += ds, h8 += dh, c8 += dc, k8 += dk;
            i8 = (16777216 / (g8 >> 8)) << 8, bias = b8 >> 8, s0 = s8 >> 8, sh = h8 >> 8, c = c8 >> 8, k = k8 >> 8;
        } else
            i8 += di;
        d = (x << 8) - lp;
        lp += (d >> 6) - (d >> 9);
        u = clamp(x + (((clamp(lp >> 8, -200000, 200000) >> 1) * sh) >> 14), -200000, 200000);
        y = mul_hi(warm_sat(((u * (g8 >> 8)) >> 8) + bias) - s0, i8 >> 8, 16u);
        top += mul_hi(y - top, c, 15u);
        dy += (top - dx) * 1024;
        dy -= dy >> 10;
        dx = top;
        y = (dy + 512) >> 10;
        *b = k == 32768 ? y : x + mul_hi(y - x, k >> 4, 11u);
    }
    aw.lp[ch] = lp, aw.top[ch] = top, aw.dx[ch] = dx, aw.dy[ch] = dy;
    aw.g[ch] = g1, aw.gi[ch] = gi1;
}
static __attribute__((noinline)) void warm_side(int32_t *b, uint32_t n, uint32_t ch, const warm_nv_t *q, int32_t g1, int32_t gi1) { warm_run(b, n, ch, q, g1, gi1, 0); }
static __attribute__((noinline)) void warm_move(int32_t *b, uint32_t n, uint32_t ch, const warm_nv_t *q, int32_t g1, int32_t gi1) { warm_run(b, n, ch, q, g1, gi1, 1u); }
static __attribute__((noinline)) int32_t warm_peak(int32_t *b, uint32_t n)
{
    int32_t pk = 0, x;
    uint32_t i;
    for (i = 0; i < n; i++) {
        x = b[i] += wet[i];
        x = x < 0 ? -x : x;
        pk = x > pk ? x : pk;
    }
    return pk;
}
static __attribute__((noinline)) void warm_stage(uint32_t n)
{
    int32_t tgt = (aw_sel <= 100u ? (int32_t)aw_sel : 0) << 8, a0 = aw.a, a, pk[2], g1, gi1;
    uint32_t ch;
    warm_nv_t q;
    a = a0 + clamp(tgt - a0, -64, 64);
    if (!(a0 | a))
        return;
    if (!a0) {
        warm_nums(0, &aw.v);
        aw.g[0] = aw.g[1] = aw.gi[0] = aw.gi[1] = 4096;
    }
    q = aw.v;
    if (a != a0)
        warm_nums(a, &q);
    pk[0] = warm_peak(mix_l, n);
    pk[1] = warm_peak(mix_r, n);
    memset(wet, 0, n * sizeof wet[0]);
    if (!dm_split)
        pk[0] = pk[1] = pk[0] > pk[1] ? pk[0] : pk[1];
    for (ch = 0; ch < 2u; ch++) {
        int32_t *b = ch ? mix_r : mix_l, x = pk[ch], cap, g0 = aw.g[ch];
        x = x < 130000 ? x + ((x * (aw.v.sh >> 3)) >> 12) : 200000;
        aw.pk[ch] -= aw.pk[ch] >> 8;
        if (x > aw.pk[ch])
            aw.pk[ch] = x < 200000 ? x : 200000;
        cap = (WM_C0 + (a * (WM_C1 / 100) >> 8)) * 4096 / (aw.pk[ch] + 1);
        g1 = 4096 + a * 5734 / 25600;
        g1 = g1 > cap ? cap : g1;
        gi1 = 16777216 / g1;
        if (a != a0 || (g1 > g0 ? g1 - g0 : g0 - g1) > g0 >> 5)
            warm_move(b, n, ch, &q, g1, gi1);
        else
            warm_side(b, n, ch, &q, g1, gi1);
    }
    aw.v = q;
    aw.a = a;
    if (!a)
        memset(&aw, 0, sizeof aw);
}

#define CMP_RATIOS 9u
#define CMP_KNEE 256
#define CMP_AMAX 262144
#define CMP_REF 3756
#define CMP_MKMAX 510
#define CMP_A_STEP 384
static const uint32_t CMP_SLOPE[CMP_RATIOS] = {0, 21845, 32768, 43691, 49152, 54613, 57344, 60075, 65536};
static const uint8_t CMP_LG[128] = {
    1, 4, 7, 10, 13, 16, 18, 21, 24, 26, 29, 32, 34, 37, 40, 42,
    45, 47, 50, 52, 55, 57, 60, 62, 65, 67, 69, 72, 74, 77, 79, 81,
    84, 86, 88, 90, 93, 95, 97, 99, 102, 104, 106, 108, 110, 112, 114, 117,
    119, 121, 123, 125, 127, 129, 131, 133, 135, 137, 139, 141, 143, 145, 147, 149,
    151, 153, 155, 156, 158, 160, 162, 164, 166, 168, 169, 171, 173, 175, 177, 178,
    180, 182, 184, 185, 187, 189, 191, 192, 194, 196, 198, 199, 201, 203, 204, 206,
    208, 209, 211, 212, 214, 216, 217, 219, 220, 222, 224, 225, 227, 228, 230, 231,
    233, 234, 236, 238, 239, 241, 242, 244, 245, 247, 248, 249, 251, 252, 254, 255,
};
static const uint16_t CMP_EX[129] = {
    32768, 32591, 32415, 32240, 32066, 31893, 31720, 31549, 31379, 31209, 31041, 30873,
    30706, 30541, 30376, 30212, 30048, 29886, 29725, 29564, 29405, 29246, 29088, 28931,
    28774, 28619, 28464, 28311, 28158, 28006, 27855, 27704, 27554, 27406, 27258, 27110,
    26964, 26818, 26674, 26530, 26386, 26244, 26102, 25961, 25821, 25681, 25543, 25405,
    25268, 25131, 24995, 24860, 24726, 24593, 24460, 24328, 24196, 24066, 23936, 23806,
    23678, 23550, 23423, 23296, 23170, 23045, 22921, 22797, 22674, 22552, 22430, 22309,
    22188, 22068, 21949, 21831, 21713, 21595, 21479, 21363, 21247, 21133, 21019, 20905,
    20792, 20680, 20568, 20457, 20347, 20237, 20127, 20019, 19911, 19803, 19696, 19590,
    19484, 19379, 19274, 19170, 19066, 18963, 18861, 18759, 18658, 18557, 18457, 18357,
    18258, 18160, 18061, 17964, 17867, 17770, 17674, 17579, 17484, 17390, 17296, 17202,
    17109, 17017, 16925, 16834, 16743, 16652, 16562, 16473, 16384,
};
static uint32_t cmp_coef(uint32_t samples)
{
    uint64_t tau32 = (uint64_t)(samples < 1u ? 1u : samples) * 4u;
    uint64_t inv = ((uint64_t)1 << 29) / tau32;
    if (tau32 >= 4u * 32u) {
        uint64_t i2 = (inv * inv) >> 24, i3 = (i2 * inv) >> 24;
        return (uint32_t)(inv - i2 / 2u + i3 / 6u);
    } else {
        uint64_t y = (inv * 24204406u) >> 24;
        uint32_t n = (uint32_t)(y >> 24), i = (uint32_t)((y >> 17) & 127u), r = (uint32_t)(y & 0x1FFFFu);
        uint32_t e = (uint32_t)(((uint64_t)CMP_EX[i] * (0x20000u - r) + (uint64_t)CMP_EX[i + 1u] * r) >> 17);
        e = n < 15u ? e >> n : 0u;
        return (32768u - e) << 9;
    }
}
#define CMP_HOLD_SAMPLES 544u
static uint32_t cmp_atk_coef(uint32_t i) { return cmp_coef((uint32_t)(((uint64_t)CMP_ATK_US(i % CMP_ATK_N) * FS + 500000u) / 1000000u)); }
static uint32_t cmp_rel_coef(uint32_t i)
{
    uint32_t smp = (uint32_t)(((uint64_t)CMP_REL_MS(i % CMP_REL_N) * FS + 500u) / 1000u);
    return cmp_coef(smp > CMP_HOLD_SAMPLES + 8u ? smp - CMP_HOLD_SAMPLES : 8u);
}
static volatile uint32_t cmp_cfg;
static struct {
    int32_t pk;
    int32_t sm, hr, ring[8];
    int32_t g, st;
    int32_t a;
    int32_t thr, slope, mk;
    uint32_t cfg;
    int32_t tthr, tslope;
    uint32_t am, as, rm, rs;
    uint32_t hc;
} cmp;
static inline int32_t cmp_lg(uint32_t a)
{
    uint32_t n = 31u - (uint32_t)__builtin_clz(a);
    uint32_t f = n >= 7u ? (a >> (n - 7u)) & 127u : (a << (7u - n)) & 127u;
    return (int32_t)(n << 8) + CMP_LG[f];
}
static inline int32_t cmp_exp2(int32_t e)
{
    int32_t n = e >> 8, f = e & 255, i = f >> 1, y = CMP_EX[i];
    y -= ((y - (int32_t)CMP_EX[i + 1]) * (f & 1)) >> 1;
    return n >= 0 ? (n > 16 ? 0 : (y << 1) >> n) : (y << 1) << -n;
}
static inline int32_t cmp_gr(int32_t over, int32_t slope)
{
    if (over <= -CMP_KNEE / 2)
        return 0;
    if (over >= CMP_KNEE / 2)
        return (over * slope) >> 16;
    over += CMP_KNEE / 2;
    return (((over * over) >> 9) * slope) >> 16;
}
static inline int32_t cmp_mk(int32_t thr, int32_t slope)
{
    int32_t m = cmp_gr(CMP_REF - thr, slope);
    return m > CMP_MKMAX ? CMP_MKMAX : m;
}
static inline int32_t cmp_thr_q8(uint32_t ti) { return 4096 - (int32_t)((40u - (ti > 40u ? 40u : ti)) * 10886u >> 8); }
static __attribute__((noinline)) void cmp_big(int32_t *l, int32_t *r)
{
    *l = clamp(*l, -524287, 524287);
    *r = clamp(*r, -524287, 524287);
}
static inline int32_t cmp_poff(int32_t mg) { return 2816 - cmp_lg((uint32_t)(mg > 1 ? mg : 1)); }
static __attribute__((noinline)) void comp_stage(uint32_t n, int32_t poff)
{
    uint32_t cfg = cmp_cfg, rat = (cfg >> 8) & 15u, i, hop, j, hc;
    int32_t at = 0, a = cmp.a, pk = cmp.pk, g = cmp.g, st, sm = cmp.sm, hr = cmp.hr, thr, slope, mk, tthr, tslope;
    uint32_t am, as, rm, rs;
    if (rat - 1u < CMP_RATIOS - 1u) {
        if (cfg != cmp.cfg) {
            cmp.cfg = cfg;
            cmp.tthr = cmp_thr_q8(cfg & 255u);
            cmp.tslope = (int32_t)CMP_SLOPE[rat];
            cmp.am = cmp_atk_coef((cfg >> 16) & 255u), cmp.as = 24u, cmp.rm = cmp_rel_coef((cfg >> 24) & 255u), cmp.rs = 24u;
        }
        at = 32768;
    }
    tthr = cmp.tthr, tslope = cmp.tslope;
    if (!a) {
        int32_t m = 0;
        for (i = 0; i < n; i++) {
            int32_t x = mix_l[i] + wet[i], y = mix_r[i] + wet[i];
            x = x < 0 ? -x : x;
            y = y < 0 ? -y : y;
            m = x > m ? x : m;
            m = y > m ? y : m;
        }
        m = m > CMP_AMAX ? CMP_AMAX : m;
        cmp.thr = tthr, cmp.slope = tslope, cmp.mk = cmp_mk(tthr, tslope);
        pk = m << 12, sm = 0, hr = m, g = 65536;
        for (j = 0; j < 8u; j++)
            cmp.ring[j] = m;
    }
    thr = cmp.thr, slope = cmp.slope, mk = cmp.mk, hc = cmp.hc;
    am = cmp.am, as = cmp.as, rm = cmp.rm, rs = cmp.rs;
    for (hop = 0; hop < n; hop += 8u) {
        int32_t gt = cmp_exp2(cmp_gr(cmp_lg((uint32_t)(pk >> 12) + 1u) + poff - thr, slope) - mk), hm = 0, d;
        a += clamp(at - a, -CMP_A_STEP, CMP_A_STEP);
        if (a != 32768)
            gt = 65536 + ((((gt - 65536) >> 3) * a) >> 12);
        st = (gt - g) >> 3;
        if (thr != tthr || slope != tslope) {
            thr += clamp(tthr - thr, -8, 8);
            slope += clamp(tslope - slope, -1024, 1024);
            mk = cmp_mk(thr, slope);
        }
        for (j = 0; j < 8u; j++) {
            int32_t w = wet[hop + j], l = mix_l[hop + j] + w, r = mix_r[hop + j] + w, x = l < 0 ? -l : l, y = r < 0 ? -r : r;
            x = x > y ? x : y;
            if (__builtin_expect(x > CMP_AMAX, 0)) {
                cmp_big(&l, &r);
                x = CMP_AMAX;
            }
            hm = x > hm ? x : hm;
            g += st;
            mix_l[hop + j] = ((l >> 2) * (g >> 4)) >> 10;
            mix_r[hop + j] = ((r >> 2) * (g >> 4)) >> 10;
            wet[hop + j] = 0;
        }
        sm = hm > sm ? hm : sm;
        if (!(++hc & 7u)) {
            cmp.ring[(hc >> 3) & 7u] = sm;
            sm = 0;
            hr = cmp.ring[0];
            for (j = 1; j < 8u; j++)
                hr = cmp.ring[j] > hr ? cmp.ring[j] : hr;
        }
        d = ((sm > hr ? sm : hr) << 12) - pk;
        if (d > 0)
            pk += (int32_t)(((int64_t)d * am) >> as);
        else
            pk -= (int32_t)(((int64_t)(-d) * rm) >> rs);
    }
    if (!at && !a) {
        memset(&cmp, 0, sizeof cmp);
        return;
    }
    cmp.pk = pk, cmp.sm = sm, cmp.hr = hr, cmp.g = g, cmp.a = a, cmp.thr = thr, cmp.slope = slope, cmp.mk = mk, cmp.hc = hc;
}

#define DM_ONE 32768
#define DM_STEP 33
#define DM_CHUNK 8192u
static uint8_t dm_cur = DM_STEREO;
static uint8_t dm_split;
static uint8_t dm_hold;
static int8_t dm_dir;
static uint8_t dm_clr;
static int32_t dm_g = DM_ONE;
static int32_t sa_c[CTL], sa_d[CTL], sa_r[CTL];

static __attribute__((noinline)) void dm_lines_clear(void)
{
    memset(cho_buf, 0, sizeof cho_buf);
    memset(cho_buf_b, 0, sizeof cho_buf_b);
    rev_clear();
    rev_clear_b();
    fx.dly_lp = fx_b.dly_lp = 0;
    dlyev_clear();
    fx.lo_lp = fx.lo_k = fx.lo_g = fx_b.lo_lp = fx_b.lo_k = fx_b.lo_g = 0;
    fx.cho_bl = fx.cho_lpl = fx.cho_lpr = fx_b.cho_bl = fx_b.cho_lpl = fx_b.cho_lpr = 0;
    fx_b.rtype = fx.rtype;
    fx_b.sp_size = fx.sp_size;
    hl_b.sz = 0;
    sw_a = SW_ONE, sw_b = 0, sw_em = sw_es = 0, sw_g = 4096;
    lim_clear();
    memset(&bm, 0, sizeof bm);
    memset(&cmp, 0, sizeof cmp);
    memset(&wdn, 0, sizeof wdn);
    memset(&aw, 0, sizeof aw);
    perf_lines_clear();
}

static void duell_mode_force(uint32_t m)
{
    m = m < DM_N ? m : DM_SPLIT;
    if ((m == DM_SPLIT) != (dm_cur == DM_SPLIT) || dm_clr) {
        memset(dly_buf, 0, sizeof dly_buf);
        dm_lines_clear();
    }
    duell_mode_req = duell_mode = dm_cur = (uint8_t)m;
    dm_split = m == DM_SPLIT;
    dm_g = DM_ONE;
    dm_dir = 0;
    dm_clr = 0;
    dm_hold = 0;
}

static __attribute__((noinline)) void dm_switch(void)
{
    uint32_t i, k;
    dm_lines_clear();
    for (k = 0; k < NPART; k++)
        for (i = 0; i < NVOICE; i++)
            if (trk[k].v[i].active && !trk[k].v[i].gate)
                voice_kill(&trk[k].v[i]);
    dm_cur = duell_mode;
    dm_split = dm_cur == DM_SPLIT;
}

static __attribute__((noinline)) void dm_step(void)
{
    uint32_t want = duell_mode;
    dm_hold = 0;
    dm_dir = 0;
    if (!dm_clr && (want == DM_SPLIT) == dm_split) {
        dm_cur = (uint8_t)want;
        dm_dir = dm_g < DM_ONE ? 1 : 0;
        return;
    }
    if (dm_g > 0 && !dm_clr) {
        dm_dir = -1;
        return;
    }
    dm_hold = 1;
    memset(dly_buf + (uint32_t)dm_clr * DM_CHUNK, 0, DM_CHUNK * sizeof dly_buf[0]);
    if (++dm_clr < DLY_LEN / DM_CHUNK)
        return;
    dm_clr = 0;
    dm_switch();
}

static __attribute__((noinline)) void dm_ramp(uint32_t n)
{
    uint32_t i;
    int32_t g = dm_g;
    for (i = 0; i < n; i++) {
        g = clamp(g + dm_dir * DM_STEP, 0, DM_ONE);
        mix_l[i] = mulq16(mix_l[i], (uint32_t)g << 1);
        mix_r[i] = mulq16(mix_r[i], (uint32_t)g << 1);
        wet[i] = mulq16(wet[i], (uint32_t)g << 1);
    }
    dm_g = g;
    if (g == DM_ONE)
        dm_dir = 0;
}

static uint32_t delay_split(void)
{
    uint32_t s = delay_samples();
    while (s >= DLY_HALF)
        s >>= 1;
    return s;
}

#define MF_STEP 33
static __attribute__((noinline)) void snd_lines_clear(void)
{
    memset(cho_buf, 0, sizeof cho_buf);
    memset(cho_buf_b, 0, sizeof cho_buf_b);
    rev_clear();
    rev_clear_b();
    fx.dly_lp = fx_b.dly_lp = 0;
    dlyev_clear();
    fx.lo_lp = fx.lo_k = fx.lo_g = fx_b.lo_lp = fx_b.lo_k = fx_b.lo_g = 0;
    fx.cho_bl = fx.cho_lpl = fx.cho_lpr = fx_b.cho_bl = fx_b.cho_lpl = fx_b.cho_lpr = 0;
    fx_b.rtype = fx.rtype;
    fx_b.sp_size = fx.sp_size;
    hl_b.sz = 0;
}
static __attribute__((noinline)) void snd_step(void)
{
    uint32_t off = snd_off();
    if (snd_st == SND_ON) {
        if (off) {
            snd_st = SND_FADE;
            snd_x = 0;
        }
        return;
    }
    if (snd_st == SND_FADE) {
        if (!off && !snd_x)
            snd_st = SND_ON;
        else if (off && snd_x >= 32768) {
            snd_st = SND_OFF;
            snd_clr = 0;
        }
        return;
    }
    if (snd_clr <= DLY_LEN / DM_CHUNK) {
        if (snd_clr < DLY_LEN / DM_CHUNK)
            memset(dly_buf + (uint32_t)snd_clr * DM_CHUNK, 0, DM_CHUNK * sizeof dly_buf[0]);
        else
            snd_lines_clear();
        snd_clr++;
        return;
    }
    snd_panic = 0;
    off = (mods_off & MODS_SENDS) != 0u;
    if (!off) {
        snd_st = SND_FADE;
        snd_x = 32768;
    }
}
static __attribute__((noinline)) void snd_fade(uint32_t n)
{
    uint32_t i;
    int32_t x = snd_x, st = snd_off() ? MF_STEP : -MF_STEP;
    for (i = 0; i < n; i++) {
        uint32_t g;
        x = clamp(x + st, 0, 32768);
        g = (uint32_t)(32768 - x) << 1;
        mix_l[i] = snd_dl[i] + mulq16(mix_l[i] + wet[i] - snd_dl[i], g);
        mix_r[i] = snd_dr[i] + mulq16(mix_r[i] + wet[i] - snd_dr[i], g);
        wet[i] = 0;
    }
    snd_x = x;
}

static __attribute__((noinline)) void split_buses(uint32_t n)
{
    uint32_t i, dl = delay_split();
    uint32_t dm = (uint32_t)song.g[G_DMODE];
    uint32_t evm = dm == DMD_RAND || dm == DMD_OCTUP, ev = evm && !OVL_LITE;
    uint32_t emode = ev ? dm - DMD_RAND + 1u : 0u;
    cho_zrun(sa_c, n);
    if (ev || dlyev.x) {
        fx_buses_ev(dl, dl, sa_c, sa_d, sa_r, wet, n, emode, 0u, 0, DLY_HALF);
    } else if (!evm && (song.g[G_DMDEP] > 0 || fx.dm_dev))
        fx_buses_mod(DLY_HALF - 1u, dl, sa_c, sa_d, sa_r, wet, n, 0u, 0);
    else
        fx_buses_m(DLY_HALF - 1u, dl, sa_c, sa_d, sa_r, wet, n, 0u, 0);
    fx.cho_zs = 0;
    for (i = 0; i < n; i++)
        mix_l[i] += wet[i];
    if (mod_gon_any()) {
        mod_bus(~1u);
        rs_step(1);
        if (sv.on)
            space_vals();
    } else
        rs_x[1] = rs_x[0];
    cho_zrun_b(send_c, n);
    if (ev || dlyev_b.x)
        fx_buses_ev_b(dl, dl, send_c, send_d, send_r, wet, n, emode, 0u, 0, DLY_HALF);
    else if (!evm && (song.g[G_DMDEP] > 0 || fx_b.dm_dev))
        fx_buses_mod_b(DLY_HALF - 1u, dl, send_c, send_d, send_r, wet, n, 0u, 0);
    else
        fx_buses_m_b(DLY_HALF - 1u, dl, send_c, send_d, send_r, wet, n, 0u, 0);
    fx_b.cho_zs = 0;
    for (i = 0; i < n; i++) {
        mix_r[i] += wet[i];
        wet[i] = 0;
    }
}

static __attribute__((noinline)) void split_master(int32_t *out, uint32_t n, int32_t mg)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        out[2u * i] = (mix_l[i] * OUT4(mg)) >> 10;
        out[2u * i + 1u] = (mix_r[i] * OUT4(mg)) >> 10;
    }
    master_out(out, n, 1);
}

static void duck_run(track_t *t, int32_t *b, int32_t *d, uint32_t n);
static int32_t duck_sm[NTRK] __attribute__((section(".pool")));
static int32_t sp_knee(int32_t fl, int32_t snd)
{
    int32_t k = fl < SV_KNEE ? fl : SV_KNEE, dd = fl - snd;
    return dd <= -k ? 0 : dd >= k ? dd : (int32_t)(((int64_t)(dd + k) * (dd + k)) / (4 * k));
}
static int32_t sp_k[NLIVE][3] MXR_BSS, sp_k0[NLIVE][3] MXR_BSS;
static int32_t mx_lv[NLIVE] MXR_BSS, mx_sd[NLIVE][3] MXR_BSS;
static uint8_t mx_ok[NLIVE] MXR_BSS;
static __attribute__((noinline)) void space_tap(const int32_t *b, int32_t lvl, int32_t c, int32_t d, int32_t r, uint32_t n, part_acc_t *ac, uint8_t *on)
{
    uint32_t i, pp = (uint32_t)(on - pacc_on);
    int32_t *o = sp_k[pp];
    int32_t g = sv.sg, rg = song.g[G_RTYPE] == 4 && g > 32768 ? 32768 : g, fr = sv.ar, kc, kd, kr, jc = o[0], jd = o[1], jr = o[2];
    int32_t lq = mx_ok[pp] ? mx_lv[pp] : lvl, mv;
    if (song.g[G_RTYPE] == 4 || song.g[G_RTYPE] == 3)
        fr = (fr * (song.g[G_RTYPE] == 4 ? SV_RESO_ADD : SV_SHIM_ADD)) >> 8;
    kc = sp_knee(sv.ac, (int32_t)(((int64_t)c * g) >> 15));
    kd = sp_knee(sv.ad, (int32_t)(((int64_t)d * g) >> 15));
    kr = sp_knee(fr, (int32_t)(((int64_t)r * rg) >> 15));
    mv = lq != lvl || jc != kc || jd != kd || jr != kr;
    for (i = 0; i < 3u; i++)
        sp_k0[pp][i] = o[i];
    o[0] = kc, o[1] = kd, o[2] = kr;
    if (!(kc | kd | kr | jc | jd | jr))
        return;
    *on |= 16u;
    if (mv) {
        int32_t dl = (lvl - lq) / (int32_t)n, dc = ((kc - jc) << 8) / (int32_t)n, dd = ((kd - jd) << 8) / (int32_t)n, dr = ((kr - jr) << 8) / (int32_t)n;
        jc <<= 8, jd <<= 8, jr <<= 8;
        for (i = 0; i < n; i++) {
            int32_t x;
            lq += dl, jc += dc, jd += dd, jr += dr;
            x = clamp(LVQ(b[i], lq), -109000, 109000);
            ac->fc[i] = (x * (jc >> 8)) >> 15;
            ac->fd[i] = (x * (jd >> 8)) >> 15;
            ac->fr[i] = (x * (jr >> 8)) >> 15;
        }
        return;
    }
    for (i = 0; i < n; i++) {
        int32_t x = clamp((b[i] * (lvl >> 10)) >> 10, -109000, 109000);
        ac->fc[i] = (x * kc) >> 15;
        ac->fd[i] = (x * kd) >> 15;
        ac->fr[i] = (x * kr) >> 15;
    }
}
static inline int32_t lvl_of(int32_t trim, int32_t level)
{
    int32_t g = ((int32_t)LEVEL_Q12[trim & 127] * (int32_t)LEVEL_Q12[level & 127]) >> 12;
    return g > (int32_t)LEVEL_Q12[127] ? (int32_t)LEVEL_Q12[127] : g;
}
static __attribute__((noinline)) int32_t part_lvl(const track_t *t) { return lvl_of(t->p[P_TRIM], t->p[P_LEVEL]); }
static int32_t pfx_x[NLIVE];
enum { PFX_RUN, PFX_FADE, PFX_SKIP };
static __attribute__((noinline)) void pfx_restart(track_t *t)
{
    duck_t *k = &duck_st[TRK_IX(t)];
    t->dist_hp = DIST_OFF;
    t->dist_lp1 = t->dist_lp2 = 0;
    ins_rest(t);
    eq_rest(t);
    k->dn = k->key = k->tg = 0;
    k->cnt = 0;
    k->ph = k->on = 0;
    duck_sm[TRK_IX(t)] = 0;
}
static uint32_t pfx_mode(track_t *t, const blockstate_t *bs)
{
    uint32_t p = TRK_IX(t);
    int32_t want = (bs->mods_off & MODS_PFX) ? 32768 : 0;
    if (pfx_x[p] == want)
        return want ? PFX_SKIP : PFX_RUN;
    if (!want && pfx_x[p] == 32768)
        pfx_restart(t);
    return PFX_FADE;
}
static __attribute__((noinline)) void pfx_snap(track_t *t, const blockstate_t *bs)
{
    uint32_t p = TRK_IX(t);
    int32_t want = (bs->mods_off & MODS_PFX) ? 32768 : 0;
    if (pfx_x[p] == want)
        return;
    if (want) {
        duck_t *k = &duck_st[TRK_IX(t)];
        k->dn = k->tg = duck_sm[TRK_IX(t)] = 0, k->ph = k->on = 0;
    } else if (pfx_x[p] == 32768)
        pfx_restart(t);
    pfx_x[p] = want;
}
static __attribute__((noinline)) void pfx_mix(track_t *t, int32_t *b, int32_t *d, uint32_t n, const blockstate_t *bs)
{
    uint32_t p = TRK_IX(t), i;
    int32_t x = pfx_x[p], st = (bs->mods_off & MODS_PFX) ? MF_STEP : -MF_STEP;
    const int32_t *dry = pscr[p].dry, *dryd = pscr[p].dryd;
    for (i = 0; i < n; i++) {
        uint32_t g;
        x = clamp(x + st, 0, 32768);
        g = (uint32_t)x << 1;
        b[i] += mulq16(dry[i] - b[i], g);
        if (d)
            d[i] += mulq16(dryd[i] - d[i], g);
    }
    pfx_x[p] = x;
    if (x == 32768) {
        duck_t *k = &duck_st[TRK_IX(t)];
        k->dn = k->tg = duck_sm[TRK_IX(t)] = 0, k->ph = k->on = 0;
    }
}
static __attribute__((noinline)) void pfx_mute(uint32_t k, int32_t *b, int32_t *d, uint32_t n, int32_t tg)
{
    int32_t g0 = pf.mg[k];
    if (d) {
        perf_mute_sd(k, b, d, n, tg);
        pf.mg[k] = g0;
        perf_mute_sd(k, pscr[k].dry, pscr[k].dryd, n, tg);
    } else {
        perf_mute(k, b, n, tg);
        pf.mg[k] = g0;
        perf_mute(k, pscr[k].dry, n, tg);
    }
}
static int32_t pan_x[NLIVE];
static int32_t pan_g[NLIVE][2];
static uint8_t pan_gv[NLIVE];
static __attribute__((noinline)) int32_t pan_follow(uint32_t p, int32_t stored, int silent, int fine)
{
    int32_t tg = stored << 8, d = tg - pan_x[p];
    if (silent || (d > -16 && d < 16)) {
        pan_x[p] = tg;
        return 0;
    }
    d = fine ? d >> 3 : (d * 5) >> 4;
    pan_x[p] += clamp(d, -SPR_SL, SPR_SL);
    return 1;
}
static int32_t dist_x[NLIVE];
static int pnv_sat(const track_t *t) { return !((byp_m[TRK_IX(t)] & BY_SAT) || (mods_off & MODS_PFX)); }
static __attribute__((noinline)) int32_t dist_follow(uint32_t p, int32_t now, int silent)
{
    int32_t tg = now << 8, d = tg - dist_x[p];
    if (silent || !dist_live[p] || (d > -16 && d < 16))
        dist_x[p] = tg;
    else
        dist_x[p] += (d >> 2) > DIST_SLEW ? DIST_SLEW : ((d >> 2) < -DIST_SLEW ? -DIST_SLEW : d >> 2);
    dist_live[p] = (uint8_t)!silent;
    d = (dist_x[p] + 128) >> 8;
    return d < 0 ? 0 : (d > 127 ? 127 : d);
}
static int32_t lv_y[NLIVE];
static int32_t lv_x[NLIVE];
static __attribute__((noinline)) int32_t lvl_follow(const track_t *t, uint32_t pp, int32_t trim_st)
{
    int32_t tg = LV4(lvl_of(trim_st, t->p[P_LEVEL])) << 10, d = tg - lv_y[pp], g;
    lv_y[pp] += !dist_live[pp] || (d > -32 && d < 32) ? d : d >> 3;
    d = lv_y[pp] - lv_x[pp];
    lv_x[pp] += !dist_live[pp] || (d > -32 && d < 32) ? d : d >> 3;
    g = lv_x[pp] + (LV4(part_lvl(t)) << 10) - tg;
    return g < 0 ? 0 : g;
}
static __attribute__((noinline)) void dist_run(int32_t *s, int32_t d, int32_t *b, uint32_t n, int32_t w0, int32_t w1)
{
    int32_t i, g, k, mk, bias = 2400, b0, q0, q1, acc = 0, st, g1, k1, mk1, gs, ks, mks, ga = 0, ka = 0, mka = 0, d0q, d1q, xl;
    if (!d && (w0 > 0 || w1 > 0))
        d = 1;
    if (!d) {
        s[0] = DIST_OFF;
        return;
    }
    if (!n)
        return;
    if (s[0] == DIST_OFF) {
        s[0] = b[0];
        s[1] = s[2] = 0;
    }
    q0 = w0 >= 12 * 256 ? 32768 : (w0 < 0 ? 0 : w0 * 32 / 3);
    q1 = w1 >= 12 * 256 ? 32768 : (w1 < 0 ? 0 : w1 * 32 / 3);
    st = ((q1 - q0) << 10) / (int32_t)n;
    d0q = clamp(w0, 256, 127 * 256);
    d1q = clamp(w1, 256, 127 * 256);
    g = 4096 + (int32_t)(((int64_t)d0q * d0q) >> 15);
    g1 = 4096 + (int32_t)(((int64_t)d1q * d1q) >> 15);
    k = 32000 - ((d0q * 95) >> 8);
    k1 = 32000 - ((d1q * 95) >> 8);
    mk = 30000 - ((d0q * 120) >> 8);
    mk1 = 30000 - ((d1q * 120) >> 8);
    gs = ((g1 - g) << 10) / (int32_t)n;
    ks = ((k1 - k) << 10) / (int32_t)n;
    mks = ((mk1 - mk) << 10) / (int32_t)n;
    b0 = softclip(bias);
    xl = (g > g1 ? g : g1) > 9000 ? 57500 : 230000;
    for (i = 0; i < (int32_t)n; i++) {
        int32_t x = b[i], dry = x, y, q, gi = g + (ga >> 10), ki = k + (ka >> 10), mki = mk + (mka >> 10);
        s[0] += HP7(x - s[0]);
        x = clamp(x - s[0], -xl, xl);
        y = softclip(((x * gi) >> 12) + bias) - b0;
        s[1] += mulq15(y - s[1], ki);
        s[2] += mulq15(s[1] - s[2], ki);
        y = mulq15(s[2], mki);
        ga += gs;
        ka += ks;
        mka += mks;
        acc += st;
        q = i == (int32_t)n - 1 ? q1 : q0 + (acc >> 10);
        b[i] = q >= 32768 ? y : dry + (int32_t)(((int64_t)(y - dry) * q) >> 15);
    }
}
_Static_assert(__builtin_offsetof(track_t, dist_lp1) == __builtin_offsetof(track_t, dist_hp) + 4u && __builtin_offsetof(track_t, dist_lp2) == __builtin_offsetof(track_t, dist_hp) + 8u, "fx.c dist_run: the part's three states in a row");
static inline void track_dist_ramp(track_t *t, int32_t *b, uint32_t n, int32_t w0, int32_t w1) { dist_run(&t->dist_hp, t->p[P_DIST], b, n, w0, w1); }

typedef struct {
    track_t *t;
    int32_t *b;
    part_acc_t *acc;
    part_scr_t *scr;
    const blockstate_t *bs;
    uint32_t n, pp, fxm;
    int32_t pan_st, dist_st, trim_st, lvl, pan_mv, pq, dist_rw0;
    uint8_t spread;
} mixpart_t;

static uint16_t byp_was[NLIVE];
static __attribute__((noinline)) void fxb_mix(int32_t *b, const int32_t *dry, uint32_t n, uint32_t by)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t w = by ? (int32_t)(i + 1u) : (int32_t)(n - 1u - i);
        b[i] += ((dry[i] - b[i]) * w) / (int32_t)n;
    }
}
static int32_t byp_dry[NLIVE][2][CTL];
static __attribute__((noinline)) void fxb_save(uint32_t pp, const int32_t *b, const int32_t *d, uint32_t n)
{
    memcpy(byp_dry[pp][0], b, n * sizeof b[0]);
    if (d)
        memcpy(byp_dry[pp][1], d, n * sizeof d[0]);
}
static __attribute__((noinline)) void fxb_done(uint32_t pp, int32_t *b, int32_t *d, uint32_t n, uint32_t by)
{
    fxb_mix(b, byp_dry[pp][0], n, by);
    if (d)
        fxb_mix(d, byp_dry[pp][1], n, by);
}
static __attribute__((noinline)) uint32_t fxb_pre(uint32_t pp, uint32_t bit, const int32_t *b, const int32_t *d, uint32_t n)
{
    uint32_t by = byp_m[pp] & bit, wb = byp_was[pp] & bit;
    byp_was[pp] = (uint16_t)((byp_was[pp] & ~bit) | by);
    if (by && wb)
        return 1u;
    if (!(by | wb))
        return 0u;
    fxb_save(pp, b, d, n);
    return by ? 2u : 3u;
}
#define FXSTAGE(pp, bit, b, d, n, ...) do { \
        uint32_t s_ = fxb_pre(pp, bit, b, d, n); \
        if (s_ != 1u) { \
            __VA_ARGS__; \
            if (s_) \
                fxb_done(pp, b, d, n, s_ == 2u); \
        } \
    } while (0)

static __attribute__((noinline)) void acc_prep(const mixpart_t *m)
{
    const track_t *t = m->t;
    uint32_t sn = m->bs->snd_st != SND_OFF && !(byp_m[m->pp] & BY_SEND);
    pacc_on[m->pp] = (uint8_t)(1u | (sn && t->p[P_CHOR] ? 2u : 0u) | (sn && t->p[P_DLY] ? 4u : 0u) | (sn && t->p[P_REV] ? 8u : 0u));
}

#define SPG_N 8
static int32_t sp_cur[NLIVE][SPG_N] __attribute__((section(".pool")));
static int32_t sp_prv[NLIVE][SPG_N] MXR_BSS;
static uint8_t sp_go[NLIVE] MXR_BSS;
static uint8_t sp_ok[NLIVE] MXR_BSS;
static uint8_t mx_was[NLIVE] __attribute__((unused)) MXR_BSS;
static int32_t mx_dl[NLIVE] __attribute__((section(".pool")));
static int16_t mx_dg[NLIVE][4] __attribute__((section(".pool")));
#define PG_BEND(i) ((int32_t)(((i) + 1) * (31 - (i)) * (31 - (i))) << 1)
#define LV_BEND(e, i) (((((e) >> 5) * ((i) + 1) * (31 - (i)) >> 5) * (31 - (i))) >> 5)
#define MIX_TOP 0x60000
static __attribute__((noinline)) void mix_top(int32_t *b)
{
    int32_t *e = b + CTL;
    for (; b < e; b++)
        *b = clamp(*b, -MIX_TOP, MIX_TOP);
}
static __attribute__((noinline)) int32_t mix_ramp(const mixpart_t *m, int32_t pk, int32_t gl, int32_t gr, int32_t lvl, int32_t c, int32_t d, int32_t r)
{
    const int32_t *b = m->b;
    part_acc_t *ac = m->acc;
    uint32_t n = m->n, pp = m->pp;
    uint32_t on = pacc_on[pp];
    int32_t gl0 = pan_gv[pp] ? pan_g[pp][0] : gl, gr0 = pan_gv[pp] ? pan_g[pp][1] : gr, ni = (int32_t)n, i, xmax = 1;
    int32_t glq = gl0 << 16, grq = gr0 << 16, dgl = ((gl - gl0) << 16) / ni, dgr = ((gr - gr0) << 16) / ni;
    int32_t lq = mx_lv[pp], dl = (lvl - mx_lv[pp]) / ni, le = mx_dl[pp] - (lvl - mx_lv[pp]);
    int32_t lgl = mx_dg[pp][0] - (gl - gl0), lgr = mx_dg[pp][1] - (gr - gr0);
    int32_t cq = mx_sd[pp][0] << 8, dq = mx_sd[pp][1] << 8, rq = mx_sd[pp][2] << 8;
    int32_t dc = ((c - mx_sd[pp][0]) << 8) / ni, dd = ((d - mx_sd[pp][1]) << 8) / ni, dr = ((r - mx_sd[pp][2]) << 8) / ni;
    for (i = 0; i < 3; i++)
        xmax = mx_sd[pp][i] > xmax ? mx_sd[pp][i] : xmax;
    xmax = c > xmax ? c : xmax;
    xmax = d > xmax ? d : xmax;
    xmax = r > xmax ? r : xmax;
    xmax = 0x7FFFFFFF / (xmax | 1);
    for (i = 0; i < ni; i++) {
        int32_t x, a, xs, l, sc, sd, sr, gli, gri;
        lq += dl; cq += dc; dq += dd; rq += dr; glq += dgl; grq += dgr;
        if (i == ni - 1) {
            l = lvl, sc = c, sd = d, sr = r, gli = gl, gri = gr;
        } else {
            l = lq + LV_BEND(le, i), l = l < 0 ? 0 : l, sc = cq >> 8, sd = dq >> 8, sr = rq >> 8, gli = (glq + lgl * PG_BEND(i)) >> 16, gri = (grq + lgr * PG_BEND(i)) >> 16;
        }
        x = LVQ(b[i], l);
        a = x < 0 ? -x : x;
        xs = clamp(x, -xmax, xmax);
        if (a > pk)
            pk = a;
        if (on & 2u)
            ac->sc[i] = mulq15(xs, sc);
        if (on & 4u)
            ac->sd[i] = mulq15(xs, sd);
        if (on & 8u)
            ac->sr[i] = mulq15(xs, sr);
        ac->l[i] = mul_q12(x, gli);
        ac->r[i] = mul_q12(x, gri);
    }
    return pk;
}

static int32_t dist_rs[NLIVE][3];
static void dist_swap(track_t *t, int32_t *r)
{
    int32_t a = t->dist_hp, b = t->dist_lp1, c = t->dist_lp2;
    t->dist_hp = r[0], t->dist_lp1 = r[1], t->dist_lp2 = r[2];
    r[0] = a, r[1] = b, r[2] = c;
}
static __attribute__((noinline)) void track_dist_lr(track_t *t, int32_t *b, int32_t *d, uint32_t n, uint32_t ramp, int32_t w0, int32_t w1)
{
    uint32_t i, k = TRK_IX(t);
    int32_t *rs = dist_rs[k];
    if (!t->p[P_DIST] && !(ramp && (w0 > 0 || w1 > 0))) {
        t->dist_hp = rs[0] = DIST_OFF;
        return;
    }
    sprw_t q;
    spread_iw(t, &q, n);
    if (t->dist_hp == DIST_OFF)
        rs[0] = DIST_OFF;
    for (i = 0; i < n; i++) {
        int32_t sd = ramp ? (d[i] << 1) - b[i] : d[i];
        int32_t x = (int32_t)(((int64_t)sd * (q.w += q.dw)) >> 16), l = b[i] + x, r = b[i] - x;
        b[i] = l;
        d[i] = r;
    }
    for (i = 0; i < 2u; i++) {
        if (i)
            dist_swap(t, rs);
        if (ramp)
            track_dist_ramp(t, i ? d : b, n, w0, w1);
        else
            track_dist(t, i ? d : b, n);
        if (i)
            dist_swap(t, rs);
    }
    spread_join(k, &q, b, d, n, ramp);
}

static void tail_end(const track_t *t, int32_t *b, int32_t *d, uint32_t n, uint32_t pp);
static __attribute__((noinline)) void spread_fx(track_t *t, int32_t *b, int32_t *d, uint32_t n, uint32_t pp)
{
    FXSTAGE(pp, BY_SAT, b, d, n, track_dist_lr(t, b, d, n, 0, 0, 0));
    FXSTAGE(pp, BY_INS, b, d, n,
            if (t->p[P_ITYPE] | t->ins_run)
                track_insert_lr(t, b, d, n));
    FXSTAGE(pp, BY_EQ, b, d, n,
            if (EQ_ON(t)) {
                track_eq(t, b, n, 0u);
                track_eq(t, d, n, 1u);
            });
    tail_end(t, b, d, n, pp);
}
static __attribute__((noinline)) void spread_duck(track_t *t, int32_t *b, int32_t *d, uint32_t n, uint32_t pp)
{
    FXSTAGE(pp, BY_DUCK, b, d, n, duck_run(t, b, d, n));
}
static __attribute__((noinline)) void mix_spread(track_t *t, int32_t *b, uint32_t n, uint32_t fxm, int32_t pan, const mixpart_t *m)
{
    part_acc_t *ac = m->acc;
    const blockstate_t *bs = m->bs;
    part_scr_t *sc = m->scr;
    int32_t *d = sc->sbuf;
    uint32_t i;
    int32_t lvl = m->lvl >> 8, s = spr_x[m->pp];
    int32_t pa = clamp(pan - s, -64 * 256, 63 * 256), pb = clamp(pan + s, -64 * 256, 63 * 256);
    int32_t gla = 4096 - (pa > 0 ? pa >> 2 : 0), gra = 4096 + (pa < 0 ? pa >> 2 : 0);
    int32_t glb = 4096 - (pb > 0 ? pb >> 2 : 0), grb = 4096 + (pb < 0 ? pb >> 2 : 0);
    int32_t glm = (gla + glb) >> 1, grm = (gra + grb) >> 1, gld = (gla - glb) >> 1, grd = (gra - grb) >> 1;
    int32_t c = t->p[P_CHOR] * 258, dl = t->p[P_DLY] * 258, r = t->p[P_REV] * 258, pk = t->peak;
    int32_t xmax;
    if (bs->snd_st == SND_OFF || (byp_m[m->pp] & BY_SEND))
        c = dl = r = 0;
    xmax = c > dl ? c : dl;
    xmax = 0x7FFFFFFF / ((xmax > r ? xmax : r) | 1);
    for (i = 0; i < n; i++)
        d[i] = (d[i] << 1) - b[i];
    if (fxm == PFX_FADE) {
        memcpy(sc->dry, b, n * sizeof b[0]);
        memcpy(sc->dryd, d, n * sizeof d[0]);
    }
    if (fxm != PFX_SKIP)
        spread_fx(t, b, d, n, m->pp);
    if ((bs->pf_mute >> m->pp) & 1u) {
        if (fxm == PFX_FADE)
            pfx_mute(m->pp, b, d, n, bs->mute_tg[m->pp]);
        else
            perf_mute_sd(m->pp, b, d, n, bs->mute_tg[m->pp]);
    }
    if (fxm != PFX_SKIP && duck_st[TRK_IX(t)].ph)
        spread_duck(t, b, d, n, m->pp);
    if (fxm == PFX_FADE)
        pfx_mix(t, b, d, n, bs);
    mix_top(b);
    mix_top(d);
    for (i = 0; i < n; i++) {
        int32_t x = (b[i] * LV4(lvl)) >> 10, a = x < 0 ? -x : x, y = (d[i] * LV4(lvl)) >> 10;
        int32_t xs = clamp(x, -xmax, xmax);
        if (a > pk)
            pk = a;
        if (c)
            ac->sc[i] = mulq15(xs, c);
        if (dl)
            ac->sd[i] = mulq15(xs, dl);
        if (r)
            ac->sr[i] = mulq15(xs, r);
        x = clamp(x, -524287, 524287);
        y = clamp(y, -1048575, 1048575);
        ac->l[i] = ((x * glm) >> 12) + ((y * gld) >> 12);
        ac->r[i] = ((x * grm) >> 12) + ((y * grd) >> 12);
    }
    t->peak = pk;
    if (bs->sp_tap)
        space_tap(b, m->lvl, c, dl, r, n, ac, &pacc_on[m->pp]);
}

static void spread_post(uint32_t pp, uint32_t n, const blockstate_t *bs);
static __attribute__((noinline)) void spread_run(mixpart_t *m, uint32_t fxm, int32_t pan)
{
    track_t *t = m->t;
    uint32_t pp = m->pp, n = m->n;
    int32_t *b = m->b, hp = 0, hpr = 0, di = t->p[P_DIST];
    if (!sp_ok[pp]) {
        ins_r[pp] = ins[pp];
        dist_rs[pp][0] = t->dist_hp, dist_rs[pp][1] = t->dist_lp1, dist_rs[pp][2] = t->dist_lp2;
        spr_u[pp] = SPR_U;
    }
    {
        uint32_t u = spr_u[pp] & 15u;
        spr_u[pp] = (uint8_t)(u << 4 | (spr_o[pp] < 0 ? u - (u > 0u) : u + (u < SPR_U)));
    }
    volatile int sat = fxm == PFX_RUN && !(byp_m[pp] & BY_SAT) && m->dist_rw0 != dist_x[pp];
    if (sat) {
        track_dist_lr(t, b, m->scr->sbuf, n, 1u, m->dist_rw0, dist_x[pp]);
        hp = t->dist_hp;
        hpr = dist_rs[TRK_IX(t)][0];
        t->p[P_DIST] = 0;
    }
    mix_spread(t, b, n, fxm, pan, m);
    if (sat) {
        t->p[P_DIST] = (int16_t)di;
        t->dist_hp = hp;
        dist_rs[TRK_IX(t)][0] = hpr;
    }
    {
        int32_t *q = sp_cur[pp];
        q[0] = m->lvl, q[1] = 0, q[2] = t->p[P_CHOR], q[3] = t->p[P_DLY], q[4] = t->p[P_REV], q[5] = spr_x[pp];
        q[6] = pan, q[7] = m->bs->snd_st == SND_OFF || (byp_m[pp] & BY_SEND) != 0u;
    }
    sp_go[pp] = mx_ok[pp] && pan_gv[pp] ? 2 : 1;
    pan_gv[pp] = 0;
    mx_ok[pp] = 0;
}
static __attribute__((noinline)) void spread_run_own(mixpart_t *m, uint32_t fxm, int32_t pan)
{
    static const uint8_t ID[3] = {P_CHOR, P_DLY, P_REV};
    track_t *t = m->t;
    int32_t f = pnp[m->pp].f, pk = t->peak;
    int16_t k[3];
    uint32_t i;
    m->lvl = (int32_t)(((uint32_t)m->lvl << 10) / (uint32_t)f) << 2;
    for (i = 0; i < 3u; i++) {
        k[i] = t->p[ID[i]];
        t->p[ID[i]] = (int16_t)((k[i] * f + 2048) >> 12);
    }
    spread_run(m, fxm, pan);
    for (i = 0; i < 3u; i++)
        t->p[ID[i]] = k[i];
    if (t->peak > pk) {
        t->peak = (t->peak >> 12) * f + (((t->peak & 4095) * f) >> 12);
        if (t->peak < pk)
            t->peak = pk;
    }
}
static void spread_gains(uint32_t pp, const int32_t *q, int32_t *g)
{
    int32_t s = q[5], pa = clamp(q[6] - s, -64 * 256, 63 * 256), pb = clamp(q[6] + s, -64 * 256, 63 * 256);
    int32_t gla = 4096 - (pa > 0 ? pa >> 2 : 0), gra = 4096 + (pa < 0 ? pa >> 2 : 0);
    int32_t glb = 4096 - (pb > 0 ? pb >> 2 : 0), grb = 4096 + (pb < 0 ? pb >> 2 : 0);
    (void)pp;
    g[0] = q[0];
    g[1] = q[7] ? 0 : q[2] * 258, g[2] = q[7] ? 0 : q[3] * 258, g[3] = q[7] ? 0 : q[4] * 258;
    g[4] = (gla + glb) >> 1, g[5] = (gra + grb) >> 1, g[6] = (gla - glb) >> 1, g[7] = (gra - grb) >> 1;
}
static __attribute__((noinline)) void mix_from_spread(uint32_t pp)
{
    int32_t g[8];
    spread_gains(pp, sp_prv[pp], g);
    mx_lv[pp] = g[0], mx_sd[pp][0] = g[1], mx_sd[pp][1] = g[2], mx_sd[pp][2] = g[3], pan_g[pp][0] = g[4], pan_g[pp][1] = g[5];
    mx_ok[pp] = pan_gv[pp] = 1;
}
static __attribute__((noinline)) void spread_post(uint32_t pp, uint32_t n, const blockstate_t *bs)
{
    int32_t *q = sp_cur[pp], *pq = sp_prv[pp];
    uint32_t k, mv = 0, pl = sp_go[pp] > 1u && !sp_ok[pp];
    if (!sp_go[pp]) {
        sp_ok[pp] = 0;
        return;
    }
    sp_go[pp] = 0;
    for (k = 0; k < SPG_N; k++)
        mv |= (uint32_t)(q[k] != pq[k]);
    if (pl)
        mv = sp_ok[pp] = 1;
    int16_t *dg = mx_dg[pp];
    if (!sp_ok[pp])
        mx_dl[pp] = 0, dg[0] = dg[1] = dg[2] = dg[3] = 0;
    if ((mv || mx_dl[pp] || (dg[0] | dg[1] | dg[2] | dg[3])) && sp_ok[pp]) {
        int32_t cur[8], prv[8], lg[4];
        spread_gains(pp, q, cur);
        if (pl)
            prv[0] = mx_lv[pp], prv[1] = mx_sd[pp][0], prv[2] = mx_sd[pp][1], prv[3] = mx_sd[pp][2], prv[4] = pan_g[pp][0], prv[5] = pan_g[pp][1], prv[6] = prv[7] = 0;
        else
            spread_gains(pp, pq, prv);
        for (k = 0, mv = (uint32_t)(mx_dl[pp] != 0); k < 8u; k++)
            mv |= (uint32_t)(cur[k] != prv[k]);
        for (k = 0; k < 4u; k++) {
            int32_t w = cur[k + 4u] - prv[k + 4u];
            lg[k] = dg[k] - w;
            mv |= (uint32_t)dg[k];
            dg[k] = (int16_t)w;
        }
        if (mv) {
            part_acc_t *ac = &pacc[pp];
            const int32_t *b = pscr[pp].buf, *d = pscr[pp].sbuf;
            int32_t ni = (int32_t)n, xmax = 1, i;
            int32_t lq = prv[0], dlq = (cur[0] - prv[0]) / ni, le = mx_dl[pp] - (cur[0] - prv[0]);
            int32_t cq = prv[1] << 8, dcq = ((cur[1] - prv[1]) << 8) / ni, eq = prv[2] << 8, deq = ((cur[2] - prv[2]) << 8) / ni, rq = prv[3] << 8, drq = ((cur[3] - prv[3]) << 8) / ni;
            int32_t aq = prv[4] << 16, daq = ((cur[4] - prv[4]) << 16) / ni, bq = prv[5] << 16, dbq = ((cur[5] - prv[5]) << 16) / ni;
            int32_t gq = prv[6] << 16, dgq = ((cur[6] - prv[6]) << 16) / ni, hq = prv[7] << 16, dhq = ((cur[7] - prv[7]) << 16) / ni;
            uint32_t on = pacc_on[pp] | (prv[1] ? 2u : 0u) | (prv[2] ? 4u : 0u) | (prv[3] ? 8u : 0u);
            for (k = 1; k < 4u; k++) {
                xmax = prv[k] > xmax ? prv[k] : xmax;
                xmax = cur[k] > xmax ? cur[k] : xmax;
            }
            pacc_on[pp] = (uint8_t)on;
            xmax = 0x7FFFFFFF / (xmax | 1);
            for (i = 0; i < ni; i++) {
                int32_t x, y, l = cur[0], ga = cur[4], gb = cur[5], gc = cur[6], gd = cur[7];
                lq += dlq, cq += dcq, eq += deq, rq += drq;
                if (i != ni - 1) {
                    l = lq + LV_BEND(le, i), l = l < 0 ? 0 : l;
                    aq += daq, bq += dbq, gq += dgq, hq += dhq;
                    k = (uint32_t)PG_BEND(i);
                    ga = (aq + lg[0] * (int32_t)k) >> 16, gb = (bq + lg[1] * (int32_t)k) >> 16, gc = (gq + lg[2] * (int32_t)k) >> 16, gd = (hq + lg[3] * (int32_t)k) >> 16;
                } else {
                    cq = cur[1] << 8, eq = cur[2] << 8, rq = cur[3] << 8;
                }
                x = LVQ(b[i], l);
                y = LVQ(d[i], l);
                if (on & 14u) {
                    int32_t xs = clamp(x, -xmax, xmax);
                    if (on & 2u)
                        ac->sc[i] = mulq15(xs, cq >> 8);
                    if (on & 4u)
                        ac->sd[i] = mulq15(xs, eq >> 8);
                    if (on & 8u)
                        ac->sr[i] = mulq15(xs, rq >> 8);
                }
                ac->l[i] = mul_q12(x, ga) + mul_q12(y, gc);
                ac->r[i] = mul_q12(x, gb) + mul_q12(y, gd);
            }
            if (bs->sp_tap) {
                mx_lv[pp] = prv[0], mx_sd[pp][0] = prv[1], mx_sd[pp][1] = prv[2], mx_sd[pp][2] = prv[3];
                mx_ok[pp] = 1;
                memcpy(sp_k[pp], sp_k0[pp], sizeof sp_k[0]);
                space_tap(b, cur[0], cur[1], cur[2], cur[3], n, ac, &pacc_on[pp]);
                mx_ok[pp] = 0;
            }
        }
    }
    mx_dl[pp] = sp_ok[pp] ? (pl ? q[0] - mx_lv[pp] : q[0] - pq[0]) : 0;
    for (k = 0; k < SPG_N; k++)
        pq[k] = q[k];
    sp_ok[pp] = 1;
}

static uint8_t sc_midi[4] = {SC_CH_DEF, SC_NOTE_DEF, SC_CH_DEF, SC_NOTE_DEF};
static uint32_t duck_note(uint32_t ch, uint32_t note, uint32_t on, uint32_t plays)
{
    uint32_t i, swallow = 0;
    for (i = 0; i < NSHOWN; i++) {
        uint32_t n = sc_midi[2u * i + 1u];
        if (trk[i].p[P_DKSRC] != 2 || sc_midi[2u * i] != ch || (n && note != n))
            continue;
        if (on && (trk[i].p[P_DKDEP] > 0 || trk[i].mdk))
            duck_st[i].ph = 1;
        swallow |= (uint32_t)(n != 0) | (plays ^ 1u);
    }
    return swallow;
}
#define DUCK_KEY_FS 16384
static void duck_start(void)
{
    uint32_t i;
    for (i = 0; i < NTRK; i++)
        duck_st[i].run = 0;
}
static __attribute__((noinline)) void duck_pump(uint32_t adv)
{
    uint32_t i;
    for (i = 0; i < NSHOWN; i++) {
        duck_t *k = &duck_st[i];
        uint32_t period, on = trk[i].p[P_DKDEP] > 0 || trk[i].mdk;
        if (trk[i].p[P_DKSRC] != 0) {
            k->run = 0;
            continue;
        }
        if (!adv)
            continue;
        period = div_samples((uint32_t)clamp(trk[i].p[P_DKRATE], 0, 16));
        period = period ? period : 1u;
        if (!k->run) {
            k->run = 1;
            k->pos = 0;
            k->ph = on ? 1 : k->ph;
            continue;
        }
        k->pos += adv;
        if (k->pos >= period) {
            k->pos -= period;
            if (k->pos >= period)
                k->pos = 0;
            k->ph = on ? 1 : k->ph;
        }
    }
}
static __attribute__((noinline)) void duck_part(track_t *t, const int32_t *b, uint32_t n, const blockstate_t *bs)
{
    uint32_t id = TRK_IX(t), o = id ^ 1u, i;
    duck_t *k = &duck_st[id];
    if (trk[o].p[P_DKSRC] == 1) {
        int32_t pk = 0, c;
        if (b)
            for (i = 0; i < n; i++) {
                int32_t a = b[i] < 0 ? -b[i] : b[i];
                if (a > pk)
                    pk = a;
            }
        pk = ((pk >> 2) * part_lvl(t)) >> 10;
        pk = pk > 32767 ? 32767 : pk;
        c = (int32_t)(n * 32768u / (n + (pk > k->key ? 88u : 2646u)));
        k->key += ((pk - k->key) * c) >> 15;
    }
    if (t->p[P_DKSRC] == 1 && t->p[P_DKDEP] > 0) {
        int32_t thr = clamp(t->p[P_DKTHR], 0, 100) * (DUCK_KEY_FS / 100), kv = bs->duck_key[o], raw = 0;
        int32_t top = (int32_t)((uint32_t)clamp(t->p[P_DKDEP], 0, 100) << 16) / 100;
        if (kv > thr && thr < DUCK_KEY_FS) {
            int32_t f = ((kv - thr) << 12) / (DUCK_KEY_FS - thr);
            raw = (top * (f > 4096 ? 4096 : f)) >> 12;
        }
        k->on = raw > 0;
        k->tg = raw;
        if (raw > 0 || k->tg || k->dn)
            k->ph = 4;
    } else if (k->ph == 4)
        k->ph = 3;
}
typedef struct { int32_t top, as, rs, ek; } duck_nv_t;
static __attribute__((noinline)) void duck_nums(const track_t *t, duck_t *k, duck_nv_t *o)
{
    int32_t rl = (int32_t)(duck_rls_ms(t->p[P_DKRLS]) * 441u);
    int32_t top = (int32_t)((uint32_t)clamp(t->p[P_DKDEP], 0, 100) << 16) / 100;
    int32_t as = top / (clamp(t->p[P_DKATK], 1, 100) * 441 / 10), rs = top / (rl / 10);
    o->top = top;
    o->ek = t->p[P_DKCRV] ? 31457280 / rl : 0;
    if (as < 1)
        as = 1;
    if (rs < 1)
        rs = 1;
    if (k->ph == 4 && t->p[P_DKSRC] != 1)
        k->ph = 3;
    if (k->ph == 4) {
        int32_t x = (k->tg - k->dn) / (int32_t)CTL;
        as = x >= 0 && x < as ? x + 1 : as;
        rs = x <= 0 && -x < rs ? 1 - x : rs;
    }
    o->as = as;
    o->rs = rs;
}
static __attribute__((noinline)) void duck_run(track_t *t, int32_t *b, int32_t *d, uint32_t n)
{
    duck_t *k = &duck_st[TRK_IX(t)];
    int32_t *sm = &duck_sm[TRK_IX(t)], ds = *sm;
    duck_nv_t v;
    int32_t top, as, rs, ek;
    uint32_t i;
    duck_nums(t, k, &v);
    top = v.top, as = v.as, rs = v.rs, ek = v.ek;
    for (i = 0; i < n; i++) {
        if (k->ph == 4) {
            if (k->dn < k->tg) {
                k->dn += as;
                if (k->dn > k->tg)
                    k->dn = k->tg;
            } else if (k->dn > k->tg) {
                k->dn -= ek ? (((k->dn * ek) >> 20) | 1) : rs;
                if (k->dn < k->tg)
                    k->dn = k->tg;
            }
            if (!(k->dn | k->tg | k->on | ds))
                k->ph = 0;
        } else if (k->ph == 1) {
            if (k->dn >= top) {
                k->ph = 3;
            } else {
                k->dn += as;
                if (k->dn > top)
                    k->dn = top;
            }
        } else if (k->ph == 3) {
            k->dn -= ek ? (((k->dn * ek) >> 20) | 1) : rs;
            if (k->dn <= 0) {
                k->dn = 0;
                if (!ds)
                    k->ph = 0;
            }
        }
        ds += (k->dn * 16 - ds) >> 4;
        if (b && ds) {
            int32_t g = ((1 << 20) - ds) >> 8;
            b[i] = ((b[i] >> 2) * g) >> 10;
            if (d)
                d[i] = ((d[i] >> 2) * g) >> 10;
        }
    }
    *sm = ds;
}

static const uint8_t KN_ID[] = {P_E0, P_E0 + 1, P_E0 + 2, P_E0 + 3, P_E0 + 4, P_E0 + 5, P_E0 + 6, P_E0 + 7, P_LD_PIT, P_ED_PIT, P_LD_SHP, P_ED_SHP,
                                XW_BASE + X_LFO1LVL, XW_BASE + X_LFO2LVL, P_FREEC, P_KTRK, XW_BASE + X_KTRK2, P_RES2, P_DRV2, P_BLEND, XW_BASE + X_SUBLVL, XW_BASE + X_SUBCLEAN, P_CHOR, P_DLY, P_REV,
                                XW_BASE + X_ODRV, XW_BASE + X_NCOL, XW_BASE + X_NLVL};
#define KN_N (sizeof KN_ID / sizeof KN_ID[0])
typedef struct {
    int8_t x[KN_N], keep[KN_N];
    uint32_t on;
    uint8_t eng;
} knob_t;
static knob_t knobs[NLIVE];
static __attribute__((noinline)) void knob_open(track_t *t, uint32_t pp)
{
    knob_t *q = &knobs[pp];
    uint32_t k, live = dist_live[pp] && q->eng == t->engine;
    q->eng = t->engine;
    q->on = 0;
    for (k = 0; k < KN_N; k++) {
        uint32_t id = KN_ID[k];
        int32_t v = t->p[id], d = v - q->x[k], sl;
        if (!d)
            continue;
        if (live && d && !(id == P_E0 && t->engine == ENGI_WAVE)) {
            const param_desc_t *pd = track_desc(t, id);
            sl = 1 + (pd->max - pd->min) / 40;
            if (!pd->names && pd->fmt != F_ENUM && pd->fmt != F_ONOFF && (d > sl || d < -sl)) {
                q->keep[k] = (int8_t)v;
                q->on |= 1u << k;
                v = q->x[k] + (d > 0 ? sl : -sl);
                t->p[id] = (int16_t)v;
            }
        }
        q->x[k] = (int8_t)v;
    }
}
static __attribute__((noinline)) void knob_close(track_t *t)
{
    knob_t *q = &knobs[TRK_IX(t)];
    uint32_t k;
    for (k = 0; q->on; k++, q->on >>= 1)
        if (q->on & 1u)
            t->p[KN_ID[k]] = q->keep[k];
}
static inline __attribute__((always_inline)) void part_open(mixpart_t *m, track_t *t, uint32_t n, const blockstate_t *bs)
{
    int32_t *b = pscr[PART_OF(t)].buf;
    m->t = t;
    m->n = n;
    m->b = b;
    m->pp = TRK_IX(t);
    m->acc = &pacc[m->pp];
    m->scr = &pscr[m->pp];
    m->bs = bs;
    pacc_on[m->pp] = 0;
    m->pan_st = t->p[P_PAN];
    m->trim_st = t->p[P_TRIM];
    m->dist_st = t->p[P_DIST];
    mod_begin(t);
    knob_open(t, m->pp);
    {
        int32_t s = (t->p[P_SPRD] + 1) >> 1 << 8, x = spr_x[m->pp];
        pnp_t *q = &pnp[m->pp];
        s = s > 0 ? s : 0;
        q->sp = dist_live[m->pp] && m->scr->spread_on;
        q->s0 = dist_live[m->pp] ? q->s0 + clamp(s - q->s0, -SPR_SL, SPR_SL) : s;
        if (pn[m->pp].fl & PNF_PAN)
            s = 64 << 8;
        spr_o[m->pp] = !dist_live[m->pp] ? s : x ? x : spr_o[m->pp] > 0 ? -SPR_HOLD : spr_o[m->pp] + (spr_o[m->pp] < 0);
        spr_x[m->pp] = dist_live[m->pp] ? x + clamp(s - x, -SPR_SL, SPR_SL) : s;
    }
    m->spread = pscr[m->pp].spread_on = (spr_x[m->pp] | spr_o[m->pp]) != 0 && (trk_vmode(t) == V_POLY || UNI_STACKED(t->p)) && !bs->dm_split;
    if ((pn[m->pp].fl & (PNF_PAN | PNF_SAT)) | pnp[m->pp].on | (uint32_t)(spr_x[m->pp] != pnp[m->pp].s0))
        pnv_open(t, spr_x[m->pp], (dist_live[m->pp] ? pan_x[m->pp] : m->pan_st * 256) + (t->p[P_PAN] - m->pan_st) * 256, m->spread);
}
static inline __attribute__((always_inline)) int part_sounds(track_t *t, uint32_t nr)
{
    if (nr)
        t->tail = 64;
    else if (!(t->p[P_DIST] | t->p[P_ITYPE] | t->p[P_EQLG] | t->p[P_EQMG] | t->p[P_EQHG]) ||
             pfx_x[TRK_IX(t)] == 32768) {
        t->tail = 0;
        return 0;
    } else if (!t->tail || !--t->tail)
        return 0;
    return 1;
}
static __attribute__((noinline)) int part_voice(mixpart_t *m, track_t *t, uint32_t n, const blockstate_t *bs)
{
    part_open(m, t, n, bs);
    return part_sounds(t, track_render(t, m->b, n));
}

static __attribute__((noinline)) void part_rest(mixpart_t *m)
{
    track_t *t = m->t;
    uint32_t n = m->n, pp = m->pp;
    int32_t pan_st = m->pan_st;
    if (t->eqlv)
        eq_rest(t);
    pfx_snap(t, m->bs);
    if (!(m->bs->mods_off & MODS_PFX)) {
        if (t->p[P_DKSRC] == 1 || trk[TRK_IX(t) ^ 1u].p[P_DKSRC] == 1)
            duck_part(t, 0, n, m->bs);
        if (duck_st[TRK_IX(t)].ph)
            duck_run(t, 0, 0, n);
    }
    hold_rest(t);
    if (t->ins_run && !t->p[P_ITYPE])
        ins_rest(t);
    if ((m->bs->pf_mute >> pp) & 1u)
        perf_mute_rest(pp, m->bs->mute_tg[pp]);
    pan_follow(pp, pan_st, 1, 0);
    dist_follow(pp, t->p[P_DIST], 1);
    pan_gv[pp] = 0;
    mx_ok[pp] = 0;
    sp_go[pp] = 0;
    knob_close(t);
    if (MODW(t).on)
        mod_end(t);
}

static __attribute__((noinline)) void fxb_sends(uint32_t pp)
{
    byp_was[pp] = (uint16_t)((byp_was[pp] & ~BY_SEND) | (byp_m[pp] & BY_SEND));
}
static uint8_t tl_a[NLIVE] __attribute__((section(".pool")));
static __attribute__((noinline)) void tail_end(const track_t *t, int32_t *b, int32_t *d, uint32_t n, uint32_t pp)
{
    int32_t a0 = tl_a[pp], a1 = t->tail < 17u ? 17 - (int32_t)t->tail : a0 > 4 ? a0 - 4 : 0;
    uint32_t i;
    if (!(a0 | a1))
        return;
    tl_a[pp] = (uint8_t)(a1 > 15 ? 0 : a1);
    for (i = 0; i < n; i++) {
        int32_t g = (512 - a0 * 32 - (a1 - a0) * (int32_t)(i + 1u)) << 6;
        b[i] = (int32_t)(((int64_t)b[i] * g) >> 15);
        if (d)
            d[i] = (int32_t)(((int64_t)d[i] * g) >> 15);
    }
}
static __attribute__((noinline)) void plain_fx(track_t *t, int32_t *b, uint32_t n, uint32_t pp, int32_t rw0)
{
    FXSTAGE(pp, BY_SAT, b, (int32_t *)0, n,
            if (rw0 != dist_x[pp])
                track_dist_ramp(t, b, n, rw0, dist_x[pp]);
            else
                track_dist(t, b, n));
    FXSTAGE(pp, BY_INS, b, (int32_t *)0, n,
            if (t->p[P_ITYPE] | t->ins_run)
                track_insert(t, b, n));
    FXSTAGE(pp, BY_EQ, b, (int32_t *)0, n,
            if (EQ_ON(t))
                track_eq(t, b, n, 0u));
    tail_end(t, b, 0, n, pp);
}
static __attribute__((noinline)) void part_fx(mixpart_t *m)
{
    track_t *t = m->t;
    int32_t *b = m->b;
    uint32_t n = m->n, pp = m->pp, fxm;
    int32_t pan_mv, pq;
    m->lvl = lvl_follow(t, pp, m->trim_st);
    pan_mv = pan_follow(pp, m->pan_st, 0, m->spread);
    pq = pan_x[pp] + ((t->p[P_PAN] - m->pan_st) << 8);
    {
        int32_t dw0 = dist_x[pp], dlv = dist_live[pp];
        t->p[P_DIST] = (int16_t)dist_follow(pp, t->p[P_DIST], 0);
        m->dist_rw0 = dlv ? dw0 : dist_x[pp];
    }
    fxb_sends(pp);
    fxm = pfx_mode(t, m->bs);
    if (fxm != PFX_SKIP && (t->p[P_DKSRC] == 1 || trk[TRK_IX(t) ^ 1u].p[P_DKSRC] == 1))
        duck_part(t, b, n, m->bs);
    if (m->spread) {
        acc_prep(m);
        if (pnp[pp].on & PNO_PAN)
            spread_run_own(m, fxm, pq);
        else
            spread_run(m, fxm, pq);
    } else {
        if (fxm == PFX_FADE)
            memcpy(pscr[pp].dry, b, n * sizeof b[0]);
        if (fxm != PFX_SKIP) {
            plain_fx(t, b, n, pp, m->dist_rw0);
        }
        if ((m->bs->pf_mute >> pp) & 1u) {
            if (fxm == PFX_FADE)
                pfx_mute(pp, b, 0, n, m->bs->mute_tg[pp]);
            else
                perf_mute(pp, b, n, m->bs->mute_tg[pp]);
        }
        if (fxm != PFX_SKIP && duck_st[TRK_IX(t)].ph)
            FXSTAGE(pp, BY_DUCK, b, (int32_t *)0, n, duck_run(t, b, 0, n));
        if (fxm == PFX_FADE)
            pfx_mix(t, b, 0, n, m->bs);
    }
    m->fxm = fxm;
    m->pan_mv = pan_mv;
    m->pq = pq;
}

static __attribute__((noinline)) void part_mix(const mixpart_t *m)
{
    track_t *t = m->t;
    int32_t *b = m->b;
    part_acc_t *ac = m->acc;
    const blockstate_t *bs = m->bs;
    uint32_t n = m->n, pp = m->pp, i;
    int32_t pq = m->pq;
    if (!m->spread) {
        int32_t lvl = m->lvl, l4 = lvl >> 10;
        int32_t gl = 4096 - (pq > 0 ? pq >> 2 : 0), gr = 4096 + (pq < 0 ? pq >> 2 : 0);
        int32_t c = t->p[P_CHOR] * 258, d = t->p[P_DLY] * 258, r = t->p[P_REV] * 258, pk = t->peak;
        uint32_t mv;
        if (bs->snd_st == SND_OFF || (byp_m[pp] & BY_SEND))
            c = d = r = 0;
        if (sp_ok[pp] && !mx_ok[pp])
            mix_from_spread(pp);
        if (bs->dm_split) {
            gl = t == trk ? 4096 : 0;
            gr = 4096 - gl;
            pan_gv[pp] = 0;
        }
        int32_t xmax = c > d ? c : d;
        xmax = 0x7FFFFFFF / ((xmax > r ? xmax : r) | 1);
        acc_prep(m);
        mix_top(b);
        if (!mx_ok[pp])
            mx_dl[pp] = 0;
        if (!mx_ok[pp] || !pan_gv[pp])
            mx_dg[pp][0] = mx_dg[pp][1] = 0;
        mv = mx_ok[pp] && (mx_lv[pp] != lvl || mx_dl[pp] || (mx_dg[pp][0] | mx_dg[pp][1]) || mx_sd[pp][0] != c || mx_sd[pp][1] != d || mx_sd[pp][2] != r || (pan_gv[pp] && (pan_g[pp][0] != gl || pan_g[pp][1] != gr)));
        if (mv) {
            pacc_on[pp] |= (uint8_t)((mx_sd[pp][0] ? 2u : 0u) | (mx_sd[pp][1] ? 4u : 0u) | (mx_sd[pp][2] ? 8u : 0u));
            pk = mix_ramp(m, pk, gl, gr, lvl, c, d, r);
        } else
        for (i = 0; i < n; i++) {
            int32_t x = (b[i] * l4) >> 10, a = x < 0 ? -x : x;
            int32_t xs = clamp(x, -xmax, xmax);
            if (a > pk)
                pk = a;
            if (c)
                ac->sc[i] = mulq15(xs, c);
            if (d)
                ac->sd[i] = mulq15(xs, d);
            if (r)
                ac->sr[i] = mulq15(xs, r);
            ac->l[i] = mul_q12(x, gl);
            ac->r[i] = mul_q12(x, gr);
        }
        for (i = 0; i < 2u; i++) {
            int32_t g = i ? gr : gl;
            mx_dg[pp][i] = (int16_t)(pan_gv[pp] && mx_ok[pp] ? g - pan_g[pp][i] : 0);
            mx_dg[pp][i + 2u] = 0;
            pan_g[pp][i] = g;
        }
        pan_gv[pp] = (uint8_t)!bs->dm_split;
        if (bs->sp_tap)
            space_tap(b, lvl, c, d, r, n, ac, &pacc_on[pp]);
        mx_dl[pp] = mx_ok[pp] ? lvl - mx_lv[pp] : 0;
        mx_lv[pp] = lvl, mx_sd[pp][0] = c, mx_sd[pp][1] = d, mx_sd[pp][2] = r;
        mx_ok[pp] = 1;
        sp_go[pp] = 0;
        t->peak = pk;
    }
}

static inline void part_end(const mixpart_t *m)
{
    m->t->p[P_DIST] = (int16_t)m->dist_st;
    knob_close(m->t);
    if (MODW(m->t).on)
        mod_end(m->t);
}

static void mix_part(track_t *t, uint32_t n, const blockstate_t *bs)
{
    mixpart_t m;
    if (!part_voice(&m, t, n, bs)) {
        part_rest(&m);
        return;
    }
    part_fx(&m);
    part_mix(&m);
    part_end(&m);
}

static void part_ctl(mixpart_t *m, vpass_t *vp, uint32_t *nrec, track_t *t, uint32_t n, const blockstate_t *bs)
{
    part_open(m, t, n, bs);
    track_ctl(t, m->b, vp, nrec);
}
static void part_stages(mixpart_t *m, const vpass_t *vp)
{
    if (!part_sounds(m->t, track_finish(m->t, vp))) {
        part_rest(m);
        return;
    }
    part_fx(m);
    part_mix(m);
    part_end(m);
}

static void mix_globals(int32_t *out, uint32_t n, int perf, int32_t mg);
#if DUELL_TWOCORE
#include "twocore_run.c"
#endif

static void acc_sum(int32_t *d, part_acc_t *const *u, uint32_t nu, uint32_t k, uint32_t n)
{
    uint32_t i, j;
    if (!nu) {
        for (i = 0; i < n; i++)
            d[i] = 0;
    } else if (nu == 1u) {
        const int32_t *a = &u[0]->l[0] + k * CTL;
        for (i = 0; i < n; i++)
            d[i] = a[i];
    } else if (nu == 2u) {
        const int32_t *a = &u[0]->l[0] + k * CTL, *b = &u[1]->l[0] + k * CTL;
        for (i = 0; i < n; i++)
            d[i] = a[i] + b[i];
    } else {
        for (i = 0; i < n; i++) {
            int32_t x = 0;
            for (j = 0; j < nu; j++)
                x += (&u[j]->l[0] + k * CTL)[i];
            d[i] = x;
        }
    }
}
static void gather_general(uint32_t n, uint32_t st, uint32_t sp, uint32_t sends)
{
    part_acc_t *all[NLIVE], *ba[3][NLIVE], *bb[3][NLIVE], *fa[NLIVE], *fb[NLIVE];
    uint32_t p, k, nl = 0, na[3] = {0, 0, 0}, nb[3] = {0, 0, 0}, nfa = 0, nfb = 0;
    for (p = 0; p < NLIVE; p++) {
        uint32_t on = pacc_on[p];
#if DUELL_TWOCORE
        if (tcr.skip)
            continue;
#endif
        if (!on)
            continue;
        all[nl++] = &pacc[p];
        for (k = 0; k < 3u; k++)
            if ((on >> (k + 1u)) & 1u) {
                if (st && p == 0u)
                    ba[k][na[k]++] = &pacc[p];
                else
                    bb[k][nb[k]++] = &pacc[p];
            }
        if (on & 16u) {
            if (st && p == 0u)
                fa[nfa++] = &pacc[p];
            else
                fb[nfb++] = &pacc[p];
        }
    }
    if (sends) {
        acc_sum(mix_l, all, nl, 0u, n);
        acc_sum(mix_r, all, nl, 1u, n);
        if (st) {
            acc_sum(sa_c, ba[0], na[0], 2u, n);
            acc_sum(sa_d, ba[1], na[1], 3u, n);
            acc_sum(sa_r, ba[2], na[2], 4u, n);
        }
        acc_sum(send_c, bb[0], nb[0], 2u, n);
        acc_sum(send_d, bb[1], nb[1], 3u, n);
        acc_sum(send_r, bb[2], nb[2], 4u, n);
    }
    if (sp) {
        if (st) {
            acc_sum(sp_fc_a, fa, nfa, 5u, n);
            acc_sum(sp_fd_a, fa, nfa, 6u, n);
            acc_sum(sp_fr_a, fa, nfa, 7u, n);
        }
        acc_sum(sp_fc, fb, nfb, 5u, n);
        acc_sum(sp_fd, fb, nfb, 6u, n);
        acc_sum(sp_fr, fb, nfb, 7u, n);
    }
}
static __attribute__((noinline)) void mix_gather(uint32_t n, const blockstate_t *bs)
{
    const part_acc_t *a = 0, *b = 0, *fl0 = 0, *fl1 = 0;
    uint32_t p, i, nl = 0, nf = 0, am = 15u, om = 0, st = bs->dm_split && bs->snd_st != SND_OFF, sp = bs->sp_tap;
#if DUELL_TWOCORE
    if (tcr_c1_in_globals(tcr.open))
        return;
#endif
    for (p = 0; p < NLIVE; p++) {
        uint32_t on = pacc_on[p];
#if DUELL_TWOCORE
        if (tcr.skip)
            continue;
#endif
        spread_post(p, n, bs);
        on = pacc_on[p];
        if (!on)
            continue;
        am &= on;
        om |= on;
        if (!nl)
            a = &pacc[p];
        else if (nl == 1u)
            b = &pacc[p];
        nl++;
        if (on & 16u) {
            if (!nf)
                fl0 = &pacc[p];
            else if (nf == 1u)
                fl1 = &pacc[p];
            nf++;
        }
    }
    uint32_t fast = !st && nl < 3u && ((am & 15u) == 15u || !(om & 14u)), flfast = sp && !st && nf < 3u;
    if (fast) {
        uint32_t snd = nl && (am & 15u) == 15u;
        if (!nl) {
            for (i = 0; i < n; i++)
                send_c[i] = send_d[i] = send_r[i] = mix_l[i] = mix_r[i] = 0;
        } else if (nl == 1u && snd) {
            for (i = 0; i < n; i++) {
                mix_l[i] = a->l[i];
                mix_r[i] = a->r[i];
                send_c[i] = a->sc[i];
                send_d[i] = a->sd[i];
                send_r[i] = a->sr[i];
            }
        } else if (nl == 1u) {
            for (i = 0; i < n; i++) {
                mix_l[i] = a->l[i];
                mix_r[i] = a->r[i];
                send_c[i] = send_d[i] = send_r[i] = 0;
            }
        } else if (snd) {
            for (i = 0; i < n; i++) {
                mix_l[i] = a->l[i] + b->l[i];
                mix_r[i] = a->r[i] + b->r[i];
                send_c[i] = a->sc[i] + b->sc[i];
                send_d[i] = a->sd[i] + b->sd[i];
                send_r[i] = a->sr[i] + b->sr[i];
            }
        } else {
            for (i = 0; i < n; i++) {
                mix_l[i] = a->l[i] + b->l[i];
                mix_r[i] = a->r[i] + b->r[i];
                send_c[i] = send_d[i] = send_r[i] = 0;
            }
        }
    }
    if (!fast || (sp && !flfast))
        gather_general(n, st, sp && !flfast, !fast);
    if (flfast) {
        if (!nf) {
            for (i = 0; i < n; i++)
                sp_fc[i] = sp_fd[i] = sp_fr[i] = 0;
        } else if (nf == 1u) {
            for (i = 0; i < n; i++) {
                sp_fc[i] = fl0->fc[i];
                sp_fd[i] = fl0->fd[i];
                sp_fr[i] = fl0->fr[i];
            }
        } else {
            for (i = 0; i < n; i++) {
                sp_fc[i] = fl0->fc[i] + fl1->fc[i];
                sp_fd[i] = fl0->fd[i] + fl1->fd[i];
                sp_fr[i] = fl0->fr[i] + fl1->fr[i];
            }
        }
    }
#if DUELL_TWOCORE
    {
        static uint8_t fl_live;
        if (!sp && fl_live)
            for (i = 0; i < n; i++)
                sp_fc[i] = sp_fd[i] = sp_fr[i] = sp_fc_a[i] = sp_fd_a[i] = sp_fr_a[i] = 0;
        fl_live = (uint8_t)sp;
    }
#endif
}

#define SCOPE_N 512u
static int16_t scope_buf[SCOPE_N] __attribute__((aligned(4)));
static uint32_t scope_w;
static volatile uint8_t scope_mix;
static __attribute__((noinline)) void scope_take_mix(uint32_t n)
{
    uint32_t i;
    for (i = 1; i < n; i += 2u)
        scope_buf[scope_w++ & (SCOPE_N - 1u)] = (int16_t)clamp(mix_l[i] + wet[i], -32767, 32767);
}

static volatile int32_t meter_bus[2];
static volatile uint8_t meter_on;
static __attribute__((noinline)) void meter_scan(uint32_t n)
{
    uint32_t i;
    int32_t a = meter_bus[0], b = meter_bus[1];
    for (i = 0; i < n; i++) {
        int32_t l = mix_l[i], r = mix_r[i];
        l = l < 0 ? -l : l;
        r = r < 0 ? -r : r;
        a = l > a ? l : a;
        b = r > b ? r : b;
    }
    meter_bus[0] = a;
    meter_bus[1] = b;
}

#define PERF_MG MASTER_USB_REF
static __attribute__((noinline)) void perf_master(uint32_t n)
{
    uint32_t i;
    int32_t mg = MIX_MG();
    if ((pf.act & PF_BIT(PF_DRV)) || pf.dw) {
        for (i = 0; i < n; i++) {
            mix_l[i] += wet[i];
            mix_r[i] += wet[i];
            wet[i] = 0;
        }
        perf_drive(mix_l, mix_r, n);
    }
    for (i = 0; i < n; i++) {
        mix_l[i] = ((mix_l[i] + wet[i]) * LV4(mg)) >> 10;
        mix_r[i] = ((mix_r[i] + wet[i]) * LV4(mg)) >> 10;
        wet[i] = 0;
    }
    perf_block(mix_l, mix_r, n);
    for (i = 0; i < n; i++) {
        mix_l[i] <<= 1;
        mix_r[i] <<= 1;
    }
}

#if DUELL_TWOCORE
static __attribute__((noinline)) void mix_events_pre(void)
{
    duck_src_norm();
    if (dm_cur != duell_mode || dm_g != DM_ONE || dm_clr)
        dm_step();
    if (snd_st != SND_ON || (mods_off & MODS_SENDS) || snd_panic)
        snd_step();
}
#else
static __attribute__((noinline)) void mix_events(uint32_t n)
{
    duck_src_norm();
    events_block(n);
    if (dm_cur != duell_mode || dm_g != DM_ONE || dm_clr)
        dm_step();
    if (snd_st != SND_ON || (mods_off & MODS_SENDS) || snd_panic)
        snd_step();
}
#endif

static __attribute__((noinline)) void byp_scale(int32_t *x, uint32_t n, int32_t g0, int32_t g1)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        x[i] = mulq16(x[i], (uint32_t)(g0 + (g1 - g0) * (int32_t)(i + 1u) / (int32_t)n) << 1);
}
static __attribute__((noinline)) void mix_sends(uint32_t n)
{
    uint32_t i;
    if (mod_gon_any())
        mod_bus(dm_split ? 1u : ~0u);
    rs_step(0);
    sv.spc0 = sv.spc;
    if (space_goal() || sv.spc) {
        space_step();
        if (snd_st != SND_OFF && (sv.on || sv.sg0 != 32768)) {
            space_sends(send_c, send_d, send_r, sp_fc, sp_fd, sp_fr, n);
            if (dm_split)
                space_sends(sa_c, sa_d, sa_r, sp_fc_a, sp_fd_a, sp_fr_a, n);
        }
    } else if (sv.on || sv.sg != 32768) {
        sv.on = 0;
        sv.sg = sv.sg0 = 32768;
        sv.ac = sv.ad = sv.ar = 0;
    }
    if (snd_st == SND_FADE) {
        memcpy(snd_dl, mix_l, n * sizeof mix_l[0]);
        memcpy(snd_dr, mix_r, n * sizeof mix_r[0]);
    }
    byp_blk = byp_sh;
    {
        int32_t cg = byp_cg, dg = byp_dg, ct = (byp_blk & BYS_CHO) ? 0 : 32768, dt = (byp_blk & BYS_DLY) ? 0 : 32768;
        cg += clamp(ct - cg, -4096, 4096);
        byp_dg = dg + clamp(dt - dg, -4096, 4096);
        if (cg != 32768 || byp_cg != 32768) {
            byp_scale(send_c, n, byp_cg, cg);
            byp_scale(sa_c, n, byp_cg, cg);
        }
        if (byp_dg != 32768 || dg != 32768) {
            byp_scale(send_d, n, dg, byp_dg);
            byp_scale(sa_d, n, dg, byp_dg);
        }
        byp_cg = cg;
    }
    if (dm_hold || snd_st == SND_OFF) {
        for (i = 0; i < n; i++)
            wet[i] = 0;
    } else if (dm_split) {
        split_buses(n);
    } else {
        fx_buses(send_c, send_d, send_r, wet, n);
        if (hl.side)
            rev_side_mix(mix_l, mix_r, n);
        if (dly_side)
            dly_side_mix(mix_l, mix_r, n);
    }
    if (snd_st == SND_FADE)
        snd_fade(n);
    if (mod_gw)
        mod_bus_end();
}

static __attribute__((noinline)) void mix_master(int32_t *out, uint32_t n, int perf, int32_t mg)
{
    uint32_t i;
    int32_t mg0 = mg;
    if (perf) {
        perf_master(n);
        mg = PERF_MG;
    }
    uint32_t wds = wd_sel, bms = bm_sel, aws = aw_sel, ccf = cmp_cfg;
    if (byp_sh & BYS_MST) {
        wd_sel = 100;
        bm_sel = 0;
        aw_sel = 0;
    }
    if (byp_sh & BYS_CMP)
        cmp_cfg &= ~0xF00u;
    if (!dm_split && sw_on())
        space_width(n);
    if (dm_g != DM_ONE || dm_dir)
        dm_ramp(n);
    if (!dm_split && (wd_sel != 100u || wdn.k))
        width_stage(n);
    if (!dm_split && (bm_sel || bm.a))
        bass_mono(n);
    if (aw_sel || aw.a)
        warm_stage(n);
    if (!dm_split && ((cmp_cfg & 0xF00u) || cmp.a))
        comp_stage(n, perf ? cmp_poff(mg0) : 0);
    wd_sel = (uint8_t)wds;
    bm_sel = (uint8_t)bms;
    aw_sel = (uint8_t)aws;
    cmp_cfg = ccf;
    if (dm_split) {
        split_master(out, n, mg);
        return;
    }
    for (i = 0; i < n; i++) {
        out[2u * i] = ((mix_l[i] + wet[i]) * OUT4(mg)) >> 10;
        out[2u * i + 1u] = ((mix_r[i] + wet[i]) * OUT4(mg)) >> 10;
    }
    master_out(out, n, 0);
}

static __attribute__((noinline)) void mix_globals(int32_t *out, uint32_t n, int perf, int32_t mg)
{
    mix_sends(n);
    if (meter_on) {
        meter_on--;
        if (dm_split)
            meter_scan(n);
    }
    if (scope_mix && !DUELL_LOADREAD)
        scope_take_mix(n);
    mix_master(out, n, perf, mg);
}

static __attribute__((noinline)) void blk_snap(blockstate_t *bs, uint32_t sp)
{
    uint32_t k;
    bs->dm_g = dm_g;
    tune_step(dist_live[0] | dist_live[1]);
    for (k = 0; k < NLIVE; k++)
        bs->duck_key[k] = duck_st[k].key;
    bs->pf_act = perf_act;
    for (k = 0; k < NLIVE; k++)
        bs->mute_tg[k] = (perf_held >> (PF_M1 + k)) & 1u && !perf_kill ? 0 : 32768;
    bs->dm_cur = dm_cur;
    bs->dm_split = dm_split;
    bs->dm_hold = dm_hold;
    bs->dm_clr = dm_clr;
    bs->dm_dir = dm_dir;
    bs->perf_space = perf_space;
    bs->perf_filt = perf_filt;
    bs->perf_depth = perf_depth;
    bs->snd_st = snd_st;
    bs->mods_off = mods_off;
    bs->sp_tap = (uint8_t)sp;
    bs->pf_mute = pf.mute;
}

static void midi_glob_late(void);
static void mix_block(int32_t *out, uint32_t n)
{
#if !DUELL_TWOCORE
    uint32_t i;
#endif
    int perf;
    blockstate_t bs;
    int32_t mg = MIX_MG();
#if DUELL_TWOCORE
    TSG_BEGIN();
    mix_events_pre();
    tcr_begin();
    if (!tcr.open)
#else
    mix_events(n);
#endif
        mod_bus_snap();
    sp_tap = snd_st != SND_OFF && (perf_space + mod_space_off() > 0 || sv.spc > 0);
    if (perf_idle()) {
        perf_tick(n);
        perf = 0;
    } else {
        perf = perf_begin(n);
    }
    blk_snap(&bs, sp_tap);
#if DUELL_TWOCORE
    TSG(SG_SNAP);
    mix_gather(n, &tc_ctx.bs);
    TSG(SG_GATHER);
    tcr_post(&bs, out, perf, mg);
    events_block(n);
    TSG(SG_EV);
    tcr_parts_a(&bs, n);
    tcr_parts_b();
    TSG(SG_REST);
#else
    {
        mixpart_t m[NLIVE];
        vpass_t vp[NLIVE];
        int mo[NLIVE];
        uint32_t nrec = 0;
        for (i = 0; i < NLIVE; i++) {
            mo[i] = morph_begin(&trk[i], 1);
            part_ctl(&m[i], &vp[i], &nrec, &trk[i], n, &bs);
        }
        for (i = 0; i < NLIVE; i++)
            track_voices(&vp[i]);
        for (i = 0; i < NLIVE; i++) {
            part_stages(&m[i], &vp[i]);
            if (mo[i])
                morph_end(&trk[i]);
        }
    }
    mix_gather(n, &bs);
    mix_globals(out, n, perf, mg);
#endif
#if DUELL_TWOCORE
    if (mod_glate_m && !tcr.open)
#else
    if (mod_glate_m)
#endif
        midi_glob_late();
}
