/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 DUELL contributors */
/* The MORPH faders for the editor (web/EDITOR_PROTOCOL.md "MORPH fader"; INFO 5C 01 1, bit 0 = commands 90 and 91). Owner 2026-11-26: the editor's MORPH
 * control as L/RRY's (its editor_morph.c, 2026-11-24), one per part: A and B at the fader's ends. The fader is the unit's own (morph.c mph[part].fader): the MORPH
 * page's knob, CC 70, the MOD WHEEL and the MIDI MAP move the same one, and a move from the editor acts on the parts the unit's fader would (morph_mask: BOTH
 * moves both). Edits follow the unit's rule (ed_put): at 127 a value is set in End B, anywhere else in the patch (A).
 *   90 MORPH   part              -> part, fader 0..127
 *              part, fader 0..127 -> part, fader as held (set as the page's knob sets it: morph_do MQ_FADER; the pages, the header capsules and every pushed value follow)
 *              anything else: no reply
 *   91 MORPH_CHANGED (push, while watched, only after the editor has sent a MORPH): part, fader, when it moved on the unit (the knob, MIDI, a sound load); 20 ms apart
 *   92 MORPH_ROLL  part, op 0..3 -> part, op, done: the MORPH page's ROLL and UNDO (owner yes 2026-11-22, "the editor sets everything": the MORPH fader and ROLL), as the page's
 *              KNOB 2 / 3 do them (ui_input.c morph_act, its message on the screen): op 0 ROLL A, 1 ROLL B, 2 UNDO A, 3 UNDO B, on the parts the page's knobs act on (morph_mask);
 *              done: 1 (an UNDO that found nothing to undo: 0); anything else: no reply */
enum { ED_MORPH = 90, ED_MORPH_CHANGED = 91, ED_MORPH_ROLL = 92 };
static struct { uint8_t on, sent[NSHOWN]; uint16_t t; } ed_mf;   /* on: the editor follows the faders; sent: each fader as it knows it */
static int ed_morph_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint32_t pi;
    if (cmd == ED_MORPH_ROLL) {
        uint32_t r;
        if (n != 2u || a[0] >= NSHOWN || a[1] > 3u)
            return 0;
        r = morph_do(a[1] < 2u ? MQ_ROLL : MQ_UNDO, morph_mask(a[0]), a[1] & 1u);
        ui_say(a[1] < 2u ? "ROLLED " : r ? "UNDO " : "NO UNDO ", (a[1] & 1u) ? "B" : "A");   /* (the page's message, as morph_act) */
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
        ui.force = 1;                                   /* (the page and the header capsules: A, or B at 127) */
    }
    ed_mf.on = 1;
    for (pi = 0; pi < NSHOWN; pi++)
        ed_mf.sent[pi] = (uint8_t)morph_fader_of(pi);   /* (BOTH may have moved the other part too: that one is known as well) */
    ed_b(a[0]);
    ed_b(ed_mf.sent[a[0]]);
    return 1;
}
/* ed_sync (main loop, while watched): a fader moved on the unit */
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
