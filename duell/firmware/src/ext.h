/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#ifndef DUELL_EXT_H_CONST
#define DUELL_EXT_H_CONST

#define NX 51
#define XW_BASE 128
#define XWID(k) (XW_BASE + (k))
#define EXT_P_LEN (XW_BASE + NX)
#define XV(t, k) ((t)->p[XW_BASE + (k)])
#define MX_AMT(a) ((a) > 0 ? (a) + (((a) + 32) >> 6) : (a))
#define DEP_AMT(a) MX_AMT(a)

enum {
    X_ROUTE,
    X_LINK,
    X_KTRK2,
    X_ENV2,
    X_LFO1,
    X_LFO2,
    X_SUBLVL,
    X_SUBOCT,
    X_SUBWAVE,
    X_DRIFT,
    X_CYMODE,
    X_CYRISE,
    X_CYFALL,
    X_CYCURVE,
    X_CYSYNC,
    X_ESAT,
    X_E2BLD,
    X_E2DRV,
    X_E2RES,
    X_CYCUT2,
    X_CYPAN,
    X_CYPIT,
    X_L2RES2,
    X_L2FMODE,
    X_L2BLD,
    X_LFO1LVL,
    X_LFO2LVL,
    X_STRUM,
    X_SUBCLEAN,
    X_BGUARD,
    X_UNI,
    X_NONE,
    X_OW1,
    X_OW2,
    X_OW3,
    X_OSYNC,
    X_ODRV,
    X_NCOL,
    X_NLVL,
    X_M9SRC, X_M9DST, X_M9AMT, X_M10SRC, X_M10DST, X_M10AMT, X_M11SRC, X_M11DST, X_M11AMT, X_M12SRC, X_M12DST, X_M12AMT
};
#define X_ANALOG(k) ((k) >= X_OW1 && (k) <= X_ODRV)
_Static_assert(X_CYSYNC == 14 && X_LFO2LVL == 26 && X_STRUM == 27 && X_BGUARD == 29 && X_UNI == 30 && X_M12AMT == NX - 1 && XWID(X_ROUTE) == 128 && XWID(X_UNI) == 158 && XWID(X_OW1) == 160 && XWID(X_M9SRC) == 167, "ext slots");

#define EXT_MD_CUT2   51
#define EXT_MD_RES2   52
#define EXT_MD_DRIVE  53
#define EXT_MD_BLEND  54
#define EXT_MD_SUBLVL 55
#define EXT_MS_CYCLE  15
#endif

#if defined(DUELL_EXT_TYPES_DONE) && !defined(DUELL_EXT_H_HOOKS)
#define DUELL_EXT_H_HOOKS

_Static_assert(P_TWTYPE == 43 && P_CUT2 == 106 && P_RES2 == 25 && P_DRV2 == 26 && P_BLEND == 101, "ext.h: the five TWIN ids");
int32_t cycle_value(track_t *t, voice_t *v);
int twin_on(const track_t *t);
void twin_link_set(track_t *t, int on);
void twin_type_set(track_t *t, int type);
int32_t twin_graph_db(const track_t *t, int which, uint32_t hz);
int chain_sub(track_t *t, voice_t *v, int32_t *tmp, uint32_t n, const vmod_t *m, int32_t *cl);
void chain_f2_pre(track_t *t, voice_t *v, int32_t *tmp, int32_t *dry, uint32_t n, const int16_t *p);
void chain_f2(track_t *t, voice_t *v, int32_t *tmp, int32_t *dry, uint32_t n, const vmod_t *m, int32_t uc);
#endif
