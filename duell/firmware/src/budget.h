/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DUELL_BUDGET_H
#define DUELL_BUDGET_H

#define BUDGET_LIMIT 84u
#define BUDGET_MARGIN 100u
#define BUDGET_DL_MARGIN 115u
#define BUDGET_HO 66u

enum { NR_NONE,
       NR_ENGINE,
       NR_FILTER,
       NR_INSERT,
       NR_SAT,
       NR_EQ,
       NR_FX,
       NR_OTHER,
       NR_MISC,
       NR_N };

static uint32_t part_cost(const track_t *t);
static uint32_t part_fixed(const track_t *t);
static uint32_t global_cost(void);
static void part_dl(const track_t *t, uint32_t *fixed, uint32_t *voice);
static uint32_t global_cost_dl(void);
static uint32_t part_notes(int part);
static uint8_t part_notes_shown(int part);
static uint8_t part_notes_reason(int part);
static void budget_poll(void);
static uint32_t bd_two_now(void);

typedef struct { uint32_t c1f, c1v, c2f, c2v, g; } bd_dl_t;
static bd_dl_t bd_dl_buf[2];
static volatile uint8_t bd_dl_i, bd_dl_ok;
static void bd_dl_publish(void);

#endif
