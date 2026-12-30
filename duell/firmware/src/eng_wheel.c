/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define DRW_NP 9
#define DRW_FOLD 584366000u
#define DRW_XOVER 77915000u

static const uint16_t DRW_LV[9] = {0, 2920, 4125, 5827, 8231, 11627, 16423, 23198, 32767};

static const char *const N_DRW_REG[] = {"FLUTE", "MELLOW", "HOLLOW", "SMOOTH", "3 BARS", "BLUES", "GOSPEL", "ROCK",
                                        "TOPS", "CLARI", "REED", "STRING", "CHAPL", "BRITE", "BASS", "FULL"};
static const char DRW_REG[16][DRW_NP + 1] = {
    "008000000",
    "008400000",
    "800800000",
    "838000000",
    "888000000",
    "888800000",
    "888600006",
    "888000888",
    "800000888",
    "008080800",
    "008765432",
    "006876540",
    "004432000",
    "008888000",
    "858000000",
    "888888888",
};
static const char *const N_DRW_PERC[] = {"OFF", "2ND", "3RD", "2SOFT", "3SOFT", "2SLOW", "3SLOW"};
static const char *const N_DRW_ROTR[] = {"OFF", "SLOW", "FAST"};

static const uint32_t DRW_FOLD_LIM[DRW_NP] = {
    DRW_FOLD * 2u, DRW_FOLD / 3u * 2u, DRW_FOLD, DRW_FOLD / 2u, DRW_FOLD / 3u, DRW_FOLD / 4u, DRW_FOLD / 5u,
    DRW_FOLD / 6u, DRW_FOLD / 8u,
};
static inline uint32_t drw_ratio(uint32_t k, uint32_t x)
{
    switch (k) {
    case 0: return x >> 1;
    case 1: return x + (x >> 1);
    case 2: return x;
    case 3: return x << 1;
    case 4: return x * 3u;
    case 5: return x << 2;
    case 6: return x * 5u;
    case 7: return x * 6u;
    default: return x << 3;
    }
}

#define DRW_HZ(h) ((int32_t)((h) * 3116457.0))
static const int32_t DRW_ROT_SPD[2][3] = {
    {0, DRW_HZ(0.8), DRW_HZ(6.7)},
    {0, DRW_HZ(0.7), DRW_HZ(5.8)},
};

typedef struct {
    int32_t g[DRW_NP];
    int32_t lv[DRW_NP];
    int32_t pn;
    int32_t pk, plev;
    uint32_t pdec;
    int32_t clk;
    int32_t dg;
    uint32_t rph[2];
    int32_t rsp[2];
    int32_t rwet;
    int32_t am[2];
    int32_t fm[2];
} drw_trk_t;

#define DRW_DG0 0xFFFFu
typedef struct {
    uint32_t ph[DRW_NP];
    int32_t gp[DRW_NP];
    int32_t perc;
    int32_t clk;
    int32_t nz, hp;
    uint8_t gate, init;
    uint16_t dg;
} drw_vc_t;

static drw_trk_t drw_t[NLIVE];
static drw_vc_t drw_v[NLIVE][NVOICE];

static uint32_t drw_part(const track_t *t) { return TRK_IX(t); }

static int32_t drw_level_r(uint32_t reg, const int16_t *p, uint32_t k)
{
    int32_t d = DRW_REG[reg & 15u][k] - '0';
    d += k < 2u ? 0 : k < 4u ? p[P_E2] : p[P_E3];
    return clamp(d, 0, 8);
}
static int32_t drw_level(const int16_t *p, uint32_t k)
{
    int32_t d = DRW_REG[(uint32_t)p[P_E0] & 15u][k] - '0';
    d += k < 2u ? 0 : k < 4u ? p[P_E2] : p[P_E3];
    return clamp(d, 0, 8);
}

