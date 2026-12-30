/* SPDX-License-Identifier: GPL-3.0-only */

#define MORPH_HIST 3u
#ifndef XH
#define XH 3u
#endif
_Static_assert(XH >= 1u && XH <= MORPH_HIST && MORPH_HIST % XH == 0u, "XH: 1 or 3");
#define MORPH_AMOUNT_DEF 15u
#define MORPH_RAMP_N (FS / 20u)
#define MORPH_RAMP_STEP ((32768u * CTL + MORPH_RAMP_N / 2u) / MORPH_RAMP_N)
enum { MT_SELECTED, MT_BOTH };
#ifndef EDITB_PINH
#define EDITB_PINH MORPH_HIST
#endif
_Static_assert(EDITB_PINH >= 1u && EDITB_PINH <= MORPH_HIST && MORPH_HIST % EDITB_PINH == 0u, "EDITB_PINH: 1 or 3");
#define PIN_BYTES ((EXT_P_LEN + 7) / 8)
#define MK_PIN 0x40u

enum { MK_EX, MK_HARD, MK_CONT, MK_FADE, MK_SLOT, MK_STEP };
#define MF_LOG 1u
#define MF_ZERO 2u
#define MF_STEREO 4u
#define MF_CAP 8u
#define MF_FLOOR 16u
#define MF_CEIL 32u
#define MF_RISE 64u
#define MF_NFADE 128u
#define MF_PIT 256u
#define MF_NEVER 512u
#define MF_DRAW 2048u
#define MF_ARP 1024u
#define MF_WONLY 8192u
#define MF_DUCK 32768u
#define MF_SW 4096u
#define MF_GONE 16384u
typedef struct { uint8_t kind; uint16_t flags; int8_t lim; } mtag_t;
#define T_EX {MK_EX, 0, 0}
#define T_HARD {MK_HARD, 0, 0}
#define T_C {MK_CONT, 0, 0}
#define T_CL {MK_CONT, MF_LOG, 0}
#define T_CF(f, l) {MK_CONT, (f), (l)}
#define T_F {MK_FADE, 0, 0}
#define T_FN(n) {MK_FADE, MF_NFADE, (n)}
#define T_SLOT {MK_SLOT, 0, 0}
#define T_PIT {MK_EX, MF_PIT, 0}
#define T_NEV {MK_EX, MF_NEVER, 0}
#define T_GONE(c) {MK_EX, MF_GONE, (c)}
#define T_ARPS {MK_HARD, MF_ARP, 0}
#define T_W(f, l) {MK_CONT, MF_WONLY | (f), (l)}
#define MORPH_SEND_CEIL 114

#define MC_WILD 1u
#define MC_ARP 2u
#define MC_PIT 4u
#define MC_STEREO 8u
#define MC_PART 16u
#define MC_SET 7u
#define MC_LIST 32u
static uint8_t mrc;

static const mtag_t MT[P_E0] = {
    [P_LEVEL] = T_NEV,
    [P_ATK] = T_CF(MF_LOG | MF_CEIL, 96), [P_DEC] = T_CL,                                     [P_SUS] = T_CF(MF_FLOOR, 24), [P_REL] = T_CL,
    [P_ED_FLT] = T_GONE(1), [P_ED_PIT] = T_CF(MF_ZERO, 0), [P_ED_SHP] = T_C, [P_EQLG] = T_W(MF_CAP, 6),
    [P_LRATE] = T_CL, [P_LWAVE] = T_F, [P_LPHASE] = T_C, [P_LFADE] = T_CL,
    [P_LD_PIT] = T_CF(MF_ZERO, 0), [P_LD_FLT] = T_CF(MF_CAP, 32), [P_LD_SHP] = T_C, [P_LD_AMP] = T_CF(MF_CAP, 12),
    [P_AMODE] = T_ARPS, [P_ARATE] = T_ARPS, [P_AOCT] = T_ARPS, [P_AGATE] = T_ARPS,
    [P_ASWING] = T_NEV, [P_APROB] = T_NEV, [P_AHOLD] = T_NEV, [P_AORDER] = T_NEV,
    [P_RES2] = T_CF(MF_CEIL, 108), [P_DRV2] = T_CF(MF_RISE, 32), [P_KTRK] = T_NEV, [P_TRANS] = T_PIT,
    [P_SLEN] = T_NEV, [P_SDIV] = T_NEV, [P_SSWING] = T_NEV, [P_SGATE] = T_NEV,
    [P_DIST] = T_CF(MF_RISE, 40), [P_CHOR] = T_CF(MF_CEIL, MORPH_SEND_CEIL), [P_DLY] = T_CF(MF_CEIL, MORPH_SEND_CEIL),
    [P_REV] = T_CF(MF_CEIL, MORPH_SEND_CEIL),
    [P_VOICE] = T_EX, [P_GLIDE] = T_CF(MF_LOG | MF_ZERO, 0), [P_PAN] = T_CF(MF_STEREO, 0), [P_MUTE] = T_NEV,
    [P_GLMODE] = T_HARD, [P_PRIO] = T_HARD, [P_TWTYPE] = T_HARD, [P_DETUNE] = T_CF(MF_CAP, 32),
    [P_FREEA] = T_GONE(0), [P_FREEB] = T_GONE(0), [P_FREEC] = T_GONE(0), [P_FREED] = T_GONE(1),
    [P_M1SRC] = T_SLOT, [P_M1DST] = T_SLOT, [P_M1AMT] = T_SLOT, [P_M2SRC] = T_SLOT, [P_M2DST] = T_SLOT, [P_M2AMT] = T_SLOT,
    [P_M3SRC] = T_SLOT, [P_M3DST] = T_SLOT, [P_M3AMT] = T_SLOT, [P_M4SRC] = T_SLOT, [P_M4DST] = T_SLOT, [P_M4AMT] = T_SLOT,
    [P_M5SRC] = T_SLOT, [P_M5DST] = T_SLOT, [P_M5AMT] = T_SLOT, [P_M6SRC] = T_SLOT, [P_M6DST] = T_SLOT, [P_M6AMT] = T_SLOT,
    [P_M7SRC] = T_SLOT, [P_M7DST] = T_SLOT, [P_M7AMT] = T_SLOT, [P_M8SRC] = T_SLOT, [P_M8DST] = T_SLOT, [P_M8AMT] = T_SLOT,
    [P_E2ATK] = T_CL, [P_E2DEC] = T_CL, [P_E2SUS] = T_C, [P_E2REL] = T_CL,
    [P_L2RATE] = T_CL, [P_L2WAVE] = T_F, [P_L2PHASE] = T_C, [P_L2FADE] = T_CL,
    [P_CHRD] = T_NEV, [P_VOIC] = T_NEV, [P_L2SYNC] = T_HARD, [P_L2TRIG] = T_HARD, [P_L2POL] = T_EX,
    [P_ATGT] = T_NEV, [P_EQLF] = T_W(0, 0), [P_EQMG] = T_W(MF_CAP, 6), [P_EQMF] = T_W(0, 0), [P_EQMQ] = T_W(0, 0),
    [P_LSYNC] = T_HARD, [P_LTRIG] = T_HARD, [P_LPOL] = T_EX, [P_SQNT] = T_NEV, [P_SPRD] = T_CF(MF_STEREO, 0),
    [P_ITYPE] = T_EX, [P_IA] = T_C, [P_IB] = T_C, [P_IC] = T_C, [P_IMIX] = T_C,
    [P_BLEND] = T_C,
    [P_ESYNC] = T_HARD,
    [P_EQHG] = T_W(MF_CAP, 6), [P_EQHF] = T_W(0, 0),
    [P_DKCRV] = T_NEV, [P_CUT2] = T_C, [P_DKSRC] = T_NEV, [P_DKRATE] = T_NEV,
    [P_DKDEP] = T_CF(MF_DUCK | MF_CEIL, 50), [P_DKATK] = T_CF(MF_DUCK, 0), [P_TRIM] = T_CF(MF_DUCK, 0), [P_DKRLS] = T_CF(MF_DUCK, 0),
    [P_DKTHR] = T_CF(MF_DUCK, 0),
    [P_E2FLT] = T_C, [P_E2SHP] = T_GONE(1),
    [P_L2PIT] = T_GONE(1), [P_L2FLT] = T_GONE(1), [P_L2SHP] = T_GONE(1),
};

static const mtag_t MTX[NX] = {
    [X_ROUTE] = T_HARD, [X_LINK] = T_HARD,
    [X_KTRK2] = T_CF(MF_CAP, 32), [X_ENV2] = T_C, [X_LFO1] = T_CF(MF_CAP, 32), [X_LFO2] = T_CF(MF_CAP, 32),
    [X_SUBLVL] = T_CF(MF_RISE, 48), [X_SUBOCT] = T_HARD, [X_SUBWAVE] = T_HARD, [X_DRIFT] = T_CF(MF_RISE, 48),
    [X_CYMODE] = T_HARD, [X_CYRISE] = T_CL, [X_CYFALL] = T_CL, [X_CYCURVE] = T_C, [X_CYSYNC] = T_HARD,
    [X_ESAT] = T_C, [X_E2BLD] = T_C, [X_E2DRV] = T_C, [X_E2RES] = T_C, [X_CYCUT2] = T_C, [X_CYPAN] = T_C,
    [X_L2RES2] = T_CF(MF_CAP, 32), [X_L2FMODE] = T_CF(MF_CAP, 32), [X_L2BLD] = T_CF(MF_CAP, 32),
    [X_OW1] = T_F, [X_OW2] = T_F, [X_OW3] = T_F, [X_OSYNC] = T_HARD, [X_ODRV] = T_CF(MF_RISE, 48), [X_NCOL] = T_C, [X_NLVL] = T_CF(MF_RISE, 48),
    [X_M9SRC] = T_SLOT, [X_M9DST] = T_SLOT, [X_M9AMT] = T_SLOT, [X_M10SRC] = T_SLOT, [X_M10DST] = T_SLOT, [X_M10AMT] = T_SLOT,
    [X_M11SRC] = T_SLOT, [X_M11DST] = T_SLOT, [X_M11AMT] = T_SLOT, [X_M12SRC] = T_SLOT, [X_M12DST] = T_SLOT, [X_M12AMT] = T_SLOT,
    [X_SUBCLEAN] = T_C,
};
#define MORPH_OLD(id) ((id) == P_RES2 || (id) == P_DRV2 || (id) == P_TWTYPE || (id) == P_BLEND || (id) == P_CUT2)

typedef struct { const engine_t *e; mtag_t t[8]; } metag_t;
static const metag_t MET[] = {
    {&ENG_ANALOG, {T_C, T_PIT, T_PIT, T_CF(MF_CAP, 10), T_C, T_C, T_C, T_C}},
    {&ENG_PHASE, {T_F, T_F, T_C, T_C, T_CF(MF_CAP, 10), T_EX, T_EX, T_EX}},
    {&ENG_LOFI, {T_HARD, T_FN(3), T_C, T_C, T_C, T_C, T_HARD, T_C}},
    {&ENG_FORMANT, {T_C, T_C, T_CL, T_CF(MF_CAP, 3), T_C, T_CF(MF_CEIL, 100), T_C, T_C}},
    {&ENG_WHEEL, {T_F, T_EX, T_C, T_C, T_HARD, T_C, T_C, T_HARD}},
    {&ENG_PHYS, {T_HARD, T_C, T_C, T_CF(MF_CEIL, 110), T_C, T_C, T_CF(MF_CEIL, 100), T_C}},
    {&ENG_NOISE, {T_HARD, T_C, T_EX, T_EX, T_EX, T_C, T_C, T_C}},
    {&ENG_FM6, {T_HARD, T_CF(MF_CEIL, 4), T_CF(MF_RISE | MF_CAP, 12), T_PIT, T_C, T_C, T_CF(MF_CAP, 35), T_EX}},
    {&ENG_WAVE, {T_NEV, T_C, T_CF(MF_CAP, 32), T_CF(MF_CAP, 32), T_EX, T_CF(MF_CAP, 10), T_EX, T_EX}},
};

static mtag_t morph_cfg_tag(mtag_t g, const engine_t *e, uint32_t id, uint32_t stereo)
{
    uint32_t pit = g.flags & (MF_ZERO | MF_PIT);
    if (g.flags & MF_GONE)
        return g;
    if (g.flags & MF_NEVER)
        return (mtag_t)T_EX;
    if (g.flags & MF_WONLY) {
        if (!(mrc & (MC_WILD | MC_LIST)))
            return (mtag_t)T_EX;
        g.flags &= (uint16_t)~MF_WONLY;
        return g;
    }
    if (g.flags & MF_DUCK) {
        if (id != P_DKDEP && !(mrc & (MC_WILD | MC_LIST))) {
            mtag_t x = T_EX;
            x.flags = MF_DRAW;
            return x;
        }
        return g;
    }
    if (g.flags & MF_ARP) {
        g.kind = !(mrc & MC_ARP) ? MK_EX : id == P_AGATE ? MK_CONT : MK_STEP;
        g.flags &= (uint16_t)~MF_ARP;
        if (id != P_AGATE && !(mrc & (MC_WILD | MC_LIST)))
            g.flags |= MF_SW;
        return g;
    }
    if (pit && !(mrc & MC_PIT)) {
        mtag_t x = T_EX;
        if (g.kind == MK_CONT)
            x.flags = MF_DRAW;
        return x;
    }
    if (mrc & MC_WILD) {
        if (g.kind == MK_EX || g.kind == MK_HARD || g.kind == MK_FADE)
            g.kind = MK_STEP;
        g.flags &= MF_LOG;
        g.lim = 0;
        return g;
    }
    if ((g.flags & MF_STEREO) && !stereo)
        g.kind = MK_EX;
    if (g.kind == MK_FADE && (id >= P_E0 || id == P_LWAVE || id == P_L2WAVE) && !(mrc & MC_LIST))
        g.flags |= MF_SW;
    if (pit) {
        if (g.kind == MK_EX)
            g.kind = MK_STEP;
        g.flags &= (uint16_t)~MF_ZERO;
        if (!(mrc & MC_LIST) && id != P_GLIDE)
            g.flags |= MF_SW;
    }
    return g;
}
static mtag_t morph_twin_gate(mtag_t g, const int8_t *o, uint32_t id)
{
    mtag_t x = T_EX;
    x.flags = MF_DRAW;
    if (id == P_TWTYPE) {
        mtag_t n = T_EX;
        return o[P_TWTYPE] ? g : n;
    }
    if (id == XW_BASE + X_DRIFT)
        return !(mrc & MC_LIST) ? x : g;
    if (id >= XW_BASE + X_SUBLVL && id <= XW_BASE + X_SUBWAVE)
        return g;
    if ((id == XW_BASE + X_E2BLD || id == XW_BASE + X_E2DRV || id == XW_BASE + X_CYCUT2 || id == XW_BASE + X_L2RES2 || id == XW_BASE + X_L2BLD) &&
        !(mrc & (MC_WILD | MC_LIST)) && !o[P_TWTYPE])
        return x;
    if (id >= XW_BASE + X_CYMODE)
        return g;
    if (!(mrc & (MC_WILD | MC_LIST)) && !o[P_TWTYPE])
        return x;
    return g;
}
static mtag_t morph_tag(const engine_t *e, const int8_t *o, uint32_t id, uint32_t stereo)
{
    mtag_t g = T_EX;
    uint32_t i, k;
    if (id >= P_COUNT) {
        if (id == XW_BASE + X_SUBCLEAN)
            return mrc & MC_LIST ? MTX[X_SUBCLEAN] : g;
        if (id >= XW_BASE + X_OW1) {
            if (X_ANALOG(id - XW_BASE) && e != &ENG_ANALOG)
                return g;
            if (!(mrc & (MC_WILD | MC_LIST)) && ((id == XW_BASE + X_NLVL && !o[id] && e != &ENG_ANALOG) || (id == XW_BASE + X_NCOL && !o[XW_BASE + X_NLVL])))
                return g;
            return morph_cfg_tag(MTX[id - XW_BASE], e, id, stereo);
        }
        if (id < XW_BASE || id > XW_BASE + X_L2BLD || id == XW_BASE + X_CYPIT)
            return g;
        return morph_twin_gate(morph_cfg_tag(MTX[id - XW_BASE], e, id, stereo), o, id);
    }
    if (id >= P_FREEA && id <= P_FREED && e->ufilt) {
        g.kind = id == P_FREED ? MK_FADE : MK_CONT;
        if (id == P_FREED && !(mrc & (MC_WILD | MC_LIST)))
            g.flags |= MF_SW;
        return g;
    }
    if (id == P_KTRK && e->ufilt) {
        g.kind = MK_CONT;
        g.flags = MF_CAP;
        g.lim = 32;
        return g;
    }
    if (id < P_E0) {
        g = morph_cfg_tag(MT[id], e, id, stereo);
        if ((MT[id].flags & MF_DUCK) && !o[P_DKDEP] && !(mrc & (MC_WILD | MC_LIST)))
            return (mtag_t)T_EX;
        if (id >= P_IA && id <= P_IMIX && !o[P_ITYPE] && !(mrc & MC_WILD))
            return (mtag_t)T_EX;
        if (MORPH_OLD(id))
            return morph_twin_gate(g, o, id);
        return g;
    }
    k = id - P_E0;
    for (i = 0; i < NELEM(MET); i++)
        if (MET[i].e == e) {
            g = MET[i].t[k];
            break;
        }
    if (e == &ENG_ANALOG && !o[id] && (k == 0u || k == 4u || k == 6u) && !(mrc & (MC_WILD | MC_LIST)))
        g.kind = MK_EX;
    if (e == &ENG_LOFI && (k == 3u || k == 2u) && o[P_E0] == BITS_STEP)
        g.kind = MK_HARD;
    else if (e == &ENG_PHYS && k == 1u && o[P_E0] == PM_SYMP)
        g.kind = MK_HARD;
    else if (e == &ENG_NOISE && k == 5u && o[P_E0] >= NZ_LFSR)
        g.kind = MK_HARD;
    else if (e == &ENG_NOISE && k == 7u && o[P_E0] >= NZ_LFSR) {
        g.kind = MK_EX;
        g.flags |= MF_PIT;
    }
    if (g.kind == MK_FADE && (g.flags & MF_NFADE) && (o[id] < 0 || o[id] >= g.lim))
        g.kind = MK_HARD;
    g = morph_cfg_tag(g, e, id, stereo);
    return g;
}

