/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#include <stdint.h>
#include "ext.h"

#define NVOICE 16
#define NVOICE_PLAY NVOICE
#define NVOICE_UNISON 5
#define NVOICE_COMB 8
#ifndef NPART
#define NPART 2
#endif
#ifndef NSHOWN
#define NSHOWN 2
#endif
_Static_assert(NSHOWN <= NPART, "core.h: NSHOWN parts are shown, NPART parts exist");
#define NTRK NPART
#define NSTEP 64
#define PV_LEN 32
#ifndef DUELL_TEST_MODE
#define DUELL_TEST_MODE 0
#endif
#ifndef DUELL_BENCH
#define DUELL_BENCH 0
#endif
#if defined(DUELL_CORE1_PROBE) && DUELL_CORE1_PROBE
#error "DUELL_CORE1_PROBE (BENCH-B's synthetic core 1 rows) is not in this line: two-core stage 1 brings core 1 (twocore.c)"
#endif
#define HALF_FRAMES 128
#define NENGINES 15
#define ENGI_ANALOG 0u
#define ENGI_WAVE 14u
#define ENGI_TRIO 6u
#define ENGI_RETIRED(e) ((e) == 1u || (e) == 4u || (e) == ENGI_TRIO || (e) == 8u || (e) == 10u || (e) == 13u)
#define NENG_RETIRED 6
#define NENG_SHOWN (NENGINES - NENG_RETIRED)
#define UP_SLOTS 128u
#define NELEM(a) (sizeof(a) / sizeof((a)[0]))
static inline int32_t vel_env_q8(int32_t vfe, uint32_t vel)
{
    int32_t f = 256 + (vfe * ((int32_t)vel - 100)) / 25;
    return f < 0 ? 0 : f;
}
static inline int32_t accent_dir_mode(int32_t mode) { return 127 - 2 * (mode < 0 ? 0 : mode > 127 ? 127 : mode); }
static inline int32_t accent_dir_type(uint32_t ty) { return (ty == 1u || ty == 5u) ? 127 : ty == 3u ? -127 : 0; }
static inline int32_t accent_dir(int32_t lift, int32_t dir) { return (lift * dir) / 127; }

enum {
    F_INT, F_PCT, F_BIPCT, F_TIME, F_LFOHZ, F_CUTOFF, F_DB, F_SEMI, F_ENUM, F_BPM, F_NOTE,
    F_ONOFF, F_OCT, F_STEPS,
    F_EQDB, F_EQLO, F_EQMID, F_EQHI, F_EQQ,
    F_DKCH, F_DKNOTE, F_DKRLS, F_DKHLD,
    F_FILT,
    F_FMODE,
    F_LOCUT,
    F_BMONO,
    F_KTRK,
    F_CTHR,
    F_CRAT,
    F_CATK,
    F_CREL,
    F_TUNEHZ,
    F_DSEMI,
    F_N99,
    F_PAN,
    F_OFFTIME, F_FADE, F_GLTIME, F_GLRATE, F_DLYFB, F_PHFB, F_FLFB, F_CHFB, F_CHANCE, F_SATDB, F_DRVDB, F_TSATDB, F_ADRVDB, F_WDRVDB, F_TWDRVDB, F_WSYNC, F_SYNCST,
    F_PW, F_LPW, F_LPWS, F_CRHZ, F_CRHZ2, F_DCYMS, F_SWEEP, F_VIBCT, F_TONEHZ, F_DAMP_ROOM, F_DAMP_SPR, F_DAMP_HALL, F_DAMP_PLATE, F_COLOR, F_RS_ROOM, F_RS_SPR,
    F_RS_HALL, F_RS_PLATE, F_SHIMCT, F_CHOBUS, F_CHOINS, F_FLSW, F_PHSW, F_DMDEP, F_WOW, F_WARP, F_DUST, F_DKTHR, F_DKDEP, F_ENVPIT, F_ENVCUT, F_COMBST, F_AMPDB,
    F_PHASE, F_FM6ML, F_FM6DT, F_PDROP, F_NDENS, F_NDRFT, F_SUBDB, F_UDET, F_MXAMP, F_MXLVL, F_MXE2
};

