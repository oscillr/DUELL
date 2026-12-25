/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca.
 * KEY SENSE: every tunable of sense.c in one table (key velocity and aftertouch from the FM-1's rubber-dome keys).
 * After Velo's method (Charles Vestal, https://github.com/charlesvestal/fm1-velocity, GPL-3.0-only): a held key's */
#pragma once

#define SC_NKEY 20u
#define SC_NNOTE 27u

#define SC_ADC_CON_KEY 0x204Fu
#define SC_ADC_CON_SLOW 0xF04Eu
#define SC_DRIVE_LEVEL 2u
#define SC_CH_PA7 0u
#define SC_CH_PA8 1u
#define SC_POT_EVERY 16u
#define SC_BATT_EVERY 256u

#define SC_OPEN_MIN 900u
#define SC_SEATED_MAX 420u
#define SC_REL_N 2u
#define SC_GAP_US 7000u
#define SC_WAIT 1u
#define SC_WAIT_US 6000u
#define SC_VEL_WIN_US 6000u
#define SC_GATE_MAX_US 12000u
#define SC_VEL_UNKNOWN 100u
#define SC_TOP_VEL 100u
#define SC_NTOP 7u
#define SC_CH_PA10 2u
#define SC_TOP_LO 20u
#define SC_TOP_HI 48u
#define SC_TOP_N 3u

#define SC_D_MIN 250u
#define SC_D_MAX 1022u

#define SC_LAND_HARD 190u
#define SC_LAND_SOFT 360u

#define SC_VEL_MIN 1u
#define SC_VEL_MAX 127u
#define SC_TYPE_N 5u
#define SC_TYPE_NORMAL 2u
#define SC_TYPE_EXP_Q8 {128u, 179u, 256u, 358u, 512u}
#define SC_CURVE_DEFAULT 100u

#define SC_FLOOR_PRIOR 700u
#define SC_CEIL_PRIOR 1000u
#define SC_INIT_BELOW 45u
#define SC_INIT_ABOVE 85u
#define SC_Q_LO 25u
#define SC_Q_HI 25u
#define SC_ETA_FAST_Q6 384u
#define SC_ETA_Q6 192u
#define SC_FAST_N 12u
#define SC_MARGIN_PCT 0u
#define SC_SPAN_MIN 150u
#define SC_SPAN_MAX 400u
#define SC_FLOOR_MIN 560u
#define SC_FLOOR_MAX 800u
#define SC_CEIL_MIN 900u
#define SC_CEIL_MAX 1020u
#define SC_CAL_SAVE_MOVED 20u
#define SC_CAL_SAVE_MS 60000u

#define SC_CHORD_US 5000u

#define SC_AT_SPAN 140u
#define SC_AT_MIN_US 40000u
#define SC_AT_STILL_US 30000u
#define SC_AT_STILL_BAND 6u
#define SC_AT_MAX_US 300000u
#define SC_AT_SMOOTH 2u
#define SC_AT_FLOOR 6u
#define SC_AT_DEAD 2u

#define SC_WALK_SOFT 3u
#define SC_WALK_HARD 3u

#define SC_CAL_VERSION 2u
