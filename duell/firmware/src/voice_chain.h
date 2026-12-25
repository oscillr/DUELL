/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#ifndef DUELL_VOICE_CHAIN_H
#define DUELL_VOICE_CHAIN_H
int chain_f2_on(track_t *t, voice_t *v);
int chain_sub_on(track_t *t, voice_t *v, const int16_t *p);
#ifdef DUELL_CHAIN_FORCE
static uint8_t chain_force;
#define CHAIN_FORCED chain_force
#else
#define CHAIN_FORCED 0
#endif
static inline uint32_t chain_on(track_t *t, voice_t *v, const int16_t *p) { return (uint32_t)(chain_f2_on(t, v) | chain_sub_on(t, v, p)) | CHAIN_FORCED; }
#endif
