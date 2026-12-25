/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 DUELL contributors */
#ifndef DUELL_MIDI_MAP_H
#define DUELL_MIDI_MAP_H

#define MAP_N 128u
#define MAP_LEARN_MAX 16u

enum {
    MAP_T_MORPH = 256,
    MAP_T_ROLL_A, MAP_T_ROLL_B,
    MAP_T_UNDO,
    MAP_T_ROLL,
    MAP_T_AMOUNT,
    MAP_T_TARGET,
    MAP_T_SMART, MAP_T_ARP, MAP_T_PITCH,
    MAP_T_MODE,
    MAP_T_SPARE_BAL,
    MAP_T_XFADE,
    MAP_T_SPLIT,
    MAP_T_CUTOFF_SMART,
    MAP_T_RES_SMART,
    MAP_T_TIMBRE, MAP_T_ENVELOPE, MAP_T_FILTER, MAP_T_CHARACTER, MAP_T_MOTION,
    MAP_T_SPACE, MAP_T_KILL,
    MAP_T_ACT_END,
    MAP_T_G0 = 320,
    MAP_T_G_END = 352,
    MAP_T_PERF0 = 512,
    MAP_T_PERF_END = 768,
    MAP_T_LOCKED = 1000,
    MAP_T_NONE = 1023
};

enum { MAP_R_CHANNEL, MAP_R_PART1, MAP_R_PART2, MAP_R_GLOBAL };
enum { MAP_W_SHIPPED, MAP_W_TYPED, MAP_W_LEARNED, MAP_W_LOCKED };
#define MAP_OUT 0x4000u
#define MAP_CLEARED 0x8000u
#define MAP_LINE(target, rule, who) ((uint16_t)((uint32_t)(target) | (uint32_t)(rule) << 10 | (uint32_t)(who) << 12))
#define MAP_EMPTY MAP_LINE(MAP_T_NONE, 0, MAP_W_SHIPPED)
#define MAP_TARGET(l) ((uint32_t)(l) & 0x3FFu)
#define MAP_RULE(l) (((uint32_t)(l) >> 10) & 3u)
#define MAP_WHO(l) (((uint32_t)(l) >> 12) & 3u)
#define MAP_IS_EMPTY(l) (MAP_TARGET(l) == MAP_T_NONE)
#define MAP_IS_LOCKED(l) (MAP_WHO(l) == MAP_W_LOCKED)
#define MAP_T_G(g) (MAP_T_G0 + (g))
#define MAP_T_X(k) (128 + (k))

#define MAP_LOCKED_CC(cc) ((cc) == 0u || (cc) == 1u || (cc) == 2u || (cc) == 4u || (cc) == 6u || (cc) == 11u || (cc) == 32u || (cc) == 38u || (cc) == 64u || \
                           ((cc) >= 96u && (cc) <= 101u) || ((cc) >= 120u && (cc) <= 127u))

enum { MAP_K_CONTINUOUS, MAP_K_SWITCH, MAP_K_STEPPED, MAP_K_ACTION };
enum { MAP_S_PATCH, MAP_S_MULTI, MAP_S_DEVICE };
typedef struct {
    uint8_t kind, saved, automation, inert;
} map_info_t;

enum { MAP_OK, MAP_E_LOCKED, MAP_E_CONFLICT, MAP_E_BAD, MAP_E_FULL };

#endif
