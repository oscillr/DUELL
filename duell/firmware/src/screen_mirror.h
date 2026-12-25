/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Patrick F. Kellogg
 *
 * FM-1 screen mirror: sends the screen over USB MIDI SysEx to FM-1 Mirror
 * (github.com/pfkellogg/fm1-mirror) or any app that speaks the same messages. */
#ifndef SCREEN_MIRROR_H
#define SCREEN_MIRROR_H
#include <stdint.h>

typedef int (*sm_send_fn)(const uint8_t *message, unsigned length);

int sm_sysex(const uint8_t *m, unsigned n);

int sm_on(void);

int sm_take_full_request(void);

int sm_rows(const uint16_t *pixels, unsigned left, unsigned top, unsigned width, unsigned rows);

void sm_poll(uint32_t now_ms, sm_send_fn send);

void sm_name(const char *name, uint32_t now_ms, sm_send_fn send);

#endif
