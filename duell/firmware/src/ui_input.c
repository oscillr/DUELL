/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca UI input: LEDs, knobs and buttons, SEQ step entry, panel setup. */
#include "ui_name.c"                                    /* NAME: naming user presets and projects */
/* ----------------------------------------------------------- LEDs --- */
/* The LED picture is built off-line and copied one byte per column: clearing
 * and relighting would let the 10 kHz scan catch the dark gap and flicker. */
static uint8_t led_pos[41];                        /* (col << 3) | row bit, 0xFF = none */

#if BOARD_SMK37
static void smk_leds(const uint8_t *lit, int playing);   /* (smk_ui.c) */
static uint32_t smk_buttons(uint32_t pressed);
static void smk_ui_poll(void);
static void led_pos_init(void)                     /* the SMK-37: LED i = button i, a bit each in the picture */
{
    uint32_t id;
    for (id = 0; id < 41u; id++)
        led_pos[id] = id < SMK_NLED ? (uint8_t)id : 0xFFu;
}
#else
static void led_pos_init(void)
{
    uint32_t id, p, r;
    for (id = 0; id < 41u; id++) {
        led_pos[id] = 0xFF;
        for (p = 0; p < FM1_NCOL; p++)
            for (r = 1; r < 5u; r++)
                if (FM1_KEYMAP[r][p] == (int8_t)id)
                    led_pos[id] = (uint8_t)((p << 3) | r);
    }
}
#endif

static void led_put(uint8_t *nl, uint32_t id, int on)
{
    uint8_t q = led_pos[id];
    if (q != 0xFF && on)
        nl[q >> 3] |= (uint8_t)(1u << (q & 7u));
}

/* PLAY's second, green LED (its key-matrix LED is the red one): not in the key matrix (no key there), found on the hardware at column 8, row PA9 (bit 1) */
#define LED_PLAY_GREEN ((8u << 3) | 1u)
static void led_clear(uint8_t *nl, uint32_t id)
{
    uint8_t q = led_pos[id];
    if (q != 0xFF)
        nl[q >> 3] &= (uint8_t)~(1u << (q & 7u));
}

static const uint8_t FAM_BTN[FAM_COUNT] = {B_HOME, B_ENV, B_LFO, B_FX, B_SCL, B_EDIT, B_GLO, B_SAVE,
                                           B_ARP, B_SEQ, B_HOME};   /* MIXER: HOME's (1.2); REC is transport */

static uint32_t cur_fam(void) { return cur_page()->fam; }

static int layer_set_open(void);                       /* (ui_layer.c) */
static int ly_keys(uint32_t l);                        /* (ui_layer.c: layer l takes the keys; 0: they stay notes, the QUICK EDIT layers) */
static void glo_knob(uint32_t k, int32_t s);            /* (ui_layer.c: GLO's MIXER page and QUICK GLO: KNOB 1 LEVEL 1, 2 LEVEL 2, 3 PAN 1, 4 PAN 2) */
/* the OCT LEDs, bit 0 OCT- lit, bit 1 OCT+ lit, OCT_BREATH OCT+ breathing (can be pressed: dark .. ~60 %,
 * hal/fm1_input.h fm1_led_breath, #119). In the dialogs and on action pages OCT- (back) is lit and OCT+ breathes
 * while it would do something; the menu: on a value row OCT- and OCT+ both breathe while that way has a value to go to,
 * on CALIBRATION / ABOUT OCT+ breathing alone (opens), in ABOUT OCT- lit (back); elsewhere the octave shift */
#define OCT_BREATH 4u
#define OCT_BREATH_DN 8u                                /* OCT- breathing (the menu: the previous value) */
/* (MOMENTARY, Felucca 1.2's LFO held + a knob = a temporary change, is gone in DUELL 0.2.9: LFO held is the QUICK LFO layer now,
 * ui_layer.c) */
static uint32_t oct_leds(void)
{
    if (name_on() && !ui.confirm && !ui.menu)           /* NAME: OCT- cancels, OCT+ (breathing) writes */
        return 1u | OCT_BREATH;
    if (layer_set_open())                               /* a SET layer: OCT- puts back (UNDO), OCT+ nothing */
        return 1u;
    if (ui.menu && !ui.confirm)                         /* DUELL 1.3: the list: OCT+ opens; a section, TEST, ABOUT, MIDI LEARN: OCT- back, lit; OCT+ opens a row that opens */
        return ui.menu == 6u ? OCT_BREATH : 1u | (ui.menu == 1u && !menu_valued(ui.menu_sel) ? OCT_BREATH : 0u);
    if (ui.confirm || act_cols())
        return 1u | (ui.confirm || act_ready() ? OCT_BREATH : 0u);
    return (song.octave < 0 ? 1u : 0u) | (song.octave > 0 ? 2u : 0u);
}

/* an ARP playing on any part flashes the ARP button on the beat, the bar's first beat longer: 1 lit, 0 dark,
 * 2 no ARP playing */
static uint32_t arp_led(void)
{
    uint32_t k, on = 0, b = beat_samples();
    for (k = 0; k < NPART; k++)
        on |= arp_mode(&trk[k]) && trk[k].nheld;      /* (0.2.14: as it plays now: MODULES' ARP OFF, no flash) */
    return !on ? 2u : beat_pos < (beat_n ? b / 6u : b / 2u);
}

/* Discussion #81: the keys of the notes MIDI IN (USB and TRS, routed by ROUT) holds on track t, bit k = key k: as
 * play_leds, where the keys play that note at the octave now, the lowest key that gives it; a note no key plays is
 * not shown. Read from midi_control.c's own state (midi_note_held: the notes each channel holds for the track, the
 * pedal's too, and the tones of MIDI chords): no state here; nothing to do while MIDI holds none of the track's */
static uint32_t midi_leds(const track_t *t)
{
    uint32_t k, note, m = 0, seen[4] = {0, 0, 0, 0};
    if (!midi_owners[trk_index(t)])
        return 0;
    for (k = 0; k < 27u; k++) {
        note = kb_map(t, k);
        if (note > 127u || ((seen[note >> 5] >> (note & 31u)) & 1u))
            continue;                                   /* (silent, or a lower key gives it) */
        seen[note >> 5] |= 1u << (note & 31u);
        m |= (uint32_t)midi_note_held(t, note) << k;
    }
    return m;
}

/* the keys of the notes the selected track's sequencer and ARP sound now (#38), bit k = key k: where the keys
 * play that note (kb_map: the octave, TRN, OFF-SCALE SNAP), the lowest key that gives it (SNAP
 * lets the keys beside a scale note give it too); a note no key plays is not shown. A snapshot of the ISR's seq_notes /
 * arp_note (arp_ch): no state of its own, nothing to do while nothing sounds */
static uint32_t play_leds(void)
{
    const track_t *t = TSEL;
    uint8_t s[4 + 4];
    uint32_t n = t->seq_n < 4u ? t->seq_n : 4u, i, k, note, used = 0, m = 0, hit;
    for (i = 0; i < n; i++)
        s[i] = t->seq_notes[i];
    if (t->arp_note)
        s[n++] = t->arp_note;
    for (i = 0; i < 3u; i++)                            /* (the ARP's CHORD) */
        if (t->arp_ch[i])
            s[n++] = t->arp_ch[i];
    for (k = 0; n && k < 27u; k++) {
        note = kb_map(t, k);
        for (i = 0, hit = 0; i < n; i++)
            if (s[i] == note && !((used >> i) & 1u)) {
                used |= 1u << i;
                hit = 1;
            }
        m |= hit << k;
    }
    return m | midi_leds(t);
}

/* Discussion #89: on SEQ > STEP (the piano roll) while stopped, the keys of the
 * notes stored in the cursor step, bit k = key k: as play_leds, where the keys play that note now (kb_map: the
 * octave, TRN, OFF-SCALE), the lowest key that gives it; a note no key plays is not shown, nor a REST step's. Playing,
 * the keys show what plays (play_leds) instead. Read from the step: no state of its own */
static uint32_t step_leds(void)
{
    const track_t *t = TSEL;
    const step_t *st;
    uint32_t i, k, note, used = 0, m = 0;
    if (ui.menu || ui.confirm || !song.seq_mode || cur_page()->graph != GR_ROLL || song.playing ||
        ui.cursor >= NSTEP)
        return 0;
    st = &t->step[ui.cursor];
    if (!st->n || st->time == ST_REST)
        return 0;
    for (k = 0; k < 27u; k++) {
        note = kb_map(t, k);
        for (i = 0; i < st->n && i < 4u; i++)
            if (st->note[i] == note && !((used >> i) & 1u)) {
                used |= 1u << i;
                m |= 1u << k;
            }
    }
    return m;
}

/* 1: the keys show a map of their own (NAME, a layer's map: SCL's scale, FX), lit or
 * dark; 0: the keys held and the notes playing, over the idle glow */
static int perf_leds_on(void) { return ui.perf && !ui.layer && !ui.menu && !ui.confirm && !name_on(); }   /* (PERFORM's map) */
static int keys_own(void)
{
    return (name_on() && !ui.menu) || ly_keys(ui.layer) || perf_leds_on();   /* (a QUICK EDIT layer: the keys play, as on the page) */
}

/* Discussion #127 (1.2), automatic since 0.2.5: while the GLOBAL scale (ROOT, SCALE; core.h) is not CHROMATIC the keys show it
 * (MENU > SCALE LEDS AUTO, the default; OFF takes it away): bit k = key k, as the keys play now: the note a key gives with
 * TRN (OFF-SCALE SNAP: the keys outside the scale play a scale note, so only these are lit; PLAY: they play as they are).
 * *root: the keys of the scale's root. None with CHROMATIC (every key is in the scale: nothing to tell apart; the keys are
 * as without it) */
static uint32_t scale_leds(uint32_t *root)
{
    const track_t *t = TSEL;
    uint32_t k, m = 0, r = 0, mask = scale_mask(t);
    int32_t pc;
    *root = 0;
    if ((ui_rec_prefs & (PREF_SCALE_LEDS_OFF >> 8)) || (mask & 0xFFFu) == 0xFFFu)
        return 0;
    for (k = 0; k < 27u; k++) {
        pc = 53 + (int32_t)k + t->p[P_TRANS];
        pc = ((pc - root_of(t)) % 12 + 12) % 12;
        m |= ((mask >> pc) & 1u) << k;
        r |= (uint32_t)(pc == 0) << k;
    }
    *root = r & m;
    return m;
}

static uint32_t song_leds(void);
/* MENU > ANIM IDLE (1.2, Discussion #135): after IDLE_LEDS_MS without panel input (ui.c scrn.idle: a button or key
 * pressed or held, a knob turned; what SCREEN OFF counts) the LEDs play the idle animation (hal/fm1_led_anim.h
 * fm1_idle_level: a soft light drifting over the keys and back, the buttons breathing with it; the scan draws it,
 * hal/fm1_input.h fm1_led_idle_start). Only with nothing going on: stopped (no count-in, no song, nothing armed or
 * waiting to start), no layer (held or locked), menu, dialog, NAME or UPDATE countdown, no key held or lit by the
 * selected track (MIDI IN notes), not with ANIM OFF. Any input ends it at once and is not swallowed (as SCREEN OFF's
 * wake would be): a key or a button down ends it in the scan before its next frame (the press acts as ever), a knob
 * here (the turn acts as ever); so does the transport starting (MIDI Start, the editor) or anything above. 1 = it has
 * the LEDs (ui_leds writes none). A dialog or the count-in count as input, as for SCREEN OFF (ui.c scr_frame) */
#define IDLE_LEDS_MS 60000u
static int idle_leds(void)
{
    int due = (ui_idle & 1u) && !(ui_prefs & PREF_ANIM_OFF) && !song.playing && !seq_counting() &&
              !song.rec && !transport_req && !ui.layer && !ui.lock && !ui.menu && !ui.confirm && !ui.uboot && !name_on() &&
              !(fm1_in.notes | fm1_in.buttons) && !panel_moved && !play_leds() && fm1_ms - scrn.idle >= IDLE_LEDS_MS;
    if (!due) {
        if (fm1_led_idle_on())
            fm1_led_anim_stop();
        return 0;
    }
    if (!fm1_led_anim_on())                            /* (not over the power-on sweep) */
        fm1_led_idle_start(settings_leds == LEDS_DIM || settings_leds == LEDS_DIM_LO);
    return fm1_led_idle_on();
}
/* CHORD live lighting (owner decision): in chord mode the keys of the notes the held keys' chords sound (ui_graph.c chord_sounding), bit k = key k: as midi_leds, where the
 * keys play that note now (kb_map: the octave, TRN, OFF-SCALE), the lowest key that gives it; a note no key plays (outside the 27 keys, or a chord tone OFF-SCALE SNAP moves the keys
 * away from) is not lit. Chord mode off: none (chord_sounding gives nothing). Main loop only */
static uint32_t chord_leds(void)
{
    const track_t *t = TSEL;
    uint32_t set[4], k, note, m = 0, seen[4] = {0, 0, 0, 0};
    if (!chord_sounding(set))
        return 0;
    for (k = 0; k < 27u; k++) {
        note = kb_map(t, k);
        if (note > 127u || ((seen[note >> 5] >> (note & 31u)) & 1u))
            continue;                                   /* (silent, or a lower key gives it) */
        seen[note >> 5] |= 1u << (note & 31u);
        m |= ((set[note >> 5] >> (note & 31u)) & 1u) << k;
    }
    return m;
}
/* the key LEDs, bit k = key k: NAME's keys, the layer's map, else the keys held and the notes
 * the selected track's sequencer, ARP and MIDI IN play, on STEP while stopped the cursor step's notes (#89), in chord mode the held keys' chord notes (chord_leds) */
static uint32_t key_leds(uint32_t *br)                 /* (*br: a layer's keys that breathe, layer_leds) */
{
    uint32_t c;
    if (br)
        *br = 0;
    c = name_on() && !ui.menu ? name_leds() : ly_keys(ui.layer) ? layer_leds(br) :
        perf_leds_on() ? perf_key_leds(0) : (fm1_in.notes & ~kb_layer & ~kb_perf) | play_leds() | step_leds() | chord_leds();   /* (chord_leds: chord mode's other chord notes) */
    return c;
}

/* The LEDs: lit = active (the page's family, PLAY / REC running, the keys held or playing, a map's keys), the ARP
 * beat flashes, the ones that can be pressed breathe (#119: the open layer's button, OCT+ when it would act, a
 * layer's keys; dark .. ~60 % of lit and back, hal/fm1_input.h fm1_led_breath, in every mode: never a hard blink in
 * a dark room; LOW up to ~30 %, MEDIUM OFF MAX ~60 %; with LEDS OFF it is the only glow; MAX leaves it as it is,
 * between the dark active ones and the lit idle ones), every other button and key glows dim (#35: the
 * buttons of the black FM-1 can be found in the dark; hal/fm1_input.h fm1_led_dim, a short pulse each frame).
 * MENU > LEDS (names: OFF, LOW, MEDIUM, MAX; stored as before; the levels are one table, hal/fm1_input.h "THE LED LEVELS"):
 * MEDIUM (default) the idle ones at the mid level (lit 1 frame in 4, 25 %), LOW the minimum glow (~1/60, fm1_led_dim_level),
 * OFF no glow (as 1.0); MAX turns it around, as the stock firmware: the idle ones fully lit, the
 * active ones dark, no glow (the ARP beat: lit / dark). The keys' own maps (keys_own) stay lit or dark in every mode: their
 * dark keys read as dark. (DUELL 0.2.14: the DRUM grid's beat LEDs, and the HAL's high level they used, are gone.) 0.2.5, SCALE LEDS AUTO (scale_leds; the scale not CHROMATIC, not over a map of the keys' own): the keys outside the scale are completely dark with OFF-SCALE SNAP (they play a scale note) and glow
 * with PLAY (they play as they are), the scale's keys are lit at one level (fm1_led_scl), the root's at a higher one,
 * steady at full power (fm1_led_root; 0.2.11), and a key held or playing pulsing at ~0.9 Hz (fm1_led_ktop).
 * 0.2.9 rev. 2 (owner: LEDS is one brightness for everything, the keys too): the keyboard's levels per LEDS mode, KEY_LV
 * (/240 of lit; hal/fm1_input.h fm1_led_key_levels). 0.2.11 (owner): the root is lit at the mode's top level, STEADY; a key
 * held or playing (keys, arp, sequencer, chord), with a scale and without, PULSES from that top level down to a still-bright
 * trough (MAX, whose active keys are dark: from dim to dark); out < scale < trough < root = peak, about 1.4x or more apart.
 * Each picture is built off-line and copied one byte per column, the
 * glow first: an LED going from lit to dim never has a dark frame */
/* THE KEYBOARD'S LEVELS (one table, /240 of lit: 24 = 1 frame in 10, 60 = 1 in 4, 120 = 1 in 2, 240 = lit), per LEDS mode
 * (its stored value): the keys out of the scale with OFF-SCALE PLAY (0: the glow, ~1.7 %; SNAP: dark in every mode), the
 * scale's keys, the root's (steady), a key held or playing: its pulse's peak and trough (TOP, LOW) */