static const param_desc_t *morph_desc(const engine_t *e, uint32_t id) { return id >= XW_BASE ? xdesc(0, id - XW_BASE) : id >= P_COUNT ? &XFREE_D : id >= P_E0 ? &e->edit[id - P_E0] : &TP[id]; }
static const param_desc_t MORPH_E7_OLD = {"-", F_INT, 0, 0, 0, 0, 0};

static uint32_t mr_next(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}
static uint32_t mr_below(uint32_t *s, uint32_t n) { return (uint32_t)(((uint64_t)mr_next(s) * n) >> 32); }
static int32_t morph_move(uint32_t *s, int32_t v, int32_t maxoff, int32_t alo, int32_t ahi)
{
    uint32_t r = mr_next(s);
    int32_t m, x;
    if (maxoff <= 0)
        return v;
    m = 1 + (int32_t)(((uint64_t)(r & 0x7FFFFFFFu) * (uint32_t)maxoff) >> 31);
    x = (r >> 31) ? v - m : v + m;
    if (x < alo || x > ahi) {
        x = 2 * v - x;
        if (x < alo || x > ahi)
            x = ahi - v >= v - alo ? ahi : alo;
    }
    return x;
}
static uint32_t morph_state(uint32_t seed, uint32_t part)
{
    uint32_t x = (seed & 0xFFFFu) * 0x9E3779B1u ^ (part + 1u) * 0x85EBCA77u;
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    x *= 0x297A2D39u;
    x ^= x >> 15;
    return x ? x : 0x6D2B79F5u;
}

#define MS_PERF(s) ((s) == MS_MODW || (s) == MS_AT || (s) == MS_EXPR || (s) == MS_BREATH || (s) == MS_FOOT || (s) == MS_BEND || (s) == MS_SUS)
static int morph_loop(uint32_t s, uint32_t d)
{
    return ((s == MS_LFO || s == MS_SH || s == MS_SLEW) && (d == MD_RATE || d == MD_DEPTH)) ||
           (s == MS_LFO2 && (d == MD_RATE2 || d == MD_DEPTH2));
}
#define MS_N_OLD (MS_DUCK + 1)
static int morph_src_ok(uint32_t s) { return s > MS_OFF && s < MS_N_OLD && !MS_PERF(s) && s != MS_MORPH; }
static int morph_pitchlike_e(const engine_t *e, const int8_t *o, uint32_t k)
{
    return (e == &ENG_LOFI && (k == 2u || k == 4u || k == 5u)) || (e == &ENG_PHASE && k == 4u) || (e == &ENG_WAVE && k == 5u) ||
           (e == &ENG_PHYS && k == 6u && o[P_E0] == PM_MEMB);
}
static int morph_dst_ok(const engine_t *e, const int8_t *o, uint32_t s, uint32_t d, uint32_t stereo)
{
    if (d == MD_OFF || d >= MD_N_026 || d == MD_PITCH || d == MD_VIB || morph_loop(s, d))
        return 0;
    if (d == MD_PAN)
        return (int)stereo;
    if (MD_ENGINE(d))
        return !morph_pitchlike_e(e, o, d - MD_E1) && morph_tag(e, o, P_E0 + d - MD_E1, stereo).kind == MK_CONT;
    return 1;
}

static int morph_route_fixed(const engine_t *e, const int8_t *o, uint32_t s, uint32_t d)
{
    return d == MD_PITCH || d == MD_VIB || MS_PERF(s) ||
           (MD_ENGINE(d) && morph_tag(e, o, P_E0 + d - MD_E1, 1).kind != MK_CONT);
}

static int32_t morph_cont(uint32_t *rs, mtag_t g, const param_desc_t *pd, int32_t v, int32_t o, uint32_t amount)
{
    int32_t lo = pd->min, hi = pd->max, maxoff = (int32_t)amount * (hi - lo) / 100;
    v = clamp(v, lo, hi);
    o = clamp(o, lo, hi);
    if ((g.flags & MF_ZERO) && !o) {
        (void)mr_next(rs);
        return v;
    }
    if (g.flags & MF_CAP) {
        if (maxoff > g.lim)
            maxoff = g.lim;
        if (lo < o - g.lim)
            lo = o - g.lim;
        if (hi > o + g.lim)
            hi = o + g.lim;
    }
    if ((g.flags & MF_FLOOR) && lo < (o < g.lim ? o : g.lim))
        lo = o < g.lim ? o : g.lim;
    if ((g.flags & MF_CEIL) && hi > (o > g.lim ? o : g.lim))
        hi = o > g.lim ? o : g.lim;
    if ((g.flags & MF_RISE) && hi > o + g.lim)
        hi = o + g.lim;
    if (lo > v)
        lo = v;
    if (hi < v)
        hi = v;
    return morph_move(rs, v, maxoff, lo, hi);
}

static int32_t morph_top(const param_desc_t *pd, uint32_t id) { return id == P_LTRIG || id == P_L2TRIG ? 2 : pd->max + 1; }
static int32_t morph_other(uint32_t *rs, int32_t lo, int32_t n, int32_t v)
{
    int32_t k;
    if (n - lo < 2)
        return v;
    k = lo + (int32_t)mr_below(rs, (uint32_t)(n - lo - 1));
    return k >= v ? k + 1 : k;
}

static void morph_slot(uint32_t *rs, uint32_t *rz, const engine_t *e, const int8_t *o, const int8_t *st, const int8_t *org, int8_t *end, uint32_t k,
                       uint32_t amount, uint32_t stereo)
{
    uint32_t id = MSLOT_ID(k), s = (uint32_t)st[id], d = (uint32_t)st[id + 1u], i, n;
    int32_t a = st[id + 2u];
    uint8_t cand[MD_N];
    if (!s || !d || s >= MS_N || d >= MD_N)
        return;
    if (!(mrc & MC_WILD) && (!org[id] || !org[id + 1u] || !org[id + 2u]))
        return;
    if (!a && (mrc & MC_WILD)) {
        if (s == MS_MORPH || (d == MD_PAN && !stereo) || ((d == MD_PITCH || d == MD_VIB) && !(mrc & MC_PIT)) ||
            (MD_ENGINE(d) && morph_tag(e, o, P_E0 + d - MD_E1, 1).kind != MK_CONT))
            return;
        for (i = 0, n = 0; i < NMSLOT; i++) {
            const int8_t *q = i < k ? end : st;
            n += q[MSLOT_ID(i)] && q[MSLOT_ID(i) + 1u] && q[MSLOT_ID(i) + 2u];
        }
        if (n < 4u)
            end[id + 2u] = (int8_t)morph_cont(rz, (mtag_t)T_C, morph_desc(e, id + 2u), 0, 0, amount);
        return;
    }
    if (!(mrc & MC_WILD)) {
        end[id] = (int8_t)s;
        end[id + 1u] = (int8_t)d;
        if ((d == MD_PITCH || d == MD_VIB) && !(mrc & MC_PIT)) {
            (void)mr_next(rs);
            end[id + 2u] = (int8_t)a;
            return;
        }
        end[id + 2u] = (int8_t)morph_cont(rs, (mtag_t)T_C, morph_desc(e, id + 2u), a, a, amount);
        return;
    }
    if (s == MS_MORPH)
        return;
    if (d == MD_PAN && !stereo)
        return;
    if (MD_ENGINE(d) && morph_tag(e, o, P_E0 + d - MD_E1, 1).kind != MK_CONT)
        return;
    if ((d == MD_PITCH || d == MD_VIB) && !(mrc & MC_PIT)) {
        (void)mr_next(rs);
        return;
    }
    if (!morph_route_fixed(e, o, s, d)) {
        if (mr_below(rs, 100u) < amount) {
            for (i = 1, n = 0; i < MS_N; i++)
                if (i != s && morph_src_ok(i) && !morph_loop(i, d))
                    cand[n++] = (uint8_t)i;
            if (n)
                s = cand[mr_below(rs, n)];
        }
        if (mr_below(rs, 100u) < amount) {
            for (i = 1, n = 0; i < MD_OSCMIX; i++)
                if (i != d && morph_dst_ok(e, o, s, i, stereo))
                    cand[n++] = (uint8_t)i;
            if (n)
                d = cand[mr_below(rs, n)];
        }
    }
    if (!(mrc & MC_WILD)) {
        s = (uint32_t)st[id];
        d = (uint32_t)st[id + 1u];
    }
    end[id] = (int8_t)s;
    end[id + 1u] = (int8_t)d;
    end[id + 2u] = (int8_t)morph_cont(rs, (mtag_t)T_C, morph_desc(e, id + 2u), a, a, amount);
}

static int morph_resp(const engine_t *e, const int8_t *end, uint32_t d)
{
    if (d == MD_CUT)
        return 1;
    if (d == MD_SHP)
        return e == &ENG_ANALOG || e == &ENG_FM6 || e == &ENG_FORMANT || e == &ENG_NOISE ||
               e == &ENG_PHASE || e == &ENG_WAVE;
    return 1;
}
static int morph_cutlike(const engine_t *e, uint32_t k)
{
    return e == &ENG_LOFI && k == 7u;
}
static int morph_route_e_ok(const engine_t *e, const int8_t *o, uint32_t k, uint32_t stereo)
{
    mtag_t g = morph_tag(e, o, P_E0 + k, stereo);
    if (g.kind != MK_CONT || (g.flags & (MF_ZERO | MF_CAP | MF_RISE | MF_CEIL | MF_FLOOR)) || morph_pitchlike_e(e, o, k))
        return 0;
    if (e == &ENG_LOFI && k == 3u)
        return 0;
    if (e == &ENG_NOISE && k == 7u)
        return 0;
    if (e == &ENG_FM6 && k != 1u && k != 2u)
        return 0;
    return 1;
}
static void morph_add_routes(uint32_t *rs, const engine_t *e, const int8_t *o, int8_t *end, uint32_t amount, uint32_t stereo)
{
    uint32_t tries, k, i, n, active = 0;
    for (k = 0; k < NMSLOT; k++)
        active += end[MSLOT_ID(k)] && end[MSLOT_ID(k) + 1u] && end[MSLOT_ID(k) + 2u];
    for (tries = 0; tries < 2u && active < 4u; tries++) {
        uint8_t ss[8], dd[24];
        uint32_t ns = 0, nd = 0, s, d, q, lfo1 = end[P_LD_FLT] || end[P_LD_SHP] || end[P_LD_AMP], lfo2 = end[P_L2FLT] || end[P_L2SHP], m;
        int32_t a;
        if (mr_below(rs, 100u) >= 2u * amount)
            continue;
        for (k = 0; k < NMSLOT; k++) {
            uint32_t es = (uint32_t)end[MSLOT_ID(k)];
            if (end[MSLOT_ID(k) + 1u] && end[MSLOT_ID(k) + 2u]) {
                lfo1 |= es == MS_LFO;
                lfo2 |= es == MS_LFO2;
            }
        }
        for (s = MS_LFO; s < MS_N; s++)
            if (s == MS_LFO || s == MS_LFO2 || (s == MS_ENV && !e->ownenv) || s == MS_ENV2 || s == MS_VEL || s == MS_KEY ||
                s == MS_RAND)
                ss[ns++] = (uint8_t)s;
        s = ss[mr_below(rs, ns)];
        for (d = MD_CUT; d < MD_N_026; d++) {
            if (d == MD_CUT || d == MD_SHP || d == MD_AMP) {
                if (!morph_resp(e, end, d))
                    continue;
            } else if (d == MD_PAN) {
                if (!stereo)
                    continue;
            } else if (MD_ENGINE(d)) {
                if (!morph_route_e_ok(e, o, d - MD_E1, stereo))
                    continue;
            } else if (d == MD_RATE || d == MD_DEPTH) {
                if (!lfo1 || morph_loop(s, d))
                    continue;
            } else if (d == MD_RATE2 || d == MD_DEPTH2) {
                if (!lfo2 || morph_loop(s, d))
                    continue;
            } else {
                continue;
            }
            for (q = 0; q < NMSLOT; q++)
                if ((uint32_t)end[MSLOT_ID(q)] == s && (uint32_t)end[MSLOT_ID(q) + 1u] == d &&
                    end[MSLOT_ID(q) + 2u])
                    break;
            if (q == NMSLOT)
                dd[nd++] = (uint8_t)d;
        }
        if (!nd)
            continue;
        d = dd[mr_below(rs, nd)];
        m = 6u + mr_below(rs, 1u + amount * 18u / 100u);
        if (d == MD_CUT || (MD_ENGINE(d) && morph_cutlike(e, d - MD_E1)))
            m = m > 16u ? 16u : m;
        else if (d == MD_SHP)
            m = m > 20u ? 20u : m;
        a = (mr_below(rs, 2u) ? -(int32_t)m : (int32_t)m);
        if (a < 0 && !MS_BIPOLAR(s) && (d == MD_CUT || (MD_ENGINE(d) && morph_cutlike(e, d - MD_E1))))
            a = -a;
        for (i = 0, n = 0; i < NMSLOT; i++)
            if (!(end[MSLOT_ID(i)] && end[MSLOT_ID(i) + 1u] && end[MSLOT_ID(i) + 2u])) {
                n = i + 1u;
                break;
            }
        if (!n)
            break;
        k = n - 1u;
        end[MSLOT_ID(k)] = (int8_t)s;
        end[MSLOT_ID(k) + 1u] = (int8_t)d;
        end[MSLOT_ID(k) + 2u] = (int8_t)clamp(a, -64, 63);
        active++;
    }
}

#define NFM 65u
static uint32_t fm_byte(uint32_t i)
{
    if (i < 54u)
        return (i / 9u) * FP_OP + ((i % 9u) < 4u ? FP_R1 + i % 9u : (i % 9u) < 8u ? FP_L1 + i % 9u - 4u : FP_OL);
    return i < 58u ? FP_PR1 + i - 54u : i < 61u ? FP_PL1 + i - 58u : FP_LFS + i - 61u;
}
typedef struct { uint8_t ex, zero, lo, rise, cap, pg; } fmtag_t;
static fmtag_t fm_tag(uint32_t i, const uint8_t *bp, uint32_t car)
{
    fmtag_t g = {0, 0, 0, 99, 99, 0};
    uint32_t pitem = (i >= 54u && i < 61u) || i == 63u;
    if (mrc & MC_WILD) {
    } else if (i < 54u) {
        uint32_t j = i % 9u;
        if ((car >> (i / 9u)) & 1u) {
            if (j == 7u)
                g.ex = 1;
            else if (j == 0u || j == 3u)
                g.lo = 40;
            else if (j < 3u)
                g.cap = bp[(i / 9u) * 9u + 6u] < 80u ? 3 : 8;
            else if (j < 7u) {
                g.lo = 60;
                g.rise = g.cap = 1;
            } else {
                g.lo = 75;
                g.rise = 2;
                g.cap = 2;
            }
        } else if (j > 3u) {
            g.rise = g.cap = 12;
        }
    } else if (i < 61u) {
        if (i >= 58u)
            g.cap = 8;
    } else if (i == 63u) {
        g.zero = !(mrc & MC_PIT);
    } else if (i == 64u) {
        g.rise = 40;
    }
    if (pitem && !(mrc & MC_PIT)) {
        g.pg = !g.ex;
        g.ex = 1;
    }
    return g;
}
static void morph_fm_roll(const uint8_t *bo, const uint8_t *bs, uint32_t car, uint8_t *end, uint32_t amount, uint32_t seed, uint32_t part)
{
    uint32_t rs = morph_state(seed, part + 4u), i;
    memcpy(end, bs, NFM);
    if (!amount)
        return;
    amount = amount > 100u ? 100u : amount;
    for (i = 0; i < NFM; i++) {
        fmtag_t g = fm_tag(i, bs, car);
        int32_t v = bs[i] > 99 ? 99 : bs[i], o = bo[i] > 99 ? 99 : bo[i], maxoff = (int32_t)amount * 99 / 100, lo, hi;
        if (g.ex && !g.pg)
            continue;
        if (g.ex || (g.zero && !o)) {
            (void)mr_next(&rs);
            continue;
        }
        if (maxoff > g.cap)
            maxoff = g.cap;
        lo = o < g.lo ? o : g.lo;
        hi = o + g.rise < 99 ? o + g.rise : 99;
        if (g.cap < 99) {
            lo = lo > o - g.cap ? lo : o - g.cap;
            hi = hi < o + g.cap ? hi : o + g.cap;
        }
        lo = lo < v ? lo : v;
        hi = hi > v ? hi : v;
        end[i] = (uint8_t)morph_move(&rs, v, maxoff, lo, hi);
    }
}