static inline int32_t wheel_drive(const int16_t *p) { return p[P_E6] ? 256 + p[P_E6] * 6 : 0; }
static void wheel_block(track_t *t)
{
    drw_trk_t *T = &drw_t[drw_part(t)];
    const int16_t *p = t->p;
    uint32_t k, perc = (uint32_t)p[P_E4] % 7u, rot = (uint32_t)p[P_E7] % 3u;
    int32_t s = 0, lv[DRW_NP];
    uint32_t norm;
    for (k = 0; k < DRW_NP; k++) {
        lv[k] = perc && k == DRW_NP - 1u ? 0 : DRW_LV[drw_level(p, k)];
        if (MXF(t).on && MXF(t).w[MX_E0] && !(perc && k == DRW_NP - 1u))
            lv[k] += ((DRW_LV[drw_level_r(MXF(t).b[MX_E0], p, k)] - lv[k]) * (int32_t)MXF(t).w[MX_E0]) >> 15;
        s += lv[k];
    }
    norm = (uint32_t)(2u * 39322u * 32768u) / (uint32_t)(s + 49152);
    T->pn = perc == 1u || perc == 2u || perc == 5u || perc == 6u;
    if (T->pn)
        norm = (norm * 23170u) >> 15;
    for (k = 0; k < DRW_NP; k++) {
        T->g[k] = (int32_t)(((uint32_t)lv[k] * norm) >> 15);
        T->lv[k] = lv[k];
    }
    T->pk = perc ? (int32_t)(3u + ((perc - 1u) & 1u)) : DRW_NP;
    T->plev = perc == 3u || perc == 4u ? 12000 : 24000;
    T->pdec = perc >= 5u ? 65457u : 65219u;
    T->clk = p[P_E5] * 180;
    T->dg = wheel_drive(p);
    for (k = 0; k < 2u; k++) {
        int32_t sp, c, sn, dep;
        T->rsp[k] += (DRW_ROT_SPD[k][rot] - T->rsp[k]) >> (k ? 11 : 9);
        sp = T->rsp[k];
        T->rph[k] += (uint32_t)sp;
        sn = sine_i(T->rph[k]);
        c = sine_i(T->rph[k] + 0x40000000u);
        dep = k ? 7000 : 13000;
        T->am[k] = 32767 - mulq15(dep, (32767 - c) >> 1);
        T->fm[k] = (sn * (sp >> (k ? 17 : 16))) >> 15;
    }
    T->rwet += ((rot ? 32767 : 0) - T->rwet) >> 5;
    for (k = 0; k < 2u; k++) {
        T->am[k] = 32767 - mulq15(T->rwet, 32767 - T->am[k]);
        T->fm[k] = mulq15(T->fm[k], T->rwet);
    }
}

static void wheel_note_on(track_t *t, voice_t *v)
{
    uint32_t vi = VOX_IX(t, v) % NVOICE, k, held = 0;
    drw_vc_t *V = &drw_v[drw_part(t)][vi];
    for (k = 0; k < NVOICE; k++)
        if (&t->v[k] != v && t->v[k].active && t->v[k].gate && t->v[k].stage != 4u)
            held = 1;
    if (!V->init) {
        for (k = 0; k < DRW_NP; k++)
            V->ph[k] = (k * 0x9E3779B9u) ^ (vi * 0x7F4A7C15u);
        V->nz = 0x13579BDF + (int32_t)vi;
        V->init = 1;
    }
    V->perc = held ? 0 : 32767;
    V->clk = 32767;
    V->hp = 0;
    V->gate = 1;
    V->dg = DRW_DG0;
}

static __attribute__((noinline)) void drw_tilt(const drw_trk_t *T, int32_t sh, int32_t *g)
{
    int32_t a = clamp(sh * 2, -32767, 32767), s = 0, lv[DRW_NP];
    uint32_t k, norm;
    for (k = 0; k < DRW_NP; k++) {
        int32_t x = T->lv[k], u = k >= 4u ? a : k < 2u ? -a : 0;
        if (k == DRW_NP - 1u && T->pk != DRW_NP)
            u = 0;
        lv[k] = u > 0 ? x + mulq15(32767 - x, u) : x + mulq15(x, u);
        s += lv[k];
    }
    norm = (uint32_t)(2u * 39322u * 32768u) / (uint32_t)(s + 49152);
    if (T->pn)
        norm = (norm * 23170u) >> 15;
    for (k = 0; k < DRW_NP; k++)
        g[k] = (int32_t)(((uint32_t)lv[k] * norm) >> 15);
}

static void wheel_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
#if defined(BENCH_WX) && (BENCH_WX & 4)
    fm1_pad2();
