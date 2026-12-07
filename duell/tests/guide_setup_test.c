/* SPDX-License-Identifier: GPL-3.0-only */
/* HANDOFF_V2 item 109: the first-start SETUP questions (ui_guide.c): K1..K4 and SELECT each step the option, no HOME message on a turn.
 * DUELL 1.3 (owner 2026-11-15): SETUP 1/5 asks the device (KEYS, CIRCUIT TRACKS, MPC/FORCE: the MIDI PRESET), SETUP 2/5 the mode with the device's mode
 * recommended and ticked; DUELL 1.6 (owner 2026-12-06): SETUP 1 splits KEYS OR OTHER MIDI into ITS OWN KEYS and OTHER MIDI, SETUP 3 asks CHORDS (KNOB 1) and
 * ARP (KNOB 2), ON or OFF (no RECOMMENDED pill: CHORDS OFF is picked for every MIDI device), set in MENU > MODULES when it is left; the legend in fixed places (OCT- BACK left, HOME middle, OCT+ right; a key with no job on that page has no word: no BACK on
 * 1/5, no HOME on the last page); the GUIDE pages (info) and the copy in SETTINGS keep their behaviour. */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static int bad;
static void expect(const char *w, int ok) { printf("guide_setup: %-100s %s\n", w, ok ? "ok" : "FAIL"); bad += !ok; }
static void open_at(uint32_t pg, uint32_t menu) { ui.menu = 0; guide_open(menu); ui.guide = (uint8_t)pg; ui.msg_t = 0; ui.msg[0] = 0; frames(100); }
static int legend(const char *a0, const char *a1, const char *a2)   /* the three places' words (0: that key has no word there) */
{
    const char *w[3] = {a0, a1, a2};
    uint32_t i;
    if (guide_kh[0].key != KC_OCTDN || guide_kh[1].key != KC_HOME || guide_kh[2].key != KC_OCTUP)
        return 0;
    for (i = 0; i < 3u; i++)
        if ((w[i] == 0) != (guide_kh[i].act == 0) || (w[i] && strcmp(w[i], guide_kh[i].act)))
            return 0;
    return 1;
}
int main(void)
{
    uint32_t k;
    const uint32_t K[5] = {EN_K1, EN_K2, EN_K3, EN_K4, EN_SELECT};   /* (owner 2026-11-16: every knob and SELECT choose; the knobs never turn pages) */
    ui_power_on();
    open_at(1, 0);
    for (k = 0; k < 5; k++) {
        guide_pick[0] = 2;
        turn(K[k], 1);  expect("SETUP 1/6: right steps MPC/FORCE -> OTHER MIDI (the last)", guide_pick[0] == 3u && ui.guide == 1u);
        turn(K[k], 1);  expect("  .. stops at the last option", guide_pick[0] == 3u);
        turn(K[k], -1); turn(K[k], -1); turn(K[k], -1); turn(K[k], -1); expect("  .. left steps to ITS OWN KEYS and stops", guide_pick[0] == 0u && ui.guide == 1u);
    }
    turn(EN_PRESET, 1); turn(EN_ALGO, 1);
    expect("SETUP 1/6: no HOME message from any knob", ui.msg_t == 0u);
    /* the device sets the MIDI PRESET and ticks its mode on 2/6 and its CHORDS on 3/6 */
    {
        static const uint32_t PRE[4] = {MPRE_STANDARD, MPRE_CIRCUIT, MPRE_MPC, MPRE_STANDARD}, REC[4] = {0u, 2u, 1u, 0u}, RCH[4] = {0u, 1u, 1u, 1u};   /* OWN KEYS LAYER CHORDS ON,
                                                                                                                                          * CIRCUIT TRACKS DUEL OFF, MPC/FORCE STEREO OFF, OTHER MIDI (last, owner 2026-12-06) LAYER OFF */
        for (k = 0; k < 4u; k++) {
            open_at(1, 0);
            guide_pick[0] = (uint8_t)k;
            press(B_OCTUP);
            frames(8);
            expect("SETUP 1/6 -> 2/6: the device's MIDI PRESET is set, its mode ticked and RECOMMENDED, its CHORDS ticked", ui.guide == 2u && mac_preset_get() == PRE[k] && guide_pick[1] == REC[k] &&
                   guide_rec_mode() == REC[k] && guide_pick[2] == RCH[k] && guide_rec_chords() == RCH[k] && guide_pick[3] == 0u);
        }
    }
    /* SETUP 3: KNOB 1 CHORDS, KNOB 2 ARP; leaving it sets MENU > MODULES */
    open_at(3, 0); guide_pick[2] = 0; guide_pick[3] = 0;
    turn(EN_K1, 1); expect("SETUP 3/6: KNOB 1 right picks CHORDS OFF, the arp untouched", guide_pick[2] == 1u && guide_pick[3] == 0u && ui.guide == 3u);
    turn(EN_K2, 1); expect("  .. KNOB 2 right picks ARP OFF", guide_pick[2] == 1u && guide_pick[3] == 1u && ui.guide == 3u);
    turn(EN_K1, -1); expect("  .. KNOB 1 left: CHORDS ON", guide_pick[2] == 0u && guide_pick[3] == 1u);
    turn(EN_SELECT, 1); expect("  .. SELECT picks CHORDS (OFF)", guide_pick[2] == 1u);
    turn(EN_PRESET, 1); turn(EN_ALGO, 1);
    expect("SETUP 3/6: no HOME message from any knob", ui.msg_t == 0u);
    mods_run_put(0u, 1u); chords_put(1u);
    press(B_OCTUP); frames(8);
    expect("SETUP 3/6 -> 4/6: MENU > MODULES CHORDS OFF and ARP OFF are set, the chord plays no more", ui.guide == 4u && !chords_on_get() && chords_off && mods_run_get(0u) == 0u);
    open_at(3, 0); guide_pick[2] = 0; guide_pick[3] = 0; press(B_OCTUP); frames(8);
    expect("  .. ON / ON: CHORDS ON, ARP ON (FOLLOWS PATCH)", ui.guide == 4u && chords_on_get() && !chords_off && mods_run_get(0u) == 1u);
    mods_run_put(0u, 2u);
    open_at(3, 0); guide_pick[2] = 0; guide_pick[3] = 0; press(B_OCTUP); frames(8);
    expect("  .. ARP ON keeps a KEEPS RUNNING as it is", mods_run_get(0u) == 2u);
    mods_run_put(0u, 1u);
    /* the CHORD page: a chord picked while CHORDS is OFF switches it ON again */
    chords_put(0u); frames(8);
    TSEL->p[P_CHRD] = 0;
    chords_wake(P_CHRD, 3);
    expect("CHORDS OFF, a chord picked on a CHORD page: CHORDS ON again, the header says it", chords_on_get() && ui.msg_t && str_eq(ui.msg, "MODULES: CHORDS ON"));
    chords_put(0u); ui.msg_t = 0;
    chords_wake(P_CHRD, 0);
    expect("  .. the chord set to OFF: CHORDS stays OFF", !chords_on_get() && !ui.msg_t);
    chords_put(1u);
    open_at(2, 0);
    for (k = 0; k < 5; k++) {
        guide_pick[1] = 0; turn(K[k], 1); expect("SETUP 2/6: right steps LAYER -> STEREO", guide_pick[1] == 1u && ui.guide == 2u);
        turn(K[k], -1); expect("  .. left back to LAYER", guide_pick[1] == 0u);
    }
    turn(EN_PRESET, 1); turn(EN_ALGO, 1);
    expect("SETUP 2/6: no HOME message from any knob", ui.msg_t == 0u);
    open_at(2, 0); guide_pick[1] = 2; press(B_OCTUP); frames(8);
    expect("SETUP 2/6 -> 3/6: DUEL is the mode asked for", ui.guide == 3u && duell_mode_req == DM_SPLIT);
    open_at(4, 0); turn(EN_K2, 1);
    expect("GUIDE 4/6 (info page): K2 changes no pick, says HOME closes the guide", ui.msg_t && str_eq(ui.msg, GUIDE_KNOB_MSG) && ui.guide == 4u);
    open_at(2, 0); guide_pick[1] = 1; turn(EN_K1, 1); frames(8);
    expect("KNOB 1 right on SETUP 2/5: the next option, the same page (the knobs never turn pages)", ui.guide == 2u && guide_pick[1] == 2u);
    turn(EN_K1, -1); turn(EN_K1, -1); frames(8);
    expect("KNOB 1 left: the options back, the same page", ui.guide == 2u && guide_pick[1] == 0u);
    open_at(5, 0); turn(EN_K1, 1); frames(8);
    expect("GUIDE 5/6 (info page): KNOB 1 turns no page, says HOME closes the guide", ui.guide == 5u && ui.msg_t && str_eq(ui.msg, GUIDE_KNOB_MSG));
    open_at(4, 1); guide_pick[0] = 1; guide_pick[1] = 1; guide_pick[2] = 1; guide_pick[3] = 0; turn(EN_K2, 1);
    expect("SETTINGS > SYSTEM > GUIDE copy (no questions): K2 picks nothing", guide_pick[0] == 1u && guide_pick[1] == 1u && guide_pick[2] == 1u && guide_pick[3] == 0u);
    open_at(1, 0); ui.force = 1; guide_draw();
    expect("legend SETUP 1/6: HOME SKIP, OCT+ NEXT, no BACK", legend(0, "SKIP", "NEXT"));
    open_at(2, 0); ui.force = 1; guide_draw();
    expect("legend SETUP 2/6: OCT- BACK, HOME SKIP, OCT+ NEXT", legend("BACK", "SKIP", "NEXT"));
    open_at(3, 0); ui.force = 1; guide_draw();
    expect("legend SETUP 3/6: OCT- BACK, HOME SKIP, OCT+ NEXT", legend("BACK", "SKIP", "NEXT"));
    open_at(GUIDE_N, 0); ui.force = 1; guide_draw();
    expect("legend GUIDE 6/6 (the last page): OCT- BACK, OCT+ FINISH, no HOME", legend("BACK", 0, "FINISH"));
    open_at(4, 1); ui.force = 1; guide_draw();
    expect("legend SETTINGS' copy 1/3: HOME CLOSE, OCT+ NEXT, no BACK", legend(0, "CLOSE", "NEXT"));
    open_at(GUIDE_N, 1); ui.force = 1; guide_draw();
    expect("legend SETTINGS' copy 3/3: OCT- BACK, OCT+ FINISH, no HOME", legend("BACK", 0, "FINISH"));
    printf("guide_setup: %s\n", bad ? "FAILED" : "ALL OK");
    return bad != 0;
}