enum { KL_OUT, KL_SCL, KL_ROOT, KL_TOP, KL_LOW };
static const uint8_t KEY_LV[LEDS_COUNT][5] = {
    {0u, 50u, 240u, 240u, 168u},                        /* MEDIUM: the glow, 21 %, root 100 %, played 100 % .. 70 % */
    {30u, 168u, 240u, 60u, 0u},                         /* MAX:    12.5 %, 70 %, root 100 %, played 25 % .. dark (inverted) */
    {0u, 60u, 240u, 240u, 168u},                        /* OFF:    the glow, 25 %, root 100 %, played 100 % .. 70 % */
    {0u, 40u, 120u, 120u, 84u},                         /* LOW:    the glow, 17 %, root 50 %, played 50 % .. 35 % */
};
static int rec_is_hold(void);                           /* (below: REC as the HOLD switch) */
static int hold_any(void);
static void ui_leds(void)
{
    uint8_t nl[FM1_NCOL] = {0}, nd[FM1_NCOL] = {0}, own[FM1_NCOL] = {0}, nb[FM1_NCOL] = {0};
    uint8_t nm[FM1_NCOL] = {0}, sh[FM1_NCOL] = {0}, sl[FM1_NCOL] = {0}, so[FM1_NCOL] = {0};
    uint8_t pm[FM1_NCOL] = {0}, rl[FM1_NCOL] = {0}, pk[FM1_NCOL] = {0}, nt[FM1_NCOL] = {0};
    uint32_t k, c, br, sc, sr = 0, pmid = 0;
    uint32_t fam = cur_fam(), mode = settings_leds < LEDS_COUNT ? settings_leds : LEDS_DIM;
    const uint8_t *kv = KEY_LV[mode];
    int keys_map = keys_own();
    static uint8_t ready;
    if (idle_leds() || fm1_led_anim_on())              /* the idle animation, the power-on sweep have them (main.c */
        return;                                         /* boot_leds) */
    if (!ready) {
        led_pos_init();
        ready = 1;
    }
    if (!ui.layer || FAM_BTN[fam] != layer_btn())
        led_put(nl, panel.btn[FAM_BTN[fam]], 1);
    if ((k = arp_led()) != 2u && (!ui.layer || layer_btn() != B_ARP))
        led_put(nl, panel.btn[B_ARP], FAM_BTN[fam] == B_ARP ? !k : (int)k);   /* (on ARP's page: dark flashes) */
    if (ui.layer)                                       /* the layer's button breathes while its map is up */
        led_put(nb, panel.btn[layer_btn()], 1);
    if (rec_is_hold())                                  /* REC is the HOLD switch here (rec_is_hold): its LED shows the HOLD */
        led_put(nl, panel.btn[B_REC], hold_any());
    else
        led_put(nl, panel.btn[B_REC], song.rec != 0u && ui.layer != LAYER_REC);   /* (its layer: it breathes) */
    k = oct_leds();
    led_put(nl, panel.btn[B_OCTDN], (int)(k & 1u));
    led_put(nl, panel.btn[B_OCTUP], (int)((k >> 1) & 1u));
    led_put(nb, panel.btn[B_OCTUP], (int)(k & OCT_BREATH));
    led_put(nb, panel.btn[B_OCTDN], (k & OCT_BREATH_DN) != 0u);
    c = key_leds(&br);
    sc = keys_map ? 0u : scale_leds(&sr);               /* SCALE LEDS: the scale's keys glow, the root's brighter */
    if (perf_leds_on())
        (void)perf_key_leds(&pmid);                     /* PERFORM: the row markers (steady, the in-scale level); lit: held */
    for (k = 0; k < 27u && !BOARD_SMK37; k++) {     /* (the SMK-37 has no key LEDs: its ids 14..17 are buttons) */
        uint32_t in = (sc >> k) & 1u, rt = (sr >> k) & 1u, idle = !((c >> k) & 1u);
        led_put(keys_map ? own : pk, 14u + k, (int)((c >> k) & 1u));   /* (held / playing: the mode's held level, below) */
        led_put(nd, 14u + k, !keys_map && !sc);   /* (the scale display: no glow) */
        led_put(nb, 14u + k, (int)((br >> k) & 1u));
        led_put(pm, 14u + k, (int)((pmid >> k) & 1u));
        if (!sc)
            continue;
        led_put(sh, 14u + k, in && !rt && idle);        /* in the scale, the root (KEY_LV; held: pk) */
        led_put(rl, 14u + k, rt && idle);
        led_put(kv[KL_OUT] ? sl : so, 14u + k, !in && idle && offscale_g == OS_PLAY);   /* OFF-SCALE PLAY: out of the scale, the glow or a level */
    }
    for (k = 0; k < NB; k++)
        led_put(nd, panel.btn[k], 1);
    led_clear(nd, panel.btn[B_PLAY]);                   /* PLAY's own LED (red) has no idle glow: it is lit only while running (below) */
    for (c = 0; c < FM1_NCOL; c++) {
        if (mode == LEDS_INV)                           /* MAX: the active ones dark, the rest lit */
            nl[c] = (uint8_t)(nd[c] & ~(nl[c] | pk[c]));
        if (mode == LEDS_DIM) {                         /* MEDIUM: the idle ones at the mid level (1 frame in 4, no glow) */
            nm[c] = nd[c];
            nd[c] = 0;
        } else if (mode != LEDS_DIM_LO) {               /* LOW: the glow; OFF, MAX: no glow (nothing at the mid level) */
            nd[c] = 0;
        }
        nm[c] &= (uint8_t)~(nb[c] | own[c]);
        nl[c] |= own[c];                                /* (the keys' own maps: lit in every mode) */
        nt[c] = (uint8_t)(pk[c] & ~nb[c]);              /* the keys held or playing: pulsing (0.2.11; MAX: dim..dark, its inversion above) */
        nd[c] |= so[c];                                 /* (the scale display's keys out of the scale: the glow, or) */
        sh[c] |= (uint8_t)(pm[c] & ~nl[c]);             /* PERFORM's row markers: the in-scale level in every mode (none inverted) */
        nd[c] &= (uint8_t)~nt[c];                       /* (no glow or mid frames under the pulse) */
        nm[c] &= (uint8_t)~nt[c];
        nl[c] &= (uint8_t)~nb[c];                       /* breathing: neither lit (MAX's idle) nor the glow */
        nd[c] &= (uint8_t)~nb[c];
    }
    /* PLAY / STOP (DUELL 0.2.10, owner): GREEN while stopped (a press plays), RED while playing, and while counting in on each beat (a press
     * stops). Two LEDs in the button, each lit or dark only (no dimmer in the hardware picture); in every LEDS mode, MAX too */
#if BOARD_SMK37
    led_clear(nl, panel.btn[B_PLAY]);
    if (oct_leds() & OCT_BREATH)                        /* (owner 2026-11-24: OCT+ blinks while it would confirm, a LOAD / SAVE picked with a knob, a dialog;
                                                           the SMK-37's LEDs cannot breathe: on / off, ~2 Hz) */
        led_put(nl, panel.btn[B_OCTUP], (int)((fm1_ms >> 8) & 1u));
    smk_leds(nl, song.playing || (seq_counting() && cin_pos < click_beat_len() / 4u));
    (void)nb; (void)nd; (void)nm; (void)sh; (void)sl; (void)rl; (void)nt;
    return;
#endif
    if (song.playing || (seq_counting() && cin_pos < click_beat_len() / 4u))
        led_put(nl, panel.btn[B_PLAY], 1);
    else if (!seq_counting())
        nl[LED_PLAY_GREEN >> 3] |= (uint8_t)(1u << (LED_PLAY_GREEN & 7u));
    fm1_led_dim_level(mode == LEDS_DIM_LO);
    {   /* 0.2.11 the played keys' pulse follows the notes: with an arp sounding, the sequencer running or a count-in, one pulse a beat
         * (the tempo's beat, 150..2000 ms), phase-locked: the peak as the beat starts, the trough by the next one; else free, ~0.9 Hz */
        uint32_t b = beat_samples(), ms = b * 1000u / (uint32_t)FS, ph = b ? (uint32_t)beat_pos * 65536u / b : 0u;
        if (arp_led() != 2u || song.playing || seq_counting())
            fm1_led_pulse(ms, ph > 65535u ? 65535u : ph);
        else
            fm1_led_pulse(0u, 0xFFFFFFFFu);
    }
    fm1_led_key_levels(kv[KL_OUT], kv[KL_SCL], kv[KL_ROOT], kv[KL_TOP], kv[KL_LOW]);
    for (c = 0; c < FM1_NCOL; c++) {
        fm1_led_dim[c] = nd[c];
        fm1_led_breath[c] = nb[c];
        fm1_led_mid[c] = nm[c];
        fm1_led_kout[c] = sl[c];                        /* the keyboard's levels (the scale display's: idle keys only, none lit, */
        fm1_led_scl[c] = sh[c];                         /* breathing or the glow; the held keys' level) */
        fm1_led_root[c] = rl[c];
        fm1_led_ktop[c] = nt[c];
    }
    for (c = 0; c < FM1_NCOL; c++)
        fm1_led[c] = nl[c];
}

/* ---------------------------------------------------------- input --- */
/* Predictable hardware response (#23): each decoded detent is one value step; a fast turn keeps its full signed
 * detent count. MENU > KNOB ACCEL ON (#52, OFF by default) multiplies a fast turn of a wide value (range > 32, not a
 * list of names; the FX and GLO layers' knobs too, #126) by 2..4, by up to 8 over a range above 64. The main loop
 * reads the knobs many times a frame (main.c), so a read holds one detent as a rule: the speed is the time per
 * detent, ACC_RATE / ms -> 25 ms x2, 16 ms x3, 12 ms x4, 10 ms x5 .. 6 ms or less x8 (a flick: 12 detents in 120 ms
 * move a -100..100 FX macro ~50). Only the longer of this read's and the previous read's time counts, and only while
 * the turn goes on (both under ACC_GAP ms) in one direction: a slow turn, the first two detents of a turn, a single
 * quick detent (a bounce) and a reversal are one step per detent, and the sign is always the detents'.
 * ui.enc_t[role]: bits 0..23 the ms of its last read, bit 24 its direction (+1), 25..31 its ms per detent (127 slow) */
#define ACC_GAP 40u
#define ACC_RATE 50u
static int32_t accel(uint32_t role, int32_t s, int32_t range)
{
    uint32_t now = fm1_ms & 0xFFFFFFu, st = ui.enc_t[role], up = s > 0, pi = st >> 25, a, i, m = 1;
    if (!(ui_prefs & PREF_ACCEL) || range <= 32 || !s)
        return s;
    a = (uint32_t)(s < 0 ? -s : s);
    i = ((now - st) & 0xFFFFFFu) / a;                   /* ms per detent of this read */
    if (!st || ((st >> 24) & 1u) != up || i >= ACC_GAP)
        i = 127u;                                       /* a new turn, or reversed */
    else if (pi < ACC_GAP) {
        m = ACC_RATE / (i > pi ? i : pi ? pi : 1u);
        a = range > 64 ? 8u : 4u;                       /* (the cap) */
        m = m < 1u ? 1u : m > a ? a : m;
    }
    ui.enc_t[role] = now | up << 24 | (i ? i : 1u) << 25;
    return s * (int32_t)m;
}


/* SEQ > STEP's piano roll: where step recording writes */
static int roll_on(void)
{
    return !ui.menu && !ui.confirm && song.seq_mode && cur_page()->graph == GR_ROLL;
}

/* REC tap on every page: arm / disarm recording on the selected track without navigating; arming while stopped
 * starts the transport too (live recording), except on STEP's piano roll (1.2, Discussion #133): there it arms step
 * recording and the transport stays stopped: the keys write the cursor step (seq_entry), PLAY then records live.
 * Armed and playing, STEP's keys record live (at the play head) instead of writing the cursor step */
/* REC as the HOLD switch (0.2.9, owner). "Sequencer mode" is the sequencer's own pages and layer: a SEQ page open (STEP, PARAMETER LOCKS: family
 * FAM_SEQ, not on HOME or PERFORM) or the SEQ layer held; there REC arms / disarms recording as ever. On EVERY other page REC toggles
 * the selected part's HOLD (arp on: OFF <-> ARP, from ALL to OFF; arp off: OFF <-> ALL) and its LED shows the HOLD (ui_leds). A recording
 * already armed (song.rec) stays armed meanwhile; it is only armed / disarmed on the sequencer pages, and the header's REC mark shows it
 * on every page */
static int rec_is_hold(void)
{
    return !(ui.layer == LAYER_SEQ || (!ui.perf && !page_over && cur_page()->fam == FAM_SEQ));
}
/* the parts the keys play (0.2.11): LAYER both (seq.c key_on), DUEL and STEREO the selected part only. REC as HOLD acts on all of them */
static uint32_t hold_parts(void)
{
    return duell_mode == DM_LAYER ? 3u : 1u << song.sel;
}
static int hold_any(void)                               /* 1: any part the keys play has HOLD on */
{
    uint32_t m = hold_parts(), i;
    for (i = 0; i < 2u; i++)
        if (((m >> i) & 1u) && arp_hold(&trk[i]))      /* (0.2.14: as HOLD acts now: HOLD ARP with MODULES' ARP OFF latches nothing) */
            return 1;
    return 0;
}
static void rec_hold_tap(void)
{
    uint32_t m = hold_parts(), i, off = (uint32_t)hold_any();   /* one direction for all: any on -> all off, else all on */
    for (i = 0; i < 2u; i++) {
        track_t *t = &trk[i];
        if (!((m >> i) & 1u))
            continue;
        t->p[P_AHOLD] = (int16_t)(off ? 0 : arp_mode(t) != AM_OFF ? 1 : 2);   /* (its own arp state: ARP or ALL; 0.2.14: the arp as it plays
                                                         * now, so with MODULES' ARP OFF the keys latch: OFF <-> ALL) */
        motion_capture(t, P_AHOLD, t->p[P_AHOLD]);
    }
    ui_message(off ? "HOLD OFF" : "HOLD ON");
    ui.force = 1;
}
static int rec_tap(void)                                /* 1: the arming changed */
{
    uint8_t bit = (uint8_t)(1u << song.sel);
    if (rec_is_hold()) {
        rec_hold_tap();
        return 1;
    }
    song.rec ^= bit;
    ui.force = 1;                                     /* also refresh the status on MENU / ABOUT */
    if ((song.rec & bit) && !song.playing && !seq_counting() && roll_on()) {
        ui_message(ui_prefs2 & (PREF_CHORD_ADD >> 16) ? "KEYS ADD TO STEP" : "KEYS WRITE STEPS");   /* step recording:
                                                         * stopped, at the cursor (CHORD ENTRY ADD: adding) */
        return 1;
    }
    if ((song.rec & bit) && !song.playing && !seq_counting())
        transport_req = 1;
    if ((song.rec & bit) && cur_page()->graph == GR_ROLL)
        ui_message("KEYS RECORD LIVE");               /* (seq_entry pauses while armed and playing) */
    return 1;
}

/* live recording into the selected track now: the STEP page's key entry pauses meanwhile */
static int live_rec_sel(void)
{
    return ((song.rec >> song.sel) & 1u) && (song.playing || transport_req == 1u || seq_counting());
}

/* the OCT- / OCT+ dialog (ui_draw.c draws it); trk: the track or the slot it is about */
static void confirm_open(uint32_t kind, uint32_t trk)
{
    ui.confirm = (uint8_t)kind;
    ui.confirm_trk = (uint8_t)trk;
    ui.act = 0;
    ui.force = 1;
}

/* MENU > CONTROL > STEP PREVIEW ON (1.2, Discussion #169): on SEQ > STEP (the roll) with the transport
 * stopped, a move of the cursor by a knob (KNOB 1, PRESETS) sounds the step it lands on once,
 * on the selected track (seq.c seq_audition). Not while playing, counting in or in a song; step recording moving on
 * after its keys (seq_entry) does not.
 * OFF (the default): the cursor moves silently, as before */
static void cursor_move(int32_t c)
{
    cursor_set(c);
    if ((ui_prefs2 & (PREF_PREVIEW >> 16)) && !song.playing && !seq_counting() && transport_req != 1u &&
        song.seq_mode && cur_page()->graph == GR_ROLL)
        aud_req = (uint16_t)((uint32_t)ui.cursor << 8 | (song.sel + 1u));
}

/* ------------------------------------------------- parameter locks --- */
/* DUELL 1.0 (owner, change list B.8): while the selected part records (song.rec: the header's REC mark), a panel knob that
 * sets a lockable parameter records a PARAMETER LOCK (motion.c motion_knob_lock, reached through motion_capture, the one place
 * every page's knob edit goes through): stopped, on the step at the cursor; playing, on the step playing now. Record off: the
 * knobs only change the sound. SEQ > PARAMETER LOCKS is the list where a lock is changed, deleted or switched LOCK / AUTO.
 * Removed with it: the old gesture (hold a step's note on SEQ > STEP and turn a knob: lock_turn, with the page remembered in
 * ui.plk_src), its EDIT tap that cleared the held step's locks (lock_clear) and the held step's NUDGE on the PRESETS knob
 * (nudge_turn); NUDGE stays on PARAMETER LOCKS' NUDGE rows. The held step's cards (ui_draw.c) and the stub lock_held
 * that answered for them are removed too: no step is ever held for a lock now */

/* a panel knob's turn is applied between these two (ui_input's knob loop, the layers' knobs): motion.c records a lock when
 * the part records; one undo per knob gesture (SAVE held takes the locks back), as the old gesture had */
static uint8_t knob_rec_k;                              /* the knob turning (its undo tag) */
static void knob_rec_undo(track_t *t)
{
    motion_undo_take(t, 0x100u | knob_rec_k);
}
static void knob_rec_begin(uint32_t k)
{
    uint32_t len = (uint32_t)clamp(TSEL->p[P_SLEN], 1, NSTEP);
    knob_rec_k = (uint8_t)k;
    motion_knob_begin(ui.cursor < len ? ui.cursor : NSTEP, knob_rec_undo);
}
static void knob_rec_end(void)
{
    if (motion_knob_end())
        motion_undo_done(TSEL);
}

static void step_edit(uint32_t slot, int32_t steps)
{
    step_t *st = &TSEL->step[ui.cursor];
    uint32_t i;
    switch (slot) {
    case 0:                                               /* STEP: the cursor */
        cursor_move(ui.cursor + steps);
        break;
    case 1:                                               /* NOTE: transpose the step */
        if (!st->n) {
            st->note[0] = last_note;
            st->n = 1;
            st->time = ST_NOTE;
            break;
        }
        for (i = 0; i < st->n; i++)
            st->note[i] = (uint8_t)clamp(st->note[i] + steps, 1, 127);
        st->time = ST_NOTE;
        last_note = st->note[0];
        break;
    case 2:                                               /* TIME; a note's LEN (1.5: ui.c note_set_len) */
        if (step_on(st)) {
            uint32_t was = note_len(TSEL, ui.cursor), n;
            step_undo_take(TSEL, 0x2000u);                /* (a knob turned on: one undo, SAVE held) */
            n = note_set_len(TSEL, ui.cursor, (uint32_t)clamp((int32_t)was + steps, 1, NSTEP));
            motion_undo_done(TSEL);
            if (steps > 0 && n == was)
                ui_message(ui.cursor + n < (uint32_t)clamp(TSEL->p[P_SLEN], 1, NSTEP) ? "NOTE AHEAD" : "END OF PATTERN");
            break;
        }
        st->time = (uint8_t)clamp((int32_t)st->time + (steps > 0 ? 1 : -1), ST_NOTE, ST_REST);
        break;
    default: {                                            /* FLAG: - / ACC / SLD / A+S */
        uint32_t f = (st->flags & SF_ACCENT ? 1u : 0u) | (st->flags & SF_SLIDE ? 2u : 0u);
        f = (uint32_t)clamp((int32_t)f + (steps > 0 ? 1 : -1), 0, 3);
        st->flags = (uint8_t)((st->flags & ~(SF_ACCENT | SF_SLIDE)) | (f & 1u ? SF_ACCENT : 0u) | (f & 2u ? SF_SLIDE : 0u));
        break;
    }
    }
}