typedef struct {
    const char *label;
    uint8_t fmt;
    int16_t min, max, def;
    const char *const *names;
    const char *unit;
} param_desc_t;

enum {
    P_LEVEL,
    P_ATK, P_DEC, P_SUS, P_REL,
    P_ED_FLT, P_ED_PIT, P_ED_SHP, P_EQLG,
    P_LRATE, P_LWAVE, P_LPHASE, P_LFADE,
    P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LD_AMP,
    P_AMODE, P_ARATE, P_AOCT, P_AGATE,
    P_ASWING, P_APROB, P_AHOLD, P_AORDER,
    P_RES2, P_DRV2, P_KTRK, P_TRANS,
    P_SLEN, P_SDIV, P_SSWING, P_SGATE,
    P_DIST, P_CHOR, P_DLY, P_REV,
    P_VOICE, P_GLIDE, P_PAN, P_MUTE,
    P_GLMODE, P_PRIO, P_TWTYPE, P_DETUNE,
    P_FREEA, P_FREEB, P_FREEC, P_FREED,
    P_M1SRC, P_M1DST, P_M1AMT,
    P_M2SRC, P_M2DST, P_M2AMT,
    P_M3SRC, P_M3DST, P_M3AMT,
    P_M4SRC, P_M4DST, P_M4AMT,
    P_M5SRC, P_M5DST, P_M5AMT,
    P_M6SRC, P_M6DST, P_M6AMT,
    P_M7SRC, P_M7DST, P_M7AMT,
    P_M8SRC, P_M8DST, P_M8AMT,
    P_E2ATK, P_E2DEC, P_E2SUS, P_E2REL,
    P_L2RATE, P_L2WAVE, P_L2PHASE, P_L2FADE,
    P_CHRD, P_VOIC,
    P_L2SYNC, P_L2TRIG, P_L2POL,
    P_ATGT,
    P_EQLF, P_EQMG, P_EQMF, P_EQMQ,
    P_LSYNC, P_LTRIG, P_LPOL,
    P_SQNT,
    P_SPRD,
    P_ITYPE, P_IA, P_IB, P_IC, P_IMIX,
    P_BLEND,
    P_ESYNC,
    P_EQHG, P_EQHF,
    P_DKCRV, P_CUT2, P_DKDEP, P_DKATK,
    P_TRIM,
    P_DKRLS,
    P_DKSRC, P_DKRATE, P_DKTHR,
    P_E2FLT, P_E2SHP,
    P_L2PIT, P_L2FLT, P_L2SHP,
    P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7,
    P_COUNT
};

#define P_DKNOTE P_COUNT
#define TUNE_MIN 4153
#define TUNE_MAX 4662
#define TUNE_DEF 4400
enum {
    G_BPM, G_SWING, G_CLOCK, G_TUNE,
    G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX,
    G_RSIZE, G_RDAMP, G_CRATE, G_CDEPTH,
    G_MIDI, G_SYNC, G_ROUTE, G_INFO,
    G_SLOT, G_NAME, G_LOAD, G_SAVE,
    G_ENGSEL, G_RLOCUT,
    G_CLRSEQ, G_INITSND,
    G_RTYPE,
    G_PINGSPREAD,
    G_FREE26,
    G_COUNT
};
#define G_BM G_COUNT
#define BM_N 11u
#define BM_DEF 8
static const uint16_t BM_HZ[BM_N] = {40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400};
#define SC_CH_DEF 9u
#define SC_NOTE_DEF 36u
#define G_CT (G_COUNT + 1)
#define G_CR (G_COUNT + 2)
#define G_CA (G_COUNT + 3)
#define G_CL (G_COUNT + 4)
#define CMP_ATK_N 121u
#define CMP_REL_N 81u
#define CMP_THR_N 41u
#define CMP_THR_DEF 23
#define CMP_ATK_DEF 80
#define CMP_REL_DEF 40
static const uint16_t CMP_T40[40] = {
    6554, 6942, 7353, 7789, 8250, 8739, 9257, 9806, 10387, 11002, 11654, 12345, 13076, 13851, 14672, 15541, 16462, 17437, 18471, 19565,
    20724, 21952, 23253, 24631, 26090, 27636, 29274, 31008, 32846, 34792, 36854, 39037, 41350, 43801, 46396, 49145, 52057, 55142, 58409, 61870};