static int32_t reflect_floor(int32_t x, int32_t o, int32_t fl)
{
    int32_t m = o < fl ? o : fl, y = 2 * o - x;
    return x >= m ? x : y <= 127 ? y : m;
}
#define MORPH_CUT_FLOOR 30
#define MORPH_HP_CEIL 70
#define MORPH_BP_LO 40
#define MORPH_BP_HI 90
#define MORPH_CUT_DOWN 32
#define MORPH_UF_LO 45
#define MORPH_UF_HI 25
#define MORPH_UF_RESBP 20
#define MORPH_UF_BP0 36
#define MORPH_UF_BP1 50
#define MORPH_UF_RES 36
#define MORPH_TW_RES 63
#define MORPH_RES_CEIL 108
static int32_t morph_band_over(const int8_t *end, uint32_t cut, int32_t wlo, int32_t whi)
{
    int32_t ed = end[P_ED_FLT], e2 = end[P_E2FLT];
    int32_t lf = ((end[P_LD_FLT] < 0 ? -end[P_LD_FLT] : end[P_LD_FLT]) + (end[P_L2FLT] < 0 ? -end[P_L2FLT] : end[P_L2FLT])) >> 1;
    int32_t lo = end[cut] + (ed < 0 ? ed : 0) + (e2 < 0 ? e2 : 0) - lf, hi = end[cut] + (ed > 0 ? ed : 0) + (e2 > 0 ? e2 : 0) + lf;
    return (lo < wlo ? wlo - lo : 0) + (hi > whi ? hi - whi : 0);
}
static int morph_band_ok(const int8_t *end, uint32_t cut, int32_t wlo, int32_t whi) { return !morph_band_over(end, cut, wlo, whi); }
static void morph_open(int8_t *end, const int8_t *o, uint32_t cut, uint32_t ftid, int sine)
{
    int32_t ft = end[ftid], wlo = ft == 1 ? MORPH_BP_LO : -255, whi = ft == 1 ? (sine ? 60 : MORPH_BP_HI) : sine ? 50 : MORPH_HP_CEIL;
    if (ft == 1 || ft == 2) {
        while (!morph_band_ok(end, cut, wlo, whi) && end[P_ED_FLT] != o[P_ED_FLT])
            end[P_ED_FLT] = (int8_t)(end[P_ED_FLT] + (o[P_ED_FLT] > end[P_ED_FLT] ? 1 : -1));
        while (!morph_band_ok(end, cut, wlo, whi) && end[P_E2FLT] != o[P_E2FLT])
            end[P_E2FLT] = (int8_t)(end[P_E2FLT] + (o[P_E2FLT] > end[P_E2FLT] ? 1 : -1));
        while (!morph_band_ok(end, cut, wlo, whi) && end[P_LD_FLT] != o[P_LD_FLT])
            end[P_LD_FLT] = (int8_t)(end[P_LD_FLT] + (o[P_LD_FLT] > end[P_LD_FLT] ? 1 : -1));
        while (!morph_band_ok(end, cut, wlo, whi) && end[P_L2FLT] != o[P_L2FLT])
            end[P_L2FLT] = (int8_t)(end[P_L2FLT] + (o[P_L2FLT] > end[P_L2FLT] ? 1 : -1));
        while (!morph_band_ok(end, cut, wlo, whi) && end[cut] != o[cut])
            end[cut] = (int8_t)(end[cut] + (o[cut] > end[cut] ? 1 : -1));
        if (morph_band_ok(end, cut, wlo, whi) || ft == o[ftid])
            return;
        end[ftid] = o[ftid];
        if (o[ftid] == 1 || o[ftid] == 2)
            return;
    }
    end[cut] = (int8_t)reflect_floor(end[cut], o[cut], MORPH_CUT_FLOOR);
}
static int morph_cut_route(const int8_t *o, const int8_t *x, uint32_t k)
{
    uint32_t id = MSLOT_ID(k);
    return o[id] && o[id] == x[id] && o[id + 1u] == MD_CUT && x[id + 1u] == MD_CUT && !MS_BIPOLAR((uint32_t)o[id]) &&
           !MS_PERF((uint32_t)o[id]);
}
static int32_t morph_cut_net(const int8_t *o, const int8_t *x, uint32_t cut)
{
    int32_t s1 = 96 + (x[P_SUS] >> 2), s2 = 96 + (x[P_E2SUS] >> 2), n, k;
    n = ((x[cut] - o[cut]) << 7) + (x[P_ED_FLT] - o[P_ED_FLT]) * s1 + (x[P_E2FLT] - o[P_E2FLT]) * s2;
    for (k = 0; k < (int32_t)NMSLOT; k++)
        if (morph_cut_route(o, x, (uint32_t)k))
            n += (x[MSLOT_ID(k) + 2u] - o[MSLOT_ID(k) + 2u]) << 6;
    return n;
}
static void morph_cut_steer(int8_t *end, const int8_t *o, const int8_t *st, uint32_t cut, int32_t win, int32_t ft)
{
    int32_t dn = win / 2 < MORPH_CUT_DOWN ? win / 2 : MORPH_CUT_DOWN, lo = -(dn << 7), hi = ft == 1 ? dn << 7 : win << 7;
    int32_t n, k, pass, ni = 3, sg = ft == 1 || ft == 2 ? -1 : 1;
    uint32_t id[3 + NMSLOT];
    id[0] = cut;
    id[1] = P_ED_FLT;
    id[2] = P_E2FLT;
    for (k = 0; k < (int32_t)NMSLOT; k++)
        if (morph_cut_route(o, end, (uint32_t)k))
            id[ni++] = MSLOT_ID(k) + 2u;
    for (pass = 0; pass < 2; pass++)
        for (k = 0; k < ni; k++) {
            int32_t best = -1, bm = 0, j;
            n = morph_cut_net(o, end, cut) * sg;
            if (n >= lo && n <= hi)
                return;
            for (j = 0; j < ni; j++) {
                int32_t m = (end[id[j]] - st[id[j]]) * sg * (j ? (j < 3 ? 112 : 64) : 128), r = 2 * st[id[j]] - end[id[j]];
                if (!pass && (r < (j ? -64 : 0) || r > (j ? 63 : 127)))
                    continue;
                if ((n < lo ? -m : m) > bm) {
                    bm = n < lo ? -m : m;
                    best = j;
                }
            }
            if (best < 0)
                break;
            if (!pass) {
                end[id[best]] = (int8_t)(2 * st[id[best]] - end[id[best]]);
            } else {
                while (end[id[best]] != st[id[best]]) {
                    end[id[best]] = (int8_t)(end[id[best]] + (st[id[best]] > end[id[best]] ? 1 : -1));
                    n = morph_cut_net(o, end, cut) * sg;
                    if (n >= lo && n <= hi)
                        return;
                }
            }
        }
}
static void morph_env_level(int8_t *end, const int8_t *o, const int8_t *st, uint32_t amount)
{
    int32_t s = o[P_SUS], lo = s - s / 5, hi = s + s / 4 + 2, d = (int32_t)amount * 127 / 450, v = st[P_SUS];
    int32_t dlo = o[P_DEC] - d, dhi = o[P_DEC] + d;
    lo = v < lo ? v : lo;
    hi = v > hi ? v : hi;
    if (s >= 24 && end[P_SUS] < lo)
        end[P_SUS] = (int8_t)(2 * v - end[P_SUS] <= (hi < 127 ? hi : 127) ? 2 * v - end[P_SUS] : lo);
    if (end[P_SUS] > hi && hi < 127)
        end[P_SUS] = (int8_t)(2 * v - end[P_SUS] >= (s >= 24 ? lo : 0) ? 2 * v - end[P_SUS] : hi);
    dlo = st[P_DEC] < dlo ? st[P_DEC] : dlo;
    dhi = st[P_DEC] > dhi ? st[P_DEC] : dhi;
    if (s < 48 && d > 0 && (end[P_DEC] > dhi || end[P_DEC] < dlo))
        end[P_DEC] = (int8_t)(end[P_DEC] > dhi ? dhi : dlo);
}
#define PD_RESO(w) ((w) >= 5)
static int32_t morph_pd_side(int32_t w, int32_t o)
{
    int32_t lo = PD_RESO(o) ? 5 : 0, n = PD_RESO(o) ? 3 : 5, k;
    if (PD_RESO(w) == PD_RESO(o))
        return w;
    k = lo + (w + o) % (n - 1);
    return k >= o ? k + 1 : k;
}
static void morph_uf_range(const int8_t *o, int32_t m, int32_t *lo, int32_t *hi, int32_t *bp)
{
    int32_t oc = o[P_FREEA];
    int32_t bw = m <= 64 ? m : (127 - m) * 64 / 63, lw = m < 64 ? 64 - m : 0, hw = m > 64 ? (m - 64) * 64 / 63 : 0;
    *lo = 0;
    *hi = UF_STEPS;
    *bp = bw >= 16;
    if (bw >= 16) {
        *lo = lw >= 16 ? MORPH_UF_LO : hw >= 16 ? 24 : MORPH_UF_BP0;
        *hi = hw >= 16 ? 30 : MORPH_UF_BP1;
    } else if (lw >= 16) {
        *lo = MORPH_UF_LO;
    } else if (hw >= 16) {
        *hi = MORPH_UF_HI;
    }
    if (m - o[P_FREEC] <= 8 && o[P_FREEC] - m <= 8) {
        *lo = oc < *lo ? oc : *lo;
        *hi = oc > *hi ? oc : *hi;
    }
}
static void morph_uf_safe(const int8_t *o, const int8_t *org, int8_t *end, uint32_t amount)
{
    int32_t m = end[P_FREEC], c = end[P_FREEA], oc = o[P_FREEA], lo, hi, bp, cc, lim = (int32_t)amount * UF_STEPS / 100, it;
    int32_t rq = org[P_FREEB] > o[P_FREEB] ? org[P_FREEB] : o[P_FREEB];
    for (it = 0; it < 64; it++) {
        morph_uf_range(o, m, &lo, &hi, &bp);
        cc = c < lo ? lo : c > hi ? hi : c;
        if (((cc - oc <= lim && oc - cc <= lim) && !(bp && o[P_FREED] == 2 && !(mrc & MC_WILD))) || m == o[P_FREEC])
            break;
        m += m < o[P_FREEC] ? 2 : -2;
        if ((m - o[P_FREEC]) * (end[P_FREEC] - o[P_FREEC]) < 0)
            m = o[P_FREEC];
    }
    end[P_FREEC] = (int8_t)m;
    morph_uf_range(o, m, &lo, &hi, &bp);
    end[P_FREEA] = (int8_t)(c < lo ? lo : c > hi ? hi : c);
    if (bp) {
        if (mrc & MC_WILD)
            end[P_FREED] = 1;
        if (end[P_FREEB] > MORPH_UF_RESBP && end[P_FREEB] > rq)
            end[P_FREEB] = (int8_t)(rq > MORPH_UF_RESBP ? rq : MORPH_UF_RESBP);
    }
    if (end[P_FREEB] > (rq > MORPH_UF_RES ? rq : MORPH_UF_RES))
        end[P_FREEB] = (int8_t)(rq > MORPH_UF_RES ? rq : MORPH_UF_RES);
}
static void morph_uf_open(const int8_t *o, int8_t *end, const engine_t *e)
{
    static const uint8_t DEP[4] = {P_ED_FLT, P_E2FLT, P_LD_FLT, P_L2FLT};
    int32_t m = end[P_FREEC], bw = m <= 64 ? m : (127 - m) * 64 / 63, lw = m < 64 ? 64 - m : 0, hw = m > 64 ? (m - 64) * 64 / 63 : 0, wlo, whi, k, over;
    uint32_t tried = 0;
    int sine = e == &ENG_ANALOG && (end[XW_BASE + X_OW1] == AW_TRI || end[XW_BASE + X_OW1] == AW_SIN);
    if (bw < 16 && hw < 16)
        return;
    wlo = bw >= 16 && hw < 16 ? MORPH_UF_BP0 - 6 : -255;
    whi = bw >= 16 ? (sine ? MORPH_UF_BP1 : MORPH_UF_BP1 + 10) : MORPH_UF_HI + 15;
    {
        int8_t mine[4];
        for (k = 0; k < 4; k++) {
            mine[k] = end[DEP[k]];
            end[DEP[k]] = o[DEP[k]];
        }
        over = morph_band_over(end, P_FREEA, wlo, whi);
        for (k = 0; k < 4; k++)
            end[DEP[k]] = mine[k];
    }
    while (morph_band_over(end, P_FREEA, wlo, whi) > over) {
        int32_t best = -1, far = 0, v, mv;
        for (k = 0; k < 4; k++) {
            int32_t d = end[DEP[k]] - o[DEP[k]];
            d = d < 0 ? -d : d;
            if (d > far) {
                far = d;
                best = k;
            }
        }
        if (best < 0)
            break;
        v = end[DEP[best]];
        mv = 2 * o[DEP[best]] - v;
        if (!(tried >> best & 1u) && mv >= TP[DEP[best]].min && mv <= TP[DEP[best]].max) {
            tried |= 1u << best;
            end[DEP[best]] = (int8_t)mv;
            if (morph_band_over(end, P_FREEA, wlo, whi) <= over)
                break;
            end[DEP[best]] = (int8_t)v;
        }
        end[DEP[best]] = (int8_t)(v + (o[DEP[best]] > v ? 1 : -1));
    }
}
static void morph_rules(const engine_t *e, const int8_t *o, const int8_t *st, int8_t *end, uint32_t amount)
{
    int32_t win = (int32_t)amount * 127 / 100;
    morph_env_level(end, o, st, amount);
    if (e == &ENG_ANALOG) {
        int32_t m = end[P_FREEC], bw = m <= 64 ? m : (127 - m) * 64 / 63, lw = m < 64 ? 64 - m : 0, hw = m > 64 ? (m - 64) * 64 / 63 : 0;
        morph_cut_steer(end, o, st, P_FREEA, win, bw >= lw && bw >= hw && bw >= 16 ? 1 : hw > lw ? 2 : 0);
    }
    if (e == &ENG_PHASE) {
        int32_t wa = st[P_E1] ? st[P_E1] - 1 : st[P_E0];
        end[P_E0] = (int8_t)morph_pd_side(end[P_E0], st[P_E0]);
        if (end[P_E1] && PD_RESO(end[P_E1] - 1) != PD_RESO(wa))
            end[P_E1] = (int8_t)(morph_pd_side(end[P_E1] - 1, wa) + 1);
    }
    if (e == &ENG_LOFI) {
        {
            int32_t s7 = st[P_E7], m7 = o[P_E7] < 20 ? o[P_E7] : 20, y = 2 * s7 - end[P_E7];
            m7 = s7 < m7 ? s7 : m7;
            if (end[P_E7] < m7)
                end[P_E7] = (int8_t)(y <= 127 ? y : m7);
        }
        if (st[P_E0] == BITS_8BIT) {
            if (st[P_E3] > 64 && end[P_E3] < 65)
                end[P_E3] = 65;
            else if (st[P_E3] <= 64 && end[P_E3] > 64)
                end[P_E3] = 64;
        }
    }
}

static void morph_old_draw(uint32_t *r, const engine_t *e, uint32_t id, uint32_t amount)
{
    uint32_t step = id == P_RES2 || id == P_DRV2 ? (mrc & MC_PIT) : id == P_TWTYPE ? (mrc & MC_WILD) : id == P_BLEND ? e == &ENG_ANALOG : 0u;
    if (step && mr_below(r, 100u) < amount)
        (void)mr_next(r);
}