/* ------------------------------------------------------- MORPH (4b) --- */
/* HOME's MORPH pages (SPEC 3.4, 3.4a, 3.5; morph.c). MORPH (v3, 2026-10-11): KNOB 1 the fader 0..127 (A .. B), 2 ROLL
 * (a turn left past the detent rolls end A, right end B), 3 UNDO (a turn left past the detent undoes end A's last roll, right end B's),
 * 4 AMOUNT 0..100 %; SAVE held saves the patch (patch_save_ask; a
 * press of SAVE opens the SAVE pages as everywhere). MORPH SET: KNOB 1 SMART (right ON, left WILD), 2 ARP, 3 PITCH,
 * KNOB 4 an empty column (0.2.9: TARGET left the page, ALGORITHM's BOTH is it: algo_step below). Each control acts on the parts of
 * morph_mask: the selected part (ALGORITHM), or with BOTH both parts. MIDI's CCs (midi_control.c midi_morph) do the same
 * through the queue morph_poll runs, with the same messages */
#define MORPH_DET 3                                     /* detents a twist needs: one or two are a nudge, nothing */
#define MORPH_REST_MS 400u                              /* .. a knob at rest this long: the gesture is over */
/* the gesture of KNOB 2 ROLL (g 0) / KNOB 3 UNDO (g 1) / GLO's KNOB 1 MUTE 1 (g 2) / KNOB 2 MUTE 2 (g 3) turned s now: -1 / +1 when it fires (once), 0 not (yet). A nudge below the
 * detent left alone fades (the rest); a reversal starts anew; a gesture that fired swallows its further detents until
 * the knob rests, so one twist is one action however far it turns */
static int32_t gesture_det(uint32_t g, int32_t s, int32_t det)
{
    uint32_t now = fm1_ms;
    if (now - ui.mg.t[g] > MORPH_REST_MS) {             /* rested: a new gesture */
        ui.mg.acc[g] = 0;
        ui.mg.fired[g] = 0;
    } else if (ui.mg.acc[g] && (ui.mg.acc[g] < 0) != (s < 0)) {
        ui.mg.acc[g] = 0;                               /* reversed before the detent: it counts anew */
    }
    ui.mg.t[g] = now;
    if (ui.mg.fired[g])
        return 0;
    ui.mg.acc[g] = (int8_t)clamp(ui.mg.acc[g] + s, -det, det);
    if (ui.mg.acc[g] > -det && ui.mg.acc[g] < det)
        return 0;
    ui.mg.fired[g] = 1;
    ui.mg.acc[g] = 0;
    return s < 0 ? -1 : 1;
}
static int32_t morph_gesture(uint32_t g, int32_t s) { return gesture_det(g, s, MORPH_DET); }
/* the way a gesture is going (the card shows it): -1 / +1 while it builds up, 0 at rest or once it fired */
static int32_t morph_pending(uint32_t g)
{
    if (fm1_ms - ui.mg.t[g] > MORPH_REST_MS || ui.mg.fired[g] || !ui.mg.acc[g])
        return 0;
    return ui.mg.acc[g] < 0 ? -1 : 1;
}
static void morph_say_end(const char *a, uint32_t e) { ui_say(a, e ? "B" : "A"); }
/* ALGORITHM's message: the position alone, as the title with its triangle (owner 2026-11-25: "it should just say part 1 or part 2" with the triangle
 * towards the part; replaces the multi's name before it, 2026-11-18). pos 0 PART 1, 1 BOTH, 2 PART 2 */
static void algo_say(uint32_t pos)
{
    ui_say(pos == 1u ? MSG_ALB : pos ? MSG_AL2 : MSG_AL1, pos == 1u ? "BOTH" : pos ? "PART 2" : "PART 1");
}
/* an action on the parts of mask its message; from the page or MIDI */
static void morph_act(uint32_t kind, uint32_t mask, uint32_t v, uint32_t pi)
{
    uint32_t r;
    if (kind == MQ_TARGET && v < 2u)
        track_select(v);                                /* (a learned CC for MORPH TARGET, which has no shipped number: PART 1 / PART 2; BOTH keeps the part the other pages edit) */
    r = morph_do(kind, mask, v);
    if (kind == MQ_ROLL)
        morph_say_end("ROLLED ", v);
    else if (kind == MQ_UNDO)
        morph_say_end(r ? "UNDO " : "NO UNDO ", v);
    else if (kind == MQ_TARGET)                         /* (ALGORITHM's words: a learned MORPH TARGET CC is the same selector) */
        algo_say(v >= 2u ? 1u : v ? 2u : 0u);
    else if (kind == MQ_SMART)
        ui_message(v ? "SMART ON" : "WILD");
    else if (kind == MQ_ARP)
        ui_message(v ? "ARP ON" : "ARP OFF");
    else if (kind == MQ_PITCH)
        ui_message(v ? "PITCH ON" : "PITCH OFF");
}
/* ALGORITHM (0.2.9, owner 2026-10-14, "option A"): on the MORPH page (HOME 1/5) and in PERFORM a three-position selector,
 * PART 1, BOTH, PART 2 from left to right (a detent a step, stopping at the ends, no wrap); it is the morph's target (it replaced
 * MORPH SET's TARGET knob): BOTH = morph.target MT_BOTH, the morph (the MORPH page, PERFORM's K1 MORPH and ROLL A / B, MIDI's CCs)
 * acts on both parts. On every other page ALGORITHM picks PART 1 or PART 2 only, as before (algo_input); BOTH stays as it was
 * left for the MORPH page and PERFORM (one shared state). song.sel is always the last single part chosen: the part every other
 * page edits and shows (its badge alone, the screen's colour), the keys' part. DUELL 1.3.x (owner 2026-11-18): SAVED in the settings
 * (morph_settings), a power-on starts where it was left; a new unit / ERASE DATA starts on BOTH; a multi load never sets BOTH; a learned MORPH TARGET CC sets it (it is this selector's state; the shipped map has no number for it).
 * ALGO_BOTH_EDIT_HOOK (future, owner idea 2026-10-14, not built): BOTH on the edit pages, an edit moving both parts by the same
 * step (relative); algo_input and edit_param's call are where it would go. Today an edit changes song.sel's part only */
static uint32_t algo_pos(void) { return morph.target == MT_BOTH ? 1u : song.sel ? 2u : 0u; }   /* 0 PART 1, 1 BOTH, 2 PART 2 */
static void algo_step(int32_t s)
{
    uint32_t cur = algo_pos();
    int32_t nv = clamp((int32_t)cur + (s > 0 ? 1 : -1), 0, 2);
    if ((uint32_t)nv == cur)
        return;
    if (nv != 1)
        track_select(nv ? 1u : 0u);
    morph_do(MQ_TARGET, 0, nv == 1 ? 2u : 0u);
    algo_say((uint32_t)nv);
    ui.force = 1;
}
static void algo_input(int32_t s)
{
    if (ui.perf || cur_page()->graph == GR_MORPH || cur_page()->scope == SC_MACRO)   /* (PERFORM: its page, shown while ui.perf; DUELL 1.3.x (owner 2026-11-18): HOME's MACROS 1/2 and 2/2 too, they act on ALGORITHM's part(s): PART 1 / BOTH / PART 2 there as on MORPH. Before, they had PART 1 / PART 2 only and from BOTH a turn moved the edited part while BOTH stayed) */
        algo_step(s);
    else if (page_global(cur_page()) || cur_page()->scope == SC_MODE)   /* 0.2.24 (owner): a GLOBAL page edits no part: ALGORITHM does nothing there (it switched the highlight colour and nothing else); the MODE page counts as global (ui_draw.c screen_global) */
        return;
    else
        track_select((uint32_t)clamp((int32_t)song.sel + (s > 0 ? 1 : -1), 0, NSHOWN - 1));
}
static void morph_knob(uint32_t slot, int32_t s)
{
    uint32_t pi = song.sel, mask = morph_mask(pi);
    int32_t d;
    if (cur_page()->graph == GR_MORPHSET) {             /* SMART ARP PITCH: right on; KNOB 4 nothing (0.2.9: TARGET is ALGORITHM's BOTH) */
        uint32_t on = s > 0;
        if (slot == 0u && on != !(morph.cfg & MC_WILD))
            morph_act(MQ_SMART, mask, on, pi);
        else if (slot == 1u && on != ((morph.cfg & MC_ARP) != 0u))
            morph_act(MQ_ARP, mask, on, pi);
        else if (slot == 2u && on != ((morph.cfg & MC_PIT) != 0u))
            morph_act(MQ_PITCH, mask, on, pi);
        return;
    }
    switch (slot) {
    case 0:
        morph_act(MQ_FADER, mask, (uint32_t)clamp((int32_t)morph_fader_of(pi) + accel(EN_K1, s, 127), 0, 127), pi);
        break;
    case 1:                                             /* (v3: ROLL on KNOB 2, UNDO on 3, AMOUNT on 4) */
        if ((d = gesture_det(0, s, 1)) != 0)           /* (one detent: a roll is instant) */
            morph_act(MQ_ROLL, mask, d > 0, pi);
        break;
    case 2:
        if ((d = morph_gesture(1, s)) != 0)
            morph_act(MQ_UNDO, mask, d > 0, pi);
        break;
    default:
        morph_act(MQ_AMOUNT, mask, (uint32_t)clamp((int32_t)morph_amount_of(pi) + accel(EN_K4, s, 100), 0, 100), pi);
        break;
    }
}
/* AMOUNT and SMART / ARP / PITCH <-> the settings bytes (ui.c ui_morph_set, ui_morph_cfg; 1.3.x: bit 7 of the first byte is ALGORITHM's BOTH,
 * bit 7 of the second the selected part PART 2, read at power-on only): bytes changed from outside
 * (power-on, a settings import, the editor's restore) are read into the morph (and each part gets a fresh End B at that
 * AMOUNT and with those settings); a change made here is written into them and saved ~2 s after the last one (settings_save;
 * while playing it waits: project.c settings_poll), so a knob turned writes the flash once */
static uint32_t mset_dec(uint32_t b) { b &= 127u; return b && b <= 101u ? b - 1u : MORPH_AMOUNT_DEF; }
static uint32_t mset_enc(uint32_t a) { return a == MORPH_AMOUNT_DEF ? 0u : a + 1u; }
static void morph_settings(void)
{
    uint8_t *b = ui_morph_set, w[3];
    uint32_t pi;
    if (!ui.mset_ok || b[0] != ui.mset_seen[0] || b[1] != ui.mset_seen[1] || ui_morph_cfg != ui.mset_seen[2]) {
        if (!ui.mset_ok) {                              /* DUELL 1.3.x (owner 2026-11-18): power-on: ALGORITHM where it was left (b[0] bit 7 BOTH, b[1] bit 7 PART 2);
                                                         * a new unit / ERASE DATA has no settings: first_boot_poll sets BOTH */
            morph.target = (b[0] & 0x80u) ? MT_BOTH : MT_SELECTED;
            track_select((b[1] & 0x80u) ? 1u : 0u);
        }
        morph.cfg = (uint8_t)(ui_morph_cfg & MC_SET);
        for (pi = 0; pi < NSHOWN; pi++) {
            morph_part_t *mp = &mph[pi];
            uint32_t was = mp->n[0], a = mset_dec(b[pi]);
            mp->aset = mp->amount = (uint8_t)a;
            mp->apre = 1;
            morph_ready(pi);                            /* (first use: rebased and rolled at this AMOUNT) */
            if (was) {                                  /* (first use: the sound's own AMOUNT stands; the settings' is the player's own) */
                mp->amount = (uint8_t)a;
                morph_roll_cfg(pi, 1u, morph_new_seed(), a, morph_cfg_of(pi));
            }
        }
        ui.mset_seen[0] = b[0];
        ui.mset_seen[1] = b[1];
        ui.mset_seen[2] = ui_morph_cfg;
        ui.mset_ok = 1;
        return;
    }
    w[0] = (uint8_t)((morph.target == MT_BOTH ? 0x80u : 0u) | mset_enc(mph[0].n[0] ? mph[0].aset : MORPH_AMOUNT_DEF));   /* (bit 7: ALGORITHM on BOTH, 1.3.x) */
    w[1] = (uint8_t)((song.sel == 1u ? 0x80u : 0u) | mset_enc(mph[1].n[0] ? mph[1].aset : MORPH_AMOUNT_DEF));          /* (bit 7: the selected part is PART 2, 1.3.x) */
    w[2] = (uint8_t)(morph.cfg & MC_SET);
    if (w[0] != b[0] || w[1] != b[1] || w[2] != ui_morph_cfg) {
        b[0] = ui.mset_seen[0] = w[0];
        b[1] = ui.mset_seen[1] = w[1];
        ui_morph_cfg = ui.mset_seen[2] = w[2];
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    } else if (ui.mset_dirty && fm1_ms - ui.mset_t >= 2000u) {
        ui.mset_dirty = 0;
        settings_save();
    }
}
/* SAVE held, from any page (SPEC 3.5, 2026-10-15): the OVERWRITE #NN NAME? dialog for the selected part's sound: the slot it came from is
 * offered and K1 picks another (the slot is written and what it held is gone); with ALGORITHM's BOTH on the MORPH page both parts', each over its own
 * (0.2.9: not MORPH SET any more) (OCT+ saves: upreset.c patch_save_do; OCT- cancels). Every slot always holds something (a saved record or the
 * default sound), so this is the only way to save: no 'new' sound, no NAME screen, no 'full'. It replaces the undo of
 * the last load SAVE held was (ui.c undo_swap: still the EDIT layer's OCT-) */
static void patch_save_ask(void)
{
    if (cur_page()->graph == GR_PATS) {     /* PATTERNS (DUELL 0.2.2): the pattern slot picked, the part's pattern over it (the slot's */
        uint32_t ps = pat_pick();                       /* under its name; every slot holds a pattern) */
        confirm_open(CF_HOLD_PSLOT, ps);
        return;
    }
    if (cur_page()->graph == GR_SLOTS) {    /* MULTIS: the multi picked, the music over it under its name (an empty slot: NAME) */
        uint32_t k = (uint32_t)(song.g[G_SLOT] - 1) % MU_SLOTS;
        if (transport_busy())
            ui_message("STOP TO SAVE");
        else if (project_used(k))
            confirm_open(CF_HOLD_MULTI, k);
        else
            name_open(NK_PROJ_SAVE, k);
        return;
    }
    if (transport_busy()) {                             /* (up_put refuses too: no dialog to say so later) */
        ui_message("STOP TO SAVE");
        return;
    }
    if (cur_page()->graph == GR_BROWSE)
        pl_commit();                                    /* (an accelerated K1 step still waiting loads first) */
    {
        uint32_t trk2 = morph.target == MT_BOTH && cur_page()->graph == GR_MORPH ? 2u : song.sel;   /* (0.2.9: the MORPH page
                                                         * only, where the header shows both; was MORPH SET too) */
        if (trk2 >= 2u) {                               /* both parts, each over its own slot: the same slot twice would lose one */
            if (slot_home(&trk[0]) == slot_home(&trk[1])) {
                ui_message("SAME SLOT");
                return;
            }
        } else {
            ui.svs = (uint8_t)slot_home(&trk[trk2 % NTRK]);   /* K1 in the dialog picks another */
        }
        save_nm[0] = 0;
        confirm_open(CF_SAVE_OVER, trk2);
    }
}
/* every pass (before the screen's own input; the screen dark too): MIDI's queued actions in order, the settings */
static void morph_poll(void)
{
    uint32_t q[MQ_N], n = morph_pop(q), i;
    for (i = 0; i < n; i++) {
        uint32_t pi = (q[i] >> 8) & 0xFFu;
        if ((q[i] & 0xFFu) >= MQ_MAC0) {                /* DUELL 1.3: a MACRO's CC (TIMBRE .. KILL: ui_perform.c mac_cc) */
            mac_cc((q[i] & 0xFFu) - MQ_MAC0 + MAC_TIMBRE, pi, (q[i] >> 16) & 127u);
            continue;
        }
        morph_act(q[i] & 0xFFu, pi == MQ_PART_ALL ? (1u << NSHOWN) - 1u : morph_mask(pi), q[i] >> 16, pi);   /* (ALL: LAYER's wheel) */
    }
    morph_settings();
}

/* ------------------------------------------------------- MODE (step 5) --- */
/* HOME's MODE page (SPEC 5b.1): KNOB 1 the output MODE, a detent a mode (SPLIT, STEREO, LAYER from left to right; the
 * detents of one read at once: SPLIT -> LAYER in one change, one dip); KNOB 2 XFADE, KNOB 3 SPLIT, KNOB 4 nothing (item 157: BALANCE gone; item 158, owner: the cards
 * line up to the left, no gap in the knobs) (core.h mix_*).
 * The audio ISR takes it at its next block (seq.c mode_apply: every note let go; fx.c the mix's ~50 ms dip). A learned MIDI CC
 * sets it too (MODE has no shipped number: MIDI_MAP_DEFAULTS.csv) */