static inline uint32_t cmp_t40(uint32_t base, uint32_t i)
{
    uint32_t dec = i / 40u, j = i % 40u, v = CMP_T40[j];
    while (dec--)
        v *= 10u;
    return (uint32_t)(((uint64_t)base * v * 10u + 32768u) >> 16);
}
#define CMP_ATK_US(i) cmp_t40(100u, (i))
#define CMP_REL_MS(i) cmp_t40(20u, (i))
static uint32_t cmp_set;
#define G_WD (G_COUNT + 5)
#define G_CHS (G_COUNT + 6)
#define G_AW (G_COUNT + 7)
#define WD_DEF 100
#define AW_DEF 17
#define G_SHPITCH G_FREE26
#define G_SHMOD G_NAME
enum { SHP_UP, SHP_DOWN, SHP_N };
#define G_DMDEP G_SYNC
#define G_DMRATE G_MIDI
#define G_DMODE G_INFO
enum { DMD_DIGITAL, DMD_PING, DMD_RAND, DMD_OCTUP, DMD_N };
#define DMD_CHANCE_DEF 40

#define EQ_HZ_LOW 120u
#define EQ_HZ_MID 1000u
#define EQ_HZ_HIGH 8000u
static uint32_t duck_rls_ms(int32_t v)
{
    static const uint16_t T10[10] = {1000, 1072, 1149, 1231, 1320, 1414, 1516, 1625, 1741, 1866};
    uint32_t u = (uint32_t)(v < 0 ? 0 : v > 67 ? 67 : v);
    return (20u * T10[u % 10u] << (u / 10u)) / 1000u;
}
static uint32_t eq_hz_q8(uint32_t band, int32_t r)
{
    static const uint16_t SEMI[12] = {32768, 34716, 36781, 38968, 41285, 43740, 46341, 49096, 52016, 55109, 58386, 61858};
    int32_t o = r >= 0 ? r / 12 : -((11 - r) / 12), j;
    uint32_t base = band == 0u ? EQ_HZ_LOW : band == 1u ? EQ_HZ_MID : EQ_HZ_HIGH, f;
    j = r - o * 12;
    f = (base * SEMI[j]) >> 7;
    return o >= 0 ? f << o : f >> -o;
}

#define PL_ED_FX 8u
#define PL_FM1_ATK 61u
#define PL_FM4_LEVEL 80u
#define PL_LN0 83u
#define PL_LN7 90u

#define UF_STEPS 82
#define UF_HP 127
#define UF_KT(k, pc) ((((k) * ((pc) - 60 * 16)) * 785) >> 12)
#define TW_OFF_MAX 36
#define TW_OFF_Q8(st) ((st) < 0 ? -(((-(st)) * 49496 + 128) >> 8) : (((st) * 49496 + 128) >> 8))
#define TW_OFF_STEPS(st) (((st) * 3093 + ((st) < 0 ? -2048 : 2048)) / 4096)
#define TW_STEPS_OFF(d) (((d) * 5423 + ((d) < 0 ? -2048 : 2048)) / 4096)

#define ENGI_PHYS 9u