static void morph_twin_roll(const int8_t *o, const int8_t *st, const int8_t *org, int8_t *end, const engine_t *e, uint32_t amount, uint32_t seed, uint32_t part)
{
    static const uint8_t TWI[5] = {P_RES2, P_DRV2, P_TWTYPE, P_BLEND, P_CUT2};
    uint32_t rsx = morph_state(seed, part + 40u), k, comb = end[P_TWTYPE] == TT_COMB;
    for (k = 0; k < 5u + X_L2BLD + 1u; k++) {
        uint32_t id = k < 5u ? TWI[k] : XW_BASE + k - 5u;
        mtag_t g = morph_tag(e, o, id, 1);
        const param_desc_t *pd = morph_desc(e, id);
        if (g.kind == MK_CONT) {
            end[id] = (int8_t)morph_cont(&rsx, g, pd, st[id], org[id], amount);
        } else if (g.kind == MK_STEP) {
            if (mr_below(&rsx, 100u) < amount)
                end[id] = (int8_t)(id == P_TWTYPE ? morph_other(&rsx, TT_LP, (e == &ENG_WAVE || e == &ENG_PHYS ? TT_LADDER : TT_COMB) + 1, st[id])
                                                  : morph_other(&rsx, pd->min, pd->max + 1, st[id]));
        } else if (g.kind == MK_EX && (g.flags & MF_DRAW)) {
            (void)mr_next(&rsx);
        }
    }
    comb = end[P_TWTYPE] == TT_COMB;
    if (end[P_CUT2] != st[P_CUT2])
        end[P_CUT2] = (int8_t)clamp(end[P_CUT2], comb ? -24 : end[XW_BASE + X_LINK] ? -TW_OFF_MAX : 0, comb ? 24 : end[XW_BASE + X_LINK] ? TW_OFF_MAX : UF_STEPS);
    if (end[P_RES2] != st[P_RES2])
        end[P_RES2] = (int8_t)clamp(end[P_RES2], comb ? -64 : 0, comb ? 63 : 127);
    if (end[P_TWTYPE] >= TT_LP && end[P_TWTYPE] <= TT_NOTCH && end[P_RES2] > MORPH_TW_RES && end[P_RES2] > st[P_RES2] && end[P_RES2] > org[P_RES2])
        end[P_RES2] = (int8_t)(st[P_RES2] > org[P_RES2] ? (st[P_RES2] > MORPH_TW_RES ? st[P_RES2] : MORPH_TW_RES) : org[P_RES2] > MORPH_TW_RES ? org[P_RES2] : MORPH_TW_RES);
}
static void morph_new_roll(const int8_t *o, const int8_t *st, const int8_t *org, int8_t *end, const engine_t *e, uint32_t amount, uint32_t seed, uint32_t part, uint32_t stereo)
{
    uint32_t rn = morph_state(seed, part + 50u), rn6 = morph_state(seed, part + 60u), k;
    for (k = X_OW1; k <= X_NLVL; k++) {
        const uint32_t id = XW_BASE + k;
        const mtag_t g = morph_tag(e, o, id, stereo);
        const param_desc_t *pd = morph_desc(e, id);
        if (g.kind == MK_CONT)
            end[id] = (int8_t)morph_cont(&rn, g, pd, st[id], org[id], amount);
        else if ((g.kind == MK_STEP || g.kind == MK_FADE) && mr_below(&rn, 100u) < amount)
            end[id] = (int8_t)morph_other(&rn, pd->min, pd->max + 1, st[id]);
    }
    for (k = 8; k < NMSLOT; k++)
        morph_slot(&rn, &rn6, e, o, st, org, end, k, amount, stereo);
}
static int32_t morph_twin_eff(const int8_t *r)
{
    int32_t bo = r[XW_BASE + X_LINK] ? r[P_FREEA] : 0;
    return bo + (r[XW_BASE + X_LINK] ? TW_OFF_STEPS(clamp(r[P_CUT2], -TW_OFF_MAX, TW_OFF_MAX)) : r[P_CUT2]);
}
static void morph_twin_rules(const int8_t *o, const int8_t *st, int8_t *end)
{
    int32_t ty = end[P_TWTYPE], link = end[XW_BASE + X_LINK], be = link ? end[P_FREEA] : 0, eo = morph_twin_eff(o), es = morph_twin_eff(st), lo = -255, hi = 255, c, cd;
    int32_t el = eo < es ? eo : es, eh = eo > es ? eo : es;
    if (ty <= TT_OFF)
        return;
    c = ty == TT_LADDER ? 100 : 56;
    if (ty != TT_COMB && end[P_RES2] > (st[P_RES2] > c ? st[P_RES2] : c) && end[P_DRV2] > st[P_DRV2])
        end[P_DRV2] = st[P_DRV2];
    if (ty == TT_LP || ty == TT_LADDER)
        lo = el < MORPH_UF_LO ? el : MORPH_UF_LO;
    else if (ty == TT_HP)
        hi = eh > MORPH_UF_HI ? eh : MORPH_UF_HI;
    else if (ty == TT_BP) {
        lo = el < MORPH_UF_BP0 ? el : MORPH_UF_BP0;
        hi = eh > MORPH_UF_BP1 ? eh : MORPH_UF_BP1;
    } else
        return;
    c = end[P_CUT2];
    cd = link ? TW_OFF_STEPS(clamp(c, -TW_OFF_MAX, TW_OFF_MAX)) : c;
    if (cd + be < lo)
        c = link ? TW_STEPS_OFF(lo - be) : lo - be;
    else if (cd + be > hi)
        c = link ? TW_STEPS_OFF(hi - be) : hi - be;
    end[P_CUT2] = (int8_t)clamp(c, link ? -TW_OFF_MAX : 0, link ? TW_OFF_MAX : UF_STEPS);
}

static int mbv_wid(uint32_t w);
static int morph_is_switch(const engine_t *e, uint32_t w)
{
    const param_desc_t *d = morph_desc(e, w);
    return d && (d->names || d->max - d->min <= 12) && !(w == P_FREEC && e->ufilt);
}
static void morph_switch_home(const int8_t *org, int8_t *end, const engine_t *e)
{
    uint32_t w;
    for (w = 0; w < NMSLOT; w++)
        if (end[MSLOT_ID(w)] != org[MSLOT_ID(w)] || end[MSLOT_ID(w) + 1u] != org[MSLOT_ID(w) + 1u])
            memcpy(end + MSLOT_ID(w), org + MSLOT_ID(w), 3);
    for (w = 0; w < EXT_P_LEN; w++)
        if (mbv_wid(w) && morph_is_switch(e, w))
            end[w] = org[w];
}

static void morph_roll_step(const int8_t *org, const int8_t *st, int8_t *end, const engine_t *e, uint32_t amount, uint32_t seed,
                            uint32_t part, uint32_t stereo)
{
    uint32_t rs = morph_state(seed, part), rs2 = morph_state(seed, part + 8u), rs3 = morph_state(seed, part + 16u), rs5 = morph_state(seed, part + 32u), rs6 = morph_state(seed, part + 48u), id;
    int8_t tv[EXT_P_LEN];
    const int8_t *o = tv;
    for (id = 0; id < EXT_P_LEN; id++)
        end[id] = tv[id] = st[id];
    tv[P_DKDEP] = org[P_DKDEP];
    tv[P_ITYPE] = org[P_ITYPE];
    tv[P_TWTYPE] = org[P_TWTYPE] ? st[P_TWTYPE] : org[P_TWTYPE];
    if (!amount)
        return;
    amount = amount > 100u ? 100u : amount;
    for (id = 0; id < P_COUNT; id++) {
        mtag_t g = morph_tag(e, o, id, stereo);
        const param_desc_t *pd = e == &ENG_WAVE && id == P_E6 ? &MORPH_E7_OLD : morph_desc(e, id);
        uint32_t *r = id >= P_E2FLT && id <= P_L2SHP ? &rs2 : &rs;
        if (MORPH_OLD(id)) {
            morph_old_draw(r, e, id, amount);
            continue;
        }
        if (id == P_KTRK) {
            if (g.kind == MK_CONT)
                end[id] = (int8_t)morph_cont(&rs5, g, pd, st[id], org[id], amount);
            continue;
        }
        if (id >= P_FREEA && id <= P_FREED && e->ufilt) {
            if (id == P_FREED)
                (void)mr_next(r);
            else if ((mrc & MC_WILD) && mr_below(r, 100u) < amount)
                (void)mr_next(r);
            if (g.kind == MK_CONT)
                end[id] = (int8_t)morph_cont(&rs3, g, pd, st[id], org[id], amount);
            else if (g.kind == MK_FADE && mr_below(&rs3, 100u) < amount) {
                int32_t v = morph_other(&rs3, pd->min, pd->max + 1, st[id]);
                if (!(g.flags & MF_SW))
                    end[id] = (int8_t)v;
            }
        } else if (g.kind == MK_CONT) {
            int32_t v = morph_cont(r, g, pd, st[id], org[id], amount);
            if (!(g.flags & MF_SW) || (org[id] && id != P_ED_PIT && id != P_LD_PIT && id != P_L2PIT))
                end[id] = (int8_t)v;
        } else if (g.kind == MK_FADE) {
            if (mr_below(r, 100u) < amount) {
                int32_t v = morph_other(r, 0, (g.flags & MF_NFADE) ? g.lim : morph_top(pd, id), st[id]);
                if (!(g.flags & MF_SW))
                    end[id] = (int8_t)v;
            }
        } else if (g.kind == MK_EX && (g.flags & MF_DRAW)) {
            (void)mr_next(r);
        } else if (g.kind == MK_EX && (g.flags & MF_GONE)) {
            if (g.lim)
                (void)mr_next(r);
            else if ((mrc & MC_WILD) && mr_below(r, 100u) < amount)
                (void)mr_next(r);
        } else if (g.kind == MK_STEP) {
            if (mr_below(r, 100u) < amount && !(id == P_AMODE && !org[id])) {
                int32_t v = morph_other(r, id == P_AMODE ? 1 : pd->min, morph_top(pd, id), st[id]);
                if (!(g.flags & MF_SW))
                    end[id] = (int8_t)v;
            }
        } else if (g.kind == MK_SLOT && mod_is_src(id)) {
            morph_slot(&rs, &rs6, e, o, st, org, end, mslot_of(id) - 1u, amount, stereo);
        }
    }
    end[P_TRIM] = org[P_TRIM];
    if (mrc & MC_WILD)
        morph_add_routes(&rs, e, o, end, amount, stereo);
    if (!(mrc & MC_WILD))
        morph_rules(e, org, st, end, amount);
    if (e->ufilt)
        morph_uf_safe(st, org, end, amount);
    if ((e == &ENG_ANALOG) && !(mrc & MC_WILD))
        morph_uf_open(st, end, e);
    morph_twin_roll(o, st, org, end, e, amount, seed, part);
    morph_new_roll(o, st, org, end, e, amount, seed, part, stereo);
    if (!(mrc & MC_WILD)) {
        morph_twin_rules(org, st, end);
        morph_switch_home(org, end, e);
    }
}
static void morph_roll_full(const int8_t *o, int8_t *end, const engine_t *e, uint32_t amount, uint32_t seed, uint32_t part, uint32_t stereo)
{
    morph_roll_step(o, o, end, e, amount, seed, part, stereo);
}
static void morph_roll_pure(const int8_t *o, int8_t *end, const engine_t *e, uint32_t amount, uint32_t seed,
                            uint32_t part, uint32_t stereo)
{
    int8_t of[EXT_P_LEN], ef[EXT_P_LEN];
    uint32_t k;
    memcpy(of, o, P_COUNT);
    of[P_COUNT] = 0;
    for (k = 0; k < NX; k++)
        of[XW_BASE + k] = (int8_t)XTP[k].def;
    morph_roll_full(of, ef, e, amount, seed, part, stereo);
    memcpy(end, ef, P_COUNT);
}

typedef struct { uint8_t id, kind, mx; int8_t lo, hi; } ment_t;
#define MK_STEREO 0x80u
#define MV_N (P_COUNT + NX)
typedef struct {
    int8_t base[EXT_P_LEN];
    int8_t h[2][MORPH_HIST][P_COUNT];
    int8_t hx[2][XH][NX];
    uint8_t xv[2];
    uint16_t seed[2][MORPH_HIST];
    uint8_t rcfg[2][MORPH_HIST], ramt[2][MORPH_HIST];
    uint8_t rdep[2][MORPH_HIST];
    uint8_t top[2], n[2];
    uint8_t fader, amount;
    uint8_t aset;
    uint8_t apre;
    uint8_t pin[EDITB_PINH][PIN_BYTES];
    uint8_t bstay;
    uint8_t eng, preset, user;
    uint8_t nid;
    uint8_t fb[NFM];
    uint8_t fh[2][MORPH_HIST][NFM];
    uint8_t fsm[NFM];
    uint8_t fnid;
    uint16_t fser;
    ment_t ent[MV_N];
    int8_t sm_old[P_COUNT];
    int8_t smx_old[NX];
    uint8_t sm_end;
    uint16_t sm_r;
    uint8_t cvalid, cfader, cst, cn;
    uint8_t cid[MV_N];
    int16_t clive[MV_N], cval[MV_N];
    mxf_t cxf;
} morph_part_t;
static morph_part_t mph[NSHOWN];
#ifndef MORPH_RT_N
#define MORPH_RT_N 16u
#endif
static uint8_t mph_ck[NSHOWN], mph_rb[NSHOWN];
static inline uint32_t morph_fxk(uint32_t pi, uint32_t knob)
{
    int32_t f = (int32_t)knob + (pi < NLIVE ? mod_morph_o[pi] : 0);
    return (uint32_t)(f < 0 ? 0 : f > 127 ? 127 : f);
}
static inline uint32_t morph_fx(const morph_part_t *mp) { return morph_fxk((uint32_t)(mp - mph), mp->fader); }
static struct {
    uint8_t cfg;
    uint8_t target;
    uint16_t seed;
    uint32_t gen;
} morph;

static const int8_t *morph_cur(const morph_part_t *mp, uint32_t e) { return mp->h[e][mp->top[e]]; }
static const int8_t *morph_curx(const morph_part_t *mp, uint32_t e) { return mp->hx[e][mp->top[e] % XH]; }
static int32_t morph_wb(uint32_t f) { return f >= 127u ? 32768 : (int32_t)((f * 32768u + 63u) / 127u); }
static uint32_t morph_mx(uint32_t id)
{
    return id == P_LWAVE ? MX_LWAVE : id == P_L2WAVE ? MX_L2WAVE : id == P_FREED ? MX_SLOPE : id >= XW_BASE + X_OW1 && id <= XW_BASE + X_OW3 ? MX_OW1 + id - XW_BASE - X_OW1 : id >= XW_BASE ? 0xFFu : id >= P_E0 ? MX_E0 + id - P_E0 : 0xFFu;
}

static int morph_isfm(const morph_part_t *mp) { return mp->eng == ENGI_FM6; }
static uint32_t morph_fm_car(uint32_t pi, const int8_t *base)
{
    uint32_t alg = base[P_E0] >= 1 && base[P_E0] <= 32 ? (uint32_t)base[P_E0] - 1u : fm6_patch[pi % NTRK][FP_ALG] & 31u;
    return fm6_carriers(alg);
}
static int32_t morph_fm_v(const morph_part_t *mp, uint32_t i, int32_t w, int ramp)
{
    const uint8_t *A = mp->fh[0][mp->top[0]], *B = mp->fh[1][mp->top[1]], *O = mp->fsm;
    int32_t a8 = A[i] << 8, b8 = B[i] << 8, r = mp->sm_r;
    uint32_t X = mp->sm_end;
    if (ramp && r < 32768 && O[i] != (X ? B : A)[i]) {
        int32_t x8 = (O[i] << 8) + ((((X ? B : A)[i] - O[i]) * 256 * r) >> 15);
        if (X)
            b8 = x8;
        else
            a8 = x8;
    }
    return (a8 + (((b8 - a8) * w) >> 15) + 128) >> 8;
}
static uint32_t morph_fm6(uint32_t tr, uint8_t *p);
static int morph_stale(const track_t *t, const morph_part_t *mp);
static void morph_fm_live(uint32_t pi, uint8_t *live);

#if defined(FM1_IRQ_TARGET) || defined(HOST_IRQ_HOOK)
#define MORPH_LOCK() fm1_irq_off()
#define MORPH_UNLOCK() fm1_irq_on()
#else
#define MORPH_LOCK() ((void)0)
#define MORPH_UNLOCK() ((void)0)
#endif