#define SPLIT_MID 67    /* SPLIT's stored value (note + 1) of the middle key: F#4 = note 66 = key 13 of F3 .. G5 (seq.c kb_raw at octave 0) */
static void mode_knob(uint32_t slot, int32_t s)
{
    int32_t m = duell_mode_req < DM_N ? duell_mode_req : DM_SPLIT;
    if (slot == 3u)                                     /* (item 158: KNOB 4 has no card: it does nothing and says nothing) */
        return;
    if (slot >= 1u && m != DM_LAYER)                    /* XFADE and SPLIT are LAYER's only: no cards, no knobs in DUEL and STEREO */
        return;
    if (slot == 1u) {                                   /* XFADE 0..100 % (LAYER) */
        int32_t v = clamp((int32_t)mix_xf + s, 0, 100);
        if (v != mix_xf) {
            mix_xf = (uint8_t)v;
        }
        return;
    }
    if (slot == 2u) {                                   /* SPLIT OFF, then the note C-1 .. G9 (LAYER) */
        int32_t v;
        if (mix_split == 0u && s != 0)                  /* item 155 (owner): OFF, the first turn either way starts at the MIDDLE KEY of the unit's 27 keys (F3 .. G5, key 13 = F#4, note 66, stored 67), then goes on from there; no snapping: the knob moves the value as ever, only the step out of OFF is this long */
            s = SPLIT_MID + (s > 0 ? s - 1 : s + 1);
        else
            s = (int32_t)mix_split + s;
        v = clamp(s, 0, 128);
        if (v != mix_split) {
            mix_split = (uint8_t)v;
        }
        return;
    }
    m = clamp(m - s, 0, DM_N - 1);                      /* (item 118: the list reads LAYER, STEREO, DUEL from the top; a turn to the right still goes DOWN it, so toward DUEL = the smaller mode number) */
    if (m == duell_mode_req)
        return;
    duell_mode_req = (uint8_t)m;
    ui_say("MODE ", DM_NAME[m]);
}
/* PERFORM's SELECT = BALANCE (item 160, owner 2026-10-29, third rule: a position, not steps). SELECT moves a position p between -1 (part 2 only) and +1 (part 1 only);
 * 0 is the middle. It changes only the two MIXER levels, LEVEL 1 and LEVEL 2 (P_LEVEL), nothing else: no limiter, no audio stage. The position is stored as a whole
 * number of detents, perf_bal_pos, -32 .. +32 (32 detents from the middle to each end; p = perf_bal_pos / 32). The levels are never changed step by step: every
 * time they are computed again from the BASE levels (the levels as the user set them) and the position, in linear gain g (the level table LEVEL_Q12, 112 = 0 dB = 4096),
 * then quantised to the nearest table index:
 *     the part that goes down:  g' = g x (1 - |p|)
 *     the part that goes up:    g' = g + (g0dB - g) x |p|        (g0dB = LEVEL_Q12[112])
 * At p = 0 the levels are exactly the base levels (written back as they were, no rounding); at p = +1 part 2 is OFF and part 1 is at 0 dB; at p = -1 the mirror.
 * The base levels are captured when the position leaves 0. While the position is not 0, a change of a level by anyone else (knob, MIDI, editor, a loaded multi) is
 * found at the next SELECT step by comparing both levels with the ones this function wrote last: the levels as they are become the new base and the position
 * goes back to 0 (the step then starts from the middle). A turn to the right moves toward part 2 (as the old balance did), to the left toward part 1.
 * As the MIXER's knob (ui_layer.c glo_knob): motion_capture (P_LEVEL is no matrix destination: no recording), no MIDI LEARN pick (the balance target stays retired,
 * item 157). Nothing new on the screen: no header message, no number */
#define PERF_BAL_DETENTS 32                             /* detents from the middle to each end */
#define PERF_BAL_HOME 112                               /* params.c P_LEVEL (F_DB): 112 = 0 dB, one step = 0.5 dB */
static int32_t perf_bal_pos;                            /* the position in detents, -32 (part 2 only) .. +32 (part 1 only); 0 = the middle */
static int16_t perf_bal_base[2];                        /* the levels as the user set them, valid while the position is not 0 */
static int16_t perf_bal_last[2];                        /* the levels this function wrote last, to find a change from outside */
/* the nearest level-table index (0 .. 127) to a linear gain held in the detent scale (Q12 x PERF_BAL_DETENTS). DUELL 1.3 (owner 2026-11-13): the gain used to be
 * divided back to Q12 first, and that rounding put the result one 0.5 dB step from the formula at 11 of the 715 positions. Nothing is rounded now: the distance to
 * each table entry is compared in the same scale, so the level is the owner's formula exactly at every position (the middle and both ends were always exact) */
static int32_t perf_bal_index(int32_t g32)
{
    int32_t i, best = 0, bd = 0x7FFFFFFF;
    for (i = 0; i < 128; i++) {
        int32_t d = (int32_t)LEVEL_Q12[i] * PERF_BAL_DETENTS - g32;
        d = d < 0 ? -d : d;
        if (d < bd)
            bd = d, best = i;
    }
    return g32 <= 0 ? 0 : best;
}
/* the stateless formula: the level of one part from its base level, the position in detents (-32 .. +32) and whether this part is the one that goes up */
static int32_t perf_bal_level(int32_t base, int32_t detents, int32_t up)
{
    int32_t n = detents < 0 ? -detents : detents, g = (int32_t)LEVEL_Q12[base & 127], g0 = (int32_t)LEVEL_Q12[PERF_BAL_HOME];
    if (!n)
        return base;                                    /* (the middle: exactly the level the user set) */
    /* in the detent scale: g32 = g x 32 x (what the formula does), so no division and no rounding before the table is searched (4096 x 32 fits a long way inside int32) */
    return perf_bal_index(up ? g * PERF_BAL_DETENTS + (g0 - g) * n        /* g' = g + (g0dB - g) x |p| */
                             : g * (PERF_BAL_DETENTS - n));               /* g' = g x (1 - |p|)        */
}
static void perf_balance(int32_t s)
{
    int32_t k, pos;
    if (perf_bal_pos != 0 && (trk[0].p[P_LEVEL] != perf_bal_last[0] || trk[1].p[P_LEVEL] != perf_bal_last[1]))
        perf_bal_pos = 0;                               /* (a level was changed from outside: what stands now is the new base, the position is the middle) */
    if (perf_bal_pos == 0) {
        perf_bal_base[0] = trk[0].p[P_LEVEL];
        perf_bal_base[1] = trk[1].p[P_LEVEL];
    }
    pos = perf_bal_pos - s;                             /* (a step to the right = toward part 2 = the position falls) */
    pos = pos < -PERF_BAL_DETENTS ? -PERF_BAL_DETENTS : pos > PERF_BAL_DETENTS ? PERF_BAL_DETENTS : pos;
    perf_bal_pos = pos;
    for (k = 0; k < 2; k++) {
        track_t *t = &trk[k];
        int32_t v = perf_bal_level(perf_bal_base[k], pos, k == 0 ? pos > 0 : pos < 0);   /* (part 1 goes up for a positive position, part 2 for a negative one) */
        if (t->p[P_LEVEL] != v) {
            t->p[P_LEVEL] = (int16_t)v;
            motion_capture(t, P_LEVEL, t->p[P_LEVEL]);
        }
        perf_bal_last[k] = t->p[P_LEVEL];
    }
}
/* the MODE <-> its settings byte (ui.c ui_mode_set), as morph_settings: a byte changed from outside (power-on, a settings
 * import, the editor's restore) is asked for; a change made here or by a learned MODE CC is written into it and saved ~2 s after the
 * last one (morph_settings saves: mset_dirty) */
static void mode_settings(void)
{
    uint32_t b = ui_mode_set, w = duell_mode_req < DM_N ? duell_mode_req : DM_SPLIT;
    uint8_t mb[2] = {ui_mix_xf, ui_mix_split}, mw[2] = {mix_xf, mix_split};   /* (item 157: [15][5], BALANCE's byte, is a spare: neither read nor written) */
    if (!ui.mix_ok || mb[0] != ui.mix_seen[0] || mb[1] != ui.mix_seen[1]) {   /* from outside */
        mix_xf = mb[0] <= 100u ? mb[0] : 0u;
        mix_split = mb[1] <= 128u ? mb[1] : 0u;
        memcpy(ui.mix_seen, mb, 2);
        ui.mix_ok = 1;
    } else if (mw[0] != mb[0] || mw[1] != mb[1]) {       /* changed here, by a typed XFADE or SPLIT CC (no shipped numbers) or a MULTI */
        ui_mix_xf = mw[0];
        ui_mix_split = mw[1];
        memcpy(ui.mix_seen, mw, 2);
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    }
    if (!ui.mode_ok || b != ui.mode_seen) {
        duell_mode_req = (uint8_t)(b < DM_N ? b : DM_SPLIT);
        ui.mode_seen = (uint8_t)b;
        ui.mode_ok = 1;
        return;
    }
    if (w != (b < DM_N ? b : DM_SPLIT)) {
        ui_mode_set = ui.mode_seen = (uint8_t)w;
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    }
}

#if DUELL_TEST_MODE
/* MENU > SYSTEM > TEST (ui_menu.c graph_test): KNOB 1 MORPH and KNOB 2 ROLL are the MORPH page's (the same code: the morph fader of the part(s) the
 * MORPH TARGET names; ROLL A|B with its twist gesture), KNOB 3 LOAD MULTI steps through the used multis M01..M16 (clamped at the
 * ends, empty slots skipped) and loads the one it stops on at once (no dialog; playing goes on), KNOB 4 RESET clears the peak hold, the
 * missed count and restarts the average window */
static void test_knob(uint32_t slot, int32_t s)
{
    if (slot < 2u) {
        morph_knob(slot, s);
        return;
    }
    if (slot == 3u) {
        test_reset();
        ui_message("RESET");
        return;
    }
    {
        int32_t k = (int32_t)test_slot(), dir = s > 0 ? 1 : -1, n = s > 0 ? s : -s, to = k;
        char b[24];
        if (k >= (int32_t)MU_SLOTS) {
            ui_message("NO MULTI SAVED");
            return;
        }
        for (; n > 0; n--) {
            int32_t j = to + dir;
            while (j >= 0 && j < (int32_t)MU_SLOTS && !project_used((uint32_t)j))
                j += dir;
            if (j < 0 || j >= (int32_t)MU_SLOTS)
                break;
            to = j;
        }
        if (to == k)
            return;
        test_pick = (uint8_t)to;
        project_load((uint32_t)to);
        if (project_cur_slot() != (uint32_t)to)        /* (empty or damaged: its own message stands) */
            return;
        str_cpy(b, "LOADED ", sizeof b);
        mu_label(b + 7, (uint32_t)to);
        str_cpy(b + str_len(b), " ", 2);
        project_cur_name(b + str_len(b));
        ui_message(b);
        test_t = 0;                                    /* (the meter's window starts over with the new load) */
    }
}
#endif

/* GLO > MIDI: the parts' MIDI channels (seq.c midi_pch) <-> their settings bytes (ui.c ui_midi_p1 / ui_midi_p2: 0 = the default, part 1
 * channel 1, part 2 channel 2; else the channel 1..16). A byte changed from outside (power-on, a settings import) is read here; a change
 * made on the page is written and saved ~2 s after the last one (morph_settings' timer) */
static uint32_t midi_ch_get(uint32_t k)
{
    uint32_t b = k ? ui_midi_p2 : ui_midi_p1;
    return b >= 1u && b <= 16u ? b - 1u : k;
}
static void midi_ch_sync(void)
{
    uint32_t k;
    for (k = 0; k < 2u; k++)
        if (midi_pch[k] != midi_ch_get(k))
            midi_pch[k] = (uint8_t)midi_ch_get(k);
    for (k = 0; k < 4u; k++)
        if (sc_midi[k] != sc_get(k))
            sc_midi[k] = (uint8_t)sc_get(k);
}
static void midi_ch_put(uint32_t k, uint32_t ch)
{
    uint8_t *b = k ? &ui_midi_p2 : &ui_midi_p1;
    if (ch > 15u || *b == (uint8_t)(ch + 1u))
        return;
    *b = (uint8_t)(ch + 1u);
    midi_pch[k] = (uint8_t)ch;
    ui.mset_dirty = 1;
    ui.mset_t = fm1_ms;
}
/* GLO's MIDI pages. MIDI (owner 2026-10-25, item 86): KNOB 1, 2 PART 1 CHANNEL, PART 2 CHANNEL (1..16, clamped, always adjustable, never faded), KNOB 3 MIDI IN (right = ANY CHANNEL,
 * left = PART CHANNEL: the project's G_ROUTE, stored as before: 0 PART, 1 ANY), KNOB 4 none (CLK is on TEMPO). MIDI LEARN: KNOB 1 right = ON, left = OFF; KNOB 2 right = CLEAR every learned CC (SIDECHAIN's two
 * knobs are the DUCK parameters': the generic path) */
/* TEMPO's KNOB 2 TAP (was the GLO layer's F key): each detent, either way, is one tap. The tempo of the last 4 taps (their mean interval; two taps
 * are enough) is set at once; 2 s without a tap starts over. The internal clock only (an external clock sets the tempo) */
#define TAP_RESET_MS 2000u
static void tempo_tap(void)
{
    uint32_t n = ui.tap_n, i, span;
    if (clock_src()) {
        ui_message("TAP: CLOCK IS EXT");
        return;
    }
    if (n && fm1_ms - ui.tap_t[n - 1u] > TAP_RESET_MS)
        n = 0;
    if (n == 4u) {
        for (i = 0; i < 3u; i++)
            ui.tap_t[i] = ui.tap_t[i + 1u];
        n = 3;
    }
    ui.tap_t[n++] = fm1_ms;
    ui.tap_n = (uint8_t)n;
    span = ui.tap_t[n - 1u] - ui.tap_t[0];
    if (n >= 2u && span) {
        song.g[G_BPM] = (int16_t)clamp((int32_t)((60000u * (n - 1u) + span / 2u) / span), GP[G_BPM].min, GP[G_BPM].max);
        ui.bpm_t = 40;
    }
}
/* the taps of the last 2 s counted (the TAP card shows them), 0 = none now */
static uint32_t tempo_tapping(void) { return ui.tap_n && fm1_ms - ui.tap_t[ui.tap_n - 1u] <= TAP_RESET_MS ? ui.tap_n : 0u; }
/* TEMPO's KNOB 4 CLK: the clock source AUTO / INT / USB / TRS (in that order: params.c CLK_ORDER), a detent a step, clamped (was the MIDI
 * page's KNOB 4) */
static void clock_knob(int32_t steps)
{
    int16_t *cp = &song.g[G_CLOCK];
    int16_t v = (int16_t)param_turn(&GP[G_CLOCK], *cp, steps > 0 ? 1 : -1);
    if (v != *cp) {
        *cp = v;
    }
}
/* DUELL 0.2.14, CLK AUTO: the header says once when the clock it plays on changes by itself (CLOCK USB, CLOCK TRS, CLOCK INT); not when
 * the CLK choice was changed (the knob says that: until the audio side has taken it, and one frame more, the source is only noted); every
 * frame (ui_input) */
static void clock_poll(void)
{
}
static void midi_knob(uint32_t slot, int32_t steps)   /* MENU > MIDI > MIDI LEARN (DUELL 1.3: GLO's page was): K1 LEARN (right ON, left OFF), K2 right CLEAR */
{
    if (steps && slot < 2u)                            /* (owner 2026-11-15, as TOOLS: a knob picks its card, OCT+ does it: ui_menu.c menu_input; was: K1 right ON / left OFF, K2 right cleared all at once) */
        ml_act = (uint8_t)(slot + 1u);
}

/* the SCALE page's (and the SCL quick layer's) knobs, GLOBAL (core.h): K1 SCALE, K2 ROOT, K3 OFF-SCALE SNAP / PLAY, K4 none. Edits the RAM globals;
 * scale_sync (ui.c) keeps them in the settings. OFF-SCALE with the scale CHROMATIC has no card (nothing to snap) and its knob does nothing: the choice is kept for when a scale
 * is set */
static void scale_knob(uint32_t slot, int32_t steps)
{
    if (slot == 0u) {
        int32_t v = clamp((int32_t)param_turn(&SCALE_D, scale_g, accel(EN_K1, steps, 0)), 0, SCALE_D.max);
        scale_g = (int16_t)v;
    } else if (slot == 1u) {
        root_g = (int16_t)clamp((int32_t)param_turn(&ROOT_D, root_g, accel(EN_K1 + 1u, steps, ROOT_D.max - ROOT_D.min)), 0, 11);
    } else if (slot == 2u && steps && scale_g) {      /* (CHROMATIC: the OFF-SCALE card is not shown, its knob does nothing) */
        offscale_g = (uint8_t)(steps > 0 ? OS_PLAY : OS_SNAP);
    }
}

static void fxsum_knob(uint32_t slot, int32_t steps);     /* (below, after the knobs' quiet-time state) */
static void schain_jump(uint32_t knob, int32_t steps);
/* the matrix's DEST knob (0.2.25, owner: the hide rule for modulation; release_drafts/MATRIX_DESTINATIONS.md): from `was`, the turn param_turn made to v
 * goes on in its direction past every destination the selected part does not offer now (mod.c mod_dst_offered: the removed EQ gains and list engine slots,
 * the slots and the SHAPE the current wave does not use, ..); with none left that way it stays where it was. A stored route to one stays and plays: the knob
 * only does not stop on it (turning away from it leaves it) */
static int32_t dst_turn(const param_desc_t *d, int32_t was, int32_t v)
{
    int32_t dir = enum_rank(d, v) > enum_rank(d, was) ? 1 : -1, n;
    if (v == was)
        return v;
    for (n = 0; n < MD_N && !mod_dst_offered(TSEL, v); n++) {
        int32_t w = param_turn(d, v, dir);
        if (w == v)
            return was;                                 /* (the end of the list: nothing offered beyond) */
        v = w;
    }
    return mod_dst_offered(TSEL, v) ? v : was;
}

#if SMK_SCREEN
/* the SMK-37's G1 cells that are no stored global (params.c SG_*): VOLUME (0 .. 100 %, a unit setting: ui.c smk_volume), CLICK, COUNT-IN, CLICK LEVEL (MENU's three, ui.c rp_*);
 * reset: OCTAVE- held + the knob (their defaults: 100 %, CLICK REC, COUNT-IN OFF, LEVEL MID). 1: the knob was such a cell (an empty one does nothing) */
