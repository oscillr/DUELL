/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
enum { MS_OFF, MS_LFO, MS_ENV, MS_VEL, MS_KEY, MS_RAND, MS_MODW, MS_AT, MS_EXPR, MS_SH, MS_SLEW,
       MS_ENV2,
       MS_LFO2,
       MS_MORPH,
       MS_DUCK,
       MS_CYCLE,
       MS_BREATH, MS_FOOT,
       MS_BEND, MS_SUS,
       MS_N };
enum { MD_OFF, MD_PITCH, MD_CUT, MD_SHP, MD_AMP, MD_PAN, MD_DIST, MD_CHO, MD_DLY, MD_REV, MD_RATE, MD_VIB, MD_E1,
       MD_DEPTH = MD_E1 + 8,
       MD_RATE2, MD_DEPTH2,
       MD_LEVEL, MD_INSA, MD_INSB, MD_INSC, MD_IMIX, MD_EQLO, MD_EQMID, MD_EQHI, MD_DUCK,
       MD_E2ATK, MD_E2DEC, MD_E2SUS, MD_E2REL, MD_E2FLT, MD_E2SHP, MD_RES,
       MD_BUS, MD_CRATE = MD_BUS, MD_CDEP, MD_DFB, MD_DMDEP, MD_DMRATE, MD_RSIZE, MD_RDAMP,
       MD_FMODE,
       MD_AATK, MD_ADEC, MD_ASUS, MD_AREL,
       MD_CUT2, MD_RES2, MD_DRIVE, MD_BLEND, MD_SUBLVL,
       MD_SPACE,
       MD_MORPH,
       MD_DRIFT,
       MD_OSCMIX, MD_ODRIVE, MD_NLEVEL, MD_NCOLOR,
       MD_N };
#define MD_N_026 (MD_DEPTH2 + 1)
#define MG_NB (MD_RDAMP + 1 - MD_BUS)
#define MG_N (MG_NB + 1)
#define MD_IS_BUS(d) (((d) >= MD_BUS && (d) < MD_BUS + MG_NB) || (d) == MD_SPACE)
#define MG_IDX(d) ((d) == MD_SPACE ? MG_NB : (d) - MD_BUS)
_Static_assert(NELEM(N_MSRC) == MS_N && NELEM(N_MDST) == MD_N, "N_MSRC / N_MDST == MS_* / MD_*");
_Static_assert(MD_LEVEL == 23 && MD_BUS == 39 && MG_NB == 7 && MD_FMODE == 46 && MD_AATK == 47 && MD_SPACE == 56 && MD_MORPH == 57 && MD_DRIFT == 58 && MD_OSCMIX == 59 && MD_NCOLOR == 62 && MD_N == 63, "matrix DST: 0.2.6's 0..22 unchanged, appended after");
_Static_assert(MD_CUT2 == EXT_MD_CUT2 && MD_RES2 == EXT_MD_RES2 && MD_DRIVE == EXT_MD_DRIVE && MD_BLEND == EXT_MD_BLEND && MD_SUBLVL == EXT_MD_SUBLVL && MS_CYCLE == EXT_MS_CYCLE && MS_BREATH == 16 && MS_FOOT == 17 && MS_BEND == 18 && MS_SUS == 19 && MS_N == 20,
               "ext.h: the matrix numbers 51..55 and source 15");
_Static_assert(P_DEC == P_ATK + 1 && P_SUS == P_ATK + 2 && P_REL == P_ATK + 3, "the AMP ENV times in a row");
#define MSLOT_ID(k) ((k) < 8u ? P_M1SRC + 3u * (k) : XW_BASE + X_M9SRC - 24u + 3u * (k))
static uint32_t mslot_of(uint32_t w) { return w >= P_M1SRC && w <= P_M8AMT ? (w - P_M1SRC) / 3u + 1u : w >= XW_BASE + X_M9SRC && w <= XW_BASE + X_M12AMT ? (w - XW_BASE - X_M9SRC) / 3u + 9u : 0u; }
static uint32_t mslot_v(uint32_t w) { return (w - (w >= XW_BASE ? XW_BASE + X_M9SRC : P_M1SRC)) % 3u; }
static const param_desc_t *mx_amt_desc(const track_t *t, uint32_t k, int32_t src, int32_t dst)
{
    int32_t u = dst == MD_PITCH ? MXU_PITCH : dst == MD_CUT ? MXU_CUT : dst == MD_CUT2 ? (t->p[P_TWTYPE] == TT_COMB ? MXU_COMB : MXU_CUT) :
                dst == MD_AMP ? MXU_AMP : dst == MD_LEVEL ? MXU_LEVEL : dst == MD_E2FLT && src != MS_VEL ? MXU_E2 : -1;
    return u < 0 ? (k < 8u ? &TP[MSLOT_ID(k) + 2u] : &XTP[MSLOT_ID(k) + 2u - XW_BASE]) : &MX_DESC[u][k % NMSLOT];
}
_Static_assert(P_M2SRC == P_M1SRC + 3 && P_M4AMT == P_M1SRC + 11 && P_M5SRC == P_M4AMT + 1 && P_M8AMT == MSLOT_ID(7) + 2 && XWID(X_M12AMT) == MSLOT_ID(NMSLOT - 1u) + 2,
               "matrix slots: 3 ids each, 1..8 in a row, 9..12 in a row");
typedef struct { uint8_t src, dst, slot; } vr_t;
static const vr_t VR[] = {
    {MS_ENV2, MD_BLEND, X_E2BLD}, {MS_ENV2, MD_DRIVE, X_E2DRV}, {MS_ENV2, MD_RES, X_E2RES},
    {MS_ENV, MD_DIST, X_ESAT},
    {MS_CYCLE, MD_CUT2, X_CYCUT2}, {MS_CYCLE, MD_PAN, X_CYPAN}, {MS_CYCLE, MD_PITCH, X_CYPIT},
    {MS_LFO2, MD_RES2, X_L2RES2}, {MS_LFO2, MD_FMODE, X_L2FMODE}, {MS_LFO2, MD_BLEND, X_L2BLD},
};
#define VR_N (sizeof VR / sizeof VR[0])
#define MR_N (NMSLOT + 2u + VR_N)
_Static_assert(MR_N <= 24u, "mod.c: the active mask is a uint32_t and two bits are the LFOs'");
static __attribute__((noinline)) int mr_get(const int16_t *p, uint32_t k, uint32_t *s, uint32_t *d, int32_t *a)
{
    if (k < NMSLOT) {
        *s = (uint32_t)p[MSLOT_ID(k)];
        *d = (uint32_t)p[MSLOT_ID(k) + 1u];
        *a = p[MSLOT_ID(k) + 2u];
        return *s && *d && *a;
    }
    k -= NMSLOT + 2u;
    *s = VR[k].src;
    *d = VR[k].dst;
    *a = p[XW_BASE + VR[k].slot];
    return *a != 0;
}
#define MR_STEP 4
#define MR_CYCUT2 (NMSLOT + 2u + 4u)
#define MR_CYPIT (NMSLOT + 2u + 6u)
static int8_t mr_x[NLIVE][MR_N];
static uint8_t dist_live[NLIVE];
#define MR_A(t, k) mr_x[TRK_IX(t)][k]
#define MS_VOICE(s) (((s) >= MS_ENV && (s) <= MS_RAND) || (s) == MS_ENV2 || (s) == MS_CYCLE)
#define MS_BIPOLAR(s) ((s) == MS_LFO || (s) == MS_KEY || (s) == MS_RAND || (s) == MS_SH || (s) == MS_SLEW || \
                       (s) == MS_LFO2 || (s) == MS_BEND)
#define MS_GAIN(p, s) (((s) == MS_LFO && (p)[P_LPOL]) || ((s) == MS_LFO2 && (p)[P_L2POL]) ? MS_ENV : (s))
#define MD_ENGINE(d) ((d) >= MD_E1 && (d) < MD_E1 + 8)

