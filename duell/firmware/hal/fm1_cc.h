/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#pragma once

#define FM1_INLINE static inline __attribute__((always_inline))

#ifndef BOARD_SMK37
#define BOARD_SMK37 0
#endif
#if BOARD_SMK37 && !defined(SMK_MODEL)
#define SMK_MODEL "SMK-37 Elite"
#endif
#ifndef SMK_SCREEN
#define SMK_SCREEN BOARD_SMK37
#endif
