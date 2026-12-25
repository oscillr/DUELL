/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */
#ifndef BOOTGUARD_H
#define BOOTGUARD_H
#define BG_START(bg, want_magic, enter)  \
    do {                                 \
        (enter) = 0;                     \
        if ((bg).magic != (want_magic)) {\
            (bg).magic = (want_magic);   \
            (bg).failed = 0;             \
            (bg).pending = 0;            \
        }                                \
        if ((bg).pending)                \
            (bg).failed++;               \
        (bg).pending = 1;                \
        if ((bg).failed >= 2u) {         \
            (bg).failed = 0;             \
            (bg).pending = 0;            \
            (enter) = 1;                 \
        }                                \
    } while (0)
#define BG_MEANT_RESET(bg) do { (bg).pending = 0; (bg).failed = 0; } while (0)
#define BG_ERASE_ALL(bg) do { (bg).magic = 0; (bg).pending = 0; (bg).failed = 0; } while (0)
#endif