static uint32_t mod_param(uint32_t d)
{
    static const uint8_t ID[MD_N] = {[MD_PAN] = P_PAN, [MD_DIST] = P_DIST, [MD_CHO] = P_CHOR, [MD_DLY] = P_DLY,
                                       [MD_REV] = P_REV, [MD_RATE] = P_LRATE, [MD_VIB] = P_LD_PIT, [MD_RATE2] = P_L2RATE,
                                       [MD_LEVEL] = P_TRIM,
                                       [MD_INSA] = P_IA, [MD_INSB] = P_IB, [MD_INSC] = P_IC,
                                       [MD_IMIX] = P_IMIX, [MD_EQLO] = P_EQLG, [MD_EQMID] = P_EQMG, [MD_EQHI] = P_EQHG,
                                       [MD_DUCK] = P_DKDEP, [MD_E2ATK] = P_E2ATK, [MD_E2DEC] = P_E2DEC, [MD_E2SUS] = P_E2SUS,
                                       [MD_E2REL] = P_E2REL, [MD_E2FLT] = P_E2FLT, [MD_E2SHP] = P_E2SHP, [MD_RES] = P_FREEB,
                                       [MD_FMODE] = P_FREEC, [MD_AATK] = P_ATK, [MD_ADEC] = P_DEC, [MD_ASUS] = P_SUS, [MD_AREL] = P_REL,
                                       [MD_CUT2] = P_CUT2, [MD_RES2] = P_RES2, [MD_DRIVE] = P_DRV2, [MD_BLEND] = P_BLEND, [MD_SUBLVL] = XW_BASE + X_SUBLVL, [MD_DRIFT] = XW_BASE + X_DRIFT,
                                       [MD_OSCMIX] = XW_BASE + X_NONE, [MD_ODRIVE] = XW_BASE + X_ODRV, [MD_NLEVEL] = XW_BASE + X_NLVL, [MD_NCOLOR] = XW_BASE + X_NCOL};    
    return MD_ENGINE(d) ? P_E0 + d - MD_E1 : ID[d];
}

static __attribute__((noinline)) const char *mod_e_why(uint32_t e, uint32_t k)
{
    const char *l = ENGINES[e % NENGINES]->edit[k & 7u].label;
    if (!l || !l[0] || l[0] == '-')
        return "UNUSED";
    if (e == ENGI_WAVE && !k)
        return "REBUILD";
    if (e == ENGI_FM6 && k == 7u)
        return "LOADS";
    return 0;
}

static int an_has(const int16_t *p, uint32_t w)
{
    return (p[XW_BASE + X_OW1] == (int32_t)w && p[P_E0]) || (p[XW_BASE + X_OW2] == (int32_t)w && p[P_E4]) || (p[XW_BASE + X_OW3] == (int32_t)w && p[P_E6]);
}
static int an_pw(const int16_t *p) { return an_has(p, AW_PLS) || an_has(p, AW_PS); }
static __attribute__((noinline)) int mod_shp_inert(const track_t *t)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    const int16_t *p = t->p;
    if (e == &ENG_ANALOG)
        return !an_pw(p) && !an_has(p, AW_FOLD) && !((p[XW_BASE + X_OSYNC] & AN_SYNC) && p[P_E4] && p[XW_BASE + X_OW2] != AW_NOI);
    if (e == &ENG_LOFI)
        return p[P_E1] != RW_PLS;
    return 0;
}
static __attribute__((noinline)) int mod_e_inert(const track_t *t, uint32_t k)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    const int16_t *p = t->p;
    if (e == &ENG_LOFI)
        return k == 2u && p[P_E1] != RW_PLS;
    if (e == &ENG_ANALOG)
        return k == 1u ? !p[P_E4] : k == 2u ? !p[P_E6] && !(p[XW_BASE + X_OSYNC] & AN_RING) : k == 3u ? !p[P_E4] && !p[P_E6] && !(p[XW_BASE + X_OSYNC] & AN_RING) : k == 5u ? !an_has(p, AW_FOLD) : k == 7u && !an_pw(p);
    return 0;
}
static __attribute__((noinline)) int mod_dst_removed(uint32_t eng, int32_t d)
{
    const engine_t *e = ENGINES[eng % NENGINES];
    uint32_t k = (uint32_t)(d - MD_E1), m;
    if (d == MD_EQLO || d == MD_EQMID || d == MD_EQHI || d == MD_RSIZE)
        return 1;
    if (d == MD_E2SHP)
        return 1;
    if (!MD_ENGINE(d))
        return 0;
    m = e == &ENG_PHASE ? 0x23u : e == &ENG_LOFI ? 0x43u
      : e == &ENG_PHYS || e == &ENG_NOISE || e == &ENG_FM6 ? 0x01u : 0u;
    return (int)((m >> k) & 1u);
}

static const uint8_t MG_ID[MG_NB] = {G_CRATE, G_CDEPTH, G_DFDBK, G_DMDEP, G_DMRATE, G_RSIZE, G_RDAMP};
static int16_t mod_goff[NLIVE][MG_N];
static int16_t mod_gkeep[MG_NB];
static uint8_t mod_gw;
static int16_t mod_glate[MG_NB];
static uint8_t mod_glate_m;
static struct { int16_t off[NLIVE][MG_N]; uint8_t on; } mgs;
static void mod_bus_snap(void)
{
    uint32_t p, g, a = 0;
    for (p = 0; p < NLIVE; p++) {
        a |= trk[p].mgon;
        for (g = 0; g < MG_N; g++)
            mgs.off[p][g] = mod_goff[p][g];
    }
    mgs.on = (uint8_t)a;
}
static __attribute__((noinline)) void mod_bus(uint32_t mask)
{
    uint32_t g, p;
    for (g = 0; g < MG_NB; g++) {
        int32_t o = 0;
        const param_desc_t *gd = &GP[MG_ID[g]];
        for (p = 0; p < NLIVE; p++)
            o += (int32_t)((mask >> p) & 1u) * mgs.off[p][g];
        if (!((mod_gw >> g) & 1u)) {
            if (!o)
                continue;
            mod_gkeep[g] = song.g[MG_ID[g]];
            mod_gw |= (uint8_t)(1u << g);
        }
        song.g[MG_ID[g]] = (int16_t)clamp(mod_gkeep[g] + o, gd->min, gd->max);
    }
}
static __attribute__((noinline)) void mod_bus_end(void)
{
    uint32_t g;
    for (g = 0; g < MG_NB; g++)
        if ((mod_gw >> g) & 1u)
            song.g[MG_ID[g]] = mod_gkeep[g];
    mod_gw = 0;
}
static int32_t mod_space_off(void)
{
    uint32_t p;
    int32_t o = 0;
    for (p = 0; p < NLIVE; p++)
        o += mgs.off[p][MG_NB];
    return clamp(o, -200, 200);
}
static uint32_t mod_gon_any(void)
{
    return mgs.on;
}
static __attribute__((noinline)) void mod_part_put(track_t *t, const int32_t *off, uint32_t dk)
{
    uint32_t p = TRK_IX(t), g;
    if (p >= NLIVE)
        return;
    t->mdk = dk != 0;
    if (!off && !t->mgon)
        return;
    for (g = 0; g < MG_N; g++)
        mod_goff[p][g] = (int16_t)(off ? clamp(off[g], -255, 255) : 0);
    t->mgon = off != 0;
}

typedef struct { int32_t dn, key, tg; uint32_t cnt, pos; uint8_t ph, on, run; } duck_t;
static duck_t duck_st[NTRK];
static uint32_t mod_seed = 0x2545F491u;
static int16_t mod_rand(void)
{
    mod_seed ^= mod_seed << 13;
    mod_seed ^= mod_seed >> 17;
    mod_seed ^= mod_seed << 5;
    return (int16_t)(mod_seed >> 16);
}

static int32_t mod_key(uint32_t note) { return clamp(((int32_t)note - 60) * 512, -32767, 32767); }

static int32_t mod_sh(const track_t *t) { return t->lfo_rnd ? (int32_t)(t->lfo_rnd >> 16) - 32768 : 0; }

static uint8_t mod_cc[2][NTRK];
static int16_t mod_bend[NTRK];
static uint16_t mod_sus[NTRK];
static int32_t mod_tsrc(const track_t *t, uint32_t s, int32_t lfo)
{
    switch (s) {
    case MS_SH:
        return mod_sh(t);
    case MS_SLEW:
        return t->lfo_prev + (((mod_sh(t) - t->lfo_prev) * (int32_t)(t->lfo_ph >> 17)) >> 15);
    case MS_LFO:
        return lfo;
    case MS_LFO2:
        return MODW(t).lfo2;
    case MS_ENV:
        return t->m_env;
    case MS_ENV2:
        return t->m_env2;
    case MS_CYCLE:
        return t->m_cycle;
    case MS_VEL:
        return t->m_vel * 258;
    case MS_KEY:
        return mod_key(t->m_key);
    case MS_RAND:
        return t->m_rnd;
    case MS_MODW:
        return t->mw * 258;
    case MS_AT:
        return t->at * 258;
    case MS_BREATH:
        return mod_cc[0][TRK_IX(t)] * 258;
    case MS_FOOT:
        return mod_cc[1][TRK_IX(t)] * 258;
    case MS_BEND:
        return (int32_t)mod_bend[TRK_IX(t)] * 4;
    case MS_SUS:
        return mod_sus[TRK_IX(t)] ? 32767 : 0;
    case MS_DUCK:
        return duck_st[TRK_IX(t)].dn >> 1;
    default:
        return (s == MS_MORPH ? t->mf : 127 - t->ex_off) * 258;
    }
}

