/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#ifndef DUELL_BUDGET_FEAT_H
#define DUELL_BUDGET_FEAT_H
enum { BX_SUB = 1, BX_CLEAN = 2, BX_NOI = 4, BX_NCOL = 8, BX_NMOVE = 16, BX_DRIFT = 32, BX_CHO = 64, BX_EQ = 128  , BX_SEEN = 1024, BX_SUBW = 2048   };
typedef struct { uint32_t ty, drive, par, bl, mod, x; int16_t nl, nc; } bd_tw_t;    
typedef struct { uint32_t m; uint16_t ins; uint8_t lf, on, dk, stp; } bd_row_t;
static void bd_feat(const track_t *t, const int16_t *p, bd_part_t *r, const bd_tw_t *wm, uint32_t pnm, const bd_row_t *rw);
#endif