static int reset_say(const char *name);
static int smk_g1_knob(const page_t *pg, uint32_t slot, int32_t steps, int reset)
{
    uint32_t id = pg->id[slot & 3u], f, v;
    if (!pg->g8 || !SG_SPECIAL(id))
        return 0;
    if (id == SG_VOL) {
        v = reset ? 100u : (uint32_t)clamp((int32_t)smk_volume() + accel(EN_K1 + (slot & 3u), steps, 100), 0, 100);
        if (v != smk_volume())
            smk_volume_put(v);
        if (reset)
            reset_say("MASTER VOLUME");
        return 1;
    }
    if (id == SG_NONE || (!steps && !reset))
        return 1;
    f = id == SG_CLICK ? RP_CLICK : id == SG_CIN ? RP_COUNTIN : RP_LEVEL;
    v = reset ? (f == RP_CLICK ? 1u : f == RP_LEVEL ? 1u : 0u) : (uint32_t)clamp((int32_t)rp_get(f) + (steps > 0 ? 1 : -1), 0, 2);
    if (v != rp_get(f)) {
        rp_put(f, v);
        smk_set_dirty();
    }
    if (reset)
        reset_say(id == SG_CLICK ? "CLICK" : id == SG_CIN ? "COUNT-IN" : "CLICK LEVEL");
    return 1;
}
#endif
static void edit_param(uint32_t slot, int32_t steps)
{
    int16_t *vp;
    const page_t *pg = cur_page();
    const param_desc_t *d;
    int32_t v;
    if (pg->scope == SC_MORPH) {                          /* HOME's MORPH, MORPH SET (4b) */
        morph_knob(slot, steps);
        return;
    }
    if (pg->scope == SC_MODE) {                           /* HOME's MODE (step 5) */
        mode_knob(slot, steps);
        return;
    }
    if (pg->scope == SC_PERF) {                           /* PERFORM: MORPH SPACE FILTER DEPTH (ui_perform.c) */
        perf_knob(slot, steps);
        return;
    }
    if (pg->scope == SC_MACRO) {                          /* DUELL 1.3: HOME's MACROS 1/2, 2/2 (ui_perform.c mac_knob; knob k of page n: macro 4n + k) */
        mac_knob((pg->graph == GR_MAC2 ? 4u : 0u) + (slot & 3u), EN_K1 + (slot & 3u), steps);
        return;
    }
#if DUELL_TEST_MODE
    if (pg->scope == SC_TEST) {                           /* MENU > SYSTEM > TEST (ui_menu.c menu_input) */
        test_knob(slot, steps);
        return;
    }
#endif
    if (pg->scope == SC_SCALE) {                          /* the GLOBAL scale (core.h) */
        scale_knob(slot, steps);
        return;
    }
    if (pg->graph == GR_GLO) {                            /* GLO's MIXER page: LEVEL 1, LEVEL 2, PAN 1, PAN 2 (ui_layer.c glo_knob) */
        glo_knob(slot, steps);
        return;
    }
#if SMK_SCREEN
    if (smk_g1_knob(pg, slot, steps, 0))                  /* (the SMK-37's G1 cells VOLUME, CLICK, COUNT-IN, CLICK LEVEL) */
        return;
#endif
    uint32_t knob = slot;                                 /* (the knob turned; slot: the page's card it addresses) */
    if (page_compacts(pg)) {                              /* T0227 (owner): the cards that show moved left: knob k is the k-th of them (ui_draw.c page_cards) */
        slot = knob_slot(pg, slot);
        if (slot > 3u)
            return;
    }
    if (pg->graph == GR_TEMPO && slot == TEMPO_TAP_SLOT) {   /* TEMPO's KNOB 2 TAP: a detent either way is one tap (external clock: no card, no tap) */
        if (!clock_src())
            tempo_tap();
        return;
    }
    if (pg->graph == GR_TEMPO && slot == 0u) {            /* KNOB 1 CLK: the clock source (0.2.18: first; the source decides whether TEMPO is live) */
        if (steps)
            clock_knob(steps);
        return;
    }
    if (pg->scope == SC_MIDI) {                           /* MENU > MIDI > MIDI LEARN's screen (DUELL 1.3): LEARN, CLEAR */
        midi_knob(slot, steps);
        return;
    }
    if (pg->scope == SC_FXSUM) {                          /* FX's SEND FX (0.2.22): K1 / K2 / K3 jump to GLO's CHORUS / DELAY 1/2 / REVERB */
        fxsum_knob(slot, steps);
        return;
    }
    if (slot == DUCK_LINK_SLOT && duck_midi_page(pg)) {   /* 0.2.22 DUCK 1/2 with SRC MIDI: K4 jumps to MENU > MIDI > SIDECHAIN (the MIDI setup lives there; DUELL 1.3: was GLO > SIDECHAIN) */
        schain_jump(knob, steps);
        return;
    }
    if (pg->graph == GR_EVENTS) {                         /* PARAMETER LOCKS (ui_events.c) */
        ev_knob(slot, steps);
        return;
    }
    if (pg->scope == SC_STEP) {
        step_edit(slot, steps);
        return;
    }
    if (pg->graph == GR_ENGINE && slot == 0u) {           /* EDIT's first page (SPEC 1.2; T0227): KNOB 1 the next / previous engine (the PRESETS order, as the PRESETS */
        select_engine(eng_step(TSEL->eng_req, steps));    /* page's KNOB 2: select_engine); KNOB 2..4 the engine's first three controls (below, as any parameter card) */
        preset_hinted();
        return;
    }
    if (pg->graph == GR_BROWSE) {                         /* PATCHES: KNOB 1 the patch (the slot), KNOB 2 TYPE, */
        if (slot != 0u)
            pl_commit();                                  /* (a waiting accelerated step loads before another knob acts) */
        if (slot == 0u) {                                 /* KNOB 3 SAVE (a turn right opens the save window), KNOB 4 FAV. No engine here: TYPE filters */
            pl_step(EN_K1, steps);                        /* (KNOB ACCEL ON: by the turn speed, the sound it ends on loads: ui.c pl_step) */
        } else if (slot == 1u) {                          /* TYPE: ALL FAV BASS .. OTHER, then one engine each (ui.c list_mode), no wrap */
            uint32_t m = (uint32_t)clamp((int32_t)list_mode() + steps, 0, (int32_t)LIST_N - 1);
            if (m != list_mode()) {
                list_set(m);
                ui_refresh();
                settings_save();
            }
        } else if (slot == 2u) {                          /* SAVE: the same window as the SAVE button held (rename, another slot, overwrite) */
            if (steps > 0)
                patch_save_ask();
        } else if (pl_cursor_slot() < UP_SLOTS) {         /* FAV (a place in no slot: no FAV card, the knob does nothing) */
            preset_mark(steps > 0);
        }
        return;
    }
    if ((act_cols() >> slot) & 1u) {                      /* an action's knob picks it (right) or drops it (left); */
        ui.act = steps > 0 ? (uint8_t)(slot + 1u) : ui.act == slot + 1u ? 0u : ui.act;   /* OCT+ does it (act_do) */
        return;
    }
    if (pg->graph == GR_PATS) {                          /* KNOB 1 the pattern */
        if (slot == 0u)
            ui.ppick = (uint8_t)clamp((int32_t)pat_pick() + steps, 0, (int32_t)pat_count() - 1);
        return;
    }
    if (fop_page(pg->graph)) {                           /* FM6's operators: KNOB 1 OP, 2..4 its bytes (ui_fm6op.c) */
        fop_knob(slot, steps);
        return;
    }
    if (pg->graph == GR_MOD && slot == 0u) {             /* MOD: KNOB 1 the slot, 2..4 its SRC DST AMT */
        mod_ui_slot = (uint8_t)clamp((int32_t)mod_ui_slot + (steps > 0 ? 1 : -1), 0, 3);
        return;
    }
    d = page_desc(pg, slot, &vp);
    if (!d || !vp || d->max == d->min || (d->label && d->label[0] == '-'))   /* (a blank "-" card: no knob acts on it; a retired engine's) */
        return;
    if (card_hidden_vp(vp))                              /* a card the selection makes inapplicable (ui_draw.c): not shown, its knob does nothing */
        return;
    int32_t was = *vp;
    uint32_t bm = 0, bwid = 0;                           /* EDITABLE B (cloud job G): at the fader's B end a knob on a value the morph can move sets End B's (1); a value both ends share moves both (2) */
    if (pg->scope != SC_GLOBAL && vp >= TSEL->p && vp < TSEL->p + EXT_P_LEN) {
        bwid = (uint32_t)(vp - TSEL->p);
        bm = morph_b_mode(song.sel, bwid);
    }
    if (bm == 1u) {                                      /* the turn starts from what is heard and shown, End B's value; A stays as it is, nothing is recorded or learned from it but the pick */
        int32_t cur = morph_view(song.sel, bwid);
        v = param_turn(d, cur, accel(EN_K1 + knob, steps, d->fmt == F_ENUM ? 0 : d->max - d->min));
        if (v != cur) {
            if (morph_b_set(song.sel, bwid, v))
                ui_message("B FULL: 32 VALUES");
            else if (rec_on(TSEL) && morph_b_say(3u, bwid))
                ui_message("B: NOT RECORDED");
        }
        if (bwid < P_COUNT)
            ml_knob(TSEL, bwid);                         /* (MIDI LEARN: picked) */
        return;
    }
    v = param_turn(d, *vp, accel(EN_K1 + knob, steps, d->fmt == F_ENUM ? 0 : d->max - d->min));   /* (the encoder turned: its acceleration) */
    if (d->names == N_MDST && pg->scope != SC_GLOBAL)
        v = dst_turn(d, was, v);                         /* 0.2.25: the matrix DEST passes what is not offered (mod.c mod_dst_offered) */
    if (vp == &TSEL->p[P_TWTYPE])
        twin_type_set(TSEL, v == TT_COMB && (TSEL->eng_req == ENGI_WAVE || TSEL->eng_req == ENGI_PHYS) ? TT_LADDER : v);   /* cloud job H: filter 2's TYPE (COMB is not in the list on WAVE and PHYS: the knob ends at LADDER, and twin_type_set refuses it anyway; entering or leaving COMB gives RES and CUTOFF 2 the new kind's defaults) */
    else if (vp == &XV(TSEL, X_LINK))
        twin_link_set(TSEL, v);                          /* .. and LINK keeps the sound (CUTOFF 2 converted between OFFSET and CUTOFF) */
    else
        *vp = (int16_t)v;
    if (vp == &TSEL->p[P_CHRD])
        chords_wake(P_CHRD, v);                          /* (a chord picked while MODULES > CHORDS is OFF: ON again, ui.c) */
    if (bm == 2u && v != was && morph_b_say(2u, bwid))
        ui_message("SAME ON A AND B");
    if (vp == &TSEL->p[P_DKSRC])
        duck_set_part(song.sel);                         /* DUCK SRC PART on one part only: the other part's ducker goes OFF (params.c) */
    if (vp == &song.g[G_DMODE]) {                        /* the MODE in full in the header; into RANDOM / OCT UP with CHANCE at 0: it starts at DMD_CHANCE_DEF, said too (params.c dly_mode_changed) */
        if (dly_mode_changed(was))   /* (the full word OCTAVE UP + ": CHANCE 40 %" is 154 px, over the header message room of 150: that one message keeps OCT UP) */
            ui_say(song.g[G_DMODE] == DMD_OCTUP ? "OCT UP" : dly_mode_full(), ": CHANCE 40%");
        else
            ui_message(dly_mode_full());
    } else if (vp == &song.g[G_DMDEP]) {
        dmd_auto = 0;                                    /* (a turn of the DEPTH / CHANCE card: the value is the player's) */
    }
    if (pg->scope != SC_GLOBAL && vp >= TSEL->p && vp < TSEL->p + P_COUNT && mod_is_src((uint32_t)(vp - TSEL->p)) && !*vp) {   /* 0.2.24: a matrix SRC set to OFF: the slots after it move up (mod.c mod_compact); the cursor stays: it shows the slot that moved in */
        mod_compact(TSEL);
        ui.force = 1;
    }
    if (pg->scope != SC_GLOBAL && vp >= TSEL->p && vp < TSEL->p + EXT_P_LEN) {   /* (a global's: no automation or learn) */
        motion_capture(TSEL, (uint32_t)(vp - TSEL->p), *vp);   /* (record on: a lock, motion.c motion_knob_lock; DUELL 1.0: the extension
                                                         * slots too, so SUB LEVEL, a matrix destination, is recorded as well) */
        if (vp < TSEL->p + P_COUNT)
            ml_knob(TSEL, (uint32_t)(vp - TSEL->p));    /* (MIDI LEARN: picked) */
    }
}

/* ---------------------------------------------------- OCT- + a knob: RESET (0.2.9) --- */
/* OCT- held and a knob turned, on a normal page: that knob's card goes to its DEFAULT (the parameter's `def` in the table; the bipolar and
 * macro cards to their natural zero / centre), once, with "RESET <CARD>" in the header. The turn itself is not applied, and the knob's further
 * detents are ignored until it has been still for KR_QUIET_MS (no creeping after the reset, also after OCT- is let go). Normal turning (OCT-
 * not held) is unchanged. OCT- used so is a modifier: its release moves no octave (oct_rel). The reset goes through the same writes as a turn
 * (motion capture, MIDI LEARN) so automation and learn see a move to the default.
 * Where OCT- keeps its other meaning there is no reset (the press never began as a plain OCT-, oct_pend bit 0): the dialogs, NAME, the menu,
 * the action pages (act_cols: PATTERNS, MULTIS, TOOLS, the SAVE / LOAD / CLEAR / INIT pages, PARAMETER LOCKS), a SET layer (put back), MIDI LEARN
 * (clear) and any layer button held (the layer's knobs are the layer's). 0.2.10: the QUICK EDIT layers (EDIT, LFO, ENV, ARP held) do reset their
 * cards (ui_layer.c layer_quick_reset); in QUICK FILTER a plain OCT- (no knob turned) still puts back */
#define KR_QUIET_MS 300u
static uint8_t oct_pend;                                /* bit 0 OCT-, bit 1 OCT+: pressed on a normal page, not let go yet */
static uint8_t oct_mod;                                 /* OCT- was used as a modifier (a knob reset): no octave on its release */
static uint8_t kr_on[4];                                /* knob k: a reset happened, its detents are ignored while it goes on */
static uint32_t kr_t[4];

/* FX's second page, SEND FX (0.2.22; the sends are shown, not edited): a twist of K1 (CHORUS), K2 (DELAY) or K3 (REVERB) either way jumps to GLO's CHORUS, DELAY 1/2 or REVERB: the page change
 * only, no value changes (the sends are the FX page's), and the knob does not stick or snap to anything. The rest of that twist is swallowed (kr_on: the same quiet time as after a reset), so it
 * does not move the new page's first card. K4 has no card. SENDS OFF: the cards are not drawn and the knobs do nothing (card_hidden_vp). The GLO family remembers the page (the next tap of GLO comes back to it) */
static void fxsum_knob(uint32_t slot, int32_t steps)
{
    uint32_t i, want;
    if (!steps || slot > 2u)
        return;
    want = FXSUM_TO[slot];
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == FAM_GLO && PAGES[i].scope == SC_GLOBAL && PAGES[i].id[0] == want)
            break;
    if (i >= NPAGES)
        return;
    ui.page = (uint8_t)i;
    ui.fam_last[FAM_GLO] = ui.page;
    kr_on[slot] = 1;
    kr_t[slot] = fm1_ms;
    page_entered();
}

/* the MENU's knob turn s of knob k (ui_menu.c): 0 while the twist that jumped there goes on (kr_on, as on the pages) */
static int32_t kr_pass(uint32_t k, int32_t s)
{
    if (s && kr_on[k & 3u]) {
        if (fm1_ms - kr_t[k & 3u] < KR_QUIET_MS) {
            kr_t[k & 3u] = fm1_ms;
            return 0;
        }
        kr_on[k & 3u] = 0;
    }
    return s;
}
/* DUELL 1.3: a twist that jumps to a MENU section opens the MENU there (t its section, MTAB_*: the row last picked in it); the rest of the twist is swallowed (kr_on), as after fxsum_knob */
static void menu_jump(uint32_t knob, int32_t steps, uint32_t t)
{
    if (!steps)
        return;
    ui.confirm = 0;
    song.seq_mode = 0;
    menu_open_sec(t);
    kr_on[knob & 3u] = 1;                               /* (the knob that jumped: its further detents are swallowed) */
    kr_t[knob & 3u] = fm1_ms;
}
/* DUCK 1/2 (FX) while the part's SRC is MIDI: K4 is a link card to MENU > MIDI > SIDECHAIN (params.c duck_midi_page; DUELL 1.3: was GLO > SIDECHAIN) */
static void schain_jump(uint32_t knob, int32_t steps) { menu_jump(knob, steps, MTAB_SCHAIN); }
/* item 125: a twist of any knob of a page whose module is OFF (ui.c off_module, the notice of ui_graph.c graph_off) jumps to MENU > MODULES (DUELL 1.3: was GLO > MODULES) */
static void off_knob(uint32_t knob, int32_t steps) { menu_jump(knob, steps, MTAB_MODULES); }