static int32_t mod_gain(uint32_t s, int32_t x, int32_t a)
{
    int32_t u = MS_BIPOLAR(s) ? (x + 32768) >> 1 : x;
    return clamp(32767 - (a > 0 ? ((32767 - u) * a) >> 6 : (u * -a) >> 6), 0, 32767);
}

static void mod_voice_add(uint32_t s, uint32_t d, int32_t x, int32_t a, int32_t *pit, int32_t *cut, int32_t *shp,
                          int32_t *gain)
{
    if (d == MD_PITCH)
        *pit += (x * a * 3) >> 15;
    else if (d == MD_CUT)
        *cut += (x * a) >> 7;
    else if (d == MD_SHP)
        *shp += (x * a) >> 7;
    else
        *gain = mulq15(*gain, mod_gain(s, x, a));
}

#ifndef MX_SLEW
#define MX_SLEW 6554
#endif
typedef struct {
    int32_t v[MR_N];
    uint8_t src[MR_N];
    uint32_t ok;
} mx_sl_t;
#define MXR_BSS __attribute__((section(".bss.mxr")))
static mx_sl_t mx_sl[NLIVE] MXR_BSS;
static __attribute__((noinline)) int32_t mx_slew(const track_t *t, uint32_t k, int32_t x)
{
    uint32_t pi = TRK_IX(t);
    mx_sl_t *c = pi < NLIVE ? &mx_sl[pi] : 0;
    int32_t v, d;
    if (!c)
        return x;
    if (!((c->ok >> k) & 1u)) {
        c->ok |= 1u << k;
        c->v[k] = x;
        return x;
    }
    v = c->v[k];
    d = x - v;
    v += d > MX_SLEW ? MX_SLEW : d < -MX_SLEW ? -MX_SLEW : d;
    c->v[k] = v;
    return v;
}
static uint8_t mod_mixmv[NLIVE] __attribute__((unused)) MXR_BSS;
#define MD_MIXED(d) ((d) == MD_PAN || (d) == MD_LEVEL || (d) == MD_CHO || (d) == MD_DLY || (d) == MD_REV)

static __attribute__((noinline)) int32_t mod_depth(const track_t *t, int32_t lfo, uint32_t dep)
{
    const int16_t *p = t->p;
    int32_t g = 32767;
    for (; dep; dep &= dep - 1u) {
        uint32_t k = (uint32_t)__builtin_ctz(dep), s = (uint32_t)p[MSLOT_ID(k)];
        if (s < MS_N)
            g = mulq15(g, mod_gain(MS_GAIN(p, s), mx_slew(t, k, mod_tsrc(t, s, lfo)), MR_A(t, k)));
    }
    return g;
}

static int mod_compact_p(int16_t *p)
{
    uint32_t k, w = 0;
    int moved = 0;
    for (k = 0; k < NMSLOT; k++) {
        if (!p[MSLOT_ID(k)])
            continue;
        if (w != k) {
            p[MSLOT_ID(w)] = p[MSLOT_ID(k)];
            p[MSLOT_ID(w) + 1u] = p[MSLOT_ID(k) + 1u];
            p[MSLOT_ID(w) + 2u] = p[MSLOT_ID(k) + 2u];
            moved = 1;
        }
        w++;
    }
    for (; w < NMSLOT; w++) {
        if (p[MSLOT_ID(w) + 1u] | p[MSLOT_ID(w) + 2u])
            moved |= !p[MSLOT_ID(w)] ? 0 : 1;
        if (p[MSLOT_ID(w)] | p[MSLOT_ID(w) + 1u] | p[MSLOT_ID(w) + 2u])
            moved = 1;
        p[MSLOT_ID(w)] = p[MSLOT_ID(w) + 1u] = p[MSLOT_ID(w) + 2u] = 0;
    }
    return moved;
}
static int mod_compact(track_t *t) { return mod_compact_p(t->p); }
static int mod_is_src(uint32_t id) { return mslot_of(id) && !mslot_v(id); }

static __attribute__((noinline)) uint32_t mod_legacy_move_p(int16_t *p)
{
    static const struct { uint8_t id, src, dst; } L[5] = {
        {P_ED_FLT, MS_ENV, MD_CUT}, {P_E2SHP, MS_ENV2, MD_SHP},
        {P_L2PIT, MS_LFO2, MD_PITCH}, {P_L2FLT, MS_LFO2, MD_CUT}, {P_L2SHP, MS_LFO2, MD_SHP}};
    uint32_t i, k, lost = 0;
    for (i = 0; i < 5u; i++) {
        if (!p[L[i].id])
            continue;
        (void)mod_compact_p(p);
        for (k = 0; k < NMSLOT && (p[MSLOT_ID(k)] | p[MSLOT_ID(k) + 1u] | p[MSLOT_ID(k) + 2u]); k++)
            ;
        if (k == NMSLOT) {
            lost++;
            continue;
        }
        p[MSLOT_ID(k)] = L[i].src;
        p[MSLOT_ID(k) + 1u] = L[i].dst;
        p[MSLOT_ID(k) + 2u] = p[L[i].id];
        p[L[i].id] = 0;
    }
    return lost;
}
static __attribute__((noinline)) uint32_t mod_legacy_move(track_t *t)
{
    byp_m[PART_OF(t)] = 0;
    return mod_legacy_move_p(t->p);
}
static const struct { uint8_t src, dst; int8_t amt; } MP_PRE[9] = {
    {MS_VEL, MD_E2FLT, 13},
    {MS_AT, MD_DIST},
    {MS_ENV, MD_REV},
    {MS_LFO2, MD_SPACE},
    {MS_CYCLE, MD_RATE},
    {MS_RAND, MD_PAN},
    {MS_KEY, MD_AREL},
    {MS_VEL, MD_AATK},
    {MS_MODW, MD_VIB},
};
static __attribute__((noinline)) void mod_vel_row_p(int16_t *p)
{
    uint32_t k, hv = 0, fz = NMSLOT;
    (void)mod_compact_p(p);
    for (k = 0; k < NMSLOT; k++) {
        hv |= p[MSLOT_ID(k)] == MS_VEL && p[MSLOT_ID(k) + 1u] == MD_E2FLT;
        if (fz == NMSLOT && k < 8u && p[MSLOT_ID(k) + 2u] == 0)
            fz = k;
    }
    if (!hv && fz < NMSLOT) {
        p[MSLOT_ID(fz)] = MP_PRE[0].src;
        p[MSLOT_ID(fz) + 1u] = MP_PRE[0].dst;
        p[MSLOT_ID(fz) + 2u] = MP_PRE[0].amt;
    }
}
static __attribute__((noinline)) void mod_preselect_p(int16_t *p)
{
    uint32_t k, n = 0, j;
    (void)mod_compact_p(p);
    for (k = 0; k < NMSLOT; k++) {
        int dup;
        if (p[MSLOT_ID(k)] | p[MSLOT_ID(k) + 1u] | p[MSLOT_ID(k) + 2u])
            continue;
        for (dup = 1; n < NELEM(MP_PRE) && dup; ) {
            dup = 0;
            for (j = 0; j < NMSLOT; j++)
                dup |= p[MSLOT_ID(j)] == MP_PRE[n].src && p[MSLOT_ID(j) + 1u] == MP_PRE[n].dst;
            if (dup)
                n++;
        }
        if (n >= NELEM(MP_PRE))
            return;
        p[MSLOT_ID(k)] = MP_PRE[n].src;
        p[MSLOT_ID(k) + 1u] = MP_PRE[n].dst;
        p[MSLOT_ID(k) + 2u] = 0;
        n++;
    }
}
static void mod_preselect(track_t *t) { mod_preselect_p(t->p); }

static const param_desc_t MOD_OMIX = {"-", F_INT, -127, 127, 0, 0, 0};
static __attribute__((noinline)) const param_desc_t *mod_pd(const track_t *t, uint32_t id)
{
    if (id == XW_BASE + X_NONE)
        return &MOD_OMIX;
    return id >= XW_BASE || id == P_RES2 ? track_desc(t, id) : id >= P_E0 ? &ENGINES[t->engine]->edit[id - P_E0] : &TP[id];
}

