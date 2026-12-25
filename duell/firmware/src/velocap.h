/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */
#pragma once
#include <stdint.h>
#define VC_N 512u
#define VC_PRE 2u
#define VC_POST 3u
#define VC_NKEY 20u
#define VC_BARRIER() __asm__ volatile("" ::: "memory")
#ifndef VC_BSS
#define VC_BSS __attribute__((section(".bench_bss")))
#endif

static struct {
    uint32_t ts[VC_N];
    uint16_t w[VC_N];
    volatile uint32_t wr, rd;
    volatile uint8_t on;
    uint32_t dropped, peak, sent;
    uint32_t pts[VC_NKEY][VC_PRE];
    uint16_t pw[VC_NKEY][VC_PRE];
    uint8_t pn[VC_NKEY], post[VC_NKEY];
} vc VC_BSS;

static void velocap_note(uint32_t key, uint32_t vel);
static void velocap_con(const char *p);                  

static inline void vc_put(uint32_t ts, uint32_t w)
{
    uint32_t n = vc.wr - vc.rd;
    if (n >= VC_N) {
        vc.dropped++;
        return;
    }
    vc.ts[vc.wr % VC_N] = ts;
    vc.w[vc.wr % VC_N] = (uint16_t)w;
    VC_BARRIER();
    vc.wr++;
    if (n + 1u > vc.peak)
        vc.peak = n + 1u;
}

static inline void velocap_reading(uint32_t key, uint32_t adc, uint32_t drive, uint32_t ts)
{
    uint32_t w, i;
    if (!vc.on || key >= VC_NKEY)
        return;
    w = adc | drive << 10 | key << 11;
    if (adc < 900u || drive) {
        if (!vc.post[key]) {
            for (i = VC_PRE - vc.pn[key]; i < VC_PRE; i++)
                vc_put(vc.pts[key][i], vc.pw[key][i]);
            vc.pn[key] = 0;
        }
        vc.post[key] = VC_POST;
        vc_put(ts, w);
    } else if (vc.post[key]) {
        vc.post[key]--;
        vc_put(ts, w);
    } else {
        for (i = 0; i + 1u < VC_PRE; i++) {
            vc.pts[key][i] = vc.pts[key][i + 1u];
            vc.pw[key][i] = vc.pw[key][i + 1u];
        }
        vc.pts[key][VC_PRE - 1u] = ts;
        vc.pw[key][VC_PRE - 1u] = (uint16_t)w;
        if (vc.pn[key] < VC_PRE)
            vc.pn[key]++;
    }
}
