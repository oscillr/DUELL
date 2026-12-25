/* SPDX-License-Identifier: GPL-3.0-only
 * SMK-37 Pro port: Copyright (C) 2026 M. Geisler (genkigenki/makkuro) */
#pragma once
#include <stdint.h>

#define SMK_PW_ST 2
#define SMK_PW_DEAD 12
#define SMK_PW_SPAN0 80
#define SMK_PW_DRIFT_MS 250u

typedef struct {
    int32_t pc, plo, phi;
    uint32_t drift_ms;
} smk_pw_t;

static int32_t smk_pw_bend(smk_pw_t *w, int32_t p, uint32_t now_ms)
{
    int32_t d, b, up, dn;
    if (!w->pc) {
        w->pc = p ? p : 1;
        w->plo = p - SMK_PW_SPAN0;
        w->phi = p + SMK_PW_SPAN0;
        w->drift_ms = now_ms;
    }
    if (p < w->plo)
        w->plo = p;
    if (p > w->phi)
        w->phi = p;
    d = p - w->pc;
    if (d > -SMK_PW_DEAD && d < SMK_PW_DEAD) {
        if (now_ms - w->drift_ms >= SMK_PW_DRIFT_MS) {
            w->pc += d > 0 ? 1 : d < 0 ? -1 : 0;
            w->drift_ms = now_ms;
        }
        return 0;
    }
    w->drift_ms = now_ms;
    up = w->phi - w->pc - SMK_PW_DEAD;
    dn = w->pc - w->plo - SMK_PW_DEAD;
    b = d > 0 ? (d - SMK_PW_DEAD) * (SMK_PW_ST * 4096) / (up > 1 ? up : 1)
              : (d + SMK_PW_DEAD) * (SMK_PW_ST * 4096) / (dn > 1 ? dn : 1);
    return b < -SMK_PW_ST * 4096 ? -SMK_PW_ST * 4096 : b > SMK_PW_ST * 4096 ? SMK_PW_ST * 4096 : b;
}