static void morph_build(morph_part_t *mp)
{
    const engine_t *e = ENGINES[eng_idx(mp->eng)];
    const int8_t *a = morph_cur(mp, 0), *b = morph_cur(mp, 1), *s = mp->sm_old;
    const int8_t *ax = morph_curx(mp, 0), *bx = morph_curx(mp, 1), *sx = mp->smx_old;
    uint32_t ii, id, q, n = 0, ramp = mp->sm_r < 32768u;
    const uint8_t *pn = mp->pin[mp->top[1] % EDITB_PINH];
    uint8_t sv = mrc;
    mrc = MC_ARP | MC_PIT | MC_LIST;
    for (ii = 0; ii < MV_N; ii++) {
        mtag_t g;
        uint32_t w, diff = 0, x = ii >= P_COUNT, ix = x ? ii - P_COUNT : ii, wq = x ? (mslot_of(XW_BASE + ix) && !mslot_v(XW_BASE + ix) ? 3u : 1u) : P_COUNT - ii < 3u ? P_COUNT - ii : 3u;
        const int8_t *A = x ? ax : a, *B = x ? bx : b, *S = x ? sx : s, *O = x ? mp->base + XW_BASE : mp->base;
        id = x ? XW_BASE + ix : ii;
        for (q = 0; q < wq; q++)
            diff |= A[ix + q] != O[ix + q] || B[ix + q] != O[ix + q] ||
                    (ramp && S[ix + q] != O[ix + q]) ||
                    (pn[(id + q) >> 3] >> ((id + q) & 7u) & 1u);
        if (!diff)
            continue;
        diff = 0;
        g = morph_tag(e, mp->base, id, 1);
        w = g.kind == MK_SLOT ? 3u : 1u;
        if (g.kind == MK_EX || g.kind == MK_HARD ||
            (g.kind == MK_FADE && (g.flags & MF_NFADE) &&
             (A[ix] < 0 || A[ix] >= g.lim || B[ix] < 0 || B[ix] >= g.lim || S[ix] < 0 || S[ix] >= g.lim)))
            g.kind = MK_STEP;
        if ((id == P_CUT2 && ax[X_LINK] != bx[X_LINK]) ||
            (id == P_RES2 && (a[P_TWTYPE] == TT_COMB) != (b[P_TWTYPE] == TT_COMB)))
            g.kind = MK_STEP;
        if (e == &ENG_WAVE && id == P_E6 && A[ix] && B[ix] && (!ramp || S[ix]))
            g.kind = MK_CONT;
        if (g.kind != MK_CONT && g.kind != MK_FADE && g.kind != MK_SLOT && g.kind != MK_STEP)
            continue;
        if (g.kind == MK_SLOT && mslot_v(id))
            continue;
        for (q = 0; q < w; q++)
            diff |= A[ix + q] != O[ix + q] || B[ix + q] != O[ix + q] ||
                    (ramp && S[ix + q] != O[ix + q]) || (pn[(id + q) >> 3] >> ((id + q) & 7u) & 1u);
        if (!diff)
            continue;
        mp->ent[n].id = (uint8_t)id;
        q = g.kind == MK_SLOT ? id + 2u : id;
        mp->ent[n].kind = (uint8_t)(g.kind | ((g.flags & MF_STEREO) ? MK_STEREO : 0u) | ((pn[q >> 3] >> (q & 7u) & 1u) ? MK_PIN : 0u));
        mp->ent[n].mx = (uint8_t)morph_mx(id);
        mp->ent[n].lo = (int8_t)morph_desc(e, id)->min;
        mp->ent[n].hi = (int8_t)morph_desc(e, id)->max;
        n++;
    }
    mrc = sv;
    mp->nid = (uint8_t)n;
    mp->cvalid = 0;
    mp->fnid = 0;
    if (morph_isfm(mp)) {
        for (id = 0; id < NFM; id++)
            mp->fnid |= mp->fh[0][mp->top[0]][id] != mp->fb[id] || mp->fh[1][mp->top[1]][id] != mp->fb[id] ||
                        (ramp && mp->fsm[id] != mp->fb[id]);
        mp->fser++;
        if (mp->fnid)
            fm6_morph = morph_fm6;
    }
}

static int32_t morph_dip(int32_t w, uint32_t x, int32_t r)
{
    int32_t d = r < 16384 ? 32768 - 2 * r : 2 * r - 32768;
    return x ? (w * d) >> 15 : 32768 - (((32768 - w) * d) >> 15);
}

static void morph_apply(const morph_part_t *mp, int16_t *p, int32_t w, int ramp, mxf_t *xf)
{
    const int8_t *A0 = morph_cur(mp, 0), *B0 = morph_cur(mp, 1), *base0 = mp->base, *O0 = mp->sm_old;
    const int8_t *Ax = morph_curx(mp, 0), *Bx = morph_curx(mp, 1), *basex = mp->base + XW_BASE, *Ox = mp->smx_old;
    uint32_t j, X = mp->sm_end;
    int32_t r = mp->sm_r;
    ramp = ramp && r < 32768;
    for (j = 0; j < mp->nid; j++) {
        const ment_t *en = &mp->ent[j];
        uint32_t id = en->id, kind = en->kind, x = id >= XW_BASE, ix = x ? id - XW_BASE : id;
        const int8_t *A = x ? Ax : A0, *B = x ? Bx : B0, *O = x ? Ox : O0, *base = x ? basex : base0;
        uint32_t pin = kind & MK_PIN;
        if ((kind & MK_STEREO) && !duell_stereo)
            continue;
        kind &= 0x3Fu;
        if (kind == MK_CONT) {
            int32_t a8 = A[ix] << 8, b8 = B[ix] << 8, v;
            if (ramp && O[ix] != (X ? B : A)[ix]) {
                int32_t o8 = O[ix] << 8, x8 = o8 + ((((X ? B : A)[ix] - O[ix]) * 256 * r) >> 15);
                if (X)
                    b8 = x8;
                else
                    a8 = x8;
            }
            if (pin)
                a8 += (p[id] - base[ix]) << 8;
            v = (a8 + (((b8 - a8) * w) >> 15) + 128) >> 8;
            p[id] = (int16_t)clamp(pin ? v : p[id] + v - base[ix], en->lo, en->hi);
        } else if (kind == MK_FADE) {
            int32_t a = A[ix], b = B[ix], we = w;
            if (p[id] != base[ix]) {
                if (!pin)
                    continue;
                a = p[id];
            }
            if (ramp && O[ix] != (X ? B : A)[ix]) {
                if (r < 16384) {
                    if (X)
                        b = O[ix];
                    else
                        a = O[ix];
                }
                we = morph_dip(w, X, r);
            }
            if (a == b || we <= 0) {
                p[id] = (int16_t)a;
            } else if (we >= 32768) {
                p[id] = (int16_t)b;
            } else {
                p[id] = (int16_t)a;
                xf->b[en->mx] = (uint8_t)b;
                xf->w[en->mx] = (uint16_t)we;
                xf->on = 1;
            }
        } else if (kind == MK_STEP) {
            if (p[id] != base[ix] && (!pin || w < 16384))
                continue;
            p[id] = (int16_t)(w < 16384 ? A[ix] : B[ix]);
        } else {
            int32_t sa = A[ix], da = A[id + 1u], aa = A[id + 2u] << 8, sb = B[ix], db = B[id + 1u], ab = B[id + 2u] << 8;
            int32_t we = w, s, d, v8;
            if (p[id] != base[ix] || p[id + 1u] != base[id + 1u])
                continue;
            if (ramp && (O[ix] != (X ? B : A)[ix] || O[id + 1u] != (X ? B : A)[id + 1u] ||
                         O[id + 2u] != (X ? B : A)[id + 2u])) {
                const int8_t *N = X ? B : A;
                if (O[ix] == N[id] && O[id + 1u] == N[id + 1u]) {
                    int32_t x8 = (O[id + 2u] << 8) + (((N[id + 2u] - O[id + 2u]) * 256 * r) >> 15);
                    if (X)
                        ab = x8;
                    else
                        aa = x8;
                } else {
                    if (r < 16384) {
                        if (X) {
                            sb = O[ix];
                            db = O[id + 1u];
                            ab = O[id + 2u] << 8;
                        } else {
                            sa = O[ix];
                            da = O[id + 1u];
                            aa = O[id + 2u] << 8;
                        }
                    }
                    we = morph_dip(w, X, r);
                }
            }
            if (pin)
                aa += (p[id + 2u] - base[id + 2u]) << 8;
            if (sa == sb && da == db) {
                s = sa;
                d = da;
                v8 = aa + (((ab - aa) * we) >> 15);
            } else if (we < 16384) {
                s = sa;
                d = da;
                v8 = (aa * (32768 - 2 * we)) >> 15;
            } else {
                s = sb;
                d = db;
                v8 = (ab * (2 * we - 32768)) >> 15;
            }
            p[id] = (int16_t)s;
            p[id + 1u] = (int16_t)d;
            p[id + 2u] = (int16_t)clamp(pin ? (v8 + 128) >> 8 : p[id + 2u] + ((v8 + 128) >> 8) - base[id + 2u], -64, 63);
        }
    }
}

static uint32_t morph_fm6(uint32_t tr, uint8_t *p)
{
    const morph_part_t *mp = tr < NSHOWN ? &mph[tr] : 0;
    uint32_t i, key;
    int32_t w;
    if (!mp || !mp->fnid || !morph_isfm(mp) || morph_stale(&trk[tr], mp))
        return 0;
    key = 0x80000000u | (uint32_t)mp->fser << 16 | (mp->sm_r < 32768u ? (uint32_t)(mp->sm_r >> 7) + 1u : 0u) << 7 | morph_fx(mp);
    if (!p)
        return key;
    w = morph_wb(morph_fx(mp));
    for (i = 0; i < NFM; i++) {
        uint32_t b = fm_byte(i);
        p[b] = (uint8_t)clamp((int32_t)p[b] + morph_fm_v(mp, i, w, 1) - (int32_t)mp->fb[i], 0, 99);
    }
    return key;
}

typedef struct {
    uint8_t tid[MV_N], chk[(MV_N + 7u) / 8u];
    int16_t tlive[MV_N];
} mwork_t;
static mwork_t mwork;

static int morph_stale(const track_t *t, const morph_part_t *mp)
{
    return t->engine != mp->eng || t->eng_req != mp->eng || t->preset != mp->preset || t->user != mp->user;
}

static int morph_begin(track_t *t, int adv)
{
    uint32_t pi = TRK_IX(t), j, q, m = 0, n;
    morph_part_t *mp;
    mxf_t *mxp = &t->mxw;
    if (pi >= NSHOWN)
        return 0;
    mp = &mph[pi];
    t->mf = mp->fader;
    if ((!mp->nid && !mp->fnid) || t->mwon || morph_stale(t, mp))
        return 0;
    t->mwon = 1;
    t->mwpi = (uint8_t)pi;
    if (mp->cvalid && mp->cst == duell_stereo &&
        (mp->cfader == morph_fx(mp) || (mph_ck[pi] == mp->fader && mph_rb[pi] + 1u < MORPH_RT_N))) {
        if (mp->cfader != morph_fx(mp))
            mph_rb[pi]++;
        n = mp->cn;
        for (j = 0; j < n; j++) {
            uint32_t id = mp->cid[j];
            if (t->p[id] != mp->clive[j])
                break;
            t->p[id] = mp->cval[j];
        }
        if (j == n) {
            if (mp->cxf.on)
                *mxp = mp->cxf;
            return 1;
        }
        while (j--)
            t->p[mp->cid[j]] = mp->clive[j];
    }
    {
        uint8_t *tid = mwork.tid, *chk = mwork.chk;
        int16_t *tlive = mwork.tlive;
        memset(chk, 0, sizeof mwork.chk);
        for (j = 0; j < mp->nid; j++) {
            const ment_t *en = &mp->ent[j];
            uint32_t kind = en->kind & 0x3Fu;
            for (q = 0; q < (kind == MK_SLOT ? 3u : 1u); q++) {
                int16_t v = t->p[en->id + q];
                tid[m] = (uint8_t)(en->id + q);
                if ((en->kind & MK_PIN) || kind != MK_CONT || v <= en->lo || v >= en->hi)
                    chk[m >> 3] |= (uint8_t)(1u << (m & 7u));
                tlive[m++] = v;
            }
        }
        morph_apply(mp, t->p, morph_wb(morph_fx(mp)), 1, mxp);
        for (j = 0, n = 0; j < m; j++)
            if (t->p[tid[j]] != tlive[j] || ((chk[j >> 3] >> (j & 7u)) & 1u)) {
                mp->cid[n] = tid[j];
                mp->clive[n] = tlive[j];
                mp->cval[n++] = t->p[tid[j]];
            }
        mp->cn = (uint8_t)n;
        mp->cxf = *mxp;
        mp->cfader = morph_fx(mp);
        mph_ck[pi] = mp->fader;
        mph_rb[pi] = 0;
        mp->cst = duell_stereo;
        mp->cvalid = mp->sm_r >= 32768u;
    }
    if (adv && mp->sm_r < 32768u)
        mp->sm_r = (uint16_t)(mp->sm_r + MORPH_RAMP_STEP < 32768u ? mp->sm_r + MORPH_RAMP_STEP : 32768u);
    return 1;
}

static void morph_end(track_t *t)
{
    const morph_part_t *mp = &mph[t->mwpi];
    uint32_t j;
    if (!t->mwon)
        return;
    for (j = 0; j < mp->cn; j++)
        t->p[mp->cid[j]] = mp->clive[j];
    t->mwon = 0;
    if (t->mxw.on)
        memset(&t->mxw, 0, sizeof t->mxw);
}

static void morph_prep(uint32_t pi, uint32_t knob)
{
    track_t *t = &trk[pi];
    morph_part_t *mp = &mph[pi];
    int16_t live[EXT_P_LEN], q[EXT_P_LEN];
    uint8_t ids[MV_N];
    mxf_t xf;
    uint32_t j, k, n = 0, f;
    if (pi >= NSHOWN)
        return;
    if (!mp->nid || mp->sm_r < 32768u || t->mwon || morph_stale(t, mp)) {
        mp->fader = (uint8_t)knob;
        return;
    }
    f = morph_fxk(pi, knob);
    memcpy(live, t->p, sizeof live);
    memcpy(q, live, sizeof q);
    memset(&xf, 0, sizeof xf);
    morph_apply(mp, q, morph_wb(f), 1, &xf);
    for (j = 0; j < mp->nid; j++) {
        const ment_t *en = &mp->ent[j];
        uint32_t kind = en->kind & 0x3Fu;
        for (k = 0; k < (kind == MK_SLOT ? 3u : 1u); k++) {
            uint32_t id = en->id + k;
            int16_t v = live[id];
            if (q[id] != v || (en->kind & MK_PIN) || kind != MK_CONT || v <= en->lo || v >= en->hi)
                ids[n++] = (uint8_t)id;
        }
    }
    MORPH_LOCK();
    mp->fader = (uint8_t)knob;
    if (!t->mwon) {
        for (j = 0; j < n; j++) {
            k = ids[j];
            mp->cid[j] = (uint8_t)k;
            mp->clive[j] = live[k];
            mp->cval[j] = q[k];
        }
        mp->cn = (uint8_t)n;
        mp->cxf = xf;
        mp->cfader = (uint8_t)f;
        mph_ck[pi] = (uint8_t)knob;
        mph_rb[pi] = 0;
        mp->cst = duell_stereo;
        mp->cvalid = 1;
    }
    MORPH_UNLOCK();
}

static void morph_route_poll(void)
{
    uint32_t pi;
    for (pi = 0; pi < NSHOWN && pi < NLIVE; pi++) {
        const morph_part_t *mp = &mph[pi];
        if (mp->nid && mp->cvalid && mp->sm_r >= 32768u && mp->cfader != morph_fx(mp))
            morph_prep(pi, mp->fader);
    }
}

