/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */
#pragma once
#include <stdint.h>

#ifndef TC_FN
#define TC_FN
#endif
#ifndef TC_BSS
#define TC_BSS
#endif
#ifndef TC_MB_ATTR
#define TC_MB_ATTR __attribute__((aligned(64)))
#endif
#ifndef TC_C1_INLINE
#define TC_C1_INLINE static inline
#endif
#ifndef TC_TICKS_PER_US
#define TC_TICKS_PER_US 24u
#endif

#ifndef TC_MEAS
#if defined(DUELL_BENCH) && DUELL_BENCH
#define TC_MEAS 1
#else
#define TC_MEAS 0
#endif
#endif

#define TC_MAGIC 0x5EA1C0DEu
#define TC_CHECK(job, arg) ((uint32_t)(job) * 0x9E3779B1u ^ (uint32_t)(arg) * 0x85EBCA6Bu ^ TC_MAGIC)
#define TC_IDLE_BEAT 4096u
#define TC_HANG_MS 100u
#define TC_PARK_US 20000u
#define TC_REREAD 2u
#define TC_PAT_N 16u
#define TC_PAT(i) ((uint32_t)(i) * 0x9E3779B1u ^ 0x5A17C3E1u)

typedef struct {
    uint32_t job, arg, chk, take;
    uint32_t c0v;
    uint32_t deal, dealchk;
    uint32_t pad0[9];
    uint32_t alive, claim, yld, done;
    uint32_t beat, bad, bad_job, misread;
    uint32_t reread;
    uint32_t gdone;
    uint32_t tend;
    uint32_t trdy;
#if TC_MEAS
    uint32_t t_seen, t_end, mj;
    uint32_t c1v;
#else
    uint32_t c1v;
    uint32_t pad1[3];
#endif
} tc_mb_t;
_Static_assert(sizeof(tc_mb_t) == 128, "twocore.h: two 64-byte lines");
static tc_mb_t tc_mb TC_MB_ATTR;
static uint32_t tc_pat[TC_PAT_N] TC_BSS;

#include "twocore_reasons.h"

#ifndef TC_JOB_RUN
#define TC_JOB_RUN tc_job_run
static void tc_job_run(uint32_t arg, uint32_t j);
#endif

typedef struct {
    uint32_t last;
    uint32_t polls, beat, bad, mis, rr, k;
} tc_c1_t;

static inline void tc_c1_init(tc_c1_t *c)
{
    c->last = TC_LD(&tc_mb.job);
    c->polls = c->beat = c->bad = c->mis = c->rr = c->k = 0;
}

TC_C1_INLINE void tc_c1_step(tc_c1_t *c)
{
    uint32_t j = TC_LD(&tc_mb.job), arg, chk, r, i;
#if TC_MEAS
    uint32_t ts, te;
#endif
    if (j == c->last) {
        if (!(++c->polls & (TC_IDLE_BEAT - 1u))) {
            c->beat++;
            TC_ST(&tc_mb.beat, c->beat);
        }
        return;
    }
#if TC_MEAS
    ts = TC_TICKS();
#endif
    for (r = 0;; r++) {
        TC_SYNC();
        arg = TC_LD(&tc_mb.arg);
        chk = TC_LD(&tc_mb.chk);
        if (j == c->last + 1u && chk == TC_CHECK(j, arg))
            break;
        if (r >= TC_REREAD) {
            c->last = j;
            TC_ST(&tc_mb.bad_job, j);
            TC_SYNC();
            c->bad++;
            TC_ST(&tc_mb.bad, c->bad);
            TC_SYNC();
            return;
        }
        j = TC_LD(&tc_mb.job);
    }
    if (r) {
        c->rr++;
        TC_ST(&tc_mb.reread, c->rr);
    }
    c->last = j;
    if (TC_LD(&tc_mb.take) == j) {
        TC_ST(&tc_mb.yld, j);
        TC_SYNC();
        return;
    }
    TC_ST(&tc_mb.claim, j);
    TC_SYNC();
    TC_JOB_RUN(arg, j);
    TC_ST(&tc_mb.tend, TC_TICKS());
#if TC_MEAS
    te = TC_TICKS();
    TC_ST(&tc_mb.t_seen, ts);
    TC_ST(&tc_mb.t_end, te);
    TC_ST(&tc_mb.mj, j);
#endif
    TC_SYNC();
    TC_ST(&tc_mb.done, j);
    c->beat++;
    TC_ST(&tc_mb.beat, c->beat);
    for (i = 0; i < 16u; i++, c->k++)
        if (TC_LD(&tc_pat[c->k & (TC_PAT_N - 1u)]) != TC_PAT(c->k & (TC_PAT_N - 1u)))
            c->mis++;
    if (c->mis)
        TC_ST(&tc_mb.misread, c->mis);
    TC_SYNC();
}

enum { TCA_NONE, TCA_CLAIMED, TCA_DONE, TCA_YIELD, TCA_REFUSED, TCA_BAD };
typedef struct { uint32_t magic, state, last; } tc_nv_t;
#ifndef TC_NV_HAL
static tc_nv_t tc_nv;
#endif
#define TCNV_MAGIC 0x54434E56u
#define TCNV_ARMED 0xA4ED17C2u
#define TCNV_RAN 0x2B17E5C2u
typedef struct {
    uint8_t up;
    uint8_t failed;
    volatile uint8_t park;
    uint8_t strike;
    uint32_t job;
    uint32_t beat, beat_t;
    uint32_t parks;
    uint32_t supply;
    uint32_t start_us;
    uint8_t armed;
    uint8_t boot_last;
} tc_t;

#define TC_STK_FILL 0xC1C1C1C1u
static inline void tc_stack_fill(uint32_t *lo, uint32_t words)
{
    uint32_t i;
    for (i = 0; i < words; i++)
        lo[i] = TC_STK_FILL;
}
static inline uint32_t tc_stack_peak(const uint32_t *lo, uint32_t words)
{
    uint32_t i = 0;
    while (i < words && lo[i] == TC_STK_FILL)
        i++;
    return (words - i) * 4u;
}
