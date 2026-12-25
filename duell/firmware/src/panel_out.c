/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 PolarPatch */
/* * which buttons and keys are down, the octave, each knob as it turns. Free for any FM-1 firmware to copy (MIT, this */
#include <stdint.h>
#ifndef PO_NAME
#define PO_NAME "FM-1"
#endif
#define PO_VER 1u
#define PO_H0 0x7Du
#define PO_H1 0x50u
#define PO_H2 0x4Fu
#define PO_GONE_MS 5000u
#define PO_KNOB_MS 20u
#define PO_KNOBS 8u
enum { PO_HELLO = 1, PO_BYE = 2, PO_STATE = 3, PO_SAY_STATE = 16, PO_KNOB = 17 };
enum { PO_REL = 0, PO_ABS = 1 };

static int po_wire_send(const uint8_t *p, uint32_t n);

static struct {
    uint8_t on, hello, state;
    uint32_t heard, sent_b, sent_k, sent_o;
    int32_t steps[PO_KNOBS], abs_v[PO_KNOBS];
    uint32_t knob_t[PO_KNOBS];
} po;

static int po_on(void) { return po.on; }

static int po_send(const uint8_t *a, uint32_t n)
{
    uint8_t f[48];
    uint32_t i;
    if (n + 6u > sizeof f) return -1;
    f[0] = 0xF0, f[1] = PO_H0, f[2] = PO_H1, f[3] = PO_H2;
    for (i = 0; i < n; i++) f[4u + i] = a[i] & 0x7Fu;
    f[4u + n] = 0xF7;
    return po_wire_send(f, n + 5u);
}

static void po_knob(uint32_t id, int32_t d)
{
    if (po.on && id < PO_KNOBS) po.steps[id] += d;
}

static void po_tick(uint32_t now, uint32_t buttons, uint32_t keys, int32_t oct, uint32_t key0, int32_t master)
{
    uint8_t a[40];
    uint32_t k, n;
    if (po.on && now - po.heard > PO_GONE_MS) po.on = 0;
    if (!po.on) return;
    if (po.hello) {
        const char *s = PO_NAME;
        a[0] = PO_HELLO, a[1] = PO_VER, a[2] = (uint8_t)key0, a[3] = (uint8_t)(oct + 64), a[4] = 27, a[5] = 14;
        for (n = 6; *s && n < sizeof a; s++) a[n++] = (uint8_t)*s;
        if (po_send(a, n) == 0) po.hello = 0;
        else return;
    }
    oct = oct < -3 ? -3 : oct > 3 ? 3 : oct;
    if (po.state || buttons != po.sent_b || keys != po.sent_k || (uint32_t)(oct + 64) != po.sent_o) {
        a[0] = PO_SAY_STATE, a[1] = (uint8_t)(buttons & 0x7Fu), a[2] = (uint8_t)(buttons >> 7 & 0x7Fu);
        for (k = 0; k < 4u; k++) a[3u + k] = (uint8_t)(keys >> (7u * k) & 0x7Fu);
        a[7] = (uint8_t)(oct + 64);
        if (po_send(a, 8) == 0) po.state = 0, po.sent_b = buttons, po.sent_k = keys, po.sent_o = (uint32_t)(oct + 64);
    }
    master = master < 0 ? 0 : master > 127 ? 127 : master;
    if (master != po.abs_v[7]) po.abs_v[7] = master, po.steps[7] = 1;
    for (k = 0; k < PO_KNOBS; k++) {
        int32_t d = po.steps[k];
        if (!d || now - po.knob_t[k] < PO_KNOB_MS) continue;
        a[0] = PO_KNOB, a[1] = (uint8_t)k;
        if (k == 7u) a[2] = PO_ABS, a[3] = (uint8_t)po.abs_v[7];
        else a[2] = PO_REL, a[3] = (uint8_t)(64 + (d < -63 ? -63 : d > 63 ? 63 : d));
        if (po_send(a, 4) != 0) break;
        po.steps[k] = k == 7u ? 0 : d - (d < -63 ? -63 : d > 63 ? 63 : d);
        po.knob_t[k] = now;
    }
}

static int po_frame(const uint8_t *p, uint32_t n, uint32_t now)
{
    uint32_t k;
    if (n < 4u || p[0] != PO_H0 || p[1] != PO_H1 || p[2] != PO_H2) return 0;
    switch (p[3]) {
    case PO_HELLO:
        if (!po.on) {
            for (k = 0; k < PO_KNOBS; k++) po.steps[k] = 0, po.knob_t[k] = now - PO_KNOB_MS;
            po.abs_v[7] = -1;
        }
        po.on = 1, po.heard = now, po.hello = 1, po.state = 1;
        break;
    case PO_BYE:
        po.on = 0;
        break;
    case PO_STATE:
        po.state = 1;
        break;
    default:
        break;
    }
    return 1;
}