/* 0: no reset on this card (the turn goes on as ever); 1: reset (said); 2: the card is not shown (a selection makes it inapplicable): nothing */
static int reset_desc(const param_desc_t *d, int16_t *vp, track_t *t, const char *name)
{
    if (!d || !vp || d->max == d->min || (d->label && d->label[0] == '-'))
        return 0;
    if (card_hidden_vp(vp))                             /* a card that is not shown (ui_draw.c card_hidden_vp): its knob does nothing */
        return 2;
    int32_t was = *vp, want = d->def;
    if (t && fm6_env_knob(t, vp) >= 0)
        want = fm6_env_value(t, (uint32_t)fm6_env_knob(t, vp));   /* (DUELL 1.1: FM6's AMP ENV knob goes back on the number its patch gives) */
    if (t && vp == &t->p[P_TWTYPE])
        twin_type_set(t, d->def);                       /* (cloud job H: TYPE and LINK reset through their setters) */
    else if (t && vp == &XV(t, X_LINK))
        twin_link_set(t, d->def);
    else
        *vp = (int16_t)want;
    if (t && vp >= t->p && vp < t->p + P_COUNT && morph_view_on((uint32_t)(t - trk))) {   /* 0.2.24 (owner: on AMP ENV the reset "did not work"): under a live morph the card shows
                                                         * live + (blend - Original) (morph.c morph_view), so the stored default is not what is heard or shown. The reset means the SOUNDING value:
                                                         * the stored one is moved by the difference (a continuous value: once; a stepped one: up to three tries), clamped to the range */
        uint32_t id = (uint32_t)(vp - t->p), tries;
        for (tries = 0; tries < 3u; tries++) {
            int32_t shown = morph_view((uint32_t)(t - trk), id);
            if (shown == want)
                break;
            *vp = (int16_t)clamp(*vp + (want - shown), d->min, d->max);
        }
    }
    if (vp == &song.g[G_DMODE])
        dly_mode_changed(was);                          /* MODE reset to DIGITAL: an unchanged CHANCE of the unit's own goes back to 0 */
    else if (vp == &song.g[G_DMDEP])
        dmd_auto = 0;
    if (t && vp >= t->p && vp < t->p + EXT_P_LEN) {
        motion_capture(t, (uint32_t)(vp - t->p), *vp);   /* (DUELL 1.0: the extension slots too, as edit_param) */
        if (vp < t->p + P_COUNT)
            ml_knob(t, (uint32_t)(vp - t->p));
    }
    (void)name;
    return 1;
}
static int reset_say(const char *name)
{
    (void)name;
    return 1;
}
static int knob_reset(uint32_t k)
{
    const page_t *pg = cur_page();
    track_t *t;
    int16_t *vp;
    const param_desc_t *d;
    if (act_cols())
        return 0;
#if BOARD_SMK37
    if (pg->graph == GR_EVENTS) {                       /* PARAMETER LOCKS: OCTAVE- held + a knob deletes the row's record (PARA never deletes) */
        ev_delete();
        return 1;
    }
#endif
    switch (pg->scope) {
    case SC_MORPH:
        if (pg->graph == GR_MORPHSET)
            return 0;
        if (k == 0u) {                                  /* the fader to A, as PERFORM's MORPH */
            morph_act(MQ_FADER, morph_mask(song.sel), 0u, song.sel);
            return reset_say("MORPH");
        }
        if (k == 3u) {
            morph_act(MQ_AMOUNT, morph_mask(song.sel), MORPH_AMOUNT_DEF, song.sel);
            return reset_say("AMOUNT");
        }
        return 0;
    case SC_MODE:                                       /* (item 157: KNOB 2's BALANCE and its reset are gone; nothing on the MODE page resets) */
        return 0;
    case SC_PERF:                                       /* (DUELL 1.3: the knob's picked macro: MENU > CONTROL > PERFORM KNOB 1..4) */
        mac_reset(mac_pick(k & 3u));
        return reset_say(MAC_NAME[mac_pick(k & 3u)]);
    case SC_MACRO:                                      /* DUELL 1.3: HOME's MACROS: to the middle (MORPH: to A, as PERFORM's) */
        mac_reset((pg->graph == GR_MAC2 ? 4u : 0u) + (k & 3u));
        return reset_say(MAC_NAME[(pg->graph == GR_MAC2 ? 4u : 0u) + (k & 3u)]);
    case SC_SCALE:
        if (k == 0u) {
            scale_g = SCALE_D.def;
            return reset_say("SCALE");
        }
        if (k == 1u) {
            root_g = ROOT_D.def;
            return reset_say("ROOT");
        }
        return 0;
    case SC_MIDI:                                       /* (MIDI LEARN: nothing to reset) */
#if BOARD_SMK37
        return 0;
    case SC_STEP:                                       /* SMK-37 (owner 2026-11-18): OCTAVE- held + a knob clears the step, its locks with it (a step's default is empty; PARA never deletes) */
        step_clear(&TSEL->step[ui.cursor]);
        (void)motion_clear_locks(TSEL, ui.cursor);
        ui_message("STEP CLEARED");
        return 1;
#else
    case SC_STEP:
#endif
    case SC_TEST:
    case SC_FXSUM:                                      /* (0.2.21: nothing to reset; the knob only jumps) */
        return 0;
    default:
        break;
    }
#if SMK_SCREEN
    if (smk_g1_knob(pg, k, 0, 1))                       /* (the SMK-37's G1 cells VOLUME, CLICK, COUNT-IN, CLICK LEVEL) */
        return 1;
#endif
    if (pg->graph == GR_GLO) {                          /* GLO's MIXER (0.2.25; the knobs as QUICK GLO's, 0.2.24; item 117, TEMPLATE 4): K1 LEVEL 1, K2 LEVEL 2, K3 PAN 1, K4 PAN 2 (PAN in DUEL: no card, no reset) */
        static const char *const GN[4] = {"LEVEL 1", "LEVEL 2", "PAN 1", "PAN 2"};
        uint32_t id = (k >> 1) & 1u ? P_PAN : P_LEVEL;
        if (id == P_PAN && duell_mode_req == DM_SPLIT)
            return 2;                                   /* (no card: the knob does nothing, OCT- was a modifier) */
        t = &trk[k & 1u];
        return reset_desc(&TP[id], &t->p[id], t, GN[k & 3u]);
    }
    if (page_compacts(pg)) {                            /* T0227: knob k is the k-th card that shows (ui_draw.c page_cards); none: nothing to reset */
        k = knob_slot(pg, k);
        if (k > 3u)
            return 2;
    }
    if (pg->graph == GR_EVENTS || (pg->graph == GR_ENGINE && k == 0u) || pg->graph == GR_BROWSE || pg->graph == GR_PATS ||
        (pg->graph == GR_MOD && k == 0u) || fop_page(pg->graph) ||
        (pg->graph == GR_TEMPO && k == TEMPO_TAP_SLOT) || (pg->scope == SC_MIDI && pg->id[k & 3u] == 0xFFu))
        return 0;
    d = page_desc(pg, k, &vp);
    if (d && vp && pg->scope != SC_GLOBAL && vp >= TSEL->p && vp < TSEL->p + EXT_P_LEN && d->max != d->min && !(d->label && d->label[0] == '-') && !card_hidden_vp(vp) &&
        morph_b_mode(song.sel, (uint32_t)(vp - TSEL->p)) == 1u) {   /* EDITABLE B: at the B end the reset is End B's value to the default, A stays */
        morph_b_set(song.sel, (uint32_t)(vp - TSEL->p), d->def);
        return 1;
    }
    return reset_desc(d, vp, pg->scope == SC_GLOBAL ? 0 : TSEL, 0);
}

/* OCT- / OCT+ on a normal page act on RELEASE (0.2.9; the dialogs, menu and action pages act on release as before: oct_taps). Called each
 * pass: a button let go moves the octave one step, unless OCT- was a modifier (a knob reset while it was down) or both were down together
 * (then the octave went to 0 at the second press, ui_input's loop). `blocked`: a screen where OCT± mean something else is up: nothing is
 * kept pending (a press made there is no octave later) */