static int morph_view_on(uint32_t pi)
{
    const morph_part_t *mp = pi < NSHOWN ? &mph[pi] : 0;
    return mp && mp->n[0] && mp->nid && !morph_stale(&trk[pi], mp);
}
static void morph_view_all(uint32_t pi, int16_t *v)
{
    mxf_t xf;
    uint32_t j;
    memcpy(v, trk[pi % NTRK].p, sizeof trk[0].p);
    if (!morph_view_on(pi))
        return;
    memset(&xf, 0, sizeof xf);
    morph_apply(&mph[pi], v, morph_wb(morph_fx(&mph[pi])), 1, &xf);
    for (j = 0; j < mph[pi].nid; j++) {
        const ment_t *en = &mph[pi].ent[j];
        if ((en->kind & 0x3Fu) == MK_FADE && en->id < EXT_P_LEN && xf.on && xf.w[en->mx] >= 16384u)
            v[en->id] = xf.b[en->mx];
    }
}
static int32_t morph_view(uint32_t pi, uint32_t id)
{
    int16_t v[EXT_P_LEN];
    if (id >= EXT_P_LEN || (id >= P_COUNT && id < XW_BASE))
        return 0;
    if (!morph_view_on(pi))
        return trk[pi].p[id];
    morph_view_all(pi, v);
    return v[id];
}
static int morph_view_moved(uint32_t pi, uint32_t id)
{
    return morph_view_on(pi) && morph_view(pi, id) != trk[pi].p[id];
}
static int32_t morph_view_fm(uint32_t pi, uint32_t b)
{
    const morph_part_t *mp = pi < NSHOWN ? &mph[pi] : 0;
    uint32_t i;
    int32_t s = fm6_patch[pi % NTRK][b];
    if (!mp || !mp->n[0] || !mp->fnid || !morph_isfm(mp) || morph_stale(&trk[pi], mp))
        return s;
    for (i = 0; i < NFM; i++)
        if (fm_byte(i) == b)
            return clamp(s + morph_fm_v(mp, i, morph_wb(morph_fx(mp)), 1) - (int32_t)mp->fb[i], 0, 99);
    return s;
}

static void morph_fm_live(uint32_t pi, uint8_t *live)
{
    uint32_t i;
    for (i = 0; i < NFM; i++)
        live[i] = fm6_patch[pi % NTRK][fm_byte(i)];
}

static uint32_t morph_new_seed(void);
static void morph_roll_cfg(uint32_t pi, uint32_t x, uint32_t seed, uint32_t amount, uint32_t cfg);
static uint32_t morph_cfg_of(uint32_t pi) { return (morph.cfg & MC_SET) | (duell_stereo ? MC_STEREO : 0u) | (pi ? MC_PART : 0u); }
#define MB_N 7u
#define MB_MARK 0x4Du
static const uint8_t *morph_ld;
static const xb_edit_t *morph_ld_e;
static uint32_t morph_ld_n;
static uint8_t morph_ld_rc;
static uint8_t morph_ld_old;
static const uint8_t *morph_ldv;
static void morph_bv_load(uint32_t pi, const uint8_t *b);
static uint16_t mb_said;
static uint8_t morph_blk_sum(const uint8_t *b) { return (uint8_t)(b[0] ^ b[1] ^ b[2] ^ b[3] ^ b[4] ^ b[5] ^ 0x5Au); }
static int morph_blk_ok(const uint8_t *b)
{
    return b && b[0] == MB_MARK && (b[1] | b[2] << 8) && b[3] <= 100u && b[4] < 32u && b[5] <= 101u && b[6] == morph_blk_sum(b);
}

static void morph_pin_load(morph_part_t *mp, const xb_edit_t *ed, uint32_t ne);
static void morph_rebase_part(uint32_t pi)
{
    morph_part_t *mp = &mph[pi];
    const track_t *t = &trk[pi];
    uint32_t id, e;
    MORPH_LOCK();
    for (id = 0; id < EXT_P_LEN; id++)
        mp->base[id] = (int8_t)clamp(t->p[id], -128, 127);
    mp->eng = t->eng_req;
    if (morph_isfm(mp))
        morph_fm_live(pi, mp->fb);
    for (e = 0; e < 2u; e++) {
        memcpy(mp->fh[e][0], mp->fb, NFM);
        memcpy(mp->h[e][0], mp->base, P_COUNT);
        memcpy(mp->hx[e][0], mp->base + XW_BASE, NX);
        mp->xv[e] = 1;
        mp->seed[e][0] = 0;
        mp->rcfg[e][0] = mp->ramt[e][0] = mp->rdep[e][0] = 0;
        mp->top[e] = 0;
        mp->n[e] = 1;
    }
    memset(mp->pin, 0, sizeof mp->pin);
    mp->bstay = 0;
    mb_said = 0;
    mp->eng = t->eng_req;
    mp->preset = t->preset;
    mp->user = t->user;
    mp->sm_r = 32768;
    mp->nid = 0;
    mp->fnid = 0;
    mp->fader = 0;
    mp->fser++;
    MORPH_UNLOCK();
    if (morph_ldv) {
        morph_bv_load(pi, morph_ldv);
    } else if (morph_blk_ok(morph_ld)) {
        mp->amount = morph_ld[5] ? (uint8_t)(morph_ld[5] - 1u) : morph_ld[3];
        morph_roll_cfg(pi, 1u, (uint32_t)(morph_ld[1] | morph_ld[2] << 8), morph_ld[3], morph_ld[4]);
    } else if (morph_ld_n) {
    } else if (!t->user && t->preset < ds_count(t->eng_req)) {
#if !DUELL_BENCH
        const uint8_t *eb = ds_endb(t->eng_req, t->preset);
        if (eb)
            morph_bv_load(pi, eb);
        else
#endif
        {
        morph_roll_cfg(pi, 1u, ds_seed(t->eng_req, t->preset), ds_amount(t->eng_req, t->preset),
                       duell_stereo ? MC_STEREO : 0u);
        mp->amount = (uint8_t)ds_amount(t->eng_req, t->preset);
        }
    } else {
        morph_roll_cfg(pi, 1u, morph_new_seed(), mp->amount, morph_cfg_of(pi));
    }
    if (morph_ld_n && !morph_ldv)
        morph_pin_load(mp, morph_ld_e, morph_ld_n);
    if (morph_ld_old) {
        uint32_t k = mp->top[1], w = XW_BASE + X_DRIFT;
        mp->hx[1][k % XH][X_DRIFT] = mp->base[w];
        mp->pin[k % EDITB_PINH][w / 8u] &= (uint8_t)~(1u << (w % 8u));
    }
}
static void morph_ready_first(uint32_t pi);
static void morph_rebase(const track_t *t)
{
    uint32_t pi = TRK_IX(t);
    if (pi < NSHOWN && mph[pi].n[0])
        morph_rebase_part(pi);
    else if (pi < NSHOWN && (morph_ld || morph_ld_n || morph_ldv))
        morph_ready_first(pi);
    morph_ld = 0;
    morph_ld_e = 0;
    morph_ld_n = 0;
    morph_ldv = 0;
}
static void morph_rebase_all(void)
{
    uint32_t pi;
    for (pi = 0; pi < NSHOWN; pi++)
        morph_rebase(&trk[pi]);
}

static void morph_ready_first(uint32_t pi)
{
    morph_part_t *mp = &mph[pi];
    if (!mp->apre)
        mp->aset = mp->amount = MORPH_AMOUNT_DEF;
    mp->n[0] = 1;
    morph_rebase_part(pi);
}
static morph_part_t *morph_ready(uint32_t pi)
{
    morph_part_t *mp = &mph[pi];
    if (!mp->n[0]) {
        morph_ready_first(pi);
    } else if (trk[pi].eng_req != mp->eng || trk[pi].preset != mp->preset || trk[pi].user != mp->user) {
        morph_rebase_part(pi);
    }
    return mp;
}

static void morph_effective_x(uint32_t pi, uint32_t e, int16_t *out)
{
    mxf_t xf;
    memcpy(out, trk[pi].p, EXT_P_LEN * sizeof trk[pi].p[0]);
    morph_apply(&mph[pi], out, e ? 32768 : 0, 0, &xf);
}
static void morph_effective(uint32_t pi, uint32_t e, int16_t *out)
{
    int16_t v[EXT_P_LEN];
    morph_effective_x(pi, e, v);
    memcpy(out, v, P_COUNT * sizeof v[0]);
}

static void morph_fold(uint32_t pi)
{
    morph_part_t *mp = &mph[pi];
    int16_t v[EXT_P_LEN];
    uint32_t e, id, gl = mp->sm_r < 32768u;
    for (e = 0; e < 2u; e++) {
        int8_t *c = mp->h[e][mp->top[e]], *cx = mp->hx[e][mp->top[e] % XH];
        uint32_t g = gl && e == mp->sm_end;
        morph_effective_x(pi, e, v);
        for (id = 0; id < P_COUNT; id++) {
            int32_t nv = clamp(v[id], -128, 127);
            if (g)
                mp->sm_old[id] = (int8_t)clamp(mp->sm_old[id] + nv - c[id], -128, 127);
            c[id] = (int8_t)nv;
        }
        for (id = 0; id < NX; id++) {
            int32_t nv = clamp(v[XW_BASE + id], -128, 127);
            if (g)
                mp->smx_old[id] = (int8_t)clamp(mp->smx_old[id] + nv - cx[id], -128, 127);
            cx[id] = (int8_t)nv;
        }
    }
    for (id = 0; id < EXT_P_LEN; id++)
        mp->base[id] = (int8_t)clamp(trk[pi].p[id], -128, 127);
    if (morph_isfm(mp)) {
        uint8_t live[NFM];
        morph_fm_live(pi, live);
        for (e = 0; e < 2u; e++) {
            uint8_t *c = mp->fh[e][mp->top[e]];
            for (id = 0; id < NFM; id++) {
                int32_t nv = clamp((int32_t)live[id] + c[id] - (int32_t)mp->fb[id], 0, 99);
                if (gl && e == mp->sm_end)
                    mp->fsm[id] = (uint8_t)clamp(mp->fsm[id] + nv - c[id], 0, 99);
                c[id] = (uint8_t)nv;
            }
        }
        memcpy(mp->fb, live, NFM);
    }
    if (!gl)
        mp->sm_r = 32768;
    morph_build(mp);
}

static void morph_ramp(morph_part_t *mp, uint32_t x)
{
    int32_t w = morph_wb(morph_fx(mp)), wx = x ? w : 32768 - w, r = mp->sm_r;
    uint32_t j;
    if (wx <= 0) {
        if (mp->sm_end == x)
            mp->sm_r = 32768;
        return;
    }
    if (r < 32768 && mp->sm_end == x) {
        const int8_t *C = morph_cur(mp, x), *Cx = morph_curx(mp, x);
        const uint8_t *F = mp->fh[x][mp->top[x]];
        for (j = 0; j < mp->nid; j++) {
            const ment_t *en = &mp->ent[j];
            uint32_t id = en->id, kind = en->kind & 0x3Fu, xs = id >= XW_BASE, ix = xs ? id - XW_BASE : id, q;
            int8_t *O = xs ? mp->smx_old : mp->sm_old;
            const int8_t *N = xs ? Cx : C;
            if (kind == MK_CONT)
                O[ix] = (int8_t)(O[ix] + (((N[ix] - O[ix]) * r + 16384) >> 15));
            else if (kind == MK_SLOT && O[ix] == N[ix] && O[ix + 1u] == N[ix + 1u])
                O[ix + 2u] = (int8_t)(O[ix + 2u] + (((N[ix + 2u] - O[ix + 2u]) * r + 16384) >> 15));
            else if (r >= 16384)
                for (q = 0; q < (kind == MK_SLOT ? 3u : 1u); q++)
                    O[ix + q] = N[ix + q];
        }
        for (j = 0; j < NFM; j++)
            mp->fsm[j] = (uint8_t)(mp->fsm[j] + (((F[j] - mp->fsm[j]) * r + 16384) >> 15));
    } else {
        memcpy(mp->sm_old, morph_cur(mp, x), P_COUNT);
        memcpy(mp->smx_old, morph_curx(mp, x), NX);
        memcpy(mp->fsm, mp->fh[x][mp->top[x]], NFM);
    }
    mp->sm_end = (uint8_t)x;
    mp->sm_r = 0;
}

static void morph_end_pure(morph_part_t *mp, const int8_t *st, const uint8_t *fst, int8_t *end, uint8_t *fend, uint32_t pi, uint32_t seed, uint32_t amount, uint32_t cfg)
{
    uint32_t part = cfg & MC_PART ? 1u : 0u;
    uint8_t sv = mrc;
    mrc = (uint8_t)(cfg & (MC_SET | MC_STEREO));
    morph_roll_step(mp->base, st, end, ENGINES[eng_idx(mp->eng)], amount, seed, part, (cfg & MC_STEREO) != 0u);
    memcpy(fend, fst, NFM);
    if (morph_isfm(mp))
        morph_fm_roll(mp->fb, fst, morph_fm_car(pi, st), fend, amount, seed, part);
    mrc = sv;
}
static uint32_t pin_count(const uint8_t *pn);
static void morph_roll_from(uint32_t pi, uint32_t x, uint32_t seed, uint32_t amount, uint32_t cfg, uint32_t chain)
{
    morph_part_t *mp;
    int8_t end[EXT_P_LEN], st[EXT_P_LEN];
    uint8_t fend[NFM], fst[NFM];
    uint32_t k, dep = 0, ndep;
    if (pi >= NSHOWN)
        return;
    mp = morph_ready(pi);
    x &= 1u;
    amount = amount > 100u ? 100u : amount;
    MORPH_LOCK();
    morph_fold(pi);
    MORPH_UNLOCK();
    memcpy(st, mp->base, EXT_P_LEN);
    memcpy(fst, mp->fb, NFM);
    if (chain) {
        memcpy(st, morph_cur(mp, x), P_COUNT);
        memcpy(st + XW_BASE, morph_curx(mp, x), NX);
        memcpy(fst, mp->fh[x][mp->top[x]], NFM);
        dep = mp->rdep[x][mp->top[x]];
    }
    morph_end_pure(mp, st, fst, end, fend, pi, seed, amount, cfg);
    ndep = dep < 255u ? dep + 1u : 255u;
    if (chain && !amount && !(x && pin_count(mp->pin[mp->top[1] % EDITB_PINH]))) {
        uint32_t t = mp->top[x];
        seed = mp->seed[x][t];
        cfg = mp->rcfg[x][t];
        amount = mp->ramt[x][t];
        ndep = dep;
    }
    MORPH_LOCK();
    morph_ramp(mp, x);
    k = (mp->top[x] + 1u) % MORPH_HIST;
    memcpy(mp->h[x][k], end, P_COUNT);
    memcpy(mp->hx[x][k % XH], end + XW_BASE, NX);
    mp->xv[x] = (uint8_t)(mp->xv[x] < XH ? mp->xv[x] + 1u : XH);
    memcpy(mp->fh[x][k], fend, NFM);
    mp->seed[x][k] = (uint16_t)seed;
    mp->rcfg[x][k] = (uint8_t)cfg;
    mp->ramt[x][k] = (uint8_t)amount;
    mp->rdep[x][k] = (uint8_t)ndep;
    mp->top[x] = (uint8_t)k;
    if (mp->n[x] < MORPH_HIST)
        mp->n[x]++;
    if (x) {
        memset(mp->pin[k % EDITB_PINH], 0, PIN_BYTES);
        mp->bstay = 0;
    }
    morph_build(mp);
    MORPH_UNLOCK();
}
static void morph_roll_cfg(uint32_t pi, uint32_t x, uint32_t seed, uint32_t amount, uint32_t cfg)
{
    morph_roll_from(pi, x, seed, amount, cfg, 0u);
}
static uint8_t morph_roll_ovr = 0xFFu;
static void morph_roll_seed(uint32_t pi, uint32_t x, uint32_t seed)
{
    morph_roll_from(pi, x, seed, pi >= NSHOWN ? 0u : morph_roll_ovr <= 100u ? morph_roll_ovr : morph_ready(pi)->amount, morph_cfg_of(pi), 1u);
}

static uint8_t *morph_pins(morph_part_t *mp) { return mp->pin[mp->top[1] % EDITB_PINH]; }
static uint32_t pin_get(const uint8_t *pn, uint32_t wid) { return pn[wid >> 3] >> (wid & 7u) & 1u; }
static uint32_t pin_count(const uint8_t *pn)
{
    uint32_t i, n = 0;
    for (i = 0; i < PIN_BYTES; i++)
        n += (uint32_t)__builtin_popcount(pn[i]);
    return n;
}
static int8_t *morph_bval(morph_part_t *mp, uint32_t wid)
{
    return wid < P_COUNT ? &mp->h[1][mp->top[1]][wid] : &mp->hx[1][mp->top[1] % XH][wid - XW_BASE];
}

static int morph_editable(const morph_part_t *mp, uint32_t wid, int strict)
{
    const engine_t *e = ENGINES[eng_idx(mp->eng)];
    uint8_t sv = mrc;
    uint32_t k;
    mtag_t g;
    if (wid >= EXT_P_LEN || wid == P_COUNT || (wid > P_COUNT && wid < XW_BASE) || (wid >= XW_BASE + NX))
        return 0;
    if (wid == P_TWTYPE || wid == XW_BASE + X_ROUTE || wid == XW_BASE + X_LINK || wid == XW_BASE + X_SUBOCT || wid == XW_BASE + X_SUBWAVE ||
        wid == XW_BASE + X_CYMODE || (e == &ENG_WAVE && wid == P_E6))
        return 1;
    mrc = (uint8_t)(MC_LIST | (strict ? morph.cfg & (MC_ARP | MC_PIT) : MC_ARP | MC_PIT));
    g = morph_tag(e, mp->base, wid, strict ? duell_stereo : 1u);
    mrc = sv;
    k = g.kind;
    if (g.flags & MF_GONE)
        return 0;
    if (k == MK_SLOT)
        return mslot_v(wid) == 2u;
    return k == MK_CONT || k == MK_FADE;
}

