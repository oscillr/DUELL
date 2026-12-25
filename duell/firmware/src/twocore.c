/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */

#include "twocore.h"

static tc_t tc TC_BSS;

static TC_FN uint32_t tc_post(uint32_t arg)
{
    uint32_t j = tc.job + 1u;
    TC_ST(&tc_mb.arg, arg);
    TC_ST(&tc_mb.chk, TC_CHECK(j, arg));
    TC_SYNC();
    TC_ST(&tc_mb.job, j);
    TC_SYNC();
    tc.job = j;
    return j;
}
static TC_FN void tc_take(uint32_t j)
{
    TC_ST(&tc_mb.take, j);
    TC_SYNC();
}
static TC_FN uint32_t tc_answer(uint32_t j)
{
    uint32_t d, y, c, b;
    TC_SYNC();
    d = TC_LD(&tc_mb.done);
    y = TC_LD(&tc_mb.yld);
    c = TC_LD(&tc_mb.claim);
    b = TC_LD(&tc_mb.bad_job);
    if ((int32_t)(d - tc.job) > 0 || (int32_t)(y - tc.job) > 0 || (int32_t)(c - tc.job) > 0)
        return TCA_BAD;
    if (d == j)
        return TCA_DONE;
    if (y == j)
        return TCA_YIELD;
    if (b == j)
        return TCA_REFUSED;
    if (c == j)
        return TCA_CLAIMED;
    return TCA_NONE;
}
static TC_FN int tc_closed(void)
{
    uint32_t a;
    if (!tc.up || !tc.job)
        return 1;
    a = tc_answer(tc.job);
    return a == TCA_DONE || a == TCA_YIELD || a == TCA_REFUSED;
}

static TC_FN void tc_fail(uint32_t why)
{
    TC_C1_HALT();
    tc.up = 0;
    tc.park = 0;
    tc.failed = (uint8_t)why;
    tc.strike = (uint8_t)tc_is_strike(why);
    tc_nv.magic = TCNV_MAGIC;
    tc_nv.state = 0;
    tc_nv.last = why;
}
static TC_FN void tc_hold_clean(void)
{
    if (tc.up) {
        TC_C1_HALT();
        tc.up = 0;
        tc_nv.magic = TCNV_MAGIC;
        tc_nv.state = 0;
        tc_nv.last = TCR_OK;
    }
}
static TC_FN void tc_watch(uint32_t now_ms)
{
    uint32_t b;
    if (!tc.up)
        return;
    TC_SYNC();
    if (TC_LD(&tc_mb.bad)) {
        tc_fail(TCR_BADJOB);
        return;
    }
    if (TC_LD(&tc_mb.misread)) {
        tc_fail(TCR_MISREAD);
        return;
    }
    if (tc.job && tc_answer(tc.job) == TCA_BAD) {
        tc_fail(TCR_BADWORD);
        return;
    }
    b = TC_LD(&tc_mb.beat);
    if (b != tc.beat) {
        tc.beat = b;
        tc.beat_t = now_ms;
    } else if (now_ms - tc.beat_t > TC_HANG_MS) {
        tc_fail(TCR_HANG);
        return;
    }
    tc.park = 0;
}
static TC_FN void tc_flash_park(void)
{
    uint32_t t0;
    if (!tc.up)
        return;
    if (!tc.park)
        tc.parks++;
    tc.park = 1;
    t0 = TC_TICKS();
    while (!tc_closed() && TC_TICKS() - t0 < TC_PARK_US * TC_TICKS_PER_US)
        TC_SYNC();
    if (!tc_closed())
        tc_fail(TCR_FLASH);
}

static TC_FN uint32_t tc_boot_reason(const tc_nv_t *nv, uint32_t rst, int crashed)
{
    if (nv->magic != TCNV_MAGIC || nv->state != TCNV_RAN)
        return nv->magic == TCNV_MAGIC ? nv->last : TCR_NONE;
    if (rst & 4u)
        return TCR_WDT;
    if (crashed)
        return TCR_CRASH;
    if (rst & 1u)
        return TCR_OK;
    return TCR_RESET;
}
static TC_FN int tc_boot(uint32_t rst, int crashed, int boot_failed)
{
    uint32_t i, t0, armed;
    if (tc_nv.magic != TCNV_MAGIC) {
        tc_nv.magic = TCNV_MAGIC;
        tc_nv.state = 0;
        tc_nv.last = TCR_NONE;
    }
    tc_nv.last = tc_boot_reason(&tc_nv, rst, crashed);
    tc.boot_last = (uint8_t)tc_nv.last;
    armed = tc_nv.state == TCNV_ARMED;
    tc.armed = armed ? TCW_ONESHOT : TCW_NOT;
#if TC_AUTO_ARM
    if (!armed) {
        armed = 1;
        tc.armed = TCW_AUTO;
    }
#endif
    if (armed && boot_failed) {
        tc_nv.last = TCR_SKIPBOOT;
        tc.boot_last = TCR_SKIPBOOT;
    }
    tc_nv.state = 0;
    if (!armed || boot_failed)
        return 0;
    tc_nv.state = TCNV_RAN;
    tc_nv.last = TCR_NONE;
    for (i = 0; i < TC_PAT_N; i++)
        tc_pat[i] = TC_PAT(i);
    tc.supply = TC_SUPPLY_STOCK();
    t0 = TC_TICKS();
    tc.up = (uint8_t)(tc.supply && TC_C1_START() == 0);
    tc.start_us = (TC_TICKS() - t0) / TC_TICKS_PER_US;
    tc.job = 0;
    tc.park = 0;
    tc.failed = 0;
    tc.strike = 0;
    TC_SYNC();
    tc.beat = TC_LD(&tc_mb.beat);
    tc.beat_t = 0;
    if (!tc.up) {
        tc_nv.state = 0;
        tc_nv.last = TCR_NOANSWER;
        tc.failed = TCR_NOANSWER;
        tc.strike = 1;
    }
    return tc.up;
}
static TC_FN void tc_forget(void)
{
    tc_nv.magic = 0;
    tc_nv.state = 0;
    tc_nv.last = TCR_NONE;
}
static TC_FN void tc_arm(void)
{
    tc_nv.magic = TCNV_MAGIC;
    tc_nv.state = TCNV_ARMED;
}
