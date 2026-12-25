/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#ifndef DUELL_BUDGET_FEAT_H
#define DUELL_BUDGET_FEAT_H
typedef struct { uint32_t ty, drive, par, mod; } bd_tw_t;
static void bd_feat(const track_t *t, const int16_t *p, bd_part_t *r, const bd_tw_t *wm, uint32_t pnm);
#endif