static int8_t lk_virt[NLIVE][64];
static uint8_t lk_virt_n[NLIVE];
_Static_assert(MD_N <= 64, "lk_virt: one byte per destination number");
static inline uint32_t byp_src(const track_t *t, uint32_t s)
{
    static const uint8_t SRCBIT[MS_N] = {[MS_LFO] = BY_LFO1, [MS_SH] = BY_LFO1, [MS_SLEW] = BY_LFO1, [MS_LFO2] = BY_LFO2, [MS_ENV2] = BY_ENV2, [MS_CYCLE] = BY_CYC};
    return MODW(t).byp & SRCBIT[s];
}
#define MAC_NT 24u
typedef struct {
    uint8_t n, eng;
    uint8_t id[MAC_NT];
    int16_t off[MAC_NT];
    int32_t shp;
} mac_set_t;
static mac_set_t mac_set[NLIVE][2];
static volatile uint8_t mac_cur[NLIVE], mac_live[NLIVE];
static __attribute__((noinline)) uint32_t mod_lock_virt(mod_win_t *mod, uint32_t pi, int32_t *goff, uint32_t gb, int32_t *off)
{
    uint32_t k, j;
    if (mac_live[pi]) {
        const mac_set_t *ms = &mac_set[pi][mac_cur[pi] & 1u];
        const track_t *t = &trk[pi];
        mod->shp += ms->shp;
        for (k = 0; k < ms->n && k < MAC_NT; k++) {
            uint32_t id = ms->id[k];
            if ((id >= P_E0 && id < P_E0 + 8u && t->engine != ms->eng) || (id == P_E0 && t->engine == ENGI_WAVE))
                continue;
            for (j = 0; j < mod->nk && mod->kid[j] != id; j++)
                ;
            if (j == mod->nk) {
                if (j >= MOD_NK)
                    continue;
                mod->kid[j] = (uint8_t)id;
                mod->keep[j] = t->p[id];
                off[j] = 0;
                mod->nk++;
            }
            off[j] += ms->off[k];
        }
    }
    if (!lk_virt_n[pi])
        return gb;
    for (k = 1; k < MD_N; k++) {
        int32_t a = lk_virt[pi][k];
        if (!a)
            continue;
        a = MX_AMT(a);
        if (k <= MD_AMP) {
            mod->amp |= k == MD_AMP;
            mod_voice_add(MS_MODW, k, 32767, a, &mod->pit, &mod->cut, &mod->shp, &mod->gain);
        } else if (k == MD_OSCMIX) {
            for (j = 0; j < mod->nk && mod->kid[j] != XW_BASE + X_NONE; j++)
                ;
            if (j == mod->nk) {
                if (j >= MOD_NK)
                    continue;
                mod->kid[j] = XW_BASE + X_NONE;
                mod->keep[j] = trk[pi].p[XW_BASE + X_NONE];
                off[j] = 0;
                mod->nk++;
            }
            off[j] += (127 * a) / 64;
        } else if (MD_IS_BUS(k)) {
            int32_t span = k == MD_SPACE ? 200 : GP[MG_ID[k - MD_BUS]].max - GP[MG_ID[k - MD_BUS]].min;
            if (!gb)
                for (j = 0; j < MG_N; j++)
                    goff[j] = 0;
            gb = 1;
            goff[MG_IDX(k)] += (((32767 * a) >> 6) * span) >> 15;
        }
    }
    return gb;
}
static int16_t mod_morph_o[NLIVE];
#define PN_N (NMSLOT + 6u)
#define PN_X (NMSLOT + 4u)
enum { PNF_E1T = 1, PNF_E2T = 2, PNF_E2FLT = 4, PNF_LEVEL = 8, PNF_DRIFT = 16, PNF_RES = 32, PNF_REND = 64, PNF_ENVS = 128, PNF_PAN = 256, PNF_SAT = 512 };
typedef struct { uint8_t k : 4, sh : 4, s, j; int8_t a; } pn_rt_t;
typedef struct { int16_t base, pv, lo, hi; uint8_t id, kj; } pn_dst_t;
typedef struct {
    pn_rt_t r[PN_N];
    pn_dst_t d[PN_N];
    uint16_t nw;
    uint16_t fl;
    uint32_t dl, dv, dr;
    uint8_t nr, nd, res;
    uint16_t dm[2], f2l;
    uint8_t lo;
} pn_t;
static pn_t pn[NLIVE] __attribute__((section(".pool")));
#define LT_EACH 2
typedef struct {
    uint32_t ph[2];
    int16_t fade[2], o[2];
    uint16_t sh[2];
    int16_t prev, shy;
    int32_t f2;
} lfn_t;
static lfn_t lfn[NLIVE][NVOICE] __attribute__((section(".pool")));
static uint32_t lfn_seed __attribute__((section(".pool")));
static uint32_t lfo2_rand(uint32_t s);
static uint32_t lfn_rand(void) { return lfn_seed = lfo2_rand(lfn_seed); }
static inline int32_t lfn_sh(uint32_t sh) { return (int32_t)sh - 32768; }
static __attribute__((noinline)) void lfn_part(track_t *t)
{
    if (t->p[P_LTRIG] == LT_EACH)
        t->lfo_ph = (uint32_t)t->p[P_LPHASE] << 25, t->lfo_fade = 0;
    if (t->p[P_L2TRIG] == LT_EACH)
        t->lfo2.ph = (uint32_t)t->p[P_L2PHASE] << 25, t->lfo2.fade = 0;
}
static __attribute__((noinline)) void lfn_start(const track_t *t, uint32_t vi, int sounding)
{
    lfn_t *q = &lfn[PART_OF(t)][vi];
    q->ph[0] = (uint32_t)t->p[P_LPHASE] << 25;
    q->ph[1] = (uint32_t)t->p[P_L2PHASE] << 25;
    q->fade[0] = q->fade[1] = 0;
    q->sh[0] = (uint16_t)(lfn_rand() >> 16);
    q->sh[1] = (uint16_t)(lfn_rand() >> 16);
    q->prev = (int16_t)lfn_sh(q->sh[0]);
    if (!sounding) {
        q->shy = q->prev;
        q->o[0] = q->o[1] = 0;
    }
}
#define MS_OWN(s, lo) (MS_VOICE(s) || (((lo) & 1u) && ((s) == MS_LFO || (s) == MS_SH || (s) == MS_SLEW)) || (((lo) & 2u) && (s) == MS_LFO2))
int32_t cycle_value(track_t *t, voice_t *v);
static int32_t mod_key(uint32_t note);
static __attribute__((noinline)) int32_t note_src(track_t *t, voice_t *v, uint32_t vi, uint32_t s, int32_t env)
{
    const lfn_t *q = &lfn[PART_OF(t)][vi];
    switch (s) {
    case MS_VEL:
        return v->mvel * 258;
    case MS_KEY:
        return mod_key(v->note);
    case MS_RAND:
        return v->mrnd;
    case MS_ENV:
        return env;
    case MS_ENV2:
        return E2Q(t, v);
    case MS_LFO:
        return q->o[0];
    case MS_LFO2:
        return q->o[1];
    case MS_SH:
        return q->shy;
    case MS_SLEW:
        return q->prev + (((lfn_sh(q->sh[0]) - q->prev) * (int32_t)(q->ph[0] >> 17)) >> 15);
    default:
        return cycle_value(t, v);
    }
}
static uint32_t trk_vmode(const track_t *t);
static uint8_t dm_split;
static __attribute__((noinline)) int pn_dest(uint32_t e, uint32_t d)
{
    if (MD_ENGINE(d)) {
        uint32_t m = e == ENGI_FM6 ? 0x06u : ENGINES[e] == &ENG_WHEEL ? 0x60u : e == ENGI_WAVE || e == ENGI_PHYS ? 0xFEu : 0xFFu;
        return (int)(m >> (d - MD_E1) & 1u);
    }
    if (d >= MD_AATK && d <= MD_AREL)
        return !ENGINES[e]->ownenv;
    return d == MD_VIB || d == MD_LEVEL || (d >= MD_E2ATK && d <= MD_E2REL) || d == MD_E2FLT || d == MD_RES || d == MD_FMODE || d == MD_RES2 || d == MD_DRIVE || d == MD_BLEND ||
           d == MD_SUBLVL || d >= MD_DRIFT;
}
static inline int pn_mix(const int16_t *p, uint32_t d) { return (d == MD_PAN && !dm_split && !UNI_STACKED(p)) || (d == MD_DIST && !UNI_STACKED(p)); }
_Static_assert(MD_AREL == MD_AATK + 3 && MD_E2REL == MD_E2ATK + 3, "mod.c pn_dest: the envelopes' destinations follow each other");
static __attribute__((noinline)) void pn_add(pn_t *c, uint32_t k, uint32_t s, uint32_t id, uint32_t kj, int32_t a, uint32_t nw, uint32_t bi)
{
    uint32_t j;
    k = k < NMSLOT ? k : k - 2u < PN_X - 1u ? k - 2u : PN_X - 1u;
    if (c->nr >= PN_N)
        return;
    for (j = 0; j < c->nd && c->d[j].id != id; j++)
        ;
    if (j == c->nd) {
        c->d[j].id = (uint8_t)id;
        c->d[j].kj = (uint8_t)kj;
        c->nd++;
        if (id == P_FREEB || id == P_FREEC || id == P_RES2 || id == P_DRV2 || id == P_BLEND || id == XW_BASE + X_SUBLVL || id == XW_BASE + X_NONE || (id >= XW_BASE + X_ODRV && id <= XW_BASE + X_NLVL) || id == P_LD_PIT || id == P_E2FLT || id == P_TRIM || id == P_PAN || id == P_DIST)
            c->dl |= 1u << j;
        if (!((id >= P_ATK && id <= P_REL) || (id >= P_E2ATK && id <= P_E2REL) || id == P_LRATE || id == P_L2RATE || id == P_LD_PIT || id == P_E2FLT))
            c->dr |= 1u << j;
    }
    c->r[c->nr].k = k & 15u;
    c->r[c->nr].sh = (bi ? 7u : 6u) + (id == XW_BASE + X_NONE);
    c->r[c->nr].s = (uint8_t)s;
    c->r[c->nr].j = (uint8_t)j;
    c->r[c->nr++].a = (int8_t)a;
    c->nw |= (uint16_t)(nw << k);
    if (!(s == MS_VEL || s == MS_KEY || s == MS_RAND))
        c->dv |= 1u << j;
    c->fl |= (uint16_t)((s == MS_VEL || s == MS_KEY || s == MS_RAND ? 0 : PNF_ENVS) |
                       (id >= P_ATK && id <= P_REL ? PNF_E1T : id >= P_E2ATK && id <= P_E2REL ? PNF_E2T : id == P_E2FLT ? PNF_E2FLT : id == P_TRIM ? PNF_LEVEL :
                        id == XW_BASE + X_DRIFT ? PNF_DRIFT : id == P_LD_PIT || id == P_LRATE || id == P_L2RATE ? 0 : id == P_PAN ? PNF_PAN : id == P_DIST ? PNF_SAT : id == P_FREEB ? PNF_RES | PNF_REND : PNF_REND));
}
_Static_assert(P_REL == P_ATK + 3 && P_E2REL == P_E2ATK + 3, "mod.c pn_add: the envelopes' settings follow each other");
static __attribute__((noinline)) void pn_bases(track_t *t, pn_t *c, const mod_win_t *mod, const int32_t *off)
{
    uint32_t i, j;
    for (j = 0; j < c->nd; j++) {
        pn_dst_t *d = &c->d[j];
        const param_desc_t *pd = mod_pd(t, d->id);
        int32_t b = clamp(mod->keep[d->kj] + off[d->kj], -32000, 32000);
        d->base = (int16_t)b;
        d->lo = pd->min;
        d->hi = pd->max;
        if (d->id == P_TRIM) {
            for (i = 0; i < c->nr; i++)
                if (c->r[i].j == j) {
                    int32_t a = c->r[i].a, bi = c->r[i].sh == 7u;
                    if (bi && a < 0)
                        a = -a;
                    if (a > 0)
                        b += (((32767 * a) >> (bi ? 7 : 6)) * (d->hi - d->lo) >> 15) + 1;
                }
            t->p[P_TRIM] = (int16_t)clamp(b, d->lo, d->hi);
        } else if (d->id == P_DIST) {
            t->p[P_DIST] = 0;
        }
        d->pv = t->p[d->id];
    }
    if (c->fl & PNF_RES)
        c->res |= 1u;
}
static __attribute__((noinline)) pn_t *pn_open(const track_t *t, uint32_t pi)
{
    pn_t *pc = &pn[pi];
    pc->res = (uint8_t)((pc->res << 1) & 2u);
    pc->nw = pc->dl = pc->dv = pc->dr = 0;
    pc->nr = pc->nd = pc->fl = 0;
    pc->lo = pc->dm[0] = pc->dm[1] = pc->f2l = 0;
    if (trk_vmode(t) != V_POLY)
        return 0;
    pc->lo = (uint8_t)((t->p[P_LTRIG] == LT_EACH ? 1u : 0u) | (t->p[P_L2TRIG] == LT_EACH ? 2u : 0u));
    return pc;
}
static __attribute__((noinline)) uint32_t pn_depth(pn_t *pc, uint32_t k, uint32_t s, uint32_t d)
{
    if (!((d == MD_DEPTH && (pc->lo & 1u)) || (d == MD_DEPTH2 && (pc->lo & 2u))) || !MS_OWN(s, pc->lo))
        return 0;
    pc->dm[d == MD_DEPTH2] |= (uint16_t)(1u << k);
    return 1;
}
static __attribute__((noinline)) uint32_t pn_own(const track_t *t, uint32_t k, uint32_t d, uint32_t lo)
{
    return pn_dest(t->engine, d) || (d == MD_RATE && (lo & 1u)) || (d == MD_RATE2 && (lo & 2u)) || (k < NMSLOT && pn_mix(t->p, d));
}
static int32_t (*volatile const mod_tsrc_x)(const track_t *, uint32_t, int32_t) = mod_tsrc;
static __attribute__((noinline)) uint32_t mod_rare(track_t *t, pn_t *pc, uint32_t k, uint32_t s, uint32_t d, int32_t a, int32_t lfo)
{
    const int16_t *p = t->p;
    uint32_t pi = TRK_IX(t);
    if (d == MD_CUT2) {
        if (k >= NMSLOT)
            t->vrm |= 1u;
        else if (MS_VOICE(s))
            return 1u << k;
        else if (pc && MS_OWN(s, pc->lo))
            pc->f2l |= (uint16_t)(1u << k);
        else
            t->f2add += (mx_slew(t, k, mod_tsrc_x(t, s, lfo)) * a) >> 7;
    } else if (d == MD_MORPH) {
        if (pi < NLIVE) {
            int32_t o = mod_morph_o[pi] + ((((mx_slew(t, k, mod_tsrc_x(t, s, lfo)) * a) >> (MS_BIPOLAR(MS_GAIN(p, s)) ? 7 : 6)) * 127) >> 15);
            mod_morph_o[pi] = (int16_t)clamp(o, -127, 127);
        }
    } else {
        mod_win_t *mod = &MODW(t);
        mod->vfe = (int8_t)clamp(mod->vfe + a, -127, 127);
    }
    return 0;
}
static __attribute__((noinline)) void mod_busoff(int32_t *goff, uint32_t gb, uint32_t d, int32_t x)
{
    int32_t span = d == MD_SPACE ? 200 : GP[MG_ID[d - MD_BUS]].max - GP[MG_ID[d - MD_BUS]].min;
    uint32_t j;
    if (!gb)
        for (j = 0; j < MG_N; j++)
            goff[j] = 0;
    goff[MG_IDX(d)] += (x * span) >> 15;
}
static __attribute__((noinline)) int mod_begin(track_t *t)
{
    const int16_t *p = t->p;
    mod_win_t *mod = &MODW(t);
    int32_t lfo, off[MOD_NK], goff[MG_N];
    uint32_t k, j, act = 0, dep = 0, dep2 = 0, dk = 0, gb = 0, pi = TRK_IX(t), vrm = 0;
    mx_sl_t *mc = pi < NLIVE ? &mx_sl[pi] : 0;
    uint32_t lo = 0, dmk = 0, f2m = 0, cym = 0, cy = 0;
    mod->on = 0;
    mod->e2 = mod->l2 = 0;
    pn_t *pc = pi < NLIVE ? pn_open(t, pi) : 0;
    if (pc)
        lo = pc->lo;
    if (pi < NLIVE)
        mod_morph_o[pi] = 0;
    mod->byp = (uint8_t)(byp_m[pi & 1u] & 0x3Fu);
    t->f2add = 0;
    for (k = 0; k < MR_N; k++) {
        uint32_t qs, qd;
        int32_t qa;
        if (k == NMSLOT || k == NMSLOT + 1u)
            continue;
        if (!p[k < NMSLOT ? MSLOT_ID(k) + 2u : XW_BASE + VR[k - NMSLOT - 2u].slot] && !(pi < NLIVE && mr_x[pi][k]))
            continue;
        (void)mr_get(p, k, &qs, &qd, &qa);
        qa = qs && qd ? MX_AMT(qa) : 0;
        if (pi < NLIVE) {
            if (qs && qd && dist_live[pi])
                qa = mr_x[pi][k] + clamp(qa - mr_x[pi][k], -MR_STEP, MR_STEP);
            mr_x[pi][k] = (int8_t)qa;
        }
        if (qa && !byp_src(t, qs)) {
            if (mc && mc->src[k] != (uint8_t)qs) {
                mc->src[k] = (uint8_t)qs;
                mc->ok &= ~(1u << k);
            }
            act |= 1u << k;
            if (lo && pn_depth(pc, k, qs, qd)) {
                dmk |= 1u << k;
            } else {
                dep |= (uint32_t)(qd == MD_DEPTH) << k;
                dep2 |= (uint32_t)(qd == MD_DEPTH2) << k;
            }
            dk |= qd == MD_DUCK;
            mod->e2 |= qs == MS_ENV2;
            mod->l2 |= qs == MS_LFO2;
            cy |= qs == MS_CYCLE;
        }
    }
    t->f2m = t->cym = t->vrm = 0;
    t->cy = (uint8_t)(cy != 0);
    if (mc) {
        mc->ok &= act | 3u << NMSLOT;
    }
    if (!act && !(pi < NLIVE && (lk_virt_n[pi] | mac_live[pi]))) {
        if (t->mgon | t->mdk)
            mod_part_put(t, 0, 0);
        return 0;
    }
    lfo = mulq15(t->lfo_val, t->lfo_fade);
    mod->lfo2 = mod->l2 ? mulq15(t->lfo2.val, t->lfo2.fade) : 0;
    mod->on = 1;
    mod->amp = 0;
    mod->nv = mod->nk = 0;
    mod->vfe = 0;
    mod->pit = mod->cut = mod->shp = 0;
    mod->gain = 32767;
    mod->ldep = dep ? mod_depth(t, lfo, dep) : 32767;
    mod->ldep2 = dep2 ? mod_depth(t, lfo, dep2) : 32767;
    if (mod->ldep < 32767)
        lfo = mulq15(lfo, mod->ldep);
    if (mod->ldep2 < 32767)
        mod->lfo2 = mulq15(mod->lfo2, mod->ldep2);
    for (act &= ~(dep | dep2 | dmk); act; act &= act - 1u) {
        uint32_t s, d;
        int32_t a, x;
        k = (uint32_t)__builtin_ctz(act);
        (void)mr_get(p, k, &s, &d, &a);
        a = MR_A(t, k);
        if (s >= MS_N || d >= MD_N)
            continue;
        if (d == MD_CUT2 || d == MD_MORPH || (d == MD_E2FLT && s == MS_VEL)) {
            f2m |= mod_rare(t, pc, k, s, d, a, lfo);
            continue;
        }
        if (d <= MD_AMP && (s == MS_CYCLE || (MS_OWN(s, lo) && !MS_VOICE(s)))) {    
            if (k >= NMSLOT)
                vrm |= 2u;
            else
                cym |= 1u << k;
            continue;
        }
        if (d <= MD_AMP) {
            mod->amp |= d == MD_AMP;
            if (MS_VOICE(s)) {
                mod->vsrc[mod->nv] = (uint8_t)s;
                mod->vdst[mod->nv] = (uint8_t)d;
                mod->vamt[mod->nv++] = (int8_t)a;
            } else {
                mod_voice_add(MS_GAIN(p, s), d, mx_slew(t, k, mod_tsrc(t, s, lfo)), a, &mod->pit, &mod->cut, &mod->shp, &mod->gain);
            }
            continue;
        }
        uint32_t own = pc && MS_OWN(s, lo) && pn_own(t, k, d, lo);
        x = own ? 0 : mx_slew(t, k, mod_tsrc(t, s, lfo));
        if (MD_IS_BUS(d)) {
            mod_busoff(goff, gb, d, (x * a) >> (MS_BIPOLAR(MS_GAIN(p, s)) ? 7 : 6));
            gb = 1;
            continue;
        }
        {
            uint32_t id = mod_param(d);
            const param_desc_t *pd;
            if (id == P_E0 && t->engine == ENGI_WAVE)
                continue;
            pd = mod_pd(t, id);
            for (j = 0; j < mod->nk && mod->kid[j] != id; j++)
                ;
            if (j == mod->nk) {
                mod->kid[j] = (uint8_t)id;
                mod->keep[j] = p[id];
                off[j] = 0;
                mod->nk++;
            }
            if (own) {
                pn_add(pc, k, s, id, j, a, !((mc->ok >> k) & 1u), MS_BIPOLAR(MS_GAIN(p, s)));
                mc->ok |= 1u << k;
                continue;
            }
            off[j] += (((x * a) >> ((MS_BIPOLAR(MS_GAIN(p, s)) ? 7 : 6) + (d == MD_OSCMIX))) * (pd->max - pd->min)) >> 15;
        }
    }
    if (pi < NLIVE && (lk_virt_n[pi] | mac_live[pi]))
        gb |= mod_lock_virt(mod, pi, goff, gb, off);
    for (j = 0; j < mod->nk; j++) {
        uint32_t id = mod->kid[j];
        const param_desc_t *pd = mod_pd(t, id);
        t->p[id] = (int16_t)clamp(mod->keep[j] + off[j], pd->min, pd->max);
    }
    if (pc && pc->nr)
        pn_bases(t, pc, mod, off);
    t->f2m = (uint16_t)f2m;
    t->cym = (uint16_t)cym;
    t->vrm |= (uint8_t)vrm;
    if (gb | dk | t->mgon | t->mdk)
        mod_part_put(t, gb ? goff : 0, dk);
    return 1;
}

