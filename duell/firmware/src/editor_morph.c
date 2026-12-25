/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 DUELL contributors */
enum { ED_MORPH = 90, ED_MORPH_CHANGED = 91, ED_MORPH_ROLL = 92 };
static struct { uint8_t on, sent[NSHOWN]; uint16_t t; } ed_mf;
static int ed_morph_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint32_t pi;
    if (cmd == ED_MORPH_ROLL) {
        uint32_t r;
        if (n != 2u || a[0] >= NSHOWN || a[1] > 3u)
            return 0;
        r = morph_do(a[1] < 2u ? MQ_ROLL : MQ_UNDO, morph_mask(a[0]), a[1] & 1u);
        ui_say(a[1] < 2u ? "ROLLED " : r ? "UNDO " : "NO UNDO ", (a[1] & 1u) ? "B" : "A");
        ui.force = 1;
        ed_b(a[0]);
        ed_b(a[1]);
        ed_b(a[1] < 2u || r ? 1u : 0u);
        return 1;
    }
    if (cmd != ED_MORPH || n < 1u || n > 2u || a[0] >= NSHOWN || (n == 2u && a[1] > 127u))
        return 0;
    if (n == 2u) {
        morph_do(MQ_FADER, morph_mask(a[0]), a[1]);
        ui.force = 1;
    }
    ed_mf.on = 1;
    for (pi = 0; pi < NSHOWN; pi++)
        ed_mf.sent[pi] = (uint8_t)morph_fader_of(pi);
    ed_b(a[0]);
    ed_b(ed_mf.sent[a[0]]);
    return 1;
}
static void ed_morph_sync(uint32_t now)
{
    uint32_t pi, f;
    if (!ed_mf.on || (uint16_t)(now - ed_mf.t) < 20u)
        return;
    for (pi = 0; pi < NSHOWN; pi++) {
        f = morph_fader_of(pi);
        if (f == ed_mf.sent[pi] || !ed_room())
            continue;
        ed_mf.sent[pi] = (uint8_t)f;
        ed_mf.t = (uint16_t)now;
        ed_begin(ED_MORPH_CHANGED);
        ed_b(pi);
        ed_b(f);
        ed_send();
    }
}