#endif
    const drw_trk_t *T = &drw_t[drw_part(t)];
    drw_vc_t *V = &drw_v[drw_part(t)][VOX_IX(t, v) % NVOICE];
    int32_t clk = T->clk, dg = T->dg;
    int32_t acc[CTL], perc1, clk0, clk1, gt[DRW_NP];
    const int32_t *gb = T->g;
    uint32_t i, k;
    if (n > CTL)
        n = CTL;
    if (m->shape != (64 << 8)) {
        drw_tilt(T, m->shape - (64 << 8), gt);
        gb = gt;
    }
    for (i = 0; i < n; i++)
        acc[i] = 0;
    perc1 = (int32_t)(((uint32_t)V->perc * T->pdec) >> 16);
    for (k = 0; k < DRW_NP; k++) {
        uint32_t x = m->inc, inc, ph = V->ph[k];
        int32_t g1 = gb[k], g0 = V->gp[k], r;
        if ((int32_t)k == T->pk)
            g1 += mulq15(T->plev, perc1);
        while (x > DRW_FOLD_LIM[k])
            x >>= 1;
        inc = drw_ratio(k, x);
        r = inc < DRW_XOVER;
        g1 = mulq15(g1, T->am[r]);
        inc += (uint32_t)((int32_t)(inc >> 16) * T->fm[r]);
        V->gp[k] = g1;
        if (!g0 && !g1) {
            V->ph[k] = ph + inc * n;
            continue;
        }
        if (g0 == g1) {
            for (i = 0; i < n; i++) {
                ph += inc;
                acc[i] += (SINE[ph >> 22] * g1) >> 15;
            }
        } else {
            int32_t gq = g0 << 5, dg = g1 - g0;
            for (i = 0; i < n; i++) {
                ph += inc;
                gq += dg;
                acc[i] += (SINE[ph >> 22] * (gq >> 5)) >> 15;
            }
        }
        V->ph[k] = ph;
    }
    V->perc = perc1;
    if (V->gate && !v->gate) {
        V->gate = 0;
        V->clk = 16384;
    }
    if (m->p != t->p) {
        clk = m->p[P_E5] * 180;
        dg = wheel_drive(m->p);
    }
    clk0 = mulq15(V->clk, clk);
    if (clk0 > 16) {
        int32_t nst = V->nz, hp = V->hp, dc;
        V->clk = (V->clk * 3) >> 2;
        clk1 = mulq15(V->clk, clk);
        dc = clk1 - clk0;
        clk0 <<= 5;
        for (i = 0; i < n; i++) {
            int32_t z = (int32_t)(noise32(&nst) >> 17) - 16384, y = z - hp;
            hp += y >> 3;
            clk0 += dc;
            acc[i] += (y * (clk0 >> 5)) >> 15;
        }
        V->nz = nst;
        V->hp = hp;
    }
    if (dg | (V->dg != DRW_DG0 ? V->dg : 0)) {
        int32_t g0 = V->dg == DRW_DG0 ? dg : V->dg, a = g0 ? g0 : dg, z = dg ? dg : g0, w = g0 ? 32 << 10 : 0, dw = ((dg ? 32 << 10 : 0) - w) / (int32_t)CTL;
        int32_t c = ((6 * 256 * 256) << 6) / (512 + a), dc = (((6 * 256 * 256) << 6) / (512 + z) - c) / (int32_t)CTL, dd = ((z - a) << 5) / (int32_t)CTL;
        a <<= 5;
        for (i = 0; i < n; i++) {
            int32_t x = acc[i], y;
            a += dd, c += dc, w += dw;
            y = (softclip((x * (a >> 2)) >> 12) * (c >> 4)) >> 10;
            acc[i] = w == 32 << 10 ? y : x + (((y - x) * (w >> 5)) >> 10);
        }
    }
    V->dg = (uint16_t)dg;
    AMP_RAMP(m);
    for (i = 0; i < n; i++)
        out[i] += voice_amp_r(acc[i] >> 1, AMP_NEXT()) << 1;
}

static const preset_t WHEEL_PRESETS[] = {
    {"FULL ORGAN", {15, 0, 0, 0, 0, 30, 20, 1}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 10, 35), PAT(5)},
    {"JAZZ PERC", {4, 0, 0, 0, 2, 50, 8, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 25), PAT(3)},
    {"GOSPEL", {6, 0, 0, 0, 1, 60, 40, 2}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 0, 40), PAT(6)},
    {"SOFT FLUTE", {1, 0, -2, 0, 0, 10, 0, 1}, {0, 64, 127, 55}, 0, 0, FX(0, 20, 15, 55), PAT(5)},
    {"ROCK DRIVE", {7, 0, 0, 0, 0, 70, 100, 2}, {0, 64, 127, 40}, 0, 0, FX(35, 0, 10, 25), PAT(4)},
};

static const uint8_t WHEEL_UIORD[8] = {0, 2, 3, 4, 5, 6, 7, 1};

static const engine_t ENG_WHEEL = {
    .name = "WHEEL",
    .page_title = {"BARS", "TONE"},
    .edit = {
        {"REG", F_ENUM, 0, 15, 4, N_DRW_REG, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
        {"BODY", F_INT, -8, 8, 0, 0, 0},
        {"TOP", F_INT, -8, 8, 0, 0, 0},
        {"PERC", F_ENUM, 0, 6, 0, N_DRW_PERC, 0},
        {"CLICK", F_PCT, 0, 127, 40, 0, 0},
        {"DRV", F_WDRVDB, 0, 127, 0, 0, 0},
        {"ROTR", F_ENUM, 0, 2, 1, N_DRW_ROTR, 0},
    },
    .presets = WHEEL_PRESETS,
    .npresets = NELEM(WHEEL_PRESETS),
    .note_on = wheel_note_on,
    .render = wheel_render,
    .knob = {P_E0, P_E4, P_E6, P_E7},
    .uiord = WHEEL_UIORD,
    .block = wheel_block,
    .ufilt = 1,
};