enum { V_POLY, V_MONO, V_LEGATO, V_UNI_OLD };
enum { UNI_OFF, UNI_2X, UNI_3X, UNI_5X, UNI_4X };
#define UNI_STACKED(p) ((p)[XW_BASE + X_UNI] >= UNI_5X && (p)[P_VOICE] != V_POLY)
#define UNI_STACK(p) (UNI_STACKED(p) ? 8u - (uint32_t)(p)[XW_BASE + X_UNI] : 0u)
typedef struct {
    uint8_t note, vel, gate, active;
    uint8_t stage;
    uint8_t side;
    uint8_t stage2;
    uint8_t chn;
    int32_t env;
    int32_t env_out;
    int32_t env2;
    int32_t pitch16, pitch_cur;
    int32_t gstep;
    int32_t fine;
    uint32_t ph[3];
    int32_t s[8];
    int32_t uf[4];
    int16_t ufw[3];
    uint8_t uft;
    int32_t apitch;
    int32_t again;
    uint32_t age;
    uint16_t xg;
    uint8_t mvel;
    int16_t mrnd;
    uint16_t gfrac;
    int32_t lastc, lastd, offc;
    uint8_t offn, offp;
    uint16_t msl;
} voice_t;
_Static_assert(sizeof(voice_t) == 140u, "voice_t: 140 bytes (the voice-share RAM figures count 140 B a slot)");
_Static_assert(NVOICE >= NVOICE_UNISON && NVOICE >= NVOICE_COMB, "core.h: UNISON's stack and COMB's lines fit the slots");
enum { VCH_OFF, VCH_NEW, VCH_RUN, VCH_FRESH };

typedef struct {
    uint32_t ph;
    int32_t val;
    int32_t fade;
    uint32_t rnd;
    int16_t prev;
} lfo_t;

enum { MX_LWAVE, MX_L2WAVE, MX_FTYPE, MX_SLOPE, MX_E0, MX_OW1 = MX_E0 + 8, MX_N = MX_OW1 + 3 };
typedef struct {
    uint8_t on;
    uint8_t b[MX_N];
    uint16_t w[MX_N];
} mxf_t;
typedef struct {
    uint32_t inc;
    int32_t pitch16;
    int32_t amp0, amp1;
    int32_t cutoff;
    int32_t shape;
    int32_t envq15;
    int32_t fine;
    uint32_t amask;
    int32_t adelta;
    int32_t again;
    int32_t acc1;
    int32_t ucn;
    int32_t ucut;
    int16_t k[4];
    const int16_t *p;
} vmod_t;

enum { DM_SPLIT, DM_STEREO, DM_LAYER, DM_N };
static volatile uint8_t duell_mode_req = DM_STEREO;
static uint8_t duell_mode = DM_STEREO;
#define duell_stereo (duell_mode != DM_SPLIT)
static volatile uint8_t mix_xf, mix_split;

typedef struct {
    const char *name;
    int8_t e[8];
    uint8_t env[4];
    int8_t fenv;
    uint8_t mono;
    uint8_t fx[4];
    uint8_t pat;
} preset_t;
#define FX(d, c, dl, r) .fx = {(d) + 1, (c) + 1, (dl) + 1, (r) + 1}
#define PAT(n) .pat = (n)

struct track;
typedef struct {
    const char *name;
    const char *page_title[2];
    param_desc_t edit[8];
    const preset_t *presets;
    uint8_t npresets;
    uint8_t knob[4];
    uint8_t poly;
    uint8_t sampled;
    uint8_t keep;
    void (*note_on)(struct track *t, voice_t *v);
    void (*render)(struct track *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m);
    int32_t (*amp)(struct track *t, voice_t *v, int32_t adsr);
    const param_desc_t *(*desc)(const struct track *t, uint32_t k);
    void (*block)(struct track *t);
    uint8_t ownenv;
    int (*done)(struct track *t, voice_t *v);
    uint16_t mem;
    const uint8_t *uiord;
    uint8_t atgt;
    uint8_t ufilt;
} engine_t;
#define PE_N 13u
#define PE_ID(i) ((i) < 8u ? P_E0 + (i) : XW_BASE + X_OW1 + (i) - 8u)
enum { ATG_NONE, ATG_ANALOG, ATG_FM6, ATG_KINDS };

