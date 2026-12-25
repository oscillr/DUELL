/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */
/* * Written for DUELL (no file copied). The register facts and the method come from these GPL-3.0-only firmwares and documents, credited
 * in NOTICE.md:
 *   - Felucca 1.6.1 (github.com/hugelton/Felucca, Leo Kuroshita / Huegelton Instruments: hal/fm1_cpu1.{h,S}), itself from X0X 1.0.5
 *     (github.com/charlesvestal/fm1-x0x), Melodee (github.com/keremimo/melodee, Kerem Kilic) and Jangada (github.com/zednaked/jangada): */
#pragma once
#if defined(DUELL_TWOCORE) && DUELL_TWOCORE
#include <stdint.h>
#include "fm1_sys.h"
#include "fm1_time.h"
#include "fm1_guard.h"

#define FM1_C1_CLK (*(volatile uint32_t *)0x00010008u)
#define FM1_C1_ENTRY (*(volatile uint32_t *)0x01C7FFF8u)
#define FM1_C1_ICFG(i) (*(volatile uint32_t *)(0x1EEF300u + 4u * (i)))
#define FM1_C1_EMU(off) (*(volatile uint32_t *)(0x1EEF2D0u + (off)))
#define FM1_C1_USER_BYTES 3072
#define FM1_C1_TOP_BYTES 3328
#define FM1_C1_STACK_WORDS (FM1_C1_USER_BYTES / 4u)
#define FM1_STR_(x) #x
#define FM1_STR(x) FM1_STR_(x)

FM1_INLINE void fm1_c1_sync(void) { __asm__ volatile("csync" ::: "memory"); }
#ifndef FM1_C1_PAUSE_N
#if defined(BENCH_C1_PAUSE)
#define FM1_C1_PAUSE_N BENCH_C1_PAUSE
#else
#define FM1_C1_PAUSE_N 128
#endif
#endif
static inline __attribute__((always_inline)) void fm1_c1_pause(void)
{
    uint32_t n = FM1_C1_PAUSE_N;
    while (n) {
        __asm__ volatile("" : "+r"(n));
        n--;
    }
}

FM1_INLINE uint32_t fm1_c1_ld(const uint32_t *p) { return *(volatile const uint32_t *)p; }
FM1_INLINE void fm1_c1_st(uint32_t *p, uint32_t v) { *(volatile uint32_t *)p = v; }
#define TC_LD(p) fm1_c1_ld(p)
#define TC_ST(p, v) fm1_c1_st((p), (uint32_t)(v))
#define TC_SYNC() fm1_c1_sync()
#define TC_TICKS() fm1_ticks()
#define TC_TICKS_PER_US FM1_TICKS_PER_US
#define TC_C1_START() fm1_cpu1_start()
#define TC_C1_HALT() fm1_cpu1_halt()
#define TC_SUPPLY_STOCK() fm1_supply_stock()
#define TC_C1_INLINE static inline __attribute__((always_inline))
#define TC_MB_ATTR __attribute__((aligned(64), section(".pool.ztwocore")))
#define TC_CTX_SECT __attribute__((section(".pool.ztwocore")))
static int fm1_cpu1_start(void);
#define TC_NV_HAL 1
#include "twocore.h"
tc_nv_t tc_nv __attribute__((section(".noinit.ztwocore")));

uint32_t fm1_c1_stack[FM1_C1_STACK_WORDS + 64u] __attribute__((aligned(8)));

_Static_assert(sizeof fm1_c1_stack == FM1_C1_TOP_BYTES && FM1_C1_TOP_BYTES == FM1_C1_USER_BYTES + 256, "fm1_core1.h: the stack's size and the entry's addresses");

void fm1_c1_main(void);
void __attribute__((section(".c1_text"), noreturn, used, noinline)) fm1_c1_main(void)
{
    uint32_t lo = (uint32_t)(uintptr_t)fm1_c1_stack + 256u, hi = (uint32_t)(uintptr_t)(fm1_c1_stack + FM1_C1_STACK_WORDS + 64u) - 1u;
    tc_c1_t c;
    FM1_C1_EMU(0x08) = hi;
    FM1_C1_EMU(0x0C) = lo;
    FM1_C1_EMU(0x10) = hi;
    FM1_C1_EMU(0x14) = lo;
    FM1_C1_EMU(0x00) = (FM1_C1_EMU(0x00) & ~((1u << 2) | (0x1Fu << 16))) | (1u << 3);
    tc_c1_init(&c);
    TC_ST(&tc_mb.alive, 1u);
    fm1_c1_sync();
    for (;;) {
        tc_c1_step(&c);
        fm1_c1_pause();
    }
}
__asm__(".section .c1_text,\"ax\",@progbits\n"
        "\t.p2align 2\n"
        "\t.globl fm1_c1_entry\n"
        "fm1_c1_entry:\n"
        "\tcli\n"
        "\ticfg = 0\n"
        "\tusp = fm1_c1_stack+" FM1_STR(FM1_C1_USER_BYTES) "\n"
        "\tsp = fm1_c1_stack+" FM1_STR(FM1_C1_TOP_BYTES) "\n"
        "\tssp = fm1_c1_stack+" FM1_STR(FM1_C1_TOP_BYTES) "\n"
        "\treti = fm1_c1_main\n"
        "\trti\n"
        "\t.previous\n");
extern char fm1_c1_entry[];

static int fm1_cpu1_start(void)
{
    uint32_t i, saved, t0;
    volatile uint32_t *w = (volatile uint32_t *)&tc_mb;
    fm1_cpu1_halt();
    for (i = 0; i < sizeof tc_mb / 4u; i++)
        w[i] = 0;
    tc_stack_fill(fm1_c1_stack, FM1_C1_STACK_WORDS + 64u);
    fm1_c1_sync();
    for (i = 0; i < 32u; i++)
        FM1_C1_ICFG(i) = 0;
    FM1_C1_ENTRY = (uint32_t)(uintptr_t)fm1_c1_entry;
    fm1__dbg_unlock();
    FM1_PC_LIMIT0_L = 0;
    FM1_PC_LIMIT0_H = 0xFFFFFFFFu;
    fm1__dbg_lock();
    saved = FM1_C1_CLK;
    FM1_C1_CLK = saved | 0x8u;
    fm1_c1_sync();
    FM1_C1_CON |= 0x8u;
    FM1_C1_CON &= ~0x2u;
    t0 = fm1_ticks();
    while (!TC_LD(&tc_mb.alive) && fm1_ticks() - t0 < 20000u * FM1_TICKS_PER_US)
        fm1_c1_sync();
    FM1_C1_CLK = saved;
    if (!TC_LD(&tc_mb.alive))
        fm1_cpu1_halt();
    else
        fm1_c1_live = 1;
    FM1_C1_ENTRY = (uint32_t)(uintptr_t)(fm1_fatal_stubs + 6u * 126u);
    fm1_guard_enable(FM1_GUARD_PC);
#if defined(BENCH_WX) && (BENCH_WX & 1)
    fm1_cpu1_halt();
    return -1;
#endif
    return TC_LD(&tc_mb.alive) ? 0 : -1;
}
#endif
