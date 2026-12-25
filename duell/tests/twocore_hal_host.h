/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */
#pragma once
#include <stdint.h>
#include <string.h>

static uint32_t (*tc_host_ld_hook)(const uint32_t *p, uint32_t v);
static uint32_t (*tc_host_st_hook)(uint32_t *p, uint32_t v);
static __thread int tc_host_is_c1;
static int tc_host_live;
static inline uint32_t tc_host_ld(const uint32_t *p)
{
    uint32_t v = __atomic_load_n(p, __ATOMIC_ACQUIRE);
    return tc_host_ld_hook ? tc_host_ld_hook(p, v) : v;
}
static inline void tc_host_st(uint32_t *p, uint32_t v)
{
    if (tc_host_is_c1 && !__atomic_load_n(&tc_host_live, __ATOMIC_RELAXED))
        return;
    if (tc_host_st_hook)
        v = tc_host_st_hook(p, v);
    __atomic_store_n(p, v, __ATOMIC_RELEASE);
}
static uint32_t tc_host_ticks, tc_host_tick_step = 1u, tc_host_tick_div = 1u, tc_host_reads, tc_host_stop;
static inline uint32_t tc_host_now(void)
{
    uint32_t d = __atomic_load_n(&tc_host_tick_div, __ATOMIC_RELAXED), t = __atomic_load_n(&tc_host_ticks, __ATOMIC_RELAXED), stop;
    if (tc_host_is_c1)
        return t;
    if (d != 1u && (!d || ++tc_host_reads % d))
        return t;
    t += tc_host_tick_step;
    stop = __atomic_load_n(&tc_host_stop, __ATOMIC_ACQUIRE);
    if (stop && (int32_t)(t - stop) > 0)
        t = stop;
    __atomic_store_n(&tc_host_ticks, t, __ATOMIC_RELAXED);
    return t;
}
static int tc_host_start_ok = 1;
static uint32_t tc_host_halts, tc_host_starts;
static void (*tc_host_c1_started)(void);
static int tc_host_start(void);
static inline void tc_host_halt(void) { __atomic_store_n(&tc_host_live, 0, __ATOMIC_RELEASE); tc_host_halts++; }
#define TC_LD(p) tc_host_ld((const uint32_t *)(p))
#define TC_ST(p, v) tc_host_st((uint32_t *)(p), (uint32_t)(v))
#define TC_SYNC() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#define TC_TICKS() tc_host_now()
#define TC_TICKS_PER_US 24u
#define TC_C1_START() tc_host_start()
#define TC_C1_HALT() tc_host_halt()
#define TC_SUPPLY_STOCK() (7u | 15u << 8)
#define TC_NV_HAL 1
#include "../firmware/src/twocore.h"
static tc_nv_t tc_nv;
static int tc_host_start(void)
{
    uint32_t i, *w = (uint32_t *)&tc_mb;
    tc_host_starts++;
    for (i = 0; i < sizeof tc_mb / 4u; i++)
        __atomic_store_n(&w[i], 0u, __ATOMIC_RELAXED);
    if (!tc_host_start_ok)
        return -1;
    __atomic_store_n(&tc_host_live, 1, __ATOMIC_RELEASE);
    __atomic_store_n(&tc_mb.alive, 1u, __ATOMIC_RELAXED);
    if (tc_host_c1_started)
        tc_host_c1_started();
    return 0;
}