enum { ST_NOTE, ST_TIE, ST_REST };
#define SF_ACCENT 1u
#define SF_SLIDE 2u
#define SF_RATCH_SH 3u
#define SF_RATCH (3u << SF_RATCH_SH)
typedef struct {
    uint8_t note[4];
    uint8_t n;
    uint8_t time;
    uint8_t flags;
    uint8_t vel;
    uint8_t probability;
} step_t;
static uint32_t step_chance(const step_t *s) { return !s->probability ? 100u : s->probability <= 100u ? s->probability : 0u; }
static void step_set_chance(step_t *s, uint32_t chance) { s->probability = (uint8_t)(chance >= 100u ? 0u : chance ? chance : 101u); }
static uint32_t step_ratchet(const step_t *s) { return ((s->flags & SF_RATCH) >> SF_RATCH_SH) + 1u; }
static void step_set_ratchet(step_t *s, uint32_t hits)
{
    s->flags = (uint8_t)((s->flags & ~SF_RATCH) | ((hits < 1u ? 0u : hits > 4u ? 3u : hits - 1u) << SF_RATCH_SH));
}
#define NUDGE_DIV 16
#define SF_NUDGE (4u | 0xE0u)
static int32_t step_nudge(const step_t *s)
{
    uint32_t u = (uint32_t)(s->flags >> 5) | (uint32_t)(s->flags & 4u) << 1;
    return (int32_t)(u ^ 8u) - 8;
}
static void step_set_nudge(step_t *s, int32_t v)
{
    uint32_t u = (uint32_t)(v < -8 ? -8 : v > 7 ? 7 : v) & 15u;
    s->flags = (uint8_t)((s->flags & ~SF_NUDGE) | (u & 7u) << 5 | (u >> 1 & 4u));
}
#define MOTION_MAX 128u
#define MOTION_LOCK 0x80u
#define MOTION_ESC 127u
#define MOTION_ID(e) ((uint32_t)(e)->param & 0x7Fu)
#define MOTION_XFLAG 0x80u
#define MOTION_TRK(e) ((uint32_t)((e)->place >> 6) & 1u)
#define MOTION_STEP(e) ((uint32_t)(e)->place & 63u)
#define MOTION_TID(e) (((uint32_t)(e)->param & 0x7Fu) | ((uint32_t)(e)->place & MOTION_XFLAG))
#define MOTION_PLACE(k, step, tid) ((uint8_t)(((k) << 6) | (step) | ((tid) >= 128u ? MOTION_XFLAG : 0u)))
#define MOTION_PARAM(tid, kind) ((uint8_t)(((tid) & 0x7Fu) | (kind)))
#define MOTION_VBASE 192u
typedef struct { uint8_t place, param; int8_t value; } motion_event_t;
typedef struct { uint8_t count, on, rsv[2]; motion_event_t event[MOTION_MAX]; } motion_store_t;
_Static_assert(sizeof(motion_store_t) == 388u, "motion disk layout (FUN10)");
#include "ins_bits.h"
#define PS_SLOTS 32u
#define MU_SLOTS 16u

#define NMSLOT 12u
#define MOD_NK 32u
typedef struct {
    uint8_t on;
    uint8_t e2;
    uint8_t l2;
    uint8_t byp;
    int32_t lfo2;
    int32_t ldep2;
    uint8_t amp;
    uint8_t nv, nk;
    int8_t vfe;
    int32_t pit, cut, shp, gain;
    int32_t ldep;
    uint8_t vsrc[NMSLOT], vdst[NMSLOT];
    int8_t vamt[NMSLOT];
    uint8_t kid[MOD_NK];
    int16_t keep[MOD_NK];
} mod_win_t;

