/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#pragma once
#include <stdint.h>
#include "fm1_cc.h"

#define FM1_P33_CON (*(volatile uint32_t *)0x13E08u)
#define FM1_P33_DAT (*(volatile uint32_t *)0x13E0Cu)
#define FM1_RST_SRC (*(volatile uint32_t *)0x100C0u)
#define FM1_BOOT_STATE ((volatile uint8_t *)0x01C7FD80u)
#define FM1_PWR_CON (*(volatile uint32_t *)0x10000u)
#define FM1_UPDATA_PARM ((volatile uint8_t *)0x01C7FD88u)
#define FM1_UPDATA_PARM_LEN 112u

static uint32_t fm1_p33_timeouts;

static uint8_t fm1__p33_xfer(uint8_t b)
{
    uint32_t n = 100000u;
    FM1_P33_DAT = b;
    FM1_P33_CON |= 1u << 4;
    (void)FM1_P33_CON;
    while (FM1_P33_CON & (1u << 1))
        if (--n == 0) {
            fm1_p33_timeouts++;
            break;
        }
    return (uint8_t)FM1_P33_DAT;
}

static void fm1__p33_cs(uint32_t a)
{
    if (a & 0x8000u) {
        FM1_P33_CON |= (1u << 0) | (1u << 8);
    } else {
        FM1_P33_CON &= ~(1u << 8);
        FM1_P33_CON |= 1u << 0;
    }
}

static void fm1__p33_op(uint32_t op, uint32_t a, uint8_t d)
{
    fm1__p33_cs(a);
    fm1__p33_xfer((uint8_t)((op << 5) | ((a >> 8) & 3u)));
    fm1__p33_xfer((uint8_t)a);
    fm1__p33_xfer(d);
    FM1_P33_CON &= ~((1u << 0) | (1u << 8));
}

static uint8_t fm1_p33_read(uint32_t a)
{
    uint8_t v;
    fm1__p33_cs(a);
    fm1__p33_xfer((uint8_t)(0x80u | ((a >> 8) & 3u)));
    fm1__p33_xfer((uint8_t)a);
    v = fm1__p33_xfer(0x5E);
    FM1_P33_CON &= ~((1u << 0) | (1u << 8));
    return v;
}
static void fm1_p33_write(uint32_t a, uint8_t d) { fm1__p33_op(0, a, d); }
static void fm1_p33_or(uint32_t a, uint8_t d) { fm1__p33_op(1, a, d); }
static void fm1_p33_and(uint32_t a, uint8_t d) { fm1__p33_op(2, a, d); }

#define FM1_P3_WDT_CON 0x80u
#define FM1_P3_VLD_KEEP 0x17u
#define FM1_P3_RST_SRC 0x12u
#define FM1_P3_PR_PWR 0xA0u

static void fm1_wdt_arm(uint8_t t)
{
    fm1_p33_write(FM1_P3_WDT_CON, 0);
    fm1_p33_and(FM1_P3_VLD_KEEP, (uint8_t)~0x40u);
    fm1_p33_write(FM1_P3_WDT_CON, (uint8_t)((t & 0x0Fu) | 0x40u));
    fm1_p33_or(FM1_P3_WDT_CON, 0x10);
}
static void fm1_wdt_feed(void) { fm1_p33_or(FM1_P3_WDT_CON, 0x40); }
static void fm1_wdt_stop(void) { fm1_p33_write(FM1_P3_WDT_CON, 0); }

/* * github.com/hugelton/Felucca, GPL-3.0-only, Leo Kuroshita / Huegelton Instruments); written again here for DUELL, register facts only.
 * fm1_supply_stock: M-VAVE's stock supply levels, raised one level per 100 us, VDC14 first (SYSVDD is regulated from it): VDC14 (P33 ANA_CON6
 * [2:0], 1.25 V + 50 mV a level) to 7 = 1.60 V, then SYSVDD (ANA_CON9 [3:0], the core and SRAM rail, 0.93 V + 30 mV a level) to 15 = 1.38 V. Up only,
 * never above. The levels and the order are those X0X 1.0.9 (github.com/charlesvestal/fm1-x0x, GPL-3.0-only: hal/fm1_sys.h fm1_vdc14_raise /
 * fm1_sysvdd_raise) and Melodee 1.3.6 (github.com/keremimo/melodee, GPL-3.0-only, Kerem Kilic: hal/fm1_power.h, the whole stock sequence) read */