static uint32_t morph_b_mode(uint32_t pi, uint32_t wid)
{
    const morph_part_t *mp = pi < NSHOWN ? &mph[pi] : 0;
    if (!mp || !mp->n[0] || mp->fader != 127u || (!mp->nid && !mp->fnid) || morph_stale(&trk[pi], mp) || wid >= EXT_P_LEN || wid == P_COUNT)
        return 0;
    return morph_editable(mp, wid, 1) ? 1u : 2u;
}
static uint32_t morph_b_say(uint32_t kind, uint32_t wid)
{
    uint16_t k = (uint16_t)(kind << 8 | (kind == 3u ? 0u : wid));
    if (k == mb_said)
        return 0;
    mb_said = k;
    return 1;
}

static void morph_b_stay(morph_part_t *mp)
{
    uint32_t t = mp->top[1], k = (t + 1u) % MORPH_HIST;
    memcpy(mp->h[1][k], mp->h[1][t], P_COUNT);
    if (k % XH != t % XH)
        memcpy(mp->hx[1][k % XH], mp->hx[1][t % XH], NX);
    memcpy(mp->fh[1][k], mp->fh[1][t], NFM);
    mp->seed[1][k] = mp->seed[1][t];
    mp->rcfg[1][k] = mp->rcfg[1][t];
    mp->ramt[1][k] = mp->ramt[1][t];
    mp->rdep[1][k] = mp->rdep[1][t];
    if (k % EDITB_PINH != t % EDITB_PINH)
        memcpy(mp->pin[k % EDITB_PINH], mp->pin[t % EDITB_PINH], PIN_BYTES);
    mp->xv[1] = (uint8_t)(mp->xv[1] < XH ? mp->xv[1] + 1u : XH);
    mp->top[1] = (uint8_t)k;
    if (mp->n[1] < MORPH_HIST)
        mp->n[1]++;
    mp->bstay = 1;
}
static int morph_b_set(uint32_t pi, uint32_t wid, int32_t v)
{
    morph_part_t *mp = &mph[pi];
    const param_desc_t *d = morph_desc(ENGINES[eng_idx(mp->eng)], wid);
    if (!pin_get(morph_pins(mp), wid) && pin_count(morph_pins(mp)) >= XB_MAX)
        return 1;
    MORPH_LOCK();
    if (!mp->bstay)
        morph_b_stay(mp);
    *morph_bval(mp, wid) = (int8_t)clamp(v, d->min, d->max);
    morph_pins(mp)[wid >> 3] |= (uint8_t)(1u << (wid & 7u));
    morph_build(mp);
    MORPH_UNLOCK();
    return 0;
}
static void morph_pin_load(morph_part_t *mp, const xb_edit_t *ed, uint32_t ne)
{
    uint32_t i, n = 0;
    uint8_t *pn = morph_pins(mp);
    MORPH_LOCK();
    for (i = 0; i < ne && n < XB_MAX; i++) {
        uint32_t wid = ed[i].wid;
        const param_desc_t *d;
        if (!morph_editable(mp, wid, 0) || pin_get(pn, wid))
            continue;
        d = morph_desc(ENGINES[eng_idx(mp->eng)], wid);
        *morph_bval(mp, wid) = (int8_t)clamp(ed[i].val, d->min, d->max);
        pn[wid >> 3] |= (uint8_t)(1u << (wid & 7u));
        n++;
    }
    morph_build(mp);
    MORPH_UNLOCK();
}
static uint32_t morph_edits(uint32_t pi, xb_edit_t *out)
{
    morph_part_t *mp;
    const uint8_t *pn;
    uint32_t wid, n = 0;
    if (pi >= NSHOWN || !mph[pi].n[0])
        return 0;
    mp = &mph[pi];
    pn = morph_pins(mp);
    for (wid = 0; wid < EXT_P_LEN && n < XB_MAX; wid++)
        if (pin_get(pn, wid)) {
            out[n].wid = (uint8_t)wid;
            out[n].val = *morph_bval(mp, wid);
            n++;
        }
    return n;
}
static uint32_t morph_sig(void)
{
    uint32_t pi, wid, h = 2166136261u;
    for (pi = 0; pi < NSHOWN; pi++) {
        morph_part_t *mp = &mph[pi];
        uint32_t e = mp->top[1], v;
        v = mp->n[0] ? (uint32_t)mp->seed[1][e] | (uint32_t)mp->rcfg[1][e] << 16 | (uint32_t)mp->ramt[1][e] << 24 : 0u;
        h = (h ^ v) * 16777619u;
        h = (h ^ (mp->n[0] ? mp->amount : 0u)) * 16777619u;
        if (!mp->n[0])
            continue;
        {
            const int8_t *b = mp->h[1][e], *bx = mp->hx[1][e % XH];
            const uint8_t *fb = mp->fh[1][e];
            for (v = 0; v < P_COUNT; v++)
                h = (h ^ (uint8_t)b[v]) * 16777619u;
            for (v = 0; v < NX; v++)
                h = (h ^ (uint8_t)bx[v]) * 16777619u;
            if (morph_isfm(mp))
                for (v = 0; v < NFM; v++)
                    h = (h ^ fb[v]) * 16777619u;
        }
        for (wid = 0; wid < EXT_P_LEN; wid++)
            if (pin_get(morph_pins(mp), wid))
                h = (h ^ (wid | (uint32_t)(uint8_t)*morph_bval(mp, wid) << 8)) * 16777619u;
    }
    return h;
}

#define MBV_PINS 1u
#define MBV_FMB 2u
#define MBV_HDR 2u
#define MBV_FMN ((NFM * 7u + 7u) / 8u)
#define MBV_MAX 204u
_Static_assert(EXT_P_LEN <= 192u && MBV_FMN == 57u, "MBV: the FM6 bytes");
static int mbv_wid(uint32_t w) { return w < P_COUNT || (w >= XW_BASE && w < EXT_P_LEN && w != XW_BASE + X_NONE); }
#define WV_LTE 159u
_Static_assert(XW_BASE + X_NONE == WV_LTE, "the LFO TRIGs' stored id is the slot that is never a value");
static int32_t wv_lte(const int16_t *v) { return (v[P_LTRIG] == LT_EACH) | (v[P_L2TRIG] == LT_EACH) << 1; }
static int mbv_never(uint32_t w)
{
    switch (w) {
    case P_LEVEL: case P_MUTE: case P_ASWING: case P_APROB: case P_AHOLD: case P_AORDER: case P_SLEN: case P_SDIV: case P_SSWING: case P_SGATE:
    case P_CHRD: case P_VOIC: case P_ATGT: case P_SQNT: case P_DKCRV: case P_DKSRC: case P_DKRATE:
    case P_ED_FLT: case P_E2SHP: case P_L2PIT: case P_L2FLT: case P_L2SHP:
    case XW_BASE + X_CYPIT: case XW_BASE + X_L2BLD + 1u: case XW_BASE + X_L2BLD + 2u: case XW_BASE + X_L2BLD + 3u: case XW_BASE + X_BGUARD: case XW_BASE + X_UNI:
        return 1;
    }
    return 0;
}
_Static_assert(X_L2BLD + 3u == X_STRUM, "mbv_never: X25 .. X27 follow X_L2BLD");
enum { WL_PATCH, WL_MULTI, WL_ENDB, WL_PINS };
static int wl_has(uint32_t eng, uint32_t w, uint32_t l)
{
    if (w == WV_LTE)
        return l != WL_PINS;
    if (!mbv_wid(w) || (w >= XW_BASE && X_ANALOG(w - XW_BASE) && eng != ENGI_ANALOG))
        return 0;
    if (l >= WL_ENDB)
        return !mbv_never(w);
    return (w != P_LEVEL || l == WL_MULTI) && w != P_ED_FLT && w != P_E2SHP && w != P_L2PIT && w != P_L2FLT && w != P_L2SHP;
}
static uint32_t wl_len(uint32_t eng, uint32_t l)
{
    uint32_t w, n = 0;
    for (w = 0; w < EXT_P_LEN; w++)
        n += (uint32_t)wl_has(eng, w, l);
    return (n + 7u) / 8u;
}
static uint32_t wv_bits(uint32_t eng, uint32_t w)
{
    const param_desc_t *d = w == WV_LTE ? 0 : param_desc_of(eng % NENGINES, w);
    uint32_t s = d ? (uint32_t)(d->max - d->min) + 1u : 4u, b = 0;
    if (w == XW_BASE + X_UNI)
        return 2u;
    if (w == P_AORDER || w == P_LTRIG || w == P_L2TRIG)
        return 1u;
    while (b < 16u && (1u << b) < s)
        b++;
    return b;
}
static uint32_t wv_code(uint32_t eng, uint32_t w, int32_t v)
{
    const param_desc_t *d;
    if (w == XW_BASE + X_UNI)
        return v == UNI_4X ? 0u : (uint32_t)clamp(v, 0, 3);
    if (w == P_AORDER || w == P_LTRIG || w == P_L2TRIG)
        return (uint32_t)v & 1u;
    if (w == WV_LTE)
        return (uint32_t)v & 3u;
    d = param_desc_of(eng % NENGINES, w);
    return (uint32_t)(clamp(v, d->min, d->max) - d->min);
}
static int32_t wv_val(uint32_t eng, uint32_t w, uint32_t c)
{
    const param_desc_t *d = param_desc_of(eng % NENGINES, w);
    int32_t v = d->min + (int32_t)c;
    if (w == XW_BASE + X_UNI)
        return c ? (int32_t)c : UNI_4X;
    if (w == P_VOICE && voice_old((int32_t)c))
        return V_MONO;
    return v > d->max ? d->max : v;
}
static void bs_put(uint8_t *b, uint32_t *at, uint32_t v, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++, (*at)++)
        if (v >> i & 1u)
            b[*at >> 3] |= (uint8_t)(1u << (*at & 7u));
}
static uint32_t bs_get(const uint8_t *b, uint32_t *at, uint32_t n)
{
    uint32_t i, v = 0;
    for (i = 0; i < n; i++, (*at)++)
        v |= (uint32_t)(b[*at >> 3] >> (*at & 7u) & 1u) << i;
    return v;
}
static uint32_t wl_bits(uint32_t eng, uint32_t w, uint32_t l) { return l == WL_MULTI && w == P_AORDER ? 3u : wv_bits(eng, w); }
static uint32_t wl_code(uint32_t eng, uint32_t w, uint32_t l, int32_t v) { return l == WL_MULTI && w == P_AORDER ? (uint32_t)v & 7u : wv_code(eng, w, v); }
static uint32_t wl_size(const uint8_t *bm, uint32_t avail, uint32_t eng, uint32_t l, uint32_t *n)
{
    uint32_t w, k = 0, nb = 0, len = wl_len(eng, l);
    *n = 0;
    if (len > avail)
        return 0;
    for (w = 0; w < EXT_P_LEN; w++)
        if (wl_has(eng, w, l)) {
            if (bm[k >> 3] >> (k & 7u) & 1u) {
                nb += l == WL_PINS ? 0u : wl_bits(eng, w, l);
                (*n)++;
            }
            k++;
        }
    for (; k & 7u; k++)
        if (bm[k >> 3] >> (k & 7u) & 1u)
            return 0;
    len += (nb + 7u) / 8u;
    return len > avail ? 0u : len;
}
static uint32_t wl_put(uint8_t *o, uint32_t eng, uint32_t l, const int16_t *v, const int16_t *d, uint32_t *n)
{
    uint32_t w, k = 0, at = wl_len(eng, l) * 8u, c;
    *n = 0;
    for (w = 0; w < EXT_P_LEN; w++) {
        if (!wl_has(eng, w, l))
            continue;
        if (w == WV_LTE ? wv_lte(v) != wv_lte(d) : wl_code(eng, w, l, v[w]) != wl_code(eng, w, l, d[w]) || (l < WL_ENDB && w == XW_BASE + X_UNI && v[w] == UNI_4X)) {
            c = w == WV_LTE ? (uint32_t)wv_lte(v) : wl_code(eng, w, l, v[w]);
            o[k >> 3] |= (uint8_t)(1u << (k & 7u));
            bs_put(o, &at, c, wl_bits(eng, w, l));
            (*n)++;
        }
        k++;
    }
    return (at + 7u) / 8u;
}
static void wl_get(const uint8_t *b, uint32_t eng, uint32_t l, int16_t *v, uint8_t *has)
{
    uint32_t w, k = 0, at = wl_len(eng, l) * 8u, c, lte = 4u;
    for (w = 0; w < EXT_P_LEN; w++) {
        if (!wl_has(eng, w, l))
            continue;
        if (b[k >> 3] >> (k & 7u) & 1u) {
            c = bs_get(b, &at, wl_bits(eng, w, l));
            if (w == WV_LTE)
                lte = c;
            else
                v[w] = (int16_t)wv_val(eng, w, c);
            if (has)
                has[w >> 3] |= (uint8_t)(1u << (w & 7u));
        }
        k++;
    }
    for (k = 0; k < 2u && lte < 4u; k++) {
        int16_t *q = &v[k ? P_L2TRIG : P_LTRIG];
        *q = (int16_t)(lte >> k & 1u ? LT_EACH : *q == LT_EACH ? 0 : *q);
    }
}
static uint32_t wl_most(uint32_t e, uint32_t l)
{
    uint32_t w, nb = 0;
    for (w = 0; w < EXT_P_LEN; w++)
        nb += wl_has(e, w, l) ? wl_bits(e, w, l) : 0u;
    return wl_len(e, l) + (l == WL_PINS ? 0u : (nb + 7u) / 8u);
}
static uint32_t morph_bv_most(uint32_t e) { return MBV_HDR + wl_most(e, WL_ENDB) + wl_most(e, WL_PINS) + (e == ENGI_FM6 ? MBV_FMN : 0u); }
static int morph_bv_limits_ok(void)
{
    uint32_t e;
    for (e = 0; e < NENGINES; e++)
        if (morph_bv_most(e) > MBV_MAX)
            return 0;
    return 1;
}
static uint32_t morph_bv_size(const uint8_t *b, uint32_t avail, uint32_t eng)
{
    uint32_t len = MBV_HDR, n, at, i;
    if (avail < MBV_HDR || eng >= NENGINES || (b[0] & ~(MBV_PINS | MBV_FMB)) || b[1] > 101u || ((b[0] & MBV_FMB) && eng != ENGI_FM6))
        return 0;
    if (!(n = wl_size(b + len, avail - len, eng, WL_ENDB, &i)))
        return 0;
    len += n;
    if (b[0] & MBV_PINS) {
        if (!(n = wl_size(b + len, avail - len, eng, WL_PINS, &i)))
            return 0;
        len += n;
    }
    if (b[0] & MBV_FMB) {
        if (len + MBV_FMN > avail)
            return 0;
        for (at = len * 8u, i = 0; i < NFM; i++)
            if (bs_get(b, &at, 7u) > 99u)
                return 0;
        len += MBV_FMN;
    }
    return len;
}
static uint32_t morph_bv_pack(uint8_t *out, uint32_t eng, uint32_t amount, const int16_t *v, const int16_t *ref, const uint8_t *pn, const uint8_t *fm)
{
    uint32_t w, k, n, at = MBV_HDR, any = 0;
    memset(out, 0, MBV_MAX);
    out[1] = (uint8_t)amount;
    at += wl_put(out + at, eng, WL_ENDB, v, ref, &n);
    for (w = k = 0; w < EXT_P_LEN; w++)
        if (wl_has(eng, w, WL_PINS)) {
            if (pn[w >> 3] >> (w & 7u) & 1u) {
                out[at + (k >> 3)] |= (uint8_t)(1u << (k & 7u));
                any = 1;
            }
            k++;
        }
    if (any) {
        out[0] |= MBV_PINS;
        at += wl_len(eng, WL_PINS);
    }
    if (fm) {
        out[0] |= MBV_FMB;
        for (at *= 8u, k = 0; k < NFM; k++)
            bs_put(out, &at, fm[k], 7u);
        at = (at + 7u) / 8u;
    }
    return at;
}
static uint32_t morph_bv_make(uint32_t pi, const int16_t *ref, uint8_t *out)
{
    morph_part_t *mp;
    int16_t v[EXT_P_LEN];
    uint8_t live[NFM], bb[NFM];
    uint32_t i, d = 0;
    if (pi >= NSHOWN || !mph[pi].n[0] || morph_stale(&trk[pi], &mph[pi]))
        return 0;
    mp = &mph[pi];
    morph_effective_x(pi, 1u, v);
    if (morph_isfm(mp)) {
        morph_fm_live(pi, live);
        for (i = 0; i < NFM; i++) {
            bb[i] = (uint8_t)clamp((int32_t)live[i] + mp->fh[1][mp->top[1]][i] - (int32_t)mp->fb[i], 0, 99);
            d |= bb[i] != live[i];
        }
    }
    return morph_bv_pack(out, mp->eng, mp->amount + 1u, v, ref, morph_pins(mp), d ? bb : 0);
}
static void morph_bv_load(uint32_t pi, const uint8_t *b)
{
    morph_part_t *mp = &mph[pi];
    uint32_t eng = mp->eng, len = morph_bv_size(b, MBV_MAX, eng), w, at = MBV_HDR, k, i;
    int8_t end[EXT_P_LEN];
    int16_t v[EXT_P_LEN];
    uint8_t has[PIN_BYTES], pn[PIN_BYTES];
    if (!len)
        return;
    if (b[1])
        mp->amount = (uint8_t)(b[1] - 1u);
    memset(has, 0, sizeof has);
    memset(pn, 0, sizeof pn);
    for (w = 0; w < EXT_P_LEN; w++)
        v[w] = mp->base[w];
    wl_get(b + at, eng, WL_ENDB, v, has);
    at += wl_size(b + at, len - at, eng, WL_ENDB, &i);
    for (w = 0; w < EXT_P_LEN; w++)
        end[w] = (int8_t)clamp(v[w], -128, 127);
    if (b[0] & MBV_PINS) {
        for (w = k = 0; w < EXT_P_LEN; w++)
            if (wl_has(eng, w, WL_PINS)) {
                if (b[at + (k >> 3)] >> (k & 7u) & 1u)
                    pn[w >> 3] |= (uint8_t)(1u << (w & 7u));
                k++;
            }
        at += wl_len(eng, WL_PINS);
    }
    at *= 8u;
    if (morph_ld_rc) {
        const int32_t sa = res_law1(mp->base[P_FREED]), sb = res_law1(end[P_FREED]), ta = res_law2(mp->base[P_TWTYPE]), tb = res_law2(end[P_TWTYPE]);
        end[P_FREEB] = (int8_t)res_new(pin_get(has, P_FREEB) ? end[P_FREEB] : res_old(end[P_FREEB], sa), sb);
        end[P_RES2] = (int8_t)res_new(pin_get(has, P_RES2) ? end[P_RES2] : res_old(end[P_RES2], ta), tb);
    }
    MORPH_LOCK();
    k = (mp->top[1] + 1u) % MORPH_HIST;
    memcpy(mp->h[1][k], end, P_COUNT);
    memcpy(mp->hx[1][k % XH], end + XW_BASE, NX);
    mp->xv[1] = (uint8_t)(mp->xv[1] < XH ? mp->xv[1] + 1u : XH);
    memcpy(mp->fh[1][k], mp->fb, NFM);
    memcpy(mp->pin[k % EDITB_PINH], pn, PIN_BYTES);
    if ((b[0] & MBV_FMB) && morph_isfm(mp))
        for (i = 0; i < NFM; i++)
            mp->fh[1][k][i] = (uint8_t)bs_get(b, &at, 7u);
    mp->seed[1][k] = 0;
    mp->rcfg[1][k] = mp->ramt[1][k] = 0;
    mp->rdep[1][k] = 2;
    mp->top[1] = (uint8_t)k;
    if (mp->n[1] < MORPH_HIST)
        mp->n[1]++;
    mp->bstay = 0;
    morph_build(mp);
    MORPH_UNLOCK();
}
static void morph_load_part_v(uint32_t pi, const uint8_t *b)
{
    morph_part_t *mp;
    if (pi >= NSHOWN)
        return;
    mp = &mph[pi];
    mp->apre = 1;
    if (!mp->n[0])
        mp->n[0] = 1;
    morph_ldv = b;
    morph_rebase_part(pi);
    morph_ldv = 0;
}