typedef struct track {
    int16_t p[EXT_P_LEN];
    uint8_t engine, preset;
    uint8_t eng_req;
    uint8_t user;
    voice_t v[NVOICE];
    union {
        struct {
            uint32_t lfo_ph;
            int32_t lfo_val;
            int32_t lfo_fade;
            uint32_t lfo_rnd;
            int16_t lfo_prev;
        };
        lfo_t lfo1;
    };
    lfo_t lfo2;
    uint8_t held[16];
    uint8_t nheld;
    uint8_t arp_phys;
    uint8_t arp_ph;
    uint8_t arp_rs;
    uint32_t arp_pos;
    uint32_t arp_idx;
    uint8_t arp_note;
    uint8_t arp_walk;
    uint8_t arp_ch[3];
    uint8_t atg_note;
    uint8_t atg_vel;
    uint8_t atg_lat;
    uint32_t arp_off;
    step_t step[NSTEP];
    uint32_t seq_pos;
    uint16_t seq_idx;
    uint8_t seq_notes[4];
    uint8_t seq_n;
    uint8_t seq_hold;
    uint8_t slide_glide;
    uint8_t rat_left;
    uint32_t seq_off;
    uint8_t seq_active;
    uint8_t rskip_idx;
    uint8_t rskip_n, rskip[4];
    uint32_t nd_late;
    uint32_t nd_early;
    uint8_t nd_fired;
    uint8_t rh_n, rh_note[4];
    uint8_t rh_start;
    uint8_t rh_ties;
    uint8_t rh_last;
    step_t rh_bak;
    uint8_t mono_stack[8];
    uint8_t nmono;
    uint8_t mono_note;
    uint8_t rr;
    int32_t peak;
    int32_t dist_hp, dist_lp1, dist_lp2;
    uint8_t tail;
    uint8_t ins_run;
    uint8_t mf;
    int16_t armp, aholdp;
    uint8_t xf_on, xf;
    int16_t pe_old[PE_N];
    uint8_t xp_n, xp_note[4], xp_vel[4];
    uint8_t mw, at;
    uint8_t ex_off;
    uint8_t m_vel, m_key, m_vi;
    uint8_t sp_alt;
    int16_t m_rnd;
    int32_t m_env;
    int32_t m_env2;
    uint16_t lay_xg;
    mod_win_t mdw;
    mxf_t mxw;
    uint8_t mwon, mwpi, mgon, mdk, eqlv;
    uint32_t esk[3], esk2[3];
    uint32_t rngs;
    int32_t m_cycle, f2add;
    uint16_t f2m, cym;
    uint8_t cy;
    uint8_t vrm;
    uint8_t rsv_sz[4];
} track_t;
_Static_assert(P_EQLG == PL_ED_FX && P_M5SRC == PL_FM1_ATK && P_E2ATK == P_M8AMT + 1 && P_L2FADE == PL_FM4_LEVEL &&
               P_L2SYNC == PL_LN0 && P_EQMQ == PL_LN7 && P_EQMQ + 1 == P_LSYNC && P_ESYNC + 3 == P_DKCRV && P_DKRLS + 1 == P_DKSRC && P_DKTHR + 1 == P_E2FLT && P_L2SHP + 1 == P_E0 && P_E0 == 119 && P_COUNT == 127,
               "DUELL: the retired ids (PL_*) and the layout");
_Static_assert(P_LWAVE == P_LRATE + 1 && P_LFADE == P_LRATE + 3 && P_LPOL == P_LSYNC + 2 && P_L2WAVE == P_L2RATE + 1 &&
               P_L2FADE == P_L2RATE + 3 && P_L2POL == P_L2SYNC + 2, "LFO ids in a row");
_Static_assert(sizeof(track_t) % 16u == 0, "track_t: a multiple of 16 bytes (a cheap trk[] index on the target)");
_Static_assert(P_COUNT < XW_BASE && EXT_P_LEN == 179, "ext.h: the grown p[] (P_COUNT 127, a gap at 127, NX slots)");
_Static_assert(P_COUNT <= MOTION_ESC && XW_BASE == MOTION_ESC + 1u, "no real parameter id is 127 (MOTION_ESC, the reserved extension escape); the slots' wide ids start at 128");
#define DUELL_EXT_TYPES_DONE
#include "ext.h"
#include "up_xb.h"