static void oct_rel(int blocked)
{
    uint32_t now = ((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u) | ((fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u) << 1;
    uint32_t rel;
    if (blocked) {
        oct_pend = 0;
    } else {
        rel = oct_pend & ~now;
        if ((rel & 1u) && !oct_mod) {
            song.octave += song.octave > -4 ? -1 : 0;   /* (owner 2026-11-29: OCTAVE -4 to +4, as 37-key controllers do, so the keys reach the full MIDI range) */
            oct_show_t0 = fm1_ms ? fm1_ms : 1u;                  /* (DUELL 1.1: the OCTAVE page, ui_draw.c) */
            ui.force = 1;
        }
        if (rel & 2u) {
            song.octave += song.octave < 4 ? 1 : 0;
            oct_show_t0 = fm1_ms ? fm1_ms : 1u;
            ui.force = 1;
        }
        oct_pend &= (uint8_t)now;
    }
    if (!(now & 1u))
        oct_mod = 0;
}

/* OCT+ on an action page: the picked action. A load stays picked (browse and load again); the others
 * are dropped once done. Flash writes only while stopped; over the user's data: the dialog */
static void act_do(void)
{
    uint32_t c = act_col(), id, k = (uint32_t)song.g[G_SLOT] - 1u;
    if (!c--)
        return;
    if (cur_page()->graph == GR_EVENTS) {
        ev_oct();
        return;
    }
    if (cur_page()->graph == GR_TOOLS) {
        if (c > 2u)
            return;
        if (!act_ready()) {                               /* nothing there to clear */
            ui_message(c == 2u ? "ALL DEFAULT" : "NOTHING TO CLEAR");
            return;
        }
        if (c == 2u && transport_busy())                  /* (RESTORE ALL writes flash) */
            ui_message("STOP TO SAVE");
        else
            confirm_open(c == 0u ? CF_CLEAR_SEQ : c == 1u ? CF_INIT_SOUND : CF_RESTORE_ALL, song.sel);
        return;
    }
    if (cur_page()->graph == GR_PATS) {                   /* LOAD (1), SAVE (2): the slot picked */
        uint32_t ps = pat_pick();
        if (c == 2u) {
            confirm_open(CF_OVR_PSLOT, ps);               /* (replaces what the slot holds: the dialog, then the NAME screen) */
        } else if (pat_needs_confirm(TSEL)) {             /* the user's steps: the dialog */
            confirm_open(CF_LOAD_PAT, song.sel);
        } else {                                          /* empty, or a pattern loaded and untouched */
            pat_load_ui(TSEL, ps);
        }
        return;
    }
    if (cur_page()->graph == GR_SLOTS) {                  /* MULTI: 1 LOAD (stays picked), 2 SAVE (NAME first) */
        if (c != 1u)
            ui.act = 0;
        if (c == 1u) {
            project_load(k);                              /* (no dialog, as PROJECT's LOAD; playing: it goes on) */
        } else if (c == 2u) {
            if (transport_busy())
                ui_message("STOP TO SAVE");
            else if (project_used(k))
                confirm_open(CF_OVR_PROJ, k);             /* OVERWRITE M05? */
            else
                name_open(NK_PROJ_SAVE, k);
        }
        return;
    }
    id = cur_page()->id[c & 3u];
    ui.act = 0;
    switch (id) {
    case G_CLRSEQ:
        confirm_open(CF_CLEAR_SEQ, song.sel);
        break;
    default:                                              /* G_INITSND */
        init_sound();                                     /* engine defaults + its first preset (the steps stay), KEY TRK at its new-sound default */
        ui_message("SOUND INIT");
        ui.force = 1;
        break;
    }
}

/* OCT- / OCT+ where they answer (the dialogs, the menu, action pages): on release, and only a press
 * that began there; both down together (UPDATE MODE, main.c) is no tap. Bit 0 OCT-, bit 1 OCT+ */
static uint32_t oct_taps(uint32_t pressed, int here)
{
    static uint8_t down, chord;
    uint32_t dn = panel.btn[B_OCTDN], up = panel.btn[B_OCTUP];
    uint32_t now = ((fm1_in.buttons >> dn) & 1u) | ((fm1_in.buttons >> up) & 1u) << 1, tap;
    if (here)
        down |= (uint8_t)(((pressed >> dn) & 1u) | ((pressed >> up) & 1u) << 1);
    if (now == 3u)
        chord = 1;
    tap = down & ~now;
    down &= (uint8_t)now;
    if (chord) {
        tap = 0;
        chord = now != 0u;
    }
    return tap;
}

/* MENU > CONTROL > CHORD ENTRY ADD (1.2, #155: chords with one hand): a key's notes go into the cursor step beside what
 * is there (up to 4), or out of it when its note is there already (a key that adds a chord takes all of it out); MONO
 * keeps one note (another key replaces it). A TIE or REST step becomes a note step; one with no note left a REST, as
 * EDIT leaves it */
static void step_toggle(const track_t *t, step_t *st, const uint8_t *ch, uint32_t n)
{
    uint32_t i, j, k;
    if (st->time != ST_NOTE) {
        st->n = 0;
        st->time = ST_NOTE;
    }
    for (j = 0; j < st->n && st->note[j] != ch[0]; j++)
        ;
    if (j < st->n) {                                   /* there: its notes out */
        for (i = 0; i < n; i++)
            for (j = 0; j < st->n; j++)
                if (st->note[j] == ch[i]) {
                    for (k = j; k + 1u < st->n; k++)
                        st->note[k] = st->note[k + 1u];
                    st->n--;
                    break;
                }
        if (!st->n)
            st->time = ST_REST;
        return;
    }
    if (t->p[P_VOICE]) {   /* MONO / LEG / UNI: one note */
        st->note[0] = ch[0];
        st->n = 1;
        return;
    }
    for (i = 0; i < n && st->n < 4u; i++) {
        for (j = 0; j < st->n && st->note[j] != ch[i]; j++)
            ;
        if (j == st->n)
            st->note[st->n++] = ch[i];
    }
}

/* SEQ step entry = step recording (1.2, Discussion #133: only with the track armed and the transport stopped), acid
 * style: the keys pressed together (POLY: up to 4 notes, MONO: the last one) become the cursor step; releasing all
 * keys moves on one step (wrapping inside LEN). With CHRD on a key writes what it sounds, as live recording does:
 * POLY its chord, MONO the chord's root. MENU > CONTROL > CHORD ENTRY ADD (1.2, #155): each key adds its notes to
 * the cursor step or takes them out (step_toggle), one after another with one hand, and letting go moves nothing: the
 * cursor moves by KNOB 1 (STEP) or PRESETS only, as it always could (EDIT still clears the step and moves on) */
static void seq_entry(uint32_t pressed)
{
    track_t *t = TSEL;
    step_t *st = &t->step[ui.cursor];
    uint32_t k, add = (ui_prefs2 & (PREF_CHORD_ADD >> 16)) != 0u;
    for (k = 0; k < 27u; k++) {
        uint8_t ch[CHORD_MAX];
        int32_t r;
        uint16_t mask;
        uint32_t note, n, i, j;
        if (!((pressed >> k) & 1u))
            continue;
        note = kb_map(t, k);
        if (note == KB_SILENT)
            continue;
        if (!ui.entry_open) {
            ui.entry_open = 1;
            if (!add) {
                st->n = 0;
                st->time = ST_NOTE;
            }
        }
        n = chord_make(t, note, ch, &r, &mask);        /* (CHRD OFF, a kit: the note alone; MONO: the root) */
        if (add)
            step_toggle(t, st, ch, n);
        else if (t->p[P_VOICE]) {
            st->note[0] = ch[0];
            st->n = 1;
        } else {
            for (i = 0; i < n && st->n < 4u; i++) {
                for (j = 0; j < st->n && st->note[j] != ch[i]; j++)
                    ;
                if (j == st->n)
                    st->note[st->n++] = ch[i];
            }
        }
        last_note = (uint8_t)note;
    }
    if (ui.entry_open && !(fm1_in.notes & ~kb_layer)) {
        if (add)
            ui.entry_open = 0;                          /* (ADD: the cursor stays) */
        else
            cursor_set(ui.cursor + 1);
    }
}

/* Discussions #92 / #94 (SPEC 1.1a: no navigation): the PRESETS knob by page (the menu, a dialog, NAME and the layers: ui_input before this).
 *   PATCHES: the same as its KNOB 1 (pl_step: the one list of slots). The SEQ pages (STEP; PARAMETER LOCKS) and the list / action pages PATTERNS, MULTI:
 *     nothing (up to DUELL 3.4 the same as their KNOB 1, the cursor / the row: a second way to navigate, SPEC 1.1a;
 *     a sound load there would drop the track's motion: never); TOOLS: nothing
 *   HOME, PRESETS and every other page (EDIT, ENV, LFO, FX, SCL, ARP, MIXER, CLOCK, ...): the selected track's
 *     sound, one list over every engine, then the used user presets (preset_step). A sound load keeps the steps
 *     (SAVE held undoes it). Up to 1.0.3 it did that on HOME and PRESETS only */
static void presets_turn(int32_t s)
{
    const page_t *pg = cur_page();
    uint32_t g = pg->graph;
    if (g == GR_BROWSE) {
        pl_step(0xFFu, s);                                /* PATCHES: the same as KNOB 1, one place a read */
    } else if (g == GR_ROLL || g == GR_SLOTS || g == GR_PATS || g == GR_EVENTS) {
        /* SPEC 1.1a: no second way to move the cursor / the row / the slot (KNOB 1 is it): nothing */
    } else if (g != GR_TOOLS) {
        preset_step(s);
    }
}

/* PLAY STOP (label: it plays and stops): running, a press stops at once; stopped, a short press starts on its RELEASE (a press never starts
 * anything: held 0.6 s it is STOP ALL and nothing starts); a second press within 300 ms (the first starts on release: a blip at most) or
 * a hold of 0.6 s STOP ALL: seq.c stop_all (transport and arps stopped, every voice faded out at once, held-note state cleared, All Sound
 * Off + All Notes Off out on both parts' channels). The hold fires once while the button is down; letting go does nothing more */
#define PLAY_DBL_TICKS (300u * 1000u * FM1_TICKS_PER_US)
#define PLAY_HOLD_TICKS (600u * 1000u * FM1_TICKS_PER_US)
static void play_stop_all(void)
{
    transport_req = 4;
    ui_message("STOP ALL");
    ui.msg_t = 50;
}
/* PLAY STOP pressed (ui_input's buttons; the GUIDE's too, ui_guide.c) */
static void play_press(uint32_t now)
{
    if (ui.play_last && now - ui.play_last < PLAY_DBL_TICKS) {   /* the second press within 300 ms: STOP ALL (the first one acted at once) */
        play_stop_all();
        ui.play_last = 0;
        ui.play_t0 = 0;
        ui.play_go = 0;
        return;
    }
    ui.play_last = now | 1u;                            /* (a hold: PLAY_HOLD_TICKS, play_hold) */
    ui.play_t0 = now | 1u;
    if (song.playing || seq_counting())                 /* (a count-in: PLAY stops it); PLAY loops the parts' */
        transport_req = 2;                              /* patterns until STOP (no song mode) */
    else
        ui.play_go = 1;                                 /* stopped: nothing starts on the press (a hold is STOP ALL, a fade-out must not */
}                                                       /* start the sequencer first); a short press starts on release (play_hold) */
static void play_hold(uint32_t now)
{
    if (!((fm1_in.buttons >> panel.btn[B_PLAY]) & 1u)) {
        ui.play_t0 = 0;
        if (ui.play_go) {                               /* a short press from stopped: it starts now, on the release (a hold is STOP ALL, */
            ui.play_go = 0;                             /* nothing starts) */
            if (!song.playing && !seq_counting() && !name_on() && !ui.confirm) {
                transport_req = 1;                      /* (not if something started it meanwhile: MIDI Start, REC) */
                if (mods_off & MODS_SEQ)
                    ui_message(MODS_FULL[1]);           /* (0.2.14: PLAY runs the clock, the arps and the LFO sync; no stored step plays) */
            }
        }
        return;
    }
    if (ui.play_t0 && now - (ui.play_t0 & ~1u) > PLAY_HOLD_TICKS) {
        ui.play_go = 0;
        play_stop_all();
        ui.play_t0 = 0;
        ui.play_last = 0;
    }
}

/* HOME / REC / SAVE: tap on release, hold 0.7 s fires once. t0 = press time | 1,
 * bit 1 = fired (or swallowed: then the release is no tap either) */
enum { BT_NONE, BT_TAP, BT_HOLD };
static uint32_t btn_hold(uint32_t *t0, uint32_t label, uint32_t now, int hold_ok)
{
    uint32_t tap;
    if ((fm1_in.buttons >> panel.btn[label]) & 1u) {
        if (!*t0)
            *t0 = (now | 1u) & ~2u;
        else if (hold_ok && !(*t0 & 2u) && now - (*t0 & ~3u) > 700u * 1000u * FM1_TICKS_PER_US) {
            *t0 |= 2u;
            return BT_HOLD;
        }
        return BT_NONE;
    }
    tap = *t0 && !(*t0 & 2u);
    *t0 = 0;
    return tap ? BT_TAP : BT_NONE;
}

/* the quick layers: ui_layer.c (included after this file); the GUIDE (ui_guide.c, at its end) */
static int guide_input(uint32_t pressed, uint32_t rec, uint32_t now);
static void layer_masks(void);
static void layer_arm(uint32_t pressed, uint32_t now);
static uint32_t layer_held(void);
static int layer_knobs_quiet(void);
static uint32_t layer_gesture(uint32_t now, uint32_t combo);
static void layer_show(void);
static void layer_tap(uint32_t l);
static void layer_keys(uint32_t keys);
static void layer_knob(uint32_t k, int32_t s);
static void fx_map_sync(void);
static void fx_assign(int32_t s);
static void fx_default(void);
static int layer_play(void);
static int layer_set_open(void);
static uint32_t layer_oct(uint32_t pressed, uint32_t oct);
static int layer_glo_oct(uint32_t b);                   /* (0.2.24: OCT- / OCT+ with GLO held: MUTE 1 / MUTE 2) */
static int layer_glo_held(void);                        /* (0.2.24: GLO down: OCT- / OCT+ are the mutes, nobody's taps) */
static void layer_oct_open(uint32_t pressed);
static int layer_allowed(void);
static uint32_t ly_bit(uint32_t l);
static void layer_lock_input(uint32_t pressed);

/* a page button went down (EDIT FX ENV LFO ARP SEQ SCL GLO: not HOME, SAVE, PLAY, REC, OCT): leaves a dialog or NAME */
static int leave_pressed(uint32_t pressed)
{
    static const uint8_t LV[] = {B_EDIT, B_FX, B_ENV, B_LFO, B_ARP, B_SEQ, B_SCL, B_GLO};
    uint32_t i, m = 0;
    for (i = 0; i < sizeof LV; i++)
        m |= 1u << panel.btn[LV[i]];
    return (pressed & m) != 0u;
}

/* a page button let go (they act on release; a layer's own button: layer_gesture). 1: it acted (EDIT on STEP, USER,
 * PROJECT, PARAMETER LOCKS) instead of opening a page */
static int page_tap(uint32_t b)
{
    uint32_t f;
#if !BOARD_SMK37                                        /* (the SMK-37: OCTAVE- held + a knob, knob_reset) */
    if (b == B_EDIT && song.seq_mode && cur_page()->graph == GR_ROLL) {   /* STEP: EDIT clears the step (its locks with it) */
        step_clear(&TSEL->step[ui.cursor]);
        (void)motion_clear_locks(TSEL, ui.cursor);
        cursor_set(ui.cursor + 1);
        ui_message("STEP CLEARED");
        return 1;
    }
    if (b == B_EDIT && cur_page()->graph == GR_EVENTS) {   /* PARAMETER LOCKS: EDIT deletes the row's record */
        ev_delete();
        return 1;
    }
#endif
    /* (SAVE > PATCHES / MULTIS: EDIT used to rename; it said NOT STORED / EMPTY PLACE and stayed, so the SAVE pages could not
     * be left with EDIT. Every page button leaves them now, saving nothing.) */
    for (f = FAM_HOME + 1u; f < FAM_COUNT; f++)        /* (GLO SEQ SAVE ..: HOME is ui_input's, home_tap) */
        if (FAM_BTN[f] == b && b != B_HOME) {
            open_family(f);
            return 0;
        }
    return 0;
}

/* a track on a retired engine (DUELL 0.2.9: a stored SAMPLE / GRAIN / SLICE sound, engines.c eng_gone_on; it plays silent): the no-file
 * icon and NO ENGINE (ui.c MSG_NO_ENGINE). Once per track and engine: at power-on, a sound, multi or project load; again after another
 * engine or a project load. One a frame; after a message already showing (LOADED) as the second message. Not on notes */
static void gone_notice(void)
{
    uint32_t k, code;
    for (k = 0; k < NSHOWN; k++) {
        code = 0;
        if (!eng_gone_on(&trk[k], &code)) {
            snd_said[k] = 0;
            continue;
        }
        if (snd_said[k] == code)
            continue;
        snd_said[k] = (uint8_t)code;
        if (ui.msg_t)
            str_cpy(ui.msg2, MSG_NO_ENGINE, sizeof ui.msg2);
        else
            ui_message(MSG_NO_ENGINE);
        return;
    }
}

/* messages of things that happened elsewhere (a load, the editor, MIDI in): after this frame's own */
static void ui_notices(void)
{
    static uint32_t midi_t, midi_last;
    gone_notice();
#if DUELL_TWOCORE
    if (tc_say) {                                       /* DUELL 1.1 (owner 2026-10-25): the second core is not playing part 2 (a fault, a pause, or it did not start): fewer voices; said once each time */
        tc_say = 0;
        notice_show("ONE CORE ONLY", "FEWER VOICES");   /* (1.3.3, owner: full screen, long enough to read; was a header message) */
    }
#endif
    ml_poll();                                          /* (MIDI LEARN: a CC came for the picked parameter) */
    if (motion_full) { motion_full = 0; ui_message("PARAMETER LOCKS FULL"); }
    if (midi_hint) {                                    /* MIDI notes into a track that is not selected */
        uint32_t h = midi_hint;
        midi_hint = 0;
        if (!ui.msg_t && (h != midi_last || fm1_ms - midi_t > 4000u)) {
            midi_last = h;
            midi_t = fm1_ms;
        }
    }
}

/* the power-on splash (ui_draw.c): any button, key or knob ends it and is used up by that (the page is not drawn under it);
 * MIDI never does. Called by ui_input while it is up */
static void splash_input(uint32_t pressed, uint32_t notes)
{
    uint32_t k, moved = 0;
    for (k = 0; k < NE; k++)
        moved |= panel_enc(k) != 0;
    if (splash_guide) {                                 /* DUELL 1.1, the first start: OCT + goes to the guide, HOME skips it (the guide is then seen); nothing else ends this splash */
        if ((pressed >> panel.btn[B_HOME]) & 1u) {
            splash_guide = 0;
            ui_prefs2 |= (uint8_t)(PREF_GUIDE_SEEN >> 16);
            settings_save();
            splash_end();
        } else if ((pressed >> panel.btn[B_OCTUP]) & 1u)
            splash_end();
        return;
    }
    if (pressed || notes || moved)
        splash_end();
}

/* DUELL 0.1: the first start of a unit with no valid settings (ui.c first_boot_pending): once the settings bytes are synced (mode_settings,
 * morph_settings have run), MODE is LAYER (the default of a new unit) and default multi M01 is loaded exactly as SAVE > MULTIS' LOAD does it
 * (project_load(0): the default record, both parts, the mode, tempo and globals the multi holds, nothing hard-coded here). The settings are
 * saved at once (settings_save, 2 s after the changes at the latest), so the next start finds valid settings and starts as any other */
static void first_boot_poll(void)
{
    if (!first_boot_pending || !ui.mode_ok || !ui.mix_ok || !ui.mset_ok)
        return;
    first_boot_pending = 0;
    duell_mode_req = DM_LAYER;
    {   /* (0.2.11: a new unit takes all of M01, XFADE .. too, whatever MODE RECALL says: it is the one load that is not the user's) */
        uint8_t keep = ui_prefs2;
        ui_prefs2 |= PREF_MODE_RECALL >> 16;
        project_load(0);
        ui_prefs2 = keep;
    }
    morph.target = MT_BOTH;                             /* (2026-10-29: a new unit in LAYER starts with the part selector on BOTH) */
    settings_save();
}

static void ui_input(void)
{
    uint32_t pressed = fm1_input_edges(0), notes = fm1_input_note_edges(), now = fm1_ticks(), id, b, k;
#if BOARD_SMK37
    smk_ui_poll();                                      /* the faders, the pads' LEDs (smk_ui.c) */
    pressed = smk_buttons(pressed);                     /* KNOB BANK, < >, CHORD: theirs, not the FM-1 labels' */
#endif
    uint32_t home, rec, save;
    uint32_t oct;
    uint32_t lay, combo = 0, lytap, lkeys, kq = 0;
    int32_t s, ks[4] = {0, 0, 0, 0};
#if DUELL_BENCH
    if (bench_input(pressed, notes))                    /* (bench builds: the BENCH screen takes the frame, its keys and knobs; src/bench.c) */
        return;
#endif
    fm6_poll();                                         /* FM6: PTCH turned -> its patch */
    morph_poll();                                       /* DUELL 4b: MIDI's MORPH actions, AMOUNT / TARGET's settings */
    mac_settings();                                     /* DUELL 1.3: the MIDI PRESET to the MIDI side, the MACROS' offsets to the audio side (ui.c) */
    pc_poll();                                          /* DUELL: MIDI's PROGRAM CHANGEs (ui.c) */
    pl_poll();                                          /* DUELL 0.2.16: PATCHES' accelerated K1 loads the sound it settled on (ui.c) */
    mode_settings();                                    /* DUELL step 5: the MODE and its settings byte */
    scale_sync();                                       /* DUELL: the global SCALE / ROOT / OFF-SCALE <-> their settings bytes (ui.c) */
    midi_ch_sync();                                     /* DUELL step 6: GLO > MIDI' parts' channels and their settings bytes */
    first_boot_poll();                                  /* DUELL 0.1: a new unit starts in LAYER with M01 */
    clock_poll();                                       /* DUELL 0.2.14: CLK AUTO's switch said in the header */
#if DUELL_VELO
    sense_enable(keyvel_on());
    sense_at_enable(aftert_on());
    sense_vel_type_set(keyvel_type());                  /* (DUELL 1.1: the curve types, from the saved setting the same way) */
    sense_at_type_set(aftert_type());                       /* (MENU > CONTROL > AFTERTOUCH: the same way, its own line) */                          /* (MENU > CONTROL > KEY VELOCITY: from the saved setting at power-on, and a record imported later; a no-op while it holds) */
#endif
#if SMK_SCREEN
    smk_pad_wait = (uint8_t)pad_wait_get();             /* (DUELL 1.5.5: MENU > PLAYING > PAD WAIT, PAD STRENGTH, from the saved setting) */
    smk_pad_str = (uint8_t)pad_str_get();
#endif
    scope_mix = 0;                                      /* (0.2.14: MENU > SCOPE is gone, the scope always draws OUT; a stored MIX bit is ignored) */
    rp_apply();                                         /* (MENU > CLICK, CLICK LEVEL, COUNT-IN: click.c, seq.c) */
    cmp_sync();                                         /* (0.2.21 GLO > COMP: song.cp[] <-> the settings word, fx.c cmp_cfg for the audio side) */
    ms_sync();                                          /* (0.2.23 GLO > WIDTH: song.ms[] <-> the settings bytes, fx.c wd_sel for the audio side) */
    bm_sel = (uint8_t)(song.bm > 0 && song.bm <= (int16_t)BM_N ? song.bm : 0);   /* (0.2.19 MASTER > BASS MONO: fx.c; the editor take effect here too) */
    mods_apply();                                       /* (0.2.14 GLO > MODULES: the four switches to the audio side, core.h mods_off) */
    if (!ui.menu)
        usb_serial_apply();                             /* (MENU > USB SERIAL: when the menu has closed) */
    if (scr_input(pressed, notes))                      /* MENU > SCREEN OFF: dark, or the wake gesture: swallowed */
        return;                                         /* (before the buttons' timers: no tap or hold after it) */
    if (splash_on) {                                    /* the power-on splash: its key ends it, nothing else sees it */
        splash_input(pressed, notes);
        return;
    }
    if (notice_on) {                                    /* 1.3.3: a full-screen notice (ui_draw.c): any button, key or knob ends it and is used up by that */
        uint32_t k, moved = 0;
        for (k = 0; k < NE; k++)
            moved |= panel_enc(k) != 0;
        if (notice_drawn && (pressed || notes || moved))
            notice_end();
        return;
    }
    play_hold(now);
#if BOARD_SMK37
    home = btn_hold(&ui.home_t0, B_HOME, now, 0);      /* (PATCH held opens no MENU: BT does, smk_ui.c) */
#else
    home = btn_hold(&ui.home_t0, B_HOME, now, 1);
#endif
    rec = btn_hold(&ui.rec_t0, B_REC, now, 0);          /* (a tap; held, the REC layer: ui_layer.c) */
    if (ui.guide && guide_input(pressed, rec, now))     /* DUELL 0.2.11: the GUIDE takes the frame (ui_guide.c); a page button or SAVE */
        return;                                         /* closed it and goes on below to its job, as from the MENU */
    if (ui.menu && (leave_pressed(pressed) || ((pressed >> panel.btn[B_SAVE]) & 1u))) {   /* DUELL 0.2.2: a page button (or SAVE) while the MENU is */
        if (ui.confirm == CF_ERASE_ALL)                 /* open (any tab, ABOUT, TEST, ERASE DATA's dialog): the menu closes (a changed setting is */
            ui_message("NOTHING ERASED");               /* saved as HOME does; a dialog is cancelled, nothing erased) and the button goes on to its */
        menu_close();                                   /* page like on any page (the same way as a dialog's, below). CALIBRATION is its own loop */
    }
    save = btn_hold(&ui.save_t0, B_SAVE, now, !ui.menu && !ui.confirm);   /* held: SAVE OVER (patch_save_ask) */
    if (!ui.menu && (ui.confirm || name_on()) && leave_pressed(pressed)) {   /* a page button in a dialog / NAME: cancelled (nothing */
        if (name_on())                                  /* written, before the layers look at it, so the button goes on to its */
            name_close();                               /* page like on any page) */
        ui.confirm = 0;
        ui.force = 1;
        ui_message("NOT SAVED");
    }
    layer_lock_input(pressed);                          /* (#83: a button closes a locked layer) */
    layer_arm(pressed, now);
    if (((pressed >> panel.btn[B_REC]) & 1u) && ui.ly == LAYER_REC)
        ui.rec_t0 |= 2u;                                /* (REC is its layer's button now: its tap is layer_tap's) */
    layer_oct_open(pressed);                            /* (OCT± with a SET layer's button down: it opens now) */
    oct = oct_taps(pressed, (ui.menu || ui.confirm || act_cols() || name_on() || layer_set_open() || ui.ml.on) && !layer_glo_held());   /* (0.2.24: with GLO held OCT- / OCT+ are the mutes: no tap for anyone) */
    oct = layer_oct(pressed, oct);                      /* (a SET layer's OCT-: put back) */
    oct_rel(ui.menu || ui.confirm || act_cols() || name_on() || layer_set_open() || ui.ml.on);   /* (OCT± on a normal page: on release) */
    layer_masks();                                      /* seq.c: keys pressed with a layer's button are its own */
    lay = layer_held();
    {   /* a key pressed with the button: a combo (its edge, or the ISR already took it); then not the grid's or a step's */
        static uint32_t kb_seen;
        lkeys = kb_layer & ~kb_seen;
        combo = lay && (lkeys || (notes && ly_keys(ui.ly)));   /* (a QUICK EDIT layer's keys are notes: no combo, its tap stays a tap) */
        kb_seen = kb_layer;
    }
    if (lay && ly_keys(ui.ly))
        lkeys |= notes & ~fm1_in.notes;                 /* (tapped and let go already) */
    notes &= ~kb_layer;
    perf_input(pressed, now, lay);                      /* PERFORM: FX held / tapped, its keys (ui_perform.c) */
    notes &= ~(kb_perf | (perf_keys ? PF_WHITE : 0u));   /* (its keys are no grid's or step's) */
    if (lay) {                                          /* a layer's button held: keys, knobs and buttons are combos */
        combo |= (pressed & ~ly_bit(ui.ly) &            /* (REC + PLAY: PLAY plays and REC let go soon is still */
                  ~(ui.ly == LAYER_REC ? 1u << panel.btn[B_PLAY] : 0u)) != 0u;   /* a tap, it arms: as before) */
        notes = 0;                                      /* (the keys are the layer's, not the grid's or a step's) */
        if (pressed & (1u << panel.btn[B_SAVE]))       /* no SAVE OVER, no page */
            ui.save_t0 |= 2u;
        if (pressed & (1u << panel.btn[B_HOME]))       /* no menu, no HOME */
            ui.home_t0 |= 2u;
        for (k = 0; k < 4u; k++)                        /* KNOB 1..4: the layer's (ui_layer.c layer_knob) */
            if ((ks[k] = panel_enc(EN_K1 + k)) != 0)
                combo = 1;
        panel_enc(EN_PRESET);                           /* (a stray turn would load another sound: dropped) */
        panel_enc(EN_ALGO);                             /* (another track: OCT- puts back the layer's track only) */
        panel_enc(EN_SELECT);                           /* (SELECT turns the page, never in a layer: nothing) */
    } else if ((kq = (uint32_t)layer_knobs_quiet()) != 0) {   /* a layer letting go: KNOB 1..4 are nobody's (#39) */
        for (k = 0; k < 4u; k++)
            if (panel_enc(EN_K1 + k) != 0)
                combo = 1;                              /* (with the button let go this frame: no tap) */
    }
    lytap = layer_gesture(now, combo);
    layer_show();
    layer_keys(lkeys);
    for (k = 0; k < 4u; k++)
        if (ks[k]) {
            knob_rec_begin(k);                          /* (record on: a lockable parameter's turn records a lock) */
            layer_knob(k, ks[k]);
            knob_rec_end();
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
        }
    song.grid = (uint8_t)keys_mode();                 /* (the menu, a dialog: the keys play again; NAME: silent) */
    if (home == BT_TAP && ui.menu) {                    /* HOME (pressed, or held) closes the menu, from ABOUT too; */
        menu_close();                                   /* the release of the hold that opened it is no tap */
        home = BT_NONE;                                 /* (menu_close went HOME already) */
    } else if (home == BT_HOLD) {                       /* HOME held: open the menu, or leave it */
        if (ui.menu) {
            menu_close();
        } else {
            ui.menu = 6;                                /* (DUELL 1.3: the list of the sections, at the section it was left at) */
            ui.confirm = 0;                             /* (a clear dialog is cancelled, NAME too) */
            name_close();
            ui.force = 1;
            song.seq_mode = 0;
        }
    }
    if (rec == BT_TAP && !ui.menu && !ui.confirm && !name_on())   /* REC pressed in another layer (REC alone: */
        rec_tap();                                      /* its layer's tap); nothing in the menu, a dialog or NAME */
    if (ui.menu) {                                      /* SAVE / REC taps do nothing here (HOME: above) */
        if (!ui.confirm) {                              /* owner 2026-11-15 (one rule with the GUIDE and every page): PLAY plays and stops, REC is the HOLD switch
                                                         * (always HOLD here, whatever page is under SETTINGS); SAVE never comes here: it closes SETTINGS and opens SAVE, above */
            if ((pressed >> panel.btn[B_PLAY]) & 1u)
                play_press(now);
            if (rec == BT_TAP)
                rec_hold_tap();
        }
        if (ui.save_t0)
            ui.save_t0 |= 2u;
        ui.pg_down = 0;
        if (ui.confirm == CF_ML_CLEAR) {                /* (owner 2026-11-15: MIDI LEARN's CLEAR ALL dialog, over SETTINGS: OCT+ YES, OCT- NO or a page button cancels) */
            if (oct & 2u) {
                ui.confirm = 0;
                ml_act = 0;
                ui.force = 1;
                ui_message(ml_clear_all() ? "LEARN CLEARED" : "NOTHING LEARNED");
            } else if ((oct & 1u) || leave_pressed(pressed)) {
                ui.confirm = 0;
                ui.force = 1;
                ui_message("NOTHING CLEARED");
            }
            enc_drop();
            return;
        }
        if (ui.confirm == CF_ERASE_ALL) {               /* DUELL 0.2.2: MENU > SYSTEM > ERASE DATA's dialog, over the menu: OCT+ YES erases and */
            if (oct & 2u) {                             /* restarts the unit as new; OCT- NO and any page button cancel, nothing erased */
                int rc = erase_data_run();
                ui.confirm = 0;
                ui.force = 1;
                ui_message(rc == 0 ? "ERASED, RESTARTING" : rc == 3 ? "STOP TO ERASE" : "ERASE FAILED");
            } else if ((oct & 1u) || leave_pressed(pressed)) {
                ui.confirm = 0;
                ui.force = 1;
                ui_message("NOTHING ERASED");
            }
            enc_drop();
            return;
        }
        if (!ui.home_t0)
            menu_input(oct);
        return;
    }
    if ((ui.confirm || name_on()) && home == BT_TAP) {  /* HOME in a dialog / NAME: cancelled, nothing written, then HOME's page */
        if (name_on())
            name_close();
        ui.confirm = 0;
        ui.force = 1;
        ui_message("NOT SAVED");
        home_tap();
        home = BT_NONE;
    }
    if (name_on() && !ui.confirm) {                     /* NAME: the keys type, KNOB 1 / 2, OCT+ / OCT- (ui_name.c); */
        if (ui.save_t0)                                 /* SAVE does nothing */
            ui.save_t0 |= 2u;
        if (((pressed >> panel.btn[B_PLAY]) & 1u) && (song.playing || seq_counting()))
            transport_req = 2;                          /* PLAY stops a transport started meanwhile (MIDI Start, the
                                                         * editor) so the name can be saved; it never starts one */
        ui.pg_down = 0;
        name_input(notes, oct);
        return;
    }
    if (save == BT_HOLD && !ui.confirm)                 /* SAVE held: the patch saved over itself, after its dialog */
        patch_save_ask();
    else if (save == BT_TAP && !ui.confirm)             /* SAVE acts on release (a hold is SAVE OVER): the SAVE pages, */
        open_family(FAM_SAVE);                          /* from every page (it saves nothing by itself) */
    if (ui.confirm) {                                   /* OCT- cancels, OCT+ does it; nothing else reacts */
        if (oct & 2u) {
            uint32_t kind = ui.confirm;
            ui.confirm = 0;
            ui.force = 1;
            if (kind == CF_OVR_PROJ) {                  /* overwrite: the NAME screen writes it */
                name_open(NK_PROJ_SAVE, ui.confirm_trk % 16u);
            } else if (kind == CF_HOLD_PSLOT) {         /* SAVE held on PATTERNS: straight into the slot, its name kept */
                char tag[4], pn[13];
                pat_label(ui.confirm_trk % PS_SLOTS, tag, pn);
                pslot_save_ui(ui.confirm_trk % PS_SLOTS, pn);
            } else if (kind == CF_HOLD_MULTI) {         /* SAVE held on MULTIS: straight into the slot, its name kept */
                char pn[13];
                project_name(ui.confirm_trk % MU_SLOTS, pn);
                project_save_as(ui.confirm_trk % MU_SLOTS, pn);
            } else if (kind == CF_RESTORE_ALL) {
                patch_restore_all_do();
            } else if (kind == CF_LOAD_PAT) {
                pat_load_ui(&trk[ui.confirm_trk % NTRK], pat_pick());
            } else if (kind == CF_CLEAR_MOTION) {
                track_t *t = &trk[ui.confirm_trk % NTRK];
                load_begin(t, UNDO_PAT); motion_clear(t); load_end(t); ui_message("PARAMETER LOCKS CLEARED");
            } else if (kind == CF_OVR_PSLOT) {
                name_open(NK_PATTERN, ui.confirm_trk % PS_SLOTS);
            } else if (kind == CF_SAVE_OVER) {
                patch_save_do(ui.confirm_trk >= 2u);
            } else if (kind == CF_INIT_SOUND) {
                init_sound(); ui_message("SOUND INIT");
            } else {
                track_t *t = &trk[ui.confirm_trk % NTRK];
                load_begin(t, UNDO_PAT);
                track_defaults_steps(t);
                load_end(t);
                t->nheld = 0;                           /* and the latched arp chord */
                t->arp_phys = 0;
                if (kind != CF_CLEAR_TRK)
                    ui_message("PATTERN CLEARED");
            }
        } else if (oct & 1u) {
            ui.confirm = 0;
            ui.force = 1;
        }
        if (ui.confirm == CF_SAVE_OVER && ui.confirm_trk < 2u) {   /* SAVE held: K1 picks the slot the sound goes to (round the ends) */
            int32_t st = panel_enc(EN_K1);
            if (st) {
                int32_t d = (ui_prefs & PREF_ACCEL) ? accel(EN_K1, st, (int32_t)UP_SLOTS) : st > 0 ? 1 : -1;
                ui.svs = (uint8_t)((((int32_t)ui.svs + d) % (int32_t)UP_SLOTS + (int32_t)UP_SLOTS) % (int32_t)UP_SLOTS);
                ui.force = 1;
            }
            if (panel_enc(EN_K2)) {                     /* 0.2.21: K2 RENAME - the NAME screen for the sound's name, back here after it */
                name_open(NK_SAVE_NAME, ui.confirm_trk);
                ui.confirm = 0;
            }
        }
        ui.pg_down = 0;
        enc_drop();
        return;
    }
    if (lytap)                                          /* a layer's button acts on release (held: the layer; SEQ's */
        layer_tap(lytap);                               /* on every page since 1.2, its tap the SEQ pages) */
    if (home == BT_TAP)                                 /* HOME acts on release: a hold opens the menu */
        home_tap();
    cursor_fix();                                       /* LEN may have changed (knob, editor, load) */
    for (id = 0; id < PANEL_NBTN; id++) {
        if (!((pressed >> id) & 1u))
            continue;
        b = panel_btn_of(id);
        switch (b) {
        case B_PLAY:
            if (!layer_play())                          /* (GLO held: RESTART) */
                play_press(now);
            break;
        case B_SEQ:
        case B_REC:                                     /* tap: above; held, its layer (ui_layer.c) */
        case B_SAVE:
        case B_GLO:                                     /* (0.2.11: QUICK GLO; a tap is layer_tap's) */
        case B_EDIT:
        case B_LFO:                                     /* (0.2.9: the QUICK EDIT layers; a tap is layer_tap's, as EDIT's) */
        case B_ENV:
        case B_ARP:
        case B_HOME:
            break;
        case B_OCTDN:
        case B_OCTUP: {
            uint32_t both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
            if (layer_glo_oct(b))                       /* (0.2.24: GLO held: OCT- mutes part 1, OCT+ part 2; no octave, no pending tap) */
                break;
            if (act_cols() || layer_set_open() || ui.ml.on)   /* action pages: enter / back (below); SET layers: OCT-; */
                break;                                  /* MIDI LEARN: clear / done (below) */
            if ((fm1_in.buttons & both) == both) {      /* both together: the octave to 0 now, no tap after it */
                song.octave = 0;
                oct_show_t0 = fm1_ms ? fm1_ms : 1u;
                ui.force = 1;
                oct_pend = 0;
            } else {                                    /* one: the octave moves when it is let go (oct_rel), unless OCT- */
                oct_press_t0 = oct_pend ? oct_press_t0 : (fm1_ms ? fm1_ms : 1u);
                oct_pend |= (uint8_t)(b == B_OCTDN ? 1u : 2u);   /* was used as a modifier (knob_reset) */
            }
            break;
        }
        case B_FX:                                      /* FX: its page when let go; held 0.7 s, PERFORM (ui_perform.c perf_input); */
            if (ui.perf || (ui.fx_t0 & 2u))             /* in PERFORM a tap goes back (perf_input), no FX page */
                break;
            /* fall through */
        default:                                        /* page buttons (GLO): when let go */
            if (!lay)                                   /* (with a layer held: swallowed) */
                ui.pg_down |= (uint16_t)(1u << id);
            break;
        }
    }
    b = ui.pg_down & ~fm1_in.buttons;
    ui.pg_down &= (uint16_t)~b;
    for (id = 0; b; id++, b >>= 1)
        if (b & 1u)
            page_tap(panel_btn_of(id));
    if (act_cols() && (oct & 2u)) {                     /* action pages: OCT+ does the picked action, */
        act_do();
    } else if (act_cols() && (oct & 1u)) {              /* OCT- drops it, or (none picked) goes HOME */
        if (cur_page()->graph != GR_PATS && ui.act)
            ui.act = 0;
        else
            go_main();
    } else if (ui.ml.on && oct) {                          /* MIDI LEARN: OCT- clears the picked CC, OCT+ done */
        ml_oct(oct);
    }
    song.grid = (uint8_t)keys_mode();                 /* (seq.c: NAME's keys are silent) */
    if (song.seq_mode && cur_page()->graph == GR_ROLL) {   /* STEP */
        if (live_rec_sel() || !((song.rec >> song.sel) & 1u))   /* armed and playing: the keys record live, not
                                                         * into the cursor step too; not armed (1.2, #133): they
                                                         * only play, being on STEP writes nothing */
            ui.entry_open = 0;
        else
            seq_entry(notes);                           /* armed and stopped: step recording at the cursor */
    }

    /* #102: the knobs a layer took above are not read again here. The TIMER5 scan (10 kHz) counts detents while this
     * pass runs, so one landing after the layer's read went to the page as well: KNOB 1..4 edited the layer's control
     * and the page under it (HOME's sound, motion recorded), PRESETS could load a sound. They stay for the next pass */
    kq |= lay;
    if (!lay && (s = panel_enc(EN_PRESET)) != 0) {
        if (ui.perf)                                    /* PERFORM: the sound of the part(s) ALGORITHM chose (BOTH: each part its own step) */
            perf_presets(s);
        else
            presets_turn(s);
    }
    if (!lay && (s = panel_enc(EN_ALGO)) != 0)        /* ALGORITHM: the part on every page; MORPH, PERFORM: PART 1 / BOTH / PART 2 */
        algo_input(s);
    if ((s = panel_enc(EN_SELECT)) != 0 && !lay) {      /* SELECT: the previous / next sub-page of the screen (SPEC 1.2); never the tempo */
        if (ui.perf)                                    /* PERFORM: one page, nothing to select: SELECT is BALANCE (item 160: the two MIXER LEVELs, perf_balance) */
            perf_balance(s);
        else
            page_select(s);
    }
    for (k = 0; k < 4u && !kq; k++) {
        const page_t *pg = cur_page();
        int16_t *hv;
        if ((s = panel_enc(EN_K1 + k)) == 0)
            continue;
        if (kr_on[k]) {                                 /* a reset's knob still turning: ignored until it has been still (no creeping) */
            if (fm1_ms - kr_t[k] < KR_QUIET_MS) {
                kr_t[k] = fm1_ms;
                continue;
            }
            kr_on[k] = 0;
        }
        if (off_module(pg)) {                           /* item 125: its module is OFF: any knob jumps to MODULES */
            off_knob(k, s);
            continue;
        }
        if ((oct_pend & 1u) && ((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u) && !((fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u)) {
            /* OCT- held + a knob: that card to its default (once; the turn is not applied). No reset for that knob / page (0): the turn is
             * swallowed all the same (item 94): the value stays, and OCT- is a modifier, so its release moves no octave. 2: inapplicable, as before */
            knob_rec_begin(k);                          /* (record on: the reset value of a lockable parameter is recorded as its lock) */
            knob_reset(k);
            knob_rec_end();
            oct_mod = 1;
            kr_on[k] = 1;
            kr_t[k] = fm1_ms;
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
            continue;
        }
        if (pg->scope == SC_STEP || page_desc(pg, k, &hv) ||
            (pg->scope == SC_MORPH && !(pg->graph == GR_MORPHSET && k == 3u)) || pg->scope == SC_MODE || pg->scope == SC_MIDI || pg->scope == SC_TEST || pg->scope == SC_PERF || pg->scope == SC_MODS || pg->scope == SC_MACRO || pg->graph == GR_GLO ||
            (k == DUCK_LINK_SLOT && duck_midi_page(pg)) || (pg->scope == SC_SCALE && k < 3u) || (pg->scope == SC_FXSUM && k < 3u) ||            /* (SCALE: K1 SCALE, K2 ROOT, K3 OFF-SCALE; K4 is an empty column) */
            (pg->graph == GR_TEMPO && k == TEMPO_TAP_SLOT) ||
            ((pg->graph == GR_MOD || pg->graph == GR_PATS) && k == 0u)
            || fop_page(pg->graph)) {   /* (not an empty
                                                                                                          * column) */
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
        }
        knob_rec_begin(k);                              /* (record on: a lockable parameter's turn records a lock, motion.c) */
        edit_param(k, s);                               /* (song.sel's part only: ALGO_BOTH_EDIT_HOOK, algo_step) */
        knob_rec_end();
    }
    ui_notices();
}

/* ---------------------------------------------------- panel setup --- */
/* 30 s without input: give up and keep the old table (a stuck key cannot hang the boot). A piano key cancels at
 * any time: the keys are not part of what is taught, so one works whatever the buttons' table says */
#define SETUP_IDLE_MS 30000u
#define SETUP_GIVE_UP(t0) (fm1_ms - (t0) > SETUP_IDLE_MS || fm1_in.notes != 0u)
static void setup_title(void)
{
    lcd_fill(0, 0, 240, 240, T_BG);
    {   /* the title with its icon (the menu row's), centred together; M from y 8 as before */
        const char *t = "BUTTON MAP";                  /* (DUELL 0.2.14: the MENU row's name; was HARDWARE CALIBRATION) */
        int32_t x = (240 - (16 + 6 + text_w(&AF_M, t))) / 2;
        cv_begin(240, 24, T_BG);
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(2), "calibration title centred");
        GFX_HOOK_ALIGN(0, HEAD_MY + AF_M_CAP_Y, 0, HEAD_MY + AF_M_CAP_Y + AF_M_CAP_H, AL_V | AL_PASS,
                       "header icon on its title's line");
        (void)x;                                        /* (DUELL 1.1: no icon in a title) */
        cv_text(x + 22, HEAD_MY, &AF_M, t, T_TEXT);
        cv_blit(0, 5);
    }
    draw_text_box(0, 32, 240, &AF_S, "Teach each button and knob", T_MID, 1);
    draw_text_box(0, 206, 240, &AF_S, "ANY KEY: CANCEL", T_DIM, 1);
}
static void setup_show(const char *what, const char *name)     /* "PRESS" / "TURN RIGHT", the control */
{
    draw_text_box(0, 80, 240, &AF_S, what, T_MID, 1);
    draw_text_box(0, 100, 240, &AF_L, name, T_THEME, 1);
}
static void panel_setup(void)
{
    uint32_t i, used = 0, t0 = fm1_ms;
    const panel_t old = panel;
    setup_title();
    while (fm1_in.buttons) {                             /* wait for OCT-/OCT+ release */
        fm1_wdt_feed();
        if (SETUP_GIVE_UP(t0))
            goto timeout;
    }
    fm1_input_edges(0);
    for (i = 0; i < NB; i++) {
        uint32_t p = 0, id;
        setup_show("PRESS", B_NAME[i]);
        t0 = fm1_ms;
        while (!(p & ~used)) {
            fm1_wdt_feed();
            p |= fm1_input_edges(0);
            if (SETUP_GIVE_UP(t0))
                goto timeout;
        }
        for (id = 0; id < 14u; id++)
            if (((p & ~used) >> id) & 1u)
                break;
        panel.btn[i] = (uint8_t)id;
        used |= 1u << id;
    }
    used = 0;
    for (i = 0; i < NE; i++) {
        uint32_t e;
        int32_t st = 0;
        setup_show("TURN RIGHT", E_NAME[i]);
        for (e = 0; e < 7u; e++)
            fm1_enc_take(e);
        t0 = fm1_ms;
        for (;;) {
            fm1_wdt_feed();
            if (SETUP_GIVE_UP(t0))
                goto timeout;
            for (e = 0; e < 7u; e++)
                if (!((used >> e) & 1u) && (st = fm1_enc_take(e)) != 0)
                    break;
            if (e < 7u)
                break;
        }
        panel.enc[i] = (uint8_t)e;
        panel.dir[i] = (int8_t)(st > 0 ? 1 : -1);
        used |= 1u << e;
        fm1_delay_ms(300);
        fm1_enc_take(e);
    }
    panel.magic = PANEL_MAGIC;
    lcd_fill(0, 0, 240, 240, T_BG);
    ui.force = 1;
    return;
timeout:
    panel = old;
    lcd_fill(0, 0, 240, 240, T_BG);
    ui.force = 1;
    ui_message("SETUP CANCELLED");
}