static __attribute__((noinline)) void mod_end(track_t *t)
{
    mod_win_t *mod = &MODW(t);
    uint32_t j;
    for (j = 0; j < mod->nk; j++)
        t->p[mod->kid[j]] = mod->keep[j];
    if (TRK_IX(t) < NLIVE)
        pn[TRK_IX(t)].fl = pn[TRK_IX(t)].nr = pn[TRK_IX(t)].nd = 0;
    mod->on = 0;
}

static __attribute__((noinline)) void mod_voice(track_t *t, voice_t *v, vmod_t *m, int32_t fine)
{
    const mod_win_t *mod = &MODW(t);
    int32_t pit = mod->pit, cut = mod->cut, shp = mod->shp, gain = mod->gain, env = m->envq15;
    uint32_t k;
    if (v == &t->v[t->m_vi]) {
        t->m_env = env;
        t->m_env2 = ((mod->byp & BY_ENV2) ? 0 : v->env2 >> 9);
    }
    for (k = 0; k < mod->nv; k++) {
        uint32_t s = mod->vsrc[k];
        int32_t x = s == MS_ENV ? env : s == MS_ENV2 ? ((mod->byp & BY_ENV2) ? 0 : v->env2 >> 9) : s == MS_VEL ? v->mvel * 258 : s == MS_KEY ?
                    mod_key(v->note) : v->mrnd;
        mod_voice_add(s, mod->vdst[k], x, mod->vamt[k], &pit, &cut, &shp, &gain);
    }
    if (pit) {
        m->pitch16 = clamp(m->pitch16 + pit, 0, 2047);
        m->inc = pitch_inc(m->pitch16);
        if (fine)
            m->inc += (uint32_t)((int32_t)(m->inc >> 12) * fine);
    }
    m->cutoff = clamp(m->cutoff + cut, -150 * 256, 150 * 256);
    m->shape = clamp(m->shape + shp, -62 * 256, 190 * 256);
    if (mod->amp) {
        m->amp1 = mulq15(m->amp1, gain);
        v->env_out = m->amp1;
    }
}