typedef struct {
    int16_t g[G_COUNT];
    uint8_t playing, seq_mode;
    uint8_t grid;
    uint8_t rec;
    uint8_t sel;
    int8_t octave;
    uint32_t tick;
    uint32_t cpu_q8;
    uint32_t master_q12;
    int32_t batt_raw;
    int16_t bm;
    int16_t cp[4];
    int16_t ms[2];
    int16_t chs;
} song_t;

#define TRK_IX(t) ((uint32_t)((t) != trk))
#define VOX_IX(t, v) ((uint32_t)((const uint8_t *)(v) - (const uint8_t *)(t)->v) * (65536u / (uint32_t)sizeof(voice_t) + 1u) >> 16)
_Static_assert(NTRK == 2, "core.h TRK_IX: a comparison, for two parts");
static track_t trk[NTRK];
#define HOTG_BSS __attribute__((section(".bss.hotg")))
#if SMK_SCREEN && !defined(__APPLE__)
#define SMK_POOL __attribute__((section(".pool")))
#else
#define SMK_POOL
#endif
#define SCRATCH_BSS __attribute__((section(".bss.scr")))
#define PT_CAP 3584u
static uint8_t wire_raw[3840] __attribute__((aligned(4), section(".pool"), unused));
static uint8_t proj_wire_gen __attribute__((unused));
#define pt_work wire_raw
_Static_assert(PT_CAP <= sizeof wire_raw, "the patch store's chunk fits the work buffer");
static uint8_t st_buf[4096u - 256u] __attribute__((aligned(4), section(".pool"), unused));
static song_t song HOTG_BSS;
#define CLK_AUTO 3
static uint32_t clock_src(void);
#define CPU_BUDGET_US (HALF_FRAMES * 1000000u / FS)
static volatile uint32_t cpu_sum, cpu_n, cpu_pk, cpu_miss;
#ifndef DUELL_LOADREAD
#define DUELL_LOADREAD 0
#endif
#if DUELL_LOADREAD
static volatile uint8_t lr_open;
static volatile uint32_t lr_under, lr_marg = 0x7FFFFFFFu;
#define LR_OPEN lr_open
#else
#define LR_OPEN 0
#endif
#if DUELL_BENCH
#define C0_STK_FILL 0xC0C0C0C0u
static void c0_stack_bounds(uint32_t **b);
#endif
#if DUELL_BENCH
static void bench_open(void);
static void bench_draw(void);
static int bench_input(uint32_t pressed, uint32_t notes);
static uint8_t bench_bopen __attribute__((section(".bench_bss")));
static uint32_t bench_mono_seed __attribute__((section(".bench_data"))) = 0x1234567u;
static void bench_con(const char *args);
static void bench_half(void);
static volatile uint8_t bench_tl_on __attribute__((section(".bench_bss")));
static void bench_late(uint32_t us);
static volatile uint32_t bench_bt[8] __attribute__((section(".bench_bss")));
static volatile uint32_t bench_noff __attribute__((section(".bench_bss")));
static volatile uint32_t bench_noff_ms __attribute__((section(".bench_bss")));
static volatile uint32_t bench_nf __attribute__((section(".bench_bss")));
static volatile uint32_t bench_t0d __attribute__((section(".bench_bss"))), bench_t0p __attribute__((section(".bench_bss")));
static volatile uint32_t bench_skips __attribute__((section(".bench_bss"))), bench_skips_duck __attribute__((section(".bench_bss"))), bench_skip_us __attribute__((section(".bench_bss")));    
static volatile uint32_t bench_nfp __attribute__((section(".bench_bss")));
#endif
#ifndef NLIVE
#define NLIVE NPART
#endif
#define TRK_HIDDEN(t) ((void)(t), 0)
#define PART_OF(t) (TRK_IX(t))