static int morph_blk_peek(uint32_t pi, uint8_t *b)
{
    const morph_part_t *mp;
    uint32_t e;
    if (pi >= NSHOWN || !mph[pi].n[0])
        return 0;
    mp = &mph[pi];
    e = mp->top[1];
    if (!mp->seed[1][e])
        return 0;
    b[0] = MB_MARK;
    b[1] = (uint8_t)mp->seed[1][e];
    b[2] = (uint8_t)(mp->seed[1][e] >> 8);
    b[3] = mp->ramt[1][e];
    b[4] = mp->rcfg[1][e];
    b[5] = (uint8_t)(mp->amount + 1u);
    b[6] = morph_blk_sum(b);
    return 1;
}

static int morph_blk_make(uint32_t pi, uint8_t *b)
{
    morph_part_t *mp = morph_ready(pi);
    uint32_t seed = mp->seed[1][mp->top[1]], cfg = mp->rcfg[1][mp->top[1]], amt = mp->ramt[1][mp->top[1]], dep = mp->rdep[1][mp->top[1]];
    int8_t end[EXT_P_LEN];
    uint8_t fend[NFM];
    if (!seed)
        return 0;
    if (dep <= 1u) {
        MORPH_LOCK();
        morph_fold(pi);
        MORPH_UNLOCK();
        morph_end_pure(mp, mp->base, mp->fb, end, fend, pi, seed, amt, cfg);
        {
            uint8_t pn[PIN_BYTES];
            uint32_t wid, any = 0;
            memcpy(pn, morph_pins(mp), PIN_BYTES);
            for (wid = 0; wid < EXT_P_LEN; wid++)
                if (pin_get(pn, wid)) {
                    end[wid] = *morph_bval(mp, wid);
                    any = 1;
                }
            if (memcmp(end, morph_cur(mp, 1), P_COUNT) || memcmp(end + XW_BASE, morph_curx(mp, 1), NX) || (morph_isfm(mp) && memcmp(fend, mp->fh[1][mp->top[1]], NFM))) {
                morph_roll_cfg(pi, 1u, seed, amt, cfg);
                if (any) {
                    MORPH_LOCK();
                    memcpy(morph_pins(mp), pn, PIN_BYTES);
                    for (wid = 0; wid < EXT_P_LEN; wid++)
                        if (pin_get(pn, wid))
                            *morph_bval(mp, wid) = end[wid];
                    morph_build(mp);
                    MORPH_UNLOCK();
                }
            }
        }
    }
    b[0] = MB_MARK;
    b[1] = (uint8_t)seed;
    b[2] = (uint8_t)(seed >> 8);
    b[3] = (uint8_t)amt;
    b[4] = (uint8_t)cfg;
    b[5] = (uint8_t)(mp->amount + 1u);
    b[6] = morph_blk_sum(b);
    return 1;
}

static void morph_load_part(uint32_t pi, const uint8_t *blk, uint32_t amount, const xb_edit_t *ed, uint32_t ne)
{
    morph_part_t *mp;
    if (pi >= NSHOWN)
        return;
    mp = &mph[pi];
    amount = amount > 100u ? 100u : amount;
    mp->amount = (uint8_t)amount;
    mp->apre = 1;
    if (!mp->n[0])
        mp->n[0] = 1;
    morph_ld = morph_blk_ok(blk) ? blk : 0;
    morph_ld_e = ed;
    morph_ld_n = ne;
    morph_rebase_part(pi);
    morph_ld = 0;
    morph_ld_e = 0;
    morph_ld_n = 0;
    mp->amount = (uint8_t)amount;
}

static uint32_t morph_parts(uint32_t *first)
{
    if (morph.target == MT_BOTH) {
        *first = 0;
        return NSHOWN;
    }
    *first = song.sel < NSHOWN ? song.sel : 0u;
    return *first + 1u;
}
static uint32_t morph_new_seed(void)
{
    uint32_t s;
    morph.gen = morph.gen * 1664525u + 1013904223u + fm1_ms;
    s = (morph.gen >> 16) & 0xFFFFu;
    return s ? s : 1u;
}

static uint32_t morph_roll(uint32_t x)
{
    uint32_t pi, end = morph_parts(&pi), seed = morph_new_seed();
    for (; pi < end; pi++)
        morph_roll_seed(pi, x, seed);
    morph.seed = (uint16_t)seed;
    return seed;
}

static int morph_undo_part(uint32_t pi, uint32_t x)
{
    morph_part_t *mp;
    if (pi >= NSHOWN)
        return 0;
    x &= 1u;
    mp = morph_ready(pi);
    if (mp->n[x] <= 1u)
        return 0;
    MORPH_LOCK();
    morph_ramp(mp, x);
    mp->top[x] = (uint8_t)((mp->top[x] + MORPH_HIST - 1u) % MORPH_HIST);
    mp->n[x]--;
    if (x) {
        mp->bstay = 0;
        if (EDITB_PINH == 1u)
            memset(mp->pin, 0, sizeof mp->pin);
    }
    if (mp->xv[x] > 1u)
        mp->xv[x]--;
    else
        memcpy(mp->hx[x][mp->top[x] % XH], mp->base + XW_BASE, NX);
    morph_build(mp);
    MORPH_UNLOCK();
    return 1;
}

static int morph_undo(uint32_t x)
{
    uint32_t pi, end = morph_parts(&pi);
    int r = 0;
    for (; pi < end; pi++)
        r |= morph_undo_part(pi, x);
    return r;
}
static void morph_set_fader(uint32_t f)
{
    uint32_t pi, end = morph_parts(&pi);
    f = f > 127u ? 127u : f;
    for (; pi < end; pi++) {
        morph_part_t *mp = morph_ready(pi);
        if (f != 127u) {
            mp->bstay = 0;
            mb_said = 0;
        }
        morph_prep(pi, f);
    }
}
static void morph_set_amount(uint32_t a)
{
    uint32_t pi, end = morph_parts(&pi);
    for (; pi < end; pi++)
        morph_ready(pi)->aset = morph_ready(pi)->amount = (uint8_t)(a > 100u ? 100u : a);
}
static void morph_set_target(uint32_t both)
{
    morph.target = both ? MT_BOTH : MT_SELECTED;
}
static void morph_set_cfg(uint32_t bit, uint32_t on)
{
    morph.cfg = (uint8_t)(on ? morph.cfg | bit : morph.cfg & ~bit);
}

enum { MQ_FADER, MQ_AMOUNT, MQ_TARGET, MQ_ROLL, MQ_UNDO, MQ_SMART, MQ_ARP, MQ_PITCH,
       MQ_MAC0 };
#define MQ_N 16u
static uint32_t mq_buf[MQ_N];
static volatile uint8_t mq_w, mq_r;
static volatile uint8_t mq_lost;

static uint32_t morph_mask(uint32_t pi)
{
#if SMK_SCREEN
    return 1u << (pi < NSHOWN ? pi : 0u);
#endif
    return morph.target == MT_BOTH ? (1u << NSHOWN) - 1u : 1u << (pi < NSHOWN ? pi : 0u);
}
static uint32_t morph_fader_of(uint32_t pi) { return pi < NSHOWN ? mph[pi].fader : 0u; }
static uint32_t morph_amount_of(uint32_t pi) { return pi < NSHOWN && mph[pi].n[0] ? mph[pi].amount : MORPH_AMOUNT_DEF; }
static uint32_t morph_seed_of(uint32_t pi, uint32_t e)
{
    const morph_part_t *mp = &mph[pi < NSHOWN ? pi : 0u];
    return mp->n[0] ? mp->seed[e & 1u][mp->top[e & 1u]] : 0u;
}
static uint32_t morph_hist_of(uint32_t pi, uint32_t e)
{
    const morph_part_t *mp = &mph[pi < NSHOWN ? pi : 0u];
    return mp->n[e & 1u] > 1u ? mp->n[e & 1u] - 1u : 0u;
}

static uint32_t morph_do(uint32_t kind, uint32_t mask, uint32_t v)
{
    uint32_t pi, r = 0, seed = 0;
    if (kind == MQ_TARGET) {
        morph_set_target(v >= 2u);
        return 0;
    }
    if (kind >= MQ_SMART) {
        morph_set_cfg(kind == MQ_SMART ? MC_WILD : kind == MQ_ARP ? MC_ARP : MC_PIT, kind == MQ_SMART ? !v : v);
        return 0;
    }
    if (kind == MQ_ROLL)
        seed = morph_new_seed();
    for (pi = 0; pi < NSHOWN; pi++) {
        if (!((mask >> pi) & 1u))
            continue;
        switch (kind) {
        case MQ_FADER:
            (void)morph_ready(pi);
            v = v > 127u ? 127u : v;
            if (v != 127u) {
                mph[pi].bstay = 0;
                mb_said = 0;
            }
            morph_prep(pi, v);
            break;
        case MQ_AMOUNT: morph_ready(pi)->aset = morph_ready(pi)->amount = (uint8_t)(v > 100u ? 100u : v); break;
        case MQ_ROLL: morph_roll_seed(pi, v & 1u, seed); break;
        default: r |= (uint32_t)morph_undo_part(pi, v); break;
        }
    }
    if (kind == MQ_ROLL) {
        morph.seed = (uint16_t)seed;
        return seed;
    }
    return r;
}

static void morph_push(uint32_t kind, uint32_t pi, uint32_t v)
{
    uint32_t w = mq_w, e = kind | pi << 8 | v << 16;
    if (w != mq_r && (kind == MQ_FADER || kind == MQ_AMOUNT || kind >= MQ_MAC0) && (mq_buf[(w - 1u) % MQ_N] & 0xFFFFu) == (kind | pi << 8)) {
        mq_buf[(w - 1u) % MQ_N] = e;
        return;
    }
    if ((uint8_t)(w - mq_r) >= MQ_N) {
        mq_lost = 1;
        return;
    }
    mq_buf[w % MQ_N] = e;
    mq_w = (uint8_t)(w + 1u);
}
static uint32_t morph_pop(uint32_t *q)
{
    uint32_t n = 0;
    MORPH_LOCK();
    while (mq_r != mq_w && n < MQ_N) {
        q[n++] = mq_buf[mq_r % MQ_N];
        mq_r = (uint8_t)(mq_r + 1u);
    }
    MORPH_UNLOCK();
    return n;
}

#define MORPH_PACK_PART (8u + 2u * P_COUNT)
#define MORPH_PACK_SIZE (4u + NSHOWN * MORPH_PACK_PART)
static uint32_t morph_pack(uint8_t *b)
{
    uint32_t pi, e;
    b[0] = 'M';
    b[1] = 1;
    b[2] = morph.target;
    b[3] = NSHOWN;
    for (pi = 0; pi < NSHOWN; pi++) {
        morph_part_t *mp = morph_ready(pi);
        uint8_t *q = b + 4u + pi * MORPH_PACK_PART;
        q[0] = mp->fader;
        q[1] = mp->amount;
        for (e = 0; e < 2u; e++) {
            q[2u + 2u * e] = (uint8_t)mp->seed[e][mp->top[e]];
            q[3u + 2u * e] = (uint8_t)(mp->seed[e][mp->top[e]] >> 8);
            memcpy(q + 8u + e * P_COUNT, morph_cur(mp, e), P_COUNT);
            q[6u + e] = mp->rdep[e][mp->top[e]];
        }
    }
    return MORPH_PACK_SIZE;
}
static int morph_unpack(const uint8_t *b, uint32_t n)
{
    uint32_t pi, e, np;
    if (n < 4u || b[0] != 'M' || b[1] != 1u)
        return 0;
    np = b[3] < NSHOWN ? b[3] : NSHOWN;
    if (n < 4u + np * MORPH_PACK_PART)
        return 0;
    for (pi = 0; pi < np; pi++) {
        morph_part_t *mp = morph_ready(pi);
        const uint8_t *q = b + 4u + pi * MORPH_PACK_PART;
        morph_rebase_part(pi);
        MORPH_LOCK();
        mp->fader = q[0] > 127u ? 127u : q[0];
        mp->amount = q[1] > 100u ? 100u : q[1];
        for (e = 0; e < 2u; e++) {
            mp->top[e] = 0;
            mp->n[e] = 1;
            mp->xv[e] = 1;
            memcpy(mp->hx[e][0], mp->base + XW_BASE, NX);
            mp->rcfg[e][0] = 0;
            mp->ramt[e][0] = mp->amount;
            mp->seed[e][0] = (uint16_t)(q[2u + 2u * e] | q[3u + 2u * e] << 8);
            mp->rdep[e][0] = q[6u + e] ? q[6u + e] : mp->seed[e][0] ? 1u : 0u;
            memcpy(mp->h[e][0], q + 8u + e * P_COUNT, P_COUNT);
            if (morph_isfm(mp) && mp->seed[e][0])
                morph_fm_roll(mp->fb, mp->fb, morph_fm_car(pi, mp->base), mp->fh[e][0], mp->amount, mp->seed[e][0], pi);
        }
        morph_build(mp);
        MORPH_UNLOCK();
    }
    return 1;
}