static __attribute__((noinline)) int32_t mod_f2_voice(track_t *t, voice_t *v, int32_t venv)
{
    const int16_t *p = t->p;
    int32_t sum = t->f2add;
    uint32_t m;
    for (m = t->f2m; m; m &= m - 1u) {
        uint32_t k = (uint32_t)__builtin_ctz(m), s = (uint32_t)p[MSLOT_ID(k)];
        int32_t x = s == MS_ENV ? venv : s == MS_ENV2 ? E2Q(t, v) : s == MS_VEL ? v->mvel * 258 : s == MS_KEY ? mod_key(v->note) : s == MS_CYCLE ? cycle_value(t, v) : v->mrnd;
        sum += (x * MR_A(t, k)) >> 7;
    }
    if (t->vrm & 1u)
        sum += (cycle_value(t, v) * MR_A(t, MR_CYCUT2)) >> 7;
    return sum;
}
static __attribute__((noinline)) void mod_cycle_voice(track_t *t, voice_t *v, uint32_t vi, vmod_t *m, int32_t fine)
{
    const int16_t *p = t->p;
    int32_t pit = 0, cut = 0, shp = 0, gain = 32767, x = cycle_value(t, v);
    uint32_t cm, amp = 0;
    if (t->cy && v == &t->v[t->m_vi])
        t->m_cycle = x;
    for (cm = t->cym; cm; cm &= cm - 1u) {
        uint32_t k = (uint32_t)__builtin_ctz(cm), d = (uint32_t)p[MSLOT_ID(k) + 1u], s = (uint32_t)p[MSLOT_ID(k)];
        amp |= d == MD_AMP;
        mod_voice_add(MS_GAIN(p, s), d, s == MS_CYCLE ? x : note_src(t, v, vi, s, 0), MR_A(t, k), &pit, &cut, &shp, &gain);
    }
    if (t->vrm & 2u)
        mod_voice_add(MS_CYCLE, MD_PITCH, x, MR_A(t, MR_CYPIT), &pit, &cut, &shp, &gain);
    if (!t->cym && !(t->vrm & 2u))
        return;
    if (pit) {
        m->pitch16 = clamp(m->pitch16 + pit, 0, 2047);
        m->inc = pitch_inc(m->pitch16);
        if (fine)
            m->inc += (uint32_t)((int32_t)(m->inc >> 12) * fine);
    }
    m->cutoff = clamp(m->cutoff + cut, -150 * 256, 150 * 256);
    m->shape = clamp(m->shape + shp, -62 * 256, 190 * 256);
    if (amp) {
        m->amp1 = mulq15(m->amp1, gain);
        v->env_out = m->amp1;
    }
}
static void mod_note(track_t *t, uint32_t note, uint32_t vel)
{
    t->m_vel = (uint8_t)vel;
    t->m_key = (uint8_t)note;
    t->m_rnd = mod_rand();
}

