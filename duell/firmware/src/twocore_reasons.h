/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */
#ifndef TWOCORE_REASONS_H
#define TWOCORE_REASONS_H
#include <stdint.h>
enum { TCR_NONE, TCR_OK, TCR_NOANSWER, TCR_HANG, TCR_MISREAD, TCR_BADJOB, TCR_BADWORD, TCR_CRASH, TCR_WDT, TCR_RESET, TCR_SKIPBOOT, TCR_FLASH, TCR_N };
static inline int tc_is_strike(uint32_t r)
{
    return r == TCR_NOANSWER || r == TCR_HANG || r == TCR_MISREAD || r == TCR_BADJOB || r == TCR_BADWORD || r == TCR_CRASH || r == TCR_WDT || r == TCR_FLASH;
}

#define TCR_NAMES { "none", "ok", "NOANSWER", "HANG", "MISREAD", "BADJOB", "BADWORD", "CRASH", "WDT", "RESET", "SKIPBOOT", "FLASH" }

#ifndef TC_AUTO_ARM
#if (defined(DUELL_BENCH) && DUELL_BENCH) || (defined(DUELL_TWOCORE) && DUELL_TWOCORE)
#define TC_AUTO_ARM 1
#else
#define TC_AUTO_ARM 0
#endif
#endif
enum { TCW_NOT, TCW_ONESHOT, TCW_AUTO };
static inline int tc_auto_arm_ok(uint32_t last) { return !tc_is_strike(last); }

#endif
