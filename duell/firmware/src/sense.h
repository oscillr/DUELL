/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */
/* * (Charles Vestal, github.com/charlesvestal/fm1-velocity, GPL-3.0-only); see sense.c. */
#pragma once
#include <stdint.h>
#include "sense_cal.h"

#define SENSE_CAL_BYTES (4u + 4u * SC_NKEY + 2u)
int velo_cal_load(uint8_t *buf, uint32_t n);
int velo_cal_save(const uint8_t *buf, uint32_t n);

uint32_t sense_want_drive(uint32_t note);
void sense_update(uint32_t note, uint32_t adc, uint32_t driven, uint32_t t_us);
void sense_missed(uint32_t note);

uint32_t sense_gate(uint32_t cur, uint32_t prev);
uint32_t sense_vel(uint32_t note);
uint32_t sense_at_value(void);

void sense_enable(uint32_t on);
uint32_t sense_enabled(void);
void sense_probe(uint32_t note, uint32_t adc, uint32_t closed);
void sense_at_enable(uint32_t on);
uint32_t sense_at_enabled(void);
uint32_t sense_running(void);
void sense_vel_type_set(uint32_t t);
uint32_t sense_vel_type_get(void);
void sense_at_type_set(uint32_t t);
uint32_t sense_at_type_get(void);
void sense_curve_set(uint32_t pct);
uint32_t sense_curve_get(void);
void sense_reset(void);
void sense_walk_start(void);
int32_t sense_walk_step(uint32_t *soft, uint32_t *hard);
uint32_t sense_walk_done(void);
void sense_walk_cancel(void);
void sense_service(uint32_t now_ms, uint32_t idle_ok);
void sense_cal_restore(void);
void sense_cal_store(void);
uint32_t sense_cal_export(uint8_t *buf);
uint32_t sense_cal_import(const uint8_t *buf);
void sense_cal_get(uint32_t note, uint32_t *floor, uint32_t *ceil);

enum { SE_LAND = 1, SE_LIFT, SE_AT, SE_GAP, SE_UNKNOWN };
typedef struct {
    uint8_t type, key, a, b;
    uint32_t t;
} sense_ev_t;
uint32_t sense_event_pop(sense_ev_t *e);
typedef struct {
    uint32_t lands, lands_driven, unknown, gaps, lifts, bounces, rejected;
} sense_stat_t;
void sense_stat_get(sense_stat_t *s);
uint32_t sense_state_bytes(void);