static __attribute__((noinline)) void mod_midi(track_t *t, uint32_t st, uint32_t d1, uint32_t d2)
{
    if (st == 0xD0u) {
        t->at = (uint8_t)d1;
    } else if (st == 0xB0u) {
        if (d1 == 1u)
            t->mw = (uint8_t)d2;
        else if (d1 == 11u)
            t->ex_off = (uint8_t)(127u - d2);
        else if (d1 == 2u)
            mod_cc[0][TRK_IX(t)] = (uint8_t)d2;
        else if (d1 == 4u)
            mod_cc[1][TRK_IX(t)] = (uint8_t)d2;
        else if (d1 == 121u) {
            t->mw = t->at = t->ex_off = 0;
            mod_cc[0][TRK_IX(t)] = mod_cc[1][TRK_IX(t)] = 0;
        }
    }
}

static __attribute__((noinline)) const char *mod_dst_name(const track_t *t, int32_t v)
{
    v = clamp(v, 0, MD_N - 1);
    if (MD_ENGINE(v) || (v >= MD_INSA && v <= MD_INSC)) {
        const param_desc_t *dd = track_desc(t, MD_ENGINE(v) ? P_E0 + (uint32_t)(v - MD_E1) : P_IA + (uint32_t)(v - MD_INSA));
        const char *l = dd->label;
        if (l && l[0] && l[0] != '-') {
            return str_eq(l, "LPF") ? "LOW-PASS" : str_eq(l, "FDBK") ? "FEEDBACK" : desc_shown(dd);
        }
    }
    if (v == MD_BUS + 3 && dly_ev_ui())
        return "DELAY\nCHANCE";
    if (v >= MD_CUT2 && v <= MD_SUBLVL) {
        int comb = t->p[P_TWTYPE] == TT_COMB;
        return v == MD_CUT2 ? (comb ? "TWIN\nTUNE" : "TWIN\nCUTOFF") : v == MD_RES2 ? (comb ? "TWIN\nFEEDBACK" : "TWIN\nRES") : v == MD_DRIVE ? "FILTER\nDRIVE" : v == MD_BLEND ? "FILTER\nBLEND" : "SUB\nLEVEL";
    }
    if (v == MD_LEVEL)
        return "PATCH\nLEVEL";
    if (v == MD_RES)
        return "MULTI\nRES";
    if (v >= MD_AATK && v < MD_CUT2) {
        static const char *const AT[4] = {"AMP ENV\nATTACK", "AMP ENV\nDECAY", "AMP ENV\nSUSTAIN", "AMP ENV\nRELEASE"};
        return AT[v - MD_AATK];
    }
    switch (v) {
    case MD_SHP:    return "TIMBRE";
    case MD_DIST:   return "SATURATION";
    case MD_CHO:    return "CHORUS\nSEND";
    case MD_DLY:    return "DELAY\nSEND";
    case MD_REV:    return "REVERB\nSEND";
    case MD_RATE:   return "LFO 1\nRATE";
    case MD_VIB:    return "LFO 1\nPITCH DEPTH";
    case MD_DEPTH:  return "LFO 1\nDEPTH";
    case MD_DEPTH2: return "LFO 2\nDEPTH";
    case MD_RATE2:  return "LFO 2\nRATE";
    case MD_IMIX:   return "INSERT\nMIX";
    case MD_E2ATK:  return "FILTER ENV\nATTACK";
    case MD_E2DEC:  return "FILTER ENV\nDECAY";
    case MD_E2SUS:  return "FILTER ENV\nSUSTAIN";
    case MD_E2REL:  return "FILTER ENV\nRELEASE";
    case MD_E2FLT:  return "FILTER ENV\nMULTI CUTOFF";
    case MD_E2SHP:  return "FILTER ENV\nTIMBRE";
    case MD_CRATE:  return "CHORUS\nRATE";
    case MD_CDEP:   return "CHORUS\nDEPTH";
    case MD_DFB:    return "DELAY\nFEEDBACK";
    case MD_DMDEP:  return "DELAY\nMOD DEPTH";
    case MD_DMRATE: return "DELAY\nMOD RATE";
    case MD_RDAMP:  return "REVERB\nDAMPING";
    case MD_OSCMIX: return "OSC\nMIX";
    case MD_ODRIVE: return "OSC\nDRIVE";
    case MD_NLEVEL: return "NOISE\nLEVEL";
    case MD_NCOLOR: return "NOISE\nCOLOR";
    case MD_AMP:    return "AMP\nLEVEL";
    case MD_FMODE:  return "MULTI\nMODE";
    case MD_SPACE:  return "SPACE";
    case MD_DRIFT:  return "ANALOG\nDRIFT";
    case MD_DUCK:   return "DUCK\nDEPTH";
    default: break;
    }
    if (v == MD_CUT)
        return "MULTI\nCUTOFF";
    return N_MDST[v];
}

static __attribute__((noinline)) const char *mod_dst_why(const track_t *t, int32_t v)
{
    v = clamp(v, 0, MD_N - 1);
    if (MD_ENGINE(v)) {
        const char *l = track_desc(t, P_E0 + (uint32_t)(v - MD_E1))->label;
        if (!l || !l[0] || l[0] == '-')
            return "UNUSED";
        return mod_e_why(eng_idx(t->eng_req), (uint32_t)(v - MD_E1)) ? mod_e_why(eng_idx(t->eng_req), (uint32_t)(v - MD_E1))
             : mod_e_inert(t, (uint32_t)(v - MD_E1)) ? "WAVE" : 0;
    }
    if ((v == MD_SHP || v == MD_E2SHP) && mod_shp_inert(t))
        return "WAVE";
    if (v == MD_PAN && duell_mode_req == DM_SPLIT)
        return "DUEL";
    if (v == MD_BUS + 4 && dly_mode_why(G_DMRATE))
        return dly_mode_why(G_DMRATE);
    if (v >= MD_INSA && v <= MD_IMIX && !t->p[P_ITYPE])
        return "INS OFF";
    if (v == MD_RES && !ENGINES[eng_idx(t->eng_req)]->ufilt)
        return "ENGINE";
    if (v >= MD_AATK && v < MD_CUT2 && ENGINES[eng_idx(t->eng_req)]->ownenv)
        return "OWN ENV";
    if ((v == MD_OSCMIX || v == MD_ODRIVE) && ENGINES[eng_idx(t->eng_req)] != &ENG_ANALOG)
        return "ENGINE";
    if (v >= MD_CUT2 && v <= MD_BLEND && !t->p[P_TWTYPE])
        return "TWIN OFF";
    return 0;
}

static __attribute__((noinline)) int mod_dst_offered(const track_t *t, int32_t v)
{
    const char *w;
    if (v <= 0)
        return 1;
    if (v >= MD_N || mod_dst_removed(eng_idx(t->eng_req), v))
        return 0;
    w = mod_dst_why(t, v);
    return !w;
}