#if defined(DUELL_TWOCORE) && DUELL_TWOCORE
#include "fm1_time.h"
#define FM1_C1_CON (*(volatile uint32_t *)0x1EEE004u)
#define FM1__C1_DBG_WR_EN (*(volatile uint32_t *)0x1EEE240u)
#define FM1__C1_DBG_MSG_CLR (*(volatile uint32_t *)0x1EEE248u)
#define FM1__C1_DBG_EN (*(volatile uint32_t *)0x1EEE340u)
#define FM1__C1_DBG_BUS 0x003F0030u
#ifndef FM1_TC_BSS
#define FM1_TC_BSS
#define FM1_TC_TEXT
#endif
static volatile uint8_t fm1_c1_live FM1_TC_BSS;
static __attribute__((noinline)) FM1_TC_TEXT void fm1_cpu1_halt(void)
{
    uint32_t locked = !(FM1__C1_DBG_WR_EN & 1u), en, bus = FM1__C1_DBG_BUS;
    volatile uint32_t n;
    __asm__("" : "+r"(bus));
    if (locked)
        FM1__C1_DBG_WR_EN = 0xE7u;
    en = FM1__C1_DBG_EN;
    FM1__C1_DBG_EN = en & ~bus;
    __asm__ volatile("csync" ::: "memory");
    FM1_C1_CON |= 0x2u;
    FM1_C1_CON &= ~0x8u;
    __asm__ volatile("csync" ::: "memory");
    for (n = 0; n < 256u; n++)
        ;
    FM1__C1_DBG_MSG_CLR = FM1__C1_DBG_BUS;
    __asm__ volatile("csync" ::: "memory");
    FM1__C1_DBG_EN = en;
    if (locked && (FM1__C1_DBG_WR_EN & 1u))
        FM1__C1_DBG_WR_EN = 0xE7u;
    __asm__ volatile("csync" ::: "memory");
    fm1_c1_live = 0;
}
#define FM1_RESET_PREP() fm1_cpu1_halt()
#define FM1_P3_ANA_CON6 0x06u
#define FM1_P3_ANA_CON9 0x09u
/* * FM-1 at: nothing above stock. The order and the values are Melodee's hal/fm1_power.h fm1_power_init (GPL-3.0-only, Kerem Kilic / Ellic Studio, */
static uint8_t fm1_supply_regs[2][4] FM1_TC_BSS;
static inline __attribute__((always_inline)) void fm1_power_settle(void)
{
    int32_t n = -1000;
    __asm__ volatile("goto 2f\n1:\n\tnop\n\t%0 += 1\n2:\n\tif (%0 != 0) goto 1b" : "+r"(n) :: "memory");
}
static int fm1__power_field(uint32_t reg, uint32_t start, uint32_t width, uint32_t value)
{
    uint32_t t = fm1_p33_timeouts, mask = ((1u << width) - 1u) << start;
    uint8_t old = fm1_p33_read(reg);
    if (fm1_p33_timeouts != t)
        return 0;
    fm1_p33_write(reg, (uint8_t)((old & ~mask) | ((value << start) & mask)));
    return fm1_p33_timeouts == t;
}
static void fm1__supply_snap(uint32_t k)
{
    fm1_supply_regs[k][0] = fm1_p33_read(0x00u);
    fm1_supply_regs[k][1] = fm1_p33_read(0x05u);
    fm1_supply_regs[k][2] = fm1_p33_read(0x06u);
    fm1_supply_regs[k][3] = fm1_p33_read(0x09u);
}
static uint32_t fm1_supply_stock(void)
{
    uint32_t t = fm1_p33_timeouts;
#define FM1__PW_STEP(op) do { op; if (fm1_p33_timeouts != t) return 0; } while (0)
#define FM1__PW_FIELD(reg, start, width, value) do { if (!fm1__power_field(reg, start, width, value)) return 0; } while (0)
    fm1__supply_snap(0);
    FM1__PW_FIELD(0x00u, 2, 1, 1);
    fm1_power_settle();
    FM1__PW_FIELD(0x00u, 3, 1, 1);
    fm1_power_settle();
    FM1__PW_FIELD(0x00u, 2, 1, 0);
    fm1_power_settle();
    FM1__PW_STEP(fm1_p33_write(0x01u, 0x20));
    FM1__PW_STEP(fm1_p33_write(0x05u, 0x40));
    FM1__PW_STEP(fm1_p33_write(0x06u, 0x0C));
    FM1__PW_STEP(fm1_p33_write(0x07u, 0xA5));
    FM1__PW_STEP(fm1_p33_write(0x08u, 0x96));
    FM1__PW_FIELD(0x09u, 4, 1, 1);
    FM1__PW_FIELD(0x05u, 0, 3, 4);
    FM1__PW_FIELD(0x06u, 0, 3, 7);
    FM1__PW_FIELD(0x05u, 4, 2, 3);
    FM1__PW_STEP((void)fm1_p33_read(0x06u));
    FM1__PW_STEP((void)fm1_p33_read(0x05u));
    FM1__PW_STEP((void)fm1_p33_read(0x05u));
    FM1__PW_STEP(fm1_p33_or(0x00u, 0x80));
    FM1__PW_FIELD(0x16u, 0, 6, 0);
    FM1__PW_STEP(fm1_p33_or(0x02u, 0x40));
    FM1__PW_STEP(fm1_p33_and(0x17u, 0xDF));
    FM1__PW_FIELD(0x09u, 0, 4, 15);
#undef FM1__PW_FIELD
#undef FM1__PW_STEP
    fm1__supply_snap(1);
    if (fm1_p33_timeouts != t || (fm1_supply_regs[1][0] & 0x0Cu) != 0x08u || (fm1_supply_regs[1][1] & 0x37u) != 0x34u ||
        (fm1_supply_regs[1][2] & 7u) != 7u || (fm1_supply_regs[1][3] & 15u) != 15u)
        return 0;
    return (fm1_supply_regs[1][2] & 7u) | (uint32_t)(fm1_supply_regs[1][3] & 15u) << 8;
}
static uint32_t fm1_supply_read(void) { return (fm1_p33_read(FM1_P3_ANA_CON6) & 7u) | (fm1_p33_read(FM1_P3_ANA_CON9) & 15u) << 8; }
#else
#define FM1_RESET_PREP() ((void)0)
#endif