typedef struct {
    int32_t buf[CTL];
    int32_t dry[CTL], dryd[CTL];
    int32_t sbuf[CTL];
    uint8_t spread_on;
} part_scr_t;
static part_scr_t pscr[NLIVE];
#if defined(DUELL_TWOCORE) && DUELL_TWOCORE
static int32_t rev_scr[CTL];
#define REV_SCR rev_scr
#else
#define REV_SCR pscr[0].buf
#endif
typedef struct {
    int32_t buf[CTL];
    int32_t sbuf[CTL];
} part_scr_c1_t;
static part_scr_c1_t pscr_c1 __attribute__((unused));
_Static_assert(sizeof(vmod_t) == (sizeof(void *) == 4u ? 68 : 72), "core.h: vmod_t is 16 words and a pointer; vr_m (VOICE SHARE B2) and the RAM plan count 68 B a voice");
#ifndef TC_CTX_SECT
#define TC_CTX_SECT
#endif
#define VR_RECS 24
static vmod_t vr_m[VR_RECS] TC_CTX_SECT;
#define MXF(t) ((t)->mxw)
#define MODW(t) ((t)->mdw)
#define TSEL (&trk[song.sel])

#define MODS_ARP 1u
#define MODS_SEQ 2u
#define MODS_SENDS 4u
#define MODS_PFX 8u
#define MODS_ALL 15u
static volatile uint8_t mods_off;
#define BY_MULTI (1u << 0)
#define BY_TWIN  (1u << 1)
#define BY_LFO1  (1u << 2)
#define BY_LFO2  (1u << 3)
#define BY_ENV2  (1u << 4)
#define BY_CYC   (1u << 5)
#define BY_SAT   (1u << 6)
#define BY_INS   (1u << 7)
#define BY_EQ    (1u << 8)
#define BY_DUCK  (1u << 9)
#define BY_SEND  (1u << 10)
#define BY_ALL   0x7FFu
#define BYS_CHO  1u
#define BYS_DLY  2u
#define BYS_REV  4u
#define BYS_MST  8u
#define BYS_CMP  16u
#define BYS_ALL  31u
static volatile uint16_t byp_m[2];
static volatile uint8_t byp_sh;
#define BYP(t, bit) ((MODW(t).byp & (bit)) != 0u)
#define E2Q(t, v) (BYP(t, BY_ENV2) ? 0 : (v)->env2 >> 9)
#define MODK_ARP 1u
#define MODK_SEQ 2u
static volatile uint8_t mods_keep;
static volatile uint8_t chords_off;
static volatile uint8_t ext_ss_off;
static inline int32_t chrd_mode(const track_t *t) { return chords_off ? 0 : t->p[P_CHRD]; }
#define AM_SEQ_ID 15
static inline int32_t arp_mode(const track_t *t)
{
    int32_t m = t->p[P_AMODE];
    return !m || (mods_off & MODS_ARP) || (m == AM_SEQ_ID && (mods_off & MODS_SEQ)) ? 0 : m;
}
static inline int32_t arp_hold(const track_t *t)
{
    int32_t h = t->p[P_AHOLD];
    return h == 1 && t->p[P_AMODE] && !arp_mode(t) ? 0 : h;
}

enum { OS_SNAP, OS_PLAY, OS_N };
static volatile int16_t scale_g, root_g;
static volatile uint8_t scale_gen;
static volatile uint8_t offscale_g;
static int32_t scale_of(const track_t *t) { (void)t; return scale_g; }
static int32_t root_of(const track_t *t) { (void)t; return root_g; }

#define SWING_MAX 100
static inline int32_t track_swing(const track_t *t)
{
    int32_t sw = t->p[P_SSWING] + song.g[G_SWING];
    return sw < 0 ? 0 : sw > SWING_MAX ? SWING_MAX : sw;
}
static inline uint32_t swing_step_len(const track_t *t, uint32_t base, uint32_t idx)
{
    int32_t sw = track_swing(t) * (int32_t)base / 250;
    return base + (uint32_t)((idx & 1u) ? -sw : sw);
}

#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
static volatile uint32_t fm1_ms;
#define BOOTGUARD_MAGIC 0x42475244u
struct { uint32_t magic, failed, pending; } bootguard __attribute__((section(".noinit")));