static __attribute__((noinline)) uint32_t mod_lock_id(uint32_t d)
{
    static const uint8_t LOCK_ID[MD_N] = {
        [MD_CUT] = P_FREEA, [MD_PAN] = P_PAN, [MD_DIST] = P_DIST, [MD_CHO] = P_CHOR, [MD_DLY] = P_DLY, [MD_REV] = P_REV,
        [MD_RATE] = P_LRATE, [MD_VIB] = P_LD_PIT, [MD_RATE2] = P_L2RATE, [MD_LEVEL] = P_TRIM,
        [MD_INSA] = P_IA, [MD_INSB] = P_IB, [MD_INSC] = P_IC, [MD_IMIX] = P_IMIX, [MD_DUCK] = P_DKDEP,
        [MD_E2ATK] = P_E2ATK, [MD_E2DEC] = P_E2DEC, [MD_E2SUS] = P_E2SUS, [MD_E2REL] = P_E2REL, [MD_E2FLT] = P_E2FLT,
        [MD_RES] = P_FREEB, [MD_FMODE] = P_FREEC,
        [MD_AATK] = P_ATK, [MD_ADEC] = P_DEC, [MD_ASUS] = P_SUS, [MD_AREL] = P_REL,
        [MD_CUT2] = P_CUT2, [MD_RES2] = P_RES2, [MD_DRIVE] = P_DRV2, [MD_BLEND] = P_BLEND,
        [MD_SUBLVL] = XW_BASE + X_SUBLVL,
        [MD_DRIFT] = XW_BASE + X_DRIFT,
        [MD_ODRIVE] = XW_BASE + X_ODRV, [MD_NLEVEL] = XW_BASE + X_NLVL, [MD_NCOLOR] = XW_BASE + X_NCOL,
        [MD_OSCMIX] = MOTION_VBASE + MD_OSCMIX,
        [MD_PITCH] = MOTION_VBASE + MD_PITCH, [MD_SHP] = MOTION_VBASE + MD_SHP, [MD_AMP] = MOTION_VBASE + MD_AMP,
        [MD_CRATE] = MOTION_VBASE + MD_CRATE, [MD_CDEP] = MOTION_VBASE + MD_CDEP, [MD_DFB] = MOTION_VBASE + MD_DFB, [MD_DMDEP] = MOTION_VBASE + MD_DMDEP,
        [MD_DMRATE] = MOTION_VBASE + MD_DMRATE, [MD_RSIZE] = MOTION_VBASE + MD_RSIZE, [MD_RDAMP] = MOTION_VBASE + MD_RDAMP, [MD_SPACE] = MOTION_VBASE + MD_SPACE};
    if (d >= MD_N)
        return 0;
    return MD_ENGINE(d) ? P_E0 + d - MD_E1 : LOCK_ID[d];
}
static __attribute__((noinline)) uint32_t mod_lock_dst(uint32_t id)
{
    uint32_t d;
    if (id == 0u || id > 255u)
        return 0;
    for (d = 1; d < MD_N; d++)
        if (mod_lock_id(d) == id)
            return d;
    return 0;
}
static const param_desc_t LOCK_VD = PD("AMT", F_BIPCT, -64, 63, 0);
static const param_desc_t *lock_desc_of(uint32_t e, uint32_t tid) { return tid >= MOTION_VBASE ? &LOCK_VD : param_desc_of(e, tid); }
static const param_desc_t *lock_desc(const track_t *t, uint32_t tid) { return tid >= MOTION_VBASE ? &LOCK_VD : track_desc(t, tid); }
static __attribute__((noinline)) int mod_lock_ok(const track_t *t, uint32_t id)
{
    uint32_t d = mod_lock_dst(id);
    return d && mod_dst_offered(t, (int32_t)d);
}

static __attribute__((noinline)) void mod_dst_line(const track_t *t, int32_t v, char *b, const char **more)
{
    static const char FULL[] =
        "NONE\0""PITCH\0""MULTI CUTOFF\0""TIMBRE\0""AMP LEVEL\0""PAN\0""SATURATION\0""CHORUS SEND\0"
        "DELAY SEND\0""REVERB SEND\0""LFO 1 RATE\0""LFO 1 PITCH DEPTH\0""\0""\0""\0""\0""\0""\0""\0""\0""LFO 1 DEPTH\0"
        "LFO 2 RATE\0""LFO 2 DEPTH\0""PATCH LEVEL\0""\0""\0""\0""INSERT MIX\0""EQ LOW GAIN\0""EQ MID GAIN\0""EQ HIGH GAIN\0"
        "DUCK DEPTH\0""FILTER ENV ATTACK\0""FILTER ENV DECAY\0""FILTER ENV SUSTAIN\0""FILTER ENV RELEASE\0""FILTER ENV MULTI CUTOFF\0"
        "FILTER ENV TIMBRE\0""MULTI RES\0""CHORUS RATE\0""CHORUS DEPTH\0""DELAY FEEDBACK\0""DELAY MOD DEPTH\0"
        "DELAY MOD RATE\0""REVERB SIZE\0""REVERB DAMPING\0""MULTI MODE\0"
        "AMP ENV ATTACK\0""AMP ENV DECAY\0""AMP ENV SUSTAIN\0""AMP ENV RELEASE\0"
        "TWIN CUTOFF\0""TWIN RES\0""FILTER DRIVE\0""FILTER BLEND\0""SUB LEVEL\0""SPACE\0""MORPH\0""ANALOG DRIFT\0""OSC MIX\0""OSC DRIVE\0""NOISE LEVEL\0""NOISE COLOR\0";
    const char *f = FULL;
    const char *why;
    uint32_t n;
    int32_t k;
    v = clamp(v, 0, MD_N - 1);
    for (k = v; k; k--)
        f += str_len(f) + 1u;
    why = mod_dst_why(t, v);
    str_cpy(b, "DEST: ", 32);
    n = str_len(b);
    if (MD_ENGINE(v) || (v >= MD_INSA && v <= MD_INSC)) {
        str_cpy(b + n, MD_ENGINE(v) ? eng_shown(ENGINES[eng_idx(t->eng_req)]->name) : "INSERT", 32 - n);
        n = str_len(b);
        str_cpy(b + n, " ", 32 - n);
        if (MD_ENGINE(v) && why && why[0] == 'U') {
            char where[14];
            str_cpy(where, "EDIT 1 KNOB 1", sizeof where);
            where[5] = (char)('1' + (v - MD_E1) / 4);
            where[12] = (char)('1' + (v - MD_E1) % 4);
            str_cpy(b + n + 1u, where, 32 - n - 1u);
        } else {
            const char *nm = mod_dst_name(t, v);
            str_cpy(b + n + 1u, nm == N_MDST[v] && !MD_ENGINE(v) ? nm + 4 : nm, 32 - n - 1u);
            for (n = n + 1u; b[n]; n++)
                if (b[n] == '\n')
                    b[n] = ' ';
        }
    } else {
        str_cpy(b + n, v == MD_BUS + 3 && dly_ev_ui() ? "DELAY CHANCE" : t->p[P_TWTYPE] == TT_COMB && v == MD_CUT2 ? "TWIN TUNE" : t->p[P_TWTYPE] == TT_COMB && v == MD_RES2 ? "TWIN FEEDBACK" : f, 32 - n);
    }
    *more = !why ? 0 : v == MD_BUS + 4 ? "NOT USED IN THIS DELAY MODE" : why[0] == 'U' ? "NOT USED BY THIS ENGINE" : why[0] == 'R' ? "A TABLE CHANGE IS A REBUILD"
          : why[0] == 'L' ? "SLOT LOADS A WHOLE PATCH" : why[0] == 'A' ? "READ ONLY AS A NOTE STARTS"
          : why[0] == 'D' ? "DUEL: EACH PART ON ITS SIDE" : why[0] == 'I' ? "THE INSERT TYPE IS OFF"
          : why[0] == 'W' ? "NOT USED WITH THIS WAVE" : why[0] == 'O' ? "NOT USED BY THIS ENGINE"
          : why[0] == 'T' ? "THE TWIN FILTER IS OFF"
          : v == MD_OSCMIX || v == MD_ODRIVE ? "ONLY ON THE ANALOG ENGINE" : "THIS ENGINE HAS ITS OWN FILTER";
    if (!why && v == MD_SPACE)
        *more = "SHARED: BOTH PARTS ADD";
    else if (!why && MD_IS_BUS(v))
        *more = duell_mode_req == DM_SPLIT ? (t == trk ? "MOVES BUS A ONLY (PART 1)" : "MOVES BUS B ONLY (PART 2)")
                                           : "SHARED BUS: BOTH PARTS ADD";
}

#include "macro.c"