static struct {
    uint8_t p3_rst;
    uint32_t rst_src;
    uint8_t wdt_con;
} fm1_boot;

static void fm1_reset_reason(void)
{
    fm1_boot.p3_rst = fm1_p33_read(FM1_P3_RST_SRC);
    fm1_boot.rst_src = FM1_RST_SRC;
    fm1_boot.wdt_con = fm1_p33_read(FM1_P3_WDT_CON);
}

static void fm1_reboot(void)
{
    __asm__ volatile("cli");
#if DUELL_TWOCORE
    FM1_RESET_PREP();
#endif
    fm1_p33_or(FM1_P3_PR_PWR, 0x10);
    for (;;)
        ;
}

static void fm1_enter_uboot(void)
{
    static const char k[16] = "usb_update_mode";
    uint32_t i;
    __asm__ volatile("cli");
#if DUELL_TWOCORE
    FM1_RESET_PREP();
#endif
    if (!(*(volatile uint32_t *)0x1EEE240u & 1u))
        *(volatile uint32_t *)0x1EEE240u = 0xE7u;
    *(volatile uint32_t *)0x1EEE348u = 0;
    for (i = 0; i < 16u; i++)
        FM1_BOOT_STATE[i] = (uint8_t)k[i];
    fm1_p33_or(FM1_P3_PR_PWR, 0x10);
    for (;;)
        ;
}

FM1_INLINE void fm1_core_reset(void)
{
#if DUELL_TWOCORE
    FM1_RESET_PREP();
#endif
    FM1_PWR_CON |= 0x10u;
    for (;;)
        ;
}

FM1_INLINE void fm1_enter_update(const uint8_t *parm)
{
    uint32_t i;
    __asm__ volatile("cli");
    if (!(*(volatile uint32_t *)0x1EEE240u & 1u))
        *(volatile uint32_t *)0x1EEE240u = 0xE7u;
    *(volatile uint32_t *)0x1EEE348u = 0;
    for (i = 0; i < FM1_UPDATA_PARM_LEN; i++)
        FM1_UPDATA_PARM[i] = parm[i];
    fm1_core_reset();
}

FM1_INLINE void fm1_updata_parm_clear(void)
{
    uint32_t i;
    for (i = 0; i < FM1_UPDATA_PARM_LEN; i++)
        FM1_UPDATA_PARM[i] = 0;
}

FM1_INLINE void fm1_mailbox_clear(void)
{
    uint32_t *s;
    for (s = (uint32_t *)0x01C7FD80u; s < (uint32_t *)0x01C7FE00u; s++)
        *s = 0;
}

static int fm1_mem_readable(uint32_t a, uint32_t n)
{
    return (a >= 0x01C00000u && a + n <= 0x01C80000u && a + n >= a) ||
           (a >= 0x02000000u && a + n <= 0x02100000u && a + n >= a);
}
FM1_INLINE uint8_t fm1_peek8(uint32_t a) { return *(const volatile uint8_t *)a; }
