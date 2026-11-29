/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Keyboard, scale, arpeggiator, sequencer and transport.
 * Everything here runs in the audio ISR, once per CTL-sample block, and
 * ends in trk_note_on / trk_note_off: engines never see where a note came from.
 * Four tracks, one transport: every track's pattern loops on its own LEN / DIV /
 * SWING / GATE (polymeter). The keys play the selected track; MIDI IN by MENU > MIDI > MIDI IN (G_ROUTE):
 * PARTS (0) the parts' own MIDI channels (GLO > MIDI: default 1 and 2; midi_pch) play parts 1 and 2, the other channels are ignored (midi_control.c midi_event); SEL (1)
 * every channel the selected track. Their CC1 (mod wheel), CC2 (breath controller), CC4 (foot controller), CC11 (expression) and channel aftertouch go to
 * the same track's modulation matrix (mod.c; the selected track: the one selected then).
 * A note into an armed track (song.rec) while
 * the transport runs is recorded into its pattern, quantised to its (swung) steps, with its
 * held length as TIE steps (rec_note, rec_hold, rec_release). With the ARP on, the notes the arp
 * plays are recorded, not the keys held (what plays back is what was heard). A key or MIDI note plays a
 * chord when the track's CHRD is on (chord.c): its notes go through the same input as so many keys. */
static const uint16_t SCALE_MASK[] = {
    0xFFF,                                   /* CHR */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),   /* MAJ */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),   /* MIN */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),   /* DOR */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),   /* MIX */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 7) | (1 << 9),                          /* PEN */
    (1 << 0) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 10),                         /* MPEN */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 11),   /* HARM */
    (1 << 0) | (1 << 1) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),   /* PHRY */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 6) | (1 << 7) | (1 << 9) | (1 << 11),   /* LYD */
    (1 << 0) | (1 << 1) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 8) | (1 << 10),   /* LOC */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),   /* MEL (ascending) */
    (1 << 0) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 7) | (1 << 10),              /* BLUES (minor) */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 6) | (1 << 8) | (1 << 10),              /* WHOLE */
    (1 << 0) | (1 << 1) | (1 << 3) | (1 << 4) | (1 << 6) | (1 << 7) | (1 << 9) | (1 << 10), /* DIMHW */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 8) | (1 << 9) | (1 << 11), /* DIMWH */
};

#define KB_SILENT 255u
static uint32_t kb_prev;
static volatile uint8_t kb_boot_hold;    /* #137: set from power-on to the end of the splash (main.c): the keys sound nothing,
                                          * and one held across its end stays silent until it is let go and pressed again */
static uint8_t kb_note[27], kb_trk[27];  /* per key: the note it started and on which track */
static uint8_t in_root;                  /* the root key_on built the chord of that part on (its own TRN): arp_add's held_dt is relative to it */
static uint8_t in_key;                   /* the key (+ 1) whose notes go into input_on now (key_on), 0: none (MIDI IN) */
#if DUELL_VELO
#define KEY_VEL(k) sense_vel(k)                  /* the velocity of key k's note: sense.c, after Velo's method (100 while the setting is OFF, and for the top 7 keys' fixed one) */
#define KEY_VELU(k) ((uint32_t)sense_vel(k))
#elif BOARD_SMK37
#define KEY_VEL(k) fm1_in.key_vel[SMK_KEY_F3 + (k)]   /* the SMK-37: the key's two contacts and the unit's factory curve (smk_input.h) */
#define KEY_VELU(k) ((uint32_t)fm1_in.key_vel[SMK_KEY_F3 + (k)])
#else
#define KEY_VEL(k) 100                           /* every key plays velocity 100 */
#define KEY_VELU(k) 100u
#endif
/* #191: where each track's held[i] came from, so the arp maps it again as it plays (arp_list: TRN and the global ROOT, SCALE, OFF-SCALE as
 * they are now). held_key: the key + 1 (1..27) + 28 x (the octave buttons then + 4, 0..8; (owner 2026-11-29: OCTAVE -4 to +4, as 37-key controllers do, so the keys reach the full MIDI range)); 0: not a key's own
 * mapping (MIDI IN), held[i] plays as it is. held_dt: held[i] above the key's
 * note (a CHRD chord's other notes). Out of track_t: its size stays as the audio ISR's trk[] indexing wants it */
static uint8_t held_key[NTRK][16];
static int8_t held_dt[NTRK][16];
static volatile uint8_t kb_asleep;       /* MENU > SCREEN OFF (ui.c): the screen dark or waking, a key pressed now only
                                          * wakes it (silent, no layer, its release nothing) */
static uint8_t last_note = 60;
static volatile uint8_t transport_req;   /* 1 start, 2 stop, 3 restart, 4 STOP ALL (from the UI) */
static volatile uint8_t panic_req;       /* bit per track: release every sounding note (preset / engine change) */
static volatile uint8_t panic_keep;      /* bit per track: that panic is a patch load (ui.c apply_preset_to, upreset.c up_load): with MODULES ARP on KEEPS RUNNING the arp's note list and phase stay */
static volatile uint8_t midi_hint;       /* MIDI IN played track n - 1, which is not the selected one (the UI says so) */

static uint32_t trk_index(const track_t *t) { return (uint32_t)(t - trk); }

/* The parts' MIDI channels (0..15): GLO > MIDI (PART 1 CH, PART 2 CH), kept with the settings (ui.c ui_midi_p1 / ui_midi_p2, synced
 * by ui_input.c midi_ch_sync); the defaults are part 1 = channel 1, part 2 = channel 2. They are what each part RECEIVES (notes,
 * bend, CCs, PROGRAM CHANGE) and what the keys SEND (MIDI out). MENU > MIDI > MIDI IN (G_ROUTE): 0 PARTS (these channels), 1 SEL (every
 * channel plays the selected part); 2..4 (CH5-8 .. CH13-16 up to DUELL step 6) now read as PARTS. If both parts are on one channel part 1
 * takes it. LAYER: part 1's channel plays both parts, part 2's is not heard (midi_event) */
static volatile uint8_t midi_pch[2] = {0, 1};
/* the part (0 / 1) channel ch plays, -1 none */
static int32_t midi_part_of(uint32_t ch) { return ch == midi_pch[0] ? 0 : ch == midi_pch[1] ? 1 : -1; }
/* MIDI channel 0..15 of track i (keys -> MIDI out): its part's channel (the hidden parts: part 1's / 2's alternately, never played) */
static uint32_t trk_midi_ch(uint32_t i) { return midi_pch[i & 1u]; }

/* MIDI OUT of the ARP and the SEQUENCER (DUELL 1.1): what they play goes to the MIDI output (USB; the unit has no DIN output) like a played key
 * (key_on), on the part's MIDI channel, velocity as played. mo_bits[part] is a bit per note the arp / sequencer has sounding on MIDI out, mo_ch[part] the
 * channel those went out on: a note-on of a note already sounding ends it first (never two note-ons), a note-off of one not sounding is not sent, and
 * mo_flush (arp_forget: stop, panic, patch / mode change) ends what is left, on the channel it started on (no hanging notes if the channel is changed).
 * LAYER: only part 1 sends, as its keys do (part 2's channel is not used there). A played key with the ARP on sends nothing (key_on): the arp's notes are what sounds */
static uint32_t kb_mo;                         /* a bit per key: its note-ons went to MIDI out (key_on), so its note-offs do (key_off) */
static uint32_t mo_bits[NSHOWN][4];
static uint8_t mo_ch[NSHOWN];
static void mo_flush(track_t *t)
{
    uint32_t i = (uint32_t)(t - trk), w, b;
    if (i >= NSHOWN)
        return;
    for (w = 0; w < 4u; w++) {
        for (b = 0; mo_bits[i][w] && b < 32u; b++)
            if ((mo_bits[i][w] >> b) & 1u)
                midi_out_event(0x08u | (0x80u | mo_ch[i]) << 8 | (w * 32u + b) << 16);
        mo_bits[i][w] = 0;
    }
}
static void mo_on(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t i = (uint32_t)(t - trk), mc;
    if (i >= NSHOWN || note > 127u || (duell_mode == DM_LAYER && i))
        return;
    mc = trk_midi_ch(i);
    if (mc != mo_ch[i]) {
        mo_flush(t);
        mo_ch[i] = (uint8_t)mc;
    }
    if ((mo_bits[i][note >> 5] >> (note & 31u)) & 1u)
        midi_out_event(0x08u | (0x80u | mc) << 8 | note << 16);
    mo_bits[i][note >> 5] |= 1u << (note & 31u);
    midi_out_event(0x09u | (0x90u | mc) << 8 | note << 16 | (vel < 1u ? 1u : vel > 127u ? 127u : vel) << 24);
}
static void mo_off(track_t *t, uint32_t note)
{
    uint32_t i = (uint32_t)(t - trk);
    if (i >= NSHOWN || note > 127u || !((mo_bits[i][note >> 5] >> (note & 31u)) & 1u))
        return;
    mo_bits[i][note >> 5] &= ~(1u << (note & 31u));
    midi_out_event(0x08u | (0x80u | mo_ch[i]) << 8 | note << 16);
}
/* the arp's / sequencer's own notes: the voice and MIDI out together */
static void arp_note_on(track_t *t, uint32_t note, uint32_t vel) { trk_note_on(t, note, vel); mo_on(t, note, vel); }
static void arp_note_off(track_t *t, uint32_t note) { trk_note_off(t, note); mo_off(t, note); }

/* the 27 keys from F: black or white, and the key's place among the keys of its colour (white 0..15, black
 * 0..10) */
static int key_black(uint32_t k) { return (int)((0x54Au >> ((k + 5u) % 12u)) & 1u); }
static uint32_t key_place(uint32_t k)
{
    uint32_t i, n = 0;
    for (i = 0; i < k; i++)
        n += (uint32_t)(key_black(i) == key_black(k));
    return n;
}
/* the steps a track plays: always its own pattern (DUELL is a jam instrument: no song mode, PLAY loops each part's
 * pattern, P_SLEN steps, until STOP) */
static const step_t *seq_steps(const track_t *t) { return t->step; }

static uint32_t scale_mask(const track_t *t)
{
    (void)t;
    return SCALE_MASK[clamp(scale_g, 0, sizeof SCALE_MASK / sizeof SCALE_MASK[0] - 1)];
}

/* note n moved DOWN onto the global scale (ROOT, SCALE): the SEQUENCER arp's offset notes and the diatonic chords' root rule */
static int32_t scale_snap(const track_t *t, int32_t n)
{
    uint32_t mask = scale_mask(t), guard = 12;
    while (guard-- && !((mask >> (uint32_t)((n - root_g + 120) % 12)) & 1u))
        n--;
    return n;
}

/* OFF-SCALE KEYS: a key's or MIDI note's note n -> the note that sounds. SNAP (the default): the NEAREST note of the global scale, a tie
 * goes DOWN (C major: C# gives C, F# gives F); PLAY, or CHROMATIC (nothing is outside it): n as it is. Every source goes through this
 * (kb_pitch for the keys, chord_make for any note that starts a chord or a single note); each part maps a key with its own TRN (key_on) */
static int32_t note_snap_to(const track_t *t, int32_t n, uint32_t force)
{
    uint32_t mask = scale_mask(t), d;
    if ((offscale_g != OS_SNAP && !force) || mask == 0xFFFu)
        return n;
    for (d = 0; d <= 6u; d++) {
        if ((mask >> (uint32_t)((n - (int32_t)d - root_g + 240) % 12)) & 1u)
            return n - (int32_t)d;                      /* (down first: a tie goes down) */
        if ((mask >> (uint32_t)((n + (int32_t)d - root_g + 240) % 12)) & 1u)
            return n + (int32_t)d;
    }
    return n;
}
static int32_t note_snap(const track_t *t, int32_t n) { return note_snap_to(t, n, 0u); }

/* key k's note with the octave buttons at oct: TRANSPOSE (TRN, P_TRANS, semitones; DUELL 1.1: the patch's own, it comes with a patch load; each part's own, so in a LAYER part 2's key_on
 * maps with trk[1]), then the global OFF-SCALE rule (note_snap). The keys (kb_map) and the arp's latched
 * keys (arp_list, #191: as the keys play now, the octave they were pressed in) */
static uint32_t kb_pitch(const track_t *t, uint32_t k, int32_t oct)
{
    int32_t n = 53 + (int32_t)k + 12 * oct + t->p[P_TRANS];
    /* DUELL 0.2.14: in PERFORM the black keys (the only keys that play) snap to the global scale whatever OFF-SCALE says (SCALE CHROMATIC: unchanged) */
    return (uint32_t)clamp(note_snap_to(t, n, perf_keys && key_black(k)), 0, 127);
}

static uint32_t kb_map(const track_t *t, uint32_t k)
{
    return kb_pitch(t, k, song.octave);
}

#include "chord.c"

/* ------------------------------------------------------------- arp --- */
/* ARP TARGET (SPEC 2.3), HOLD: the root voices of the latched keys (let go, still sounding) end */
static __attribute__((noinline)) void atg_release(track_t *t)
{
    uint32_t i;
    for (i = 0; i < t->nheld; i++)
        trk_note_off(t, t->held[i]);
    t->atg_lat = 0;
}

/* HOLD ALL (P_AHOLD 2) with the arp off: the keys' own voices are the latched chord (held[]) */
static int hold_all_keys(const track_t *t) { return arp_hold(t) == 2 && !arp_mode(t); }   /* (0.2.14: as they act now, MODULES' ARP / SEQ OFF: core.h) */

static int in_held(const track_t *t, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < t->nheld; i++)
        if (t->held[i] == note)
            return 1;
    return 0;
}

static void arp_add(track_t *t, uint32_t note)
{
    uint32_t i;
    if (arp_hold(t) && t->arp_phys == 0u) {
        if (t->atg_lat)
            atg_release(t);                         /* ARP TARGET: the latched root voices end */
        if (hold_all_keys(t))
            for (i = 0; i < t->nheld; i++)
                trk_note_off(t, t->held[i]);        /* HOLD ALL, arp off: the old chord's voices end */
        t->nheld = 0;                               /* new chord replaces the latched one */
    }
    t->arp_phys++;                                  /* every key-down: arp_remove counts every key-up */
    for (i = 0; i < t->nheld; i++)
        if (t->held[i] == note)
            return;                                 /* repeated note-on: not a new note */
    if (t->nheld < 16u) {
        /* #191: a key the track's scale keyboard maps is kept as that
         * key, so TRN and the global ROOT, SCALE and OFF-SCALE reach the notes the arp holds (arp_list); the octave stays the one it was
         * pressed in. Anything else (MIDI IN) plays as it came, as before */
        uint8_t *hk = held_key[trk_index(t)];
        hk[t->nheld] = in_key
                           ? (uint8_t)(in_key + 28u * (uint32_t)(song.octave + 4)) : 0u;
        held_dt[trk_index(t)][t->nheld] = (int8_t)(hk[t->nheld] ? (int32_t)note - (int32_t)in_root : 0);
        t->held[t->nheld++] = (uint8_t)note;
    }
    if (t->nheld == 1u) {
        t->arp_pos = 0xFFFFFFF;                     /* fire on this block */
        t->arp_idx = 0xFFFFFFFFu;
        t->atg_note = t->atg_vel = 0;               /* ARP TARGET: a new phrase starts on the root */
    }
}

static void arp_remove(track_t *t, uint32_t note)
{
    uint32_t i, k = 0;
    uint8_t *hk = held_key[trk_index(t)];
    int8_t *dt = held_dt[trk_index(t)];
    if (t->arp_phys)
        t->arp_phys--;
    if (arp_hold(t))
        return;
    for (i = 0; i < t->nheld; i++)
        if (t->held[i] != note) {
            hk[k] = hk[i];
            dt[k] = dt[i];
            t->held[k++] = t->held[i];
        }
    t->nheld = (uint8_t)k;
}

#define ND_NONE 0u                      /* track_t nd_late / nd_early: nothing latched (seq_tick; else its seq_pos + 1) */
static void rec_note(track_t *t, uint32_t note, uint32_t vel);
static void rec_release(track_t *t, uint32_t note);
static int rec_on(const track_t *t) { return ((song.rec >> trk_index(t)) & 1u) && song.playing; }

static uint32_t step_samples(const track_t *t, uint32_t period, uint32_t idx);   /* (below; motion.c) */
#include "motion.c"

/* the ARP's modes (P_AMODE). Append-only: a stored value keeps its meaning. ORD (1.2, it played as UP before) plays
 * the held notes in the order they were pressed, whatever ARP 2's ORD switch says (that switch orders the list of the
 * other modes). 1.2 (Discussion #95), over the note list (the held notes low to high, or as played,
 * across OCT octaves), C E G held: DNUP G E C E; UP+8 C E G C' (the first note again an octave above the top);
 * CONV C G E (outside in); DIVG E G C (inside out); PINKY C G E G (the top note between the others); THUMB
 * C E C G (the bottom one); WALK a random step up or down the list (bouncing off its ends); CHORD all the held
 * notes together (the first 4), an octave higher each step through OCT */
enum { AM_OFF, AM_UP, AM_DN, AM_UPDN, AM_RND, AM_ORD, AM_REPEAT, AM_DNUP, AM_UP8, AM_CONV, AM_DIVG, AM_PINKY,
       AM_THUMB, AM_WALK, AM_CHORD, AM_SEQ };
_Static_assert(AM_SEQ == AM_SEQ_ID, "core.h arp_mode: the SEQUENCER mode's value");
/* SEQ (DUELL): the track's step pattern (P_SLEN steps, SEQ button) as the arp's rhythm: each arp tick plays the next
 * step; empty / rest / tie step = rest; a NOTE step = all the held notes (the first 4, lowest first) together, moved by
 * step.note[0] - 60 semitones, onto the scale when SCALE is not CHR; ACCENT = velocity 127; gate = AGATE; OCT: one
 * octave up per pass through the pattern */

static void arp_forget(track_t *t)               /* (its notes ended otherwise: trk_all_off) */
{
    mo_flush(t);
    t->arp_note = t->arp_ch[0] = t->arp_ch[1] = t->arp_ch[2] = 0;
    t->atg_note = t->atg_vel = t->atg_lat = 0;
    t->arp_ph = 0;
}

/* CHORD's notes. Not inlined: they run once an arp step, and kept out of the audio ISR's loop over the tracks
 * (tests/target_budget.py) */
static __attribute__((noinline)) void arp_chord_off(track_t *t, int rec)   /* the other notes end */
{
    uint32_t i;
    for (i = 0; i < 3u; i++)
        if (t->arp_ch[i]) {
            if (rec)
                rec_release(t, t->arp_ch[i]);
            arp_note_off(t, t->arp_ch[i]);
            t->arp_ch[i] = 0;
        }
}

static __attribute__((noinline)) void arp_chord(track_t *t, const uint32_t *list, uint32_t n)
{
    uint32_t i, nt, top = 0, o = t->arp_idx % (uint32_t)(t->p[P_AOCT] > 0 ? t->p[P_AOCT] : 1);
    if (n > 4u)
        n = 4u;
    for (i = 0; i < n; i++) {                       /* the held notes (sorted or as played), o octaves up */
        nt = (uint32_t)clamp((int32_t)list[i] + 12 * (int32_t)o, 0, 127);
        if (nt == 127u && top++)
            continue;                               /* (notes clamped onto the top one: once) */
        if (!t->arp_note)
            t->arp_note = (uint8_t)nt;
        else
            t->arp_ch[i - 1u] = (uint8_t)nt;
        if (rec_on(t))
            rec_note(t, nt, 100);
        arp_note_on(t, nt, 100);
    }
}

/* the notes SEQ's step arp_idx plays (out, their number returned; 0: a rest), *vel their velocity */
static uint32_t arp_seq_notes(track_t *t, const uint32_t *list, uint32_t n, uint8_t *out, uint32_t *vel)
{
    uint32_t len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u, k = t->arp_idx, i, j, m = 0, nt, lo = 127, oc;
    const step_t *s = &seq_steps(t)[k % len];
    int32_t off;
    if (s->time != ST_NOTE || !s->n)
        return 0;                                   /* a rest */
    oc = (k / len) % (uint32_t)(t->p[P_AOCT] > 0 ? t->p[P_AOCT] : 1);
    off = (int32_t)s->note[0] - 60;
    for (i = 0; i < n; i++)
        lo = list[i] < lo ? list[i] : lo;
    for (i = 0; i < n; i++) {                       /* (lo: the root; every held note moves by the same offset) */
        int32_t x = (int32_t)list[i] + off + 12 * (int32_t)oc;
        if (scale_of(t))
            x = scale_snap(t, x);
        nt = (uint32_t)clamp(x, 0, 127);
        for (j = 0; j < m && out[j] != nt; j++)
            ;
        if (j == m && m < 4u)
            out[m++] = (uint8_t)nt;
    }
    *vel = (s->flags & SF_ACCENT) ? 127u : 100u;
    return m;
}

static __attribute__((noinline)) void arp_seq(track_t *t, const uint32_t *list, uint32_t n, uint32_t period)
{
    uint8_t out[4];
    uint32_t vel, i, m = arp_seq_notes(t, list, n, out, &vel);
    if (!m)
        return;                                     /* a rest */
    for (i = 0; i < m; i++) {
        if (!t->arp_note)
            t->arp_note = out[i];
        else
            t->arp_ch[i - 1u] = out[i];
        if (rec_on(t))
            rec_note(t, out[i], vel);
        arp_note_on(t, out[i], vel);
    }
    t->arp_off = period * (uint32_t)t->p[P_AGATE] / 128u;
}

static void arp_silence(track_t *t)              /* the sounding arp note(s) end */
{
    if (t->arp_ch[0] | t->arp_ch[1] | t->arp_ch[2])
        arp_chord_off(t, 0);
    arp_note_off(t, t->arp_note);
    t->arp_note = 0;
}

static void arp_off(track_t *t)                  /* the sounding arp note(s) end (a recorded one too) */
{
    if (t->arp_ch[0] | t->arp_ch[1] | t->arp_ch[2])
        arp_chord_off(t, rec_on(t));
    arp_note_off(t, t->arp_note);
    if (rec_on(t))
        rec_release(t, t->arp_note);
    t->arp_note = 0;
}

/* the place in the note list (len notes) the step arp_idx plays (not inlined, as arp_chord); UP+8 adds its note */
static __attribute__((noinline)) uint32_t arp_pick(track_t *t, uint32_t *list, uint32_t len)
{
    uint32_t i = t->arp_idx, m = (uint32_t)t->p[P_AMODE], cyc, k, w;
    if (m == AM_UP8 && len < 64u)                   /* UP+8: the first note again over the top */
        list[len++] = (uint32_t)clamp((int32_t)list[0] + 12 * t->p[P_AOCT], 0, 127);
    cyc = len > 1u ? 2u * len - 2u : 1u;
    k = i % cyc;
    switch (m) {
    case AM_DN:
        return len - 1u - i % len;
    case AM_UPDN:
        return k < len ? k : cyc - k;
    case AM_DNUP:
        return k < len ? len - 1u - k : k - (len - 1u);
    case AM_RND:
        return rng() % len;
    case AM_CONV:
    case AM_DIVG:
        k = i % len;
        if (m == AM_DIVG)
            k = len - 1u - k;
        return (k & 1u) ? len - 1u - k / 2u : k / 2u;
    case AM_PINKY:
        return len < 2u ? 0u : (k & 1u) ? len - 1u : k / 2u;
    case AM_THUMB:
        return len < 2u ? 0u : (k & 1u) ? 1u + k / 2u : 0u;
    case AM_WALK:
        w = t->arp_walk;
        if (!i)
            w = 0;                                  /* (from the bottom) */
        else if (w >= len)
            w = len - 1u;                           /* (notes let go) */
        else if (len > 1u)
            w = !w ? 1u : w == len - 1u ? w - 1u : (rng() >> 7) & 1u ? w + 1u : w - 1u;
        t->arp_walk = (uint8_t)w;
        return w;
    default:
        return i % len;
    }
}

/* n: samples the arp advances by (the external clock's while it runs, 0 stopped); gate_n: samples its
 * gate counts down by (real time when the external transport stops: a tapped or latched note still ends) */
static volatile uint32_t beat_pos, beat_n;      /* samples into the beat, the beat of the bar (0..3) */

/* the metronome (click.c) and the count-in (1.1, Discussion #131). The click follows the song tempo's quarter notes
 * (BPM, or the external clock's 24 pulses), 4 to the bar, the first accented, whatever a track's DIV or SWING: a beat is
 * four 1/16 steps as the sequencer counts them (click_beat_len: 4 x div_samples(1/16), which may be a few samples
 * shorter than beat_samples, so the click never drifts from the 1/16 tracks it is recorded against). clk_pos and
 * clk_step count the 1/16 steps as seq_tick counts a 1/16 track's (and midi_clock_pulse rescales clk_pos with them when
 * an external clock's tempo moves): CLK_START at seq_start clicks the first beat in the block step 0 starts in, and
 * beat k in the block a 1/16 track's step 4k starts in (every 4th step; step 0 of 16, the bar's first, accented).
 * The count-in: with MENU > COUNT-IN on, PLAY from stop with a track armed (REC while stopped starts PLAY too) on
 * the internal clock counts cin_total beats first (1 or 2 bars, clicked whatever CLICK is), then
 * starts the sequencer at step 1 exactly that many beats later (song.playing stays 0 until then: nothing plays or
 * records; the keys sound). A note into an armed track in the count-in's last eighth (the second half of its last
 * beat) is recorded onto step 1 when it starts (cin_keep, cin_flush), held on or let go as it was. An external clock
 * never counts in (its Start starts). STOP (seq_stop) cancels it. */
#define CLK_START 0xFFFFFFFFu
static uint32_t clk_pos = CLK_START, clk_step;  /* samples into the 1/16 step, the step of the bar (0..15) */
static volatile uint8_t cin_left, cin_total;    /* the count-in's beats still to come (0: none), of how many */
static volatile uint32_t cin_pos;               /* samples into its beat playing */
static uint8_t cin_flush;                       /* the count-in ended in this block: record what was kept */
static uint8_t cin_note[NTRK][4], cin_vel[NTRK][4], cin_n[NTRK], cin_up[NTRK];   /* kept notes; cin_up bit k: let go */
static int seq_counting(void) { return cin_left != 0u; }
static uint32_t click_beat_len(void) { return 4u * div_samples(2); }   /* DIV 2: 1/16 */
static int click_wanted(void)                  /* CLICK REC: while a track is armed (not in a song: no recording) */
{
    return click_mode == CLICK_ON || (click_mode == CLICK_REC && song.rec);
}
/* the arp's note list (list, its length returned; 0: nothing to play): the held notes (sorted or as played) over OCT
 * octaves, *cnt of them. #191: the notes as they play now, a key's mapped again through kb_pitch (TRN, ROOT, SCALE,
 * OFF-SCALE now, the octave it was pressed in; a chord's note as far above it), the rest (MIDI IN) as they came; each once
 * (two keys may meet on one note now), a key silent now (KB_SILENT) left out. With nothing changed
 * since the keys were pressed, exactly the list of held[] as before */
static uint32_t arp_list(const track_t *t, uint32_t *list, uint32_t *cnt)
{
    uint32_t i, j, n = 0, x, s, last = 0, len = 0, o;
    const uint8_t *hk = held_key[trk_index(t)];
    const int8_t *dt = held_dt[trk_index(t)];
    for (i = 0; i < t->nheld; i++) {
        x = t->held[i];
        if ((s = hk[i]) != 0u) {
            x = kb_pitch(t, s % 28u - 1u, (int32_t)(s / 28u) - 4);
            if (x == KB_SILENT)
                continue;
            x = (uint32_t)clamp((int32_t)x + dt[i], 0, 127);
        }
        last = x;
        for (j = 0; j < n && list[j] != x; j++)
            ;
        if (j == n)
            list[n++] = x;
    }
    *cnt = n;
    if (!t->p[P_AORDER] && t->p[P_AMODE] != AM_ORD)   /* (ORD: as pressed, held[] keeps that order) */
        for (i = 1; i < n; i++)
            for (j = i; j > 0 && list[j - 1] > list[j]; j--) {
                x = list[j];
                list[j] = list[j - 1];
                list[j - 1] = x;
            }
    for (o = 0; o < (uint32_t)t->p[P_AOCT]; o++)
        for (i = 0; i < n && len < 64u; i++)
            list[len++] = clamp((int32_t)list[i] + 12 * (int32_t)o, 0, 127);
    if (n && t->p[P_AMODE] == AM_REPEAT) { list[0] = last; len = 1; } /* REPEAT: last played note, no octave traversal */
    return len;
}

/* ARP TARGET (SPEC 2.3): with units masked (params.c atgt_bits) an arp step plays no note: the held keys sound as notes
 * (input_on), and the step sets the note their masked units go to (atg_note: the note the classic arp would play; SEQ
 * and CHORD, which play several, their lowest) and the gate on those units' level (atg_vel: the step's velocity, 100,
 * accent 127, for GATE of the step; voice.c atg_voice). A rest (SEQ's empty step, a step PROB skips) closes the gate; the
 * units stay on the last note */
static __attribute__((noinline)) void atg_fire(track_t *t, uint32_t *list, uint32_t cnt, uint32_t len, uint32_t period)
{
    uint32_t nt = 128, vel = 100, i, m, o;
    uint8_t out[4];
    if (t->arp_note)
        arp_off(t);                                 /* (a classic step's note: the mask just changed) */
    if (t->p[P_AMODE] == AM_SEQ) {
        if ((uint32_t)(rng() & 127u) <= (uint32_t)t->p[P_APROB])
            for (i = 0, m = arp_seq_notes(t, list, cnt, out, &vel); i < m; i++)
                nt = out[i] < nt ? out[i] : nt;
    } else if (t->p[P_AMODE] == AM_CHORD) {         /* CHORD: its lowest note, an octave up each step through OCT */
        o = t->arp_idx % (uint32_t)(t->p[P_AOCT] > 0 ? t->p[P_AOCT] : 1);
        for (i = 0; i < cnt; i++)
            nt = list[i] < nt ? list[i] : nt;
        nt = (uint32_t)clamp((int32_t)nt + 12 * (int32_t)o, 0, 127);
        if ((uint32_t)(rng() & 127u) > (uint32_t)t->p[P_APROB])
            nt = 128;
    } else {
        i = arp_pick(t, list, len);
        if ((uint32_t)(rng() & 127u) <= (uint32_t)t->p[P_APROB])
            nt = list[i];
    }
    if (nt > 127u || !nt) {
        t->atg_vel = 0;                             /* a rest: the gate closes, the pitch stays */
        return;
    }
    t->atg_note = (uint8_t)nt;
    t->atg_vel = (uint8_t)vel;
    t->arp_off = period * (uint32_t)t->p[P_AGATE] / 128u;
}

/* an arp step starts (period: its length): the next note of the list. Not inlined: once a step, kept out of the audio
 * ISR's loop over the tracks (tests/target_budget.py) */
static __attribute__((noinline)) void arp_fire(track_t *t, uint32_t period)
{
    uint32_t cnt, list[64], len, j;
    if (!(len = arp_list(t, list, &cnt))) {        /* (every key silent now) */
        if (t->arp_note)
            arp_off(t);
        return;
    }
    t->arp_idx++;
    if (atgt_bits(t)) {                             /* ARP TARGET: the units move, no note (atg_fire) */
        atg_fire(t, list, cnt, len, period);
        return;
    }
    t->atg_vel = 0;                                 /* (arp_off is the note's again) */
    if (t->p[P_AMODE] == AM_SEQ) {                  /* SEQ: the step pattern (chance: the arp's PROB) */
        if (t->arp_note)
            arp_off(t);
        if ((uint32_t)(rng() & 127u) <= (uint32_t)t->p[P_APROB])
            arp_seq(t, list, cnt, period);
        return;
    }
    j = t->p[P_AMODE] == AM_CHORD ? 0u : arp_pick(t, list, len);
    if (t->arp_note)
        arp_off(t);
    if ((uint32_t)(rng() & 127u) <= (uint32_t)t->p[P_APROB]) {
        t->arp_off = period * (uint32_t)t->p[P_AGATE] / 128u;
        if (t->p[P_AMODE] == AM_CHORD) {            /* CHORD: the first 4 notes, an octave up each step */
            arp_chord(t, list, cnt);
            return;
        }
        t->arp_note = (uint8_t)list[j];
        if (rec_on(t))
            rec_note(t, t->arp_note, 100);           /* recording: what the arp plays */
        arp_note_on(t, t->arp_note, 100);
    }
}

/* SWING is stored and shown as 50 .. 75 % (50 = straight, owner 2026-10-28). The timing keeps its old 0 .. 100 scale: old v = (percent - 50) * 4,
 * so 50 % = 0, 75 % = 100, and every step of 1 % is 4 old units; the same sums as before (core.h track_swing / swing_step_len: / 250) */
static inline int32_t sw_old(int32_t pct) { return pct <= 50 ? 0 : pct >= 75 ? 100 : (pct - 50) * 4; }
static void arp_step(track_t *t, uint32_t n, uint32_t gate_n)
{
    uint32_t period;
    int32_t sw;
    if (t->arp_note) {
        if (t->arp_off <= gate_n)
            arp_off(t);
        else
            t->arp_off -= gate_n;
    }
    if (t->atg_vel) {                               /* ARP TARGET: the step's gate */
        if (t->arp_off <= gate_n)
            t->atg_vel = 0;
        else
            t->arp_off -= gate_n;
    }
    if (!arp_mode(t) || !t->nheld) {                 /* (0.2.14: MODULES' ARP OFF / SEQ OFF: as the arp's MODE OFF) */
        t->arp_ph = 0;                              /* (a new press starts a new phrase) */
        if (!t->nheld && t->arp_note)
            arp_off(t);
        return;
    }
    period = div_samples((uint32_t)t->p[P_ARATE]);
    sw = sw_old(t->p[P_ASWING]) * (int32_t)period / 250;
    t->arp_pos += n;
    if (t->arp_pos < period + (uint32_t)((t->arp_idx & 1u) ? sw : -sw) && t->arp_pos != 0xFFFFFFF + n)
        return;
    t->arp_pos = 0;
    arp_fire(t, period);
    if (t->arp_note)
        t->arp_ph = 1;                              /* (the next step's note-on continues this phrase: voice.c) */
}

static void arp_tick(track_t *t, uint32_t n) { arp_step(t, n, n); }

/* -------------------------------------------------------- note input --- */
/* the length of step idx in samples: SWING (the track's + the global, at most 100) makes the even steps longer
 * and the odd ones shorter, so every odd step starts late */
static uint32_t step_samples(const track_t *t, uint32_t period, uint32_t idx)
{
    int32_t sw = sw_old(t->p[P_SSWING]) + sw_old(song.g[G_SWING]);   /* the track's + the global, at most 100 (core.h track_swing / swing_step_len, same arithmetic) */
    sw = (sw > 100 ? 100 : sw) * (int32_t)period / 250;
    return period + (uint32_t)((idx & 1u) ? -sw : sw);
}

/* NUDGE (1.2, #162): a note `off` samples from the start of the step it goes into, in 1/NUDGE_DIV of the step (period),
 * rounded (step_set_nudge keeps -8..+7): the first note of a fresh step sets it; QUANTIZE (P_SQNT) decides whether it
 * plays (not inlined: its divide stays out of the audio ISR's loops) */
static __attribute__((noinline)) int32_t rec_nudge(int32_t off, uint32_t period)
{
    return (off * NUDGE_DIV + (off < 0 ? -(int32_t)period / 2 : (int32_t)period / 2)) / (int32_t)(period ? period : 1u);
}

/* live recording: the note goes into the nearest step, as swung (the one playing, or
 * the next one when it is past the middle of the playing one). Overdub: a step that
 * holds notes gets this one added (a chord of up to 4; when full, the last note is
 * replaced); MONO / LEGATO / UNISON parts keep one note per step, as step entry does.
 * Held on (synth parts): each further step the sequencer enters while the note is
 * held becomes a TIE (rec_hold), up to the pattern length; a release before the middle
 * of the last one puts that step back (rec_release), so a short note stays one step.
 * A note recorded into another step ends the hold before (the step model ties the
 * notes of one step only). */
static void rec_note(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u, idx = t->seq_idx % len, k;
    uint32_t period = div_samples((uint32_t)t->p[P_SDIV]), cur = step_samples(t, period, t->seq_idx);
    uint32_t next = t->seq_pos > cur / 2u, sounds;
    int32_t off = rec_nudge(t->seq_pos >= cur ? 0 : next ? -(int32_t)(cur - t->seq_pos) : (int32_t)t->seq_pos, period);
    step_t *s;
    if (next)
        idx = (idx + 1u) % len;
    s = &t->step[idx];
    /* the step's notes play later in this pass (it is the next one, not played early yet, or the one playing whose
     * nudge has not come yet): what sounds now must not play again there (rskip) */
    sounds = next ? t->nd_fired != idx + 1u : t->nd_late != ND_NONE;
    if (s->time != ST_NOTE || !s->n || trk_vmode(t) != V_POLY) {
        s->n = 0;                                   /* a fresh step */
        s->flags = 0;
        s->vel = 0;
        step_set_nudge(s, off);
    }
    for (k = 0; k < s->n && s->note[k] != note; k++)
        ;
    if (k == s->n) {
        if (s->n < 4u)
            s->n++;
        s->note[s->n - 1u] = (uint8_t)note;
    }
    s->time = ST_NOTE;
    if (vel > 110)
        s->flags |= SF_ACCENT;
    if (vel > s->vel)
        s->vel = (uint8_t)vel;
    t->seq_active = 1;
    if (sounds) {                                   /* it sounds now: the step must not trigger it again */
        if (t->rskip_idx != idx)
            t->rskip_n = 0;
        t->rskip_idx = (uint8_t)idx;
        if (t->rskip_n < 4u)
            t->rskip[t->rskip_n++] = (uint8_t)note;
    }
    if (!t->rh_n || t->rh_start != idx) {           /* a new hold (one in another step ends) */
        t->rh_n = 0;
        t->rh_start = (uint8_t)idx;
        t->rh_ties = 0;
    }
    for (k = 0; k < t->rh_n && t->rh_note[k] != note; k++)
        ;
    if (k == t->rh_n && t->rh_n < 4u)
        t->rh_note[t->rh_n++] = (uint8_t)note;      /* a chord: held until its last key is up */
}

/* the sequencer enters step idx (before playing it): a recorded note still held ties into it */
static void rec_hold(track_t *t, uint32_t idx, uint32_t len)
{
    step_t *s;
    uint32_t k;
    if (!t->rh_n)
        return;
    if (!((song.rec >> trk_index(t)) & 1u) || t->rh_ties + 1u >= len) {
        t->rh_n = 0;                                /* disarmed, or the whole pattern is this note */
        return;
    }
    if (idx == t->rh_start)
        return;                                     /* (recorded ahead into the step now starting) */
    s = &t->step[idx];
    t->rh_bak = *s;
    t->rh_last = (uint8_t)idx;
    t->rh_ties++;
    for (k = 0; k < 4u; k++)
        s->note[k] = 0;
    s->n = 0;
    s->time = ST_TIE;
    s->flags = 0;
    s->vel = 0;
}

/* a key of a recorded note is up: the hold ends with the last one */
static void rec_release(track_t *t, uint32_t note)
{
    uint32_t i, k = 0;
    for (i = 0; i < t->rh_n; i++)
        if (t->rh_note[i] != note)
            t->rh_note[k++] = t->rh_note[i];
    if (k == t->rh_n || (t->rh_n = (uint8_t)k))
        return;                                     /* not one of them, or others still held */
    if (t->rh_ties && t->seq_idx == t->rh_last &&
        t->seq_pos < step_samples(t, div_samples((uint32_t)t->p[P_SDIV]), t->seq_idx) / 2u)
        t->step[t->rh_last] = t->rh_bak;            /* released early in it: not held into this step */
}

/* a note into armed track t in the count-in's last eighth: kept for step 1 (cin_flush); once each, 4 per track */
static __attribute__((noinline)) void cin_keep(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t i = trk_index(t), k;
    if (cin_left != 1u || cin_pos < click_beat_len() / 2u || !((song.rec >> i) & 1u) || arp_mode(t))
        return;
    for (k = 0; k < cin_n[i] && cin_note[i][k] != note; k++)
        ;
    if (k == cin_n[i]) {
        if (k == 4u)
            return;
        cin_n[i]++;
    }
    cin_note[i][k] = (uint8_t)note;
    cin_vel[i][k] = (uint8_t)vel;
    cin_up[i] &= (uint8_t)~(1u << k);
}

static void input_on(track_t *t, uint32_t note, uint32_t vel)
{
    last_note = (uint8_t)note;
    if (cin_left)
        cin_keep(t, note, vel);
    if (rec_on(t) && !arp_mode(t))                 /* (ARP on: arp_tick records its notes) */
        rec_note(t, note, vel);
    if (arp_mode(t)) {                              /* (0.2.14: the arp as it plays now: MODULES' ARP OFF, SEQ OFF: the keys play directly) */
        arp_add(t, note);
        if (atgt_bits(t))                           /* ARP TARGET: the key sounds, the arp moves its units */
            trk_note_on(t, note, vel);
    } else {
        if (arp_hold(t) == 2)
            arp_add(t, note);                       /* HOLD ALL: latch the chord (the next one replaces it) */
        trk_note_on(t, note, vel);
    }
}

/* LAYER (core.h mix_xf, mix_split): XFADE's gain of a note of velocity v for part 1 (part 0) or part 2 (part 1), Q15, 0 = none
 * (XFADE 0): equal power cos / sin of v / 127 over a quarter turn, blended to 1 by XFADE (soft favours part 1, hard part 2) */
static uint32_t xf_gain(uint32_t part, uint32_t v)
{
    int32_t x = mix_xf, e, g;
    if (!x)
        return 0;
    v = v > 127u ? 127u : v;
    e = sine_i(v * 8454143u + (part ? 0u : 0x40000000u));     /* 2^30 / 127 per step: a quarter period at 127 */
    g = 32767 + (e - 32767) * x / 100;
    return (uint32_t)(g < 1 ? 1 : g > 32767 ? 32767 : g);
}
/* the key as played: the octave buttons, no TRN, no scale (what the SPLIT note is compared with, whatever each part's TRN) */
static uint32_t kb_raw(uint32_t k)
{
    return (uint32_t)clamp(53 + (int32_t)k + 12 * song.octave, 0, 127);
}
/* LAYER with SPLIT set: which parts play note n (bit 0 part 1 below the split, bit 1 part 2 at or above it); 3 both */
#if BOARD_SMK37
/* the part(s) the SMK's keys play (owner 2026-11-18; GLOBE + CHN 1 / CHN 2: smk_ui.c smk_layer_key): 0 as the MODE says (LAYER both, STEREO and
 * DUEL split, part 1 below F#4, part 2 from it), 1 part 1 alone, 2 part 2 alone. smk_lay_ext: the outer keys pressed in a layer (smk_play.c), bit b of key k
 * (k 0..4 bit k, 32..36 bit k - 27), for the layer's keys in the main loop */
static uint8_t smk_kp;
static volatile uint32_t smk_lay_ext, smk_ext_down;
static uint32_t smk_key_part(uint32_t k37);
#endif
static uint32_t lay_route(uint32_t n)
{
    uint32_t s = mix_split;
#if BOARD_SMK37
    if (smk_kp)                                     /* (a part alone: LAYER plays that part only) */
        return smk_kp;
#endif
    return !s ? 3u : n + 1u < s ? 1u : 2u;
}
/* input_on of a LAYER note: the part's XFADE share rides with the voices it starts (an arp's later notes keep it) */
static void lay_input(track_t *t, uint32_t note, uint32_t vel)
{
    t->lay_xg = (uint16_t)xf_gain(t != trk, vel);
    input_on(t, note, vel);
    if (!arp_mode(t))
        t->lay_xg = 0;
}

static int midi_note_held(const track_t *t, uint32_t note);
static int midi_local_held(const track_t *t, uint32_t note);
static void input_off(track_t *t, uint32_t note)
{
    if (midi_note_held(t, note))
        return;
    if (cin_left) {                                 /* a kept note let go before step 1: recorded, then let go */
        uint32_t i = trk_index(t), k;
        for (k = 0; k < cin_n[i]; k++)
            if (cin_note[i][k] == note)
                cin_up[i] |= (uint8_t)(1u << k);
    }
    rec_release(t, note);
    arp_remove(t, note);                            /* both: the note may have started in the */
    if (hold_all_keys(t) && in_held(t, note))
        return;                                     /* HOLD ALL: the latched chord keeps sounding */
    if (arp_hold(t) && atgt_bits(t))                /* ARP TARGET, HOLD: the root voice stays with the latched key */
        t->atg_lat = 1;                             /* (atg_release ends it) */
    else
        trk_note_off(t, note);                      /* other mode (ARP switched while held) */
}

/* key k's tone i of its chord on track t (key_on, and STRUM's later tones: strum_block): played unless another key holds that note already (then it
 * sounds once; nor sent to MIDI OUT twice); kb_chn[k] counts it as started either way (its release ends exactly the started ones) */
static void key_tone(uint32_t k, track_t *t, uint32_t i, uint32_t vel)
{
    uint32_t x = kb_chord[k][i], mc = trk_midi_ch(trk_index(t));
    if (midi_local_held(t, x))
        return;
    if (duell_mode == DM_LAYER && t == trk)
        lay_input(t, x, vel);
    else
        input_on(t, x, vel);
    if (!(arp_mode(t) && !atgt_bits(t))) {          /* (ARP on: the arp's notes are what sounds and goes out: arp_note_on) */
        midi_out_event(0x09u | (0x90u | mc) << 8 | x << 16 | vel << 24);
        kb_mo |= 1u << k;
    }
}
/* .. LAYER part 2's copy of it */
static void key_tone2(uint32_t k, uint32_t i, uint32_t vel)
{
    if (!midi_local_held(&trk[1], kb_chord2[k][i]))
        lay_input(&trk[1], kb_chord2[k][i], vel);
}

/* key k plays kb_note[k] on track t: its chord (chord.c; the note alone with CHRD OFF). A note another key
 * holds already sounds: it is not started again (nor sent to MIDI OUT); the key keeps its notes. STRUM (item 144, chord.c strum_blocks): only the lowest
 * tone now, strum_block the others STRUM apart (kb_sw) */
static void key_on(uint32_t k, track_t *t)
{
    uint32_t n = chord_build(t, kb_note[k], kb_chord[k]), i, m;
    uint32_t lay = duell_mode == DM_LAYER && t == trk, rt = lay ? lay_route(kb_raw(k)) : 3u;   /* (SPLIT: who plays it; the played key, before any TRN) */
    uint32_t vel = KEY_VELU(k), sb;
#if DUELL_VELO_CAPTURE
    velocap_note(k, KEY_VELU(k));                   /* developer capture build only: the velocity this note-on plays, with the key's range */
#endif
    kb_chn[k] = kb_chn2[k] = 0;
    kb_sw[k] = kb_sw2[k] = 0;
    kb_svel[k] = (uint8_t)vel;
    kb_mo &= ~(1u << k);
    if (!(rt & 1u))
        n = 0;
    sb = n > 1u ? strum_blocks(t) : 0u;
    m = sb ? 1u : n;                                /* (STRUM: the lowest tone now) */
    in_key = (uint8_t)(k + 1u);                     /* (the arp keeps the key: arp_add) */
    in_root = kb_note[k];
    for (i = 0; i < m; i++)
        key_tone(k, t, i, vel);
    kb_ctot[k] = (uint8_t)n;
    kb_sw[k] = (uint8_t)(m < n ? sb : 0u);
    if (lay && (rt & 2u)) {                         /* LAYER: part 2 gets the held key too, its own chord and arp */
        uint32_t r2 = kb_map(&trk[1], k), n2, sb2;  /* (part 2's own TRN, on the key: not part 1's note) */
        in_root = (uint8_t)r2;
        n2 = chord_build(&trk[1], r2, kb_chord2[k]);
        sb2 = n2 > 1u ? strum_blocks(&trk[1]) : 0u;
        m = sb2 ? 1u : n2;
        for (i = 0; i < m; i++)
            key_tone2(k, i, vel);
        kb_chn2[k] = (uint8_t)m;
        kb_ctot2[k] = (uint8_t)n2;
        kb_sw2[k] = (uint8_t)(m < n2 ? sb2 : 0u);
    }
    in_key = 0;
    kb_chn[k] = (uint8_t)(sb && n > 1u ? 1u : n);
    last_note = kb_note[k];                         /* (step entry: the key's note) */
}

/* key k is up: the notes it started end, but those another key still holds */
static void key_off(uint32_t k, track_t *t)
{
    uint32_t n = kb_chn[k], i, mc = trk_midi_ch(trk_index(t));
    kb_chn[k] = 0;
    kb_sw[k] = kb_sw2[k] = 0;                       /* (STRUM: the tones not started yet never start) */
    for (i = 0; i < n; i++) {
        uint32_t x = kb_chord[k][i];
        if (midi_local_held(t, x))
            continue;
        input_off(t, x);
        if ((kb_mo >> k) & 1u)
            midi_out_event(0x08u | (0x80u | mc) << 8 | x << 16);
    }
    kb_mo &= ~(1u << k);
    if (kb_chn2[k]) {                               /* (LAYER: part 2's copy) */
        uint32_t n2 = kb_chn2[k];
        kb_chn2[k] = 0;
        for (i = 0; i < n2; i++)
            if (!midi_local_held(&trk[1], kb_chord2[k][i]))
                input_off(&trk[1], kb_chord2[k][i]);
    }
}

#ifdef FM1_INPUT_LAT
/* the press latency stats (hal/fm1_input.h fm1_in_stat, console `inp`): from the first scan that saw
 * key k closed to its note-on here, and to the note's first sample leaving the DMA (kb_out_tick:
 * audio.c, the TIMER4 tick at which the block being rendered starts to play) */
static uint32_t kb_out_tick;
static __attribute__((noinline)) void kb_lat(uint32_t k)
{
    uint32_t t0 = fm1_in.note_t0[k], d = fm1_ticks() - t0, o = kb_out_tick - t0;
    fm1_in_stat.kb_n++;
    fm1_in_stat.kb_sum += d;
    fm1_in_stat.dac_sum += o;
    if (d > fm1_in_stat.kb_max)
        fm1_in_stat.kb_max = d;
    if (o > fm1_in_stat.dac_max)
        fm1_in_stat.dac_max = o;
}
#endif

/* the quick layers' keys (ui_layer.c): kb_mask the button bits whose hold makes keys a layer's (main sets it), kb_lock a layer
 * locked open (#83, no button held), kb_layer the keys held that are a layer's (a bit per key; ISR) */
static volatile uint32_t kb_mask;
static volatile uint8_t kb_lock;
static volatile uint32_t kb_layer;

/* PERFORM (perform.c): white key k down / up, the effect of its place (F3 = 1 .. G5 = 16). noinline: out of keyboard_block's
 * loop (the audio ISR) */
static __attribute__((noinline)) void perf_key_press(uint32_t k, int down)
{
    uint32_t p = key_place(k);
    if (p < PF_KEYS)
        perf_press(p, down);
}

/* The global SCALE / ROOT / OFF-SCALE changed (ui.c scale_sync bumps scale_gen): the chord shape of every key the arp holds is built
 * again on the key's note as it maps now (held_dt: each held note above it). held[] stays as it came (the key's release matches it,
 * MIDI OUT matches kb_chord), arp_idx / arp_pos / arp_ph are not touched (the phrase goes on); nothing is retriggered */
static __attribute__((noinline)) void arp_rechord(void)
{
    uint32_t ti, i, m, j;
    for (ti = 0; ti < NTRK; ti++) {
        track_t *t = &trk[ti];
        const uint8_t *hk = held_key[ti];
        int8_t *dt = held_dt[ti];
        for (i = 0; i < t->nheld; i++) {
            uint32_t s = hk[i], n, root;
            uint8_t out[CHORD_MAX];
            int32_t r;
            uint16_t mask;
            if (!s)
                continue;
            for (m = 0; m < i && hk[m] != s; m++)
                ;
            if (m < i)
                continue;                           /* (this key's notes are done with its first one) */
            root = kb_pitch(t, s % 28u - 1u, (int32_t)(s / 28u) - 4);
            n = chord_make(t, root, out, &r, &mask);
            for (m = i, j = 0; m < t->nheld; m++)
                if (hk[m] == s) {
                    dt[m] = (int8_t)((int32_t)out[j < n ? j : n - 1u] - (int32_t)root);
                    j++;
                }
        }
    }
}

#if DUELL_VELO
/* the keys' aftertouch, the cheap form: the strongest held key's pressure (sense.c) as channel pressure (0xD0) to the part the keys play and to MIDI out,
 * through mod_midi's path (t->at, the matrix source AFTERTOUCH). Nothing per voice. Sent when it moves by SC_AT_DEAD, and 0 when it falls to 0, the
 * setting goes OFF or the keys play another part (the old one's pressure goes). With the setting OFF it never calls mod_midi. */
static __attribute__((noinline)) void velo_at_block(void)
{
    static uint8_t sent, tm;                      /* the last value sent; the parts (bit per part) it went to */
    uint32_t v = sense_at_value(), lay = duell_mode == DM_LAYER;
    uint32_t bits = lay ? 3u : 1u << song.sel, d = v > sent ? v - sent : sent - v, i;
    if (bits != tm) {
        for (i = 0; i < NTRK; i++)
            if (sent && (tm >> i) & 1u) {
                mod_midi(&trk[i], 0xD0u, 0, 0);
                if (!(i && (tm & 1u)))              /* (MIDI out: LAYER's pressure goes on part 1's channel once) */
                    midi_out_event(0x0Du | (0xD0u | trk_midi_ch(i)) << 8);
            }
        tm = (uint8_t)bits;
        sent = 0;
        d = v;
    }
    if (d >= SC_AT_DEAD || (!v && sent)) {
        sent = (uint8_t)v;
        for (i = 0; i < NTRK; i++)
            if ((bits >> i) & 1u) {
                mod_midi(&trk[i], 0xD0u, v, 0);
                if (!(i && (bits & 1u)))            /* MIDI out too, as channel pressure on the part's channel (2026-11-29, owner: aftertouch internal and external) */
                    midi_out_event(0x0Du | (0xD0u | trk_midi_ch(i)) << 8 | v << 16);
            }
    }
}
#endif

#if BOARD_SMK37
static void smk_events_block(void);              /* (smk_play.c, at the end of this file: the pads, the wheels, the outer keys) */
#endif
static void keyboard_block(void)
{
    uint32_t cur = fm1_in.notes, ch, k;
    uint32_t lay, mute, pk;
#if BOARD_SMK37
    smk_events_block();
#endif
    static uint8_t gen_seen;
    if (gen_seen != scale_gen) {
        gen_seen = scale_gen;
        arp_rechord();
    }
#if DUELL_VELO
    cur = sense_gate(cur, kb_prev);              /* a key whose velocity is not in yet waits for it (sense.c); at most SC_GATE_MAX_US */
    velo_at_block();
#endif
    ch = cur ^ kb_prev;                          /* keys also sound while entering steps */
    if (!ch)
        return;
    if (kb_boot_hold) {                           /* #137: under the splash; their release is silent too */
        for (k = 0; k < 27u; k++)
            if ((ch & cur) >> k & 1u)
                kb_note[k] = KB_SILENT;
        kb_prev = cur;
        return;
    }
    lay = (fm1_in.buttons & kb_mask) || kb_lock;  /* (#83: kb_lock, a layer locked open with no button held) */
    pk = perf_keys ? 1u : (fm1_in.buttons & perf_fxb) ? 2u : 0u;   /* PERFORM's white keys (2: FX held, PERFORM opens) */
    mute = song.grid == 2u ? ~0u : 0u;           /* the keys that never sound here */
    for (k = 0; k < 27u; k++) {
        if (!((ch >> k) & 1u))
            continue;
        if ((cur >> k) & 1u) {                    /* the selected track; the key-up goes to the same one */
#if BOARD_SMK37
            kb_trk[k] = duell_mode == DM_LAYER ? 0u : smk_key_part(k + SMK_KEY_F3);   /* (LAYER: part 1, key_on's copy; STEREO, DUEL: the split or the part alone) */
#else
            kb_trk[k] = duell_mode == DM_LAYER ? 0u : song.sel;   /* (LAYER: part 1; key_on gives part 2 its own copy) */
#endif
            if (kb_asleep) {                      /* (SCREEN OFF: the wake press is swallowed) */
                kb_note[k] = KB_SILENT;
                continue;
            }
            if (lay) {                            /* a layer's button held (or locked): the key is the layer's */
                kb_note[k] = KB_SILENT;           /* (ui_layer.c) */
                kb_layer |= 1u << k;
                continue;
            }
            if (pk && !key_black(k)) {            /* PERFORM: a white key holds its effect, no note, no MIDI, no record */
                kb_note[k] = KB_SILENT;
                kb_perf |= 1u << k;
                if (pk == 2u)
                    perf_fx_hit = 1;
                perf_key_press(k, 1);
                continue;
            }
            if ((mute >> k) & 1u)                 /* NAME (ui_name.c): every key types, none sounds */
                kb_note[k] = KB_SILENT;
            else
                kb_note[k] = (uint8_t)kb_map(&trk[kb_trk[k]], k);
            if (kb_note[k] == KB_SILENT)
                continue;
            key_on(k, &trk[kb_trk[k]]);
#ifdef FM1_INPUT_LAT
            kb_lat(k);
#endif
        } else {
            if ((kb_layer >> k) & 1u) {
                kb_layer &= ~(1u << k);
                continue;
            }
            if ((kb_perf >> k) & 1u) {            /* (a PERFORM key: its effect ends, whatever is on now) */
                kb_perf &= ~(1u << k);
                perf_key_press(k, 0);
                continue;
            }
            if (kb_note[k] == KB_SILENT)
                continue;
            key_off(k, &trk[kb_trk[k] % NTRK]);
        }
    }
    kb_prev = cur;
}

/* -------------------------------------------------------- sequencer --- */
static void seq_start(void)
{
    uint32_t i;
    motion_begin();
    for (i = 0; i < NTRK; i++) {                   /* every track from its step 0, together */
        track_t *t = &trk[i];
        t->seq_idx = (uint16_t)(t->p[P_SLEN] - 1);
        t->seq_pos = 0x7FFFFFFF;                   /* step 0 fires on the first block */
        t->rskip_n = 0;
        t->rh_n = 0;
        t->rat_left = 0;
        t->nd_late = t->nd_early = ND_NONE;
        t->nd_fired = 0;
        if (t->p[P_LTRIG] && t->p[P_LSYNC])        /* LFO (1.2: "LFO 2") FREE + SYNC: in time with the bars from PLAY */
            t->lfo_ph = (uint32_t)t->p[P_LPHASE] << 25;
        if (t->p[P_L2TRIG] && t->p[P_L2SYNC])      /* DUELL: LFO 2 the same */
            t->lfo2.ph = (uint32_t)t->p[P_L2PHASE] << 25;
    }
    song.tick = 0;
    beat_pos = 0; beat_n = 0;                      /* the ARP LED's beat from the top too */
    clk_pos = CLK_START;                           /* the metronome's first beat with step 0 */
    song.playing = 1;
    duck_start();                                  /* fx.c: the DUCK's PUMP from the top as well */
    dlyev_start();                                 /* fx.c: the delay's event clock (RAND / OCT+) from the top as well */
    perf_start();                                  /* perform.c: its 1/16 grid and PUMP's beat too */
}

static void seq_release(track_t *t)
{
    uint32_t i;
    for (i = 0; i < t->seq_n; i++)
        arp_note_off(t, t->seq_notes[i]);
    t->seq_n = 0;
    t->seq_hold = 0;
    t->slide_glide = 0;                             /* live MONO / LEG keys must not glide after it */
}

static void seq_stop(void)
{
    uint32_t i;
    song.playing = 0;
    cin_left = 0;                                  /* (a count-in: cancelled, nothing recorded) */
    cin_flush = 0;
    memset(cin_n, 0, sizeof cin_n);
    if (clock_src())                               /* external clock: the arp stops with the transport, */
        for (i = 0; i < NPART; i++)                /* its sounding note too (HOLD keeps the latched chord) */
            if (trk[i].arp_note)
                arp_off(&trk[i]);
    for (i = 0; i < NTRK; i++) {
        seq_release(&trk[i]);
        trk[i].rh_n = 0;                           /* a recorded note held over the stop: as far as it got */
        trk[i].rat_left = 0;
        trk[i].nd_late = trk[i].nd_early = ND_NONE;   /* (a nudged step not played yet: not after the stop) */
        trk[i].nd_fired = 0;
    }
    motion_end();
}

/* play one step: TIE extends, REST releases, NOTE (re)triggers its notes; a SLIDE on the previous step makes this one legato with a
 * glide (acid style). skip: bit k = note k already sounds from live
 * recording (not triggered, not released here); SEQ_REP: a RATCH repeat (seq_ratchet).
 * RATCH x2..x4 (core.h step_ratchet): a NOTE step plays all of it again in equal parts of its swung length, each
 * part retriggered with GATE of the part; the chance is rolled once for the whole step (a failed roll: no part),
 * a slide into it glides into the first part only, and it never slides or ties out (its last part ends at its
 * gate). x1, what every older pattern holds, is the step exactly as before. */
#define SEQ_REP (1u << 16)
#define SEQ_ROLLED (1u << 17)   /* seq_tick rolled the chance already (before the step's parameter locks): it passed */
#define SEQ_MISS (1u << 18)     /* .. it failed: nothing plays */
static __attribute__((noinline)) void seq_step(track_t *t, const step_t *s, uint32_t idx, uint32_t period, uint32_t skip)
{
    uint32_t i, j, gate = period * (uint32_t)t->p[P_SGATE] / 128u;
    uint32_t vel = (s->flags & SF_ACCENT) ? 127u : (s->vel ? s->vel : 96u);
    uint32_t slide_in = t->seq_hold && t->seq_n && !(skip & SEQ_REP);
    uint32_t len = t->p[P_SLEN] ? (uint32_t)t->p[P_SLEN] : 1u;
    uint32_t next_tie = seq_steps(t)[(idx + 1u) % len].time == ST_TIE;
    uint32_t hits = step_ratchet(s);
    uint8_t nn[4], vv[4];                           /* the notes it plays */
    uint32_t m = 0, sk = 0;
    if (!(skip & SEQ_REP)) {
        t->rat_left = 0;
        if ((skip & SEQ_MISS) ||
            (!(skip & SEQ_ROLLED) && step_chance(s) < 100u && rng() % 100u >= step_chance(s))) {
            seq_release(t);
            return;
        }
    }
    if (s->time == ST_TIE) {
        if (t->seq_n) {
            t->seq_off = gate + period / 2u;
            t->seq_hold = (s->flags & SF_SLIDE) != 0 || next_tie;   /* chains hold at any GATE / swing */
        }
        return;
    }
    if (s->time == ST_REST || !s->n) {
        seq_release(t);
        return;
    }
    if (hits > 1u) {                                /* RATCH: the gate of a part, no slide or tie out */
        gate = step_samples(t, period, idx) / hits * (uint32_t)t->p[P_SGATE] / 128u;
        if (!(skip & SEQ_REP))
            t->rat_left = (uint8_t)(hits - 1u);
    }
    for (i = 0; i < s->n && i < 4u; i++) {
        uint32_t x = s->note[i];
        x = (uint32_t)clamp(note_snap(t, (int32_t)x), 0, 127);   /* the global scale at playback (the step keeps its raw note) */
        nn[m] = (uint8_t)x;
        vv[m] = (uint8_t)vel;
        sk |= ((skip >> i) & 1u) << m;
        m++;
    }
    t->slide_glide = (uint8_t)slide_in;
    if (!slide_in)
        seq_release(t);
    for (i = 0; i < m; i++)
        if (!((sk >> i) & 1u))
            arp_note_on(t, nn[i], vv[i]);
    if (slide_in)                                   /* release what is not held over */
        for (i = 0; i < t->seq_n; i++) {
            for (j = 0; j < m && nn[j] != t->seq_notes[i]; j++)
                ;
            if (j == m)
                arp_note_off(t, t->seq_notes[i]);
        }
    t->seq_n = 0;
    for (i = 0; i < m; i++)
        if (!((sk >> i) & 1u))
            t->seq_notes[t->seq_n++] = nn[i];
    t->seq_off = gate;
    t->seq_hold = hits == 1u && ((s->flags & SF_SLIDE) != 0 || next_tie);   /* next step a TIE: keep the notes to it */
}

/* MENU > CONTROL > STEP PREVIEW (1.2, Discussion #169): the UI asks for a step of a track to sound once (aud_req: step
 * << 8 | track + 1; ui_input.c cursor_move); with the transport stopped it plays here as the sequencer would play it,
 * through the track's sound: its notes or hits, accent (not its chance, ratchet repeats or locks), for a 1/16
 * at the track's GATE (seq_tick lets it go, stopped too). A SLIDE or TIE after it does not hold it. Nothing is recorded:
 * the step is only read */
static volatile uint16_t aud_req;
static __attribute__((noinline)) void seq_audition(void)
{
    uint32_t r = aud_req, i = (r & 0xFFu) - 1u, idx = r >> 8;
    track_t *t;
    uint16_t at;
    aud_req = 0;
    if (song.playing || cin_left || i >= NTRK || idx >= NSTEP)
        return;
    t = &trk[i];
    at = t->seq_idx;
    t->seq_idx = (uint16_t)idx;
    seq_step(t, &t->step[idx], idx, div_samples(2), SEQ_ROLLED);
    t->seq_idx = at;
    t->seq_hold = 0;
    t->rat_left = 0;
}

/* RATCH: the next part of the playing step once the sequencer is that far into it (seq_step played the first).
 * The step is read again: an edit to fewer parts (or another source in a song) ends the repeats */
static __attribute__((noinline)) void seq_ratchet(track_t *t, uint32_t period)
{
    const step_t *s = &seq_steps(t)[t->seq_idx];
    uint32_t hits = step_ratchet(s);
    if (t->rat_left >= hits) {
        t->rat_left = 0;
        return;
    }
    if (t->seq_pos < (hits - t->rat_left) * (step_samples(t, period, t->seq_idx) / hits))
        return;
    t->rat_left--;
    seq_step(t, s, t->seq_idx, period, SEQ_REP);
}

/* the nudge of step s in 1/NUDGE_DIV of the step (NUDGE, core.h) when it plays off its start: the track's QUANTIZE OFF,
 * a NOTE step that plays something, x1 (a ratcheted step's parts divide the step: on its start); else 0 */
static int32_t seq_nudge(const track_t *t, const step_t *s)
{
    if (t->p[P_SQNT] || s->time != ST_NOTE || !s->n || step_ratchet(s) != 1u)
        return 0;
    return step_nudge(s);
}

/* MODULES' SEQ OFF (core.h MODS_SEQ), a step's time: nothing plays; what the steps still sound ends (a TIE or SLIDE held over: let go), the
 * automation's and the locks' values go back to the sound's own (they would otherwise stay where the last step left them) */
static __attribute__((noinline)) void seq_mods_off(track_t *t)
{
    uint32_t k = trk_index(t), w, any = 0;
    t->rskip_n = 0;
    t->rat_left = 0;
    if (t->seq_n)
        seq_release(t);
    for (w = 0; k < NLIVE && w < (P_COUNT + 31u) / 32u; w++)
        any |= motion_active[k][w];
    if (any)
        motion_restore(t);
}

/* step idx plays: its chance (the one roll, as seq_step made it: a step that does not play applies no lock), the
 * automation and the locks before the notes (so a note-on reads them), the notes live recording
 * already sounds left out (rskip), then its notes. On its start, or (NUDGE) at its start + its nudge */
static __attribute__((noinline)) void seq_play(track_t *t, uint32_t idx, uint32_t period)
{
    const step_t *s = &seq_steps(t)[idx];
    const motion_store_t *m = &motion;
    uint32_t skip = SEQ_ROLLED, i, k;
    if (mods_off & MODS_SEQ) {                      /* DUELL 0.2.14 GLO > MODULES SEQ OFF: no stored step plays, neither its notes nor its */
        seq_mods_off(t);                            /* locks nor the automation (the transport, the arp and the LFO sync run on) */
        return;
    }
    if (step_chance(s) < 100u && rng() % 100u >= step_chance(s))
        skip = SEQ_MISS;
    motion_step(t, idx, m, skip == SEQ_ROLLED);
    if (t->p[P_AMODE] == AM_SEQ) {                  /* DUELL 0.2.12: the steps are the SEQUENCER arp's (offsets on the held keys, */
        t->rskip_n = 0;                             /* arp_seq): PLAY does not also play them from C4 (the transport, the locks */
        return;                                     /* and the automation run on; STEP PREVIEW still sounds a step) */
    }
    if (t->rskip_n && t->rskip_idx == idx) {
        for (k = 0; k < t->rskip_n; k++) {
            for (i = 0; i < s->n; i++)
                if (s->note[i] == t->rskip[k])
                    skip |= 1u << i;
        }
        t->rskip_n = 0;
    }
    seq_step(t, s, idx, period, skip);
}

/* NUDGE (1.2, #162; QUANTIZE OFF): a step plays at its start + nudge x DIV / 16. When a step starts its own late play
 * (nd_late) and the next step's early one (nd_early: that much before the end of this one) are latched; an early
 * play marks the step (nd_fired), whose start then plays nothing. A late play falls before the next start (at most
 * 7/16 of the step, the shortest swung step is 0.6 of it); an early one never before the late one of the step before.
 * The pattern loops, so the first step's early play may fall at the end of the last one. QUANTIZE ON (the default), or every nudge 0 (every older pattern): each step plays on its start, as before.
 * seq_nd_due: before step seq_idx's end is checked, the latched plays due by now (seq_pos): this step's late one, then
 * the next step's early one (not inlined: off the audio ISR's loop, and only called with one latched) */
static __attribute__((noinline)) void seq_nd_due(track_t *t, uint32_t period, uint32_t len, uint32_t cur_len, uint32_t n)
{
    if (t->nd_late != ND_NONE && (t->seq_pos >= t->nd_late - 1u || t->seq_pos >= cur_len)) {
        t->nd_late = ND_NONE;                       /* (also when a shorter DIV / LEN left it past the end) */
        seq_play(t, t->seq_idx, period);
    }
    if (t->nd_early != ND_NONE && t->seq_pos >= t->nd_early - 1u && t->seq_pos != 0x7FFFFFFFu + n) {
        uint32_t nx = (t->seq_idx + 1u) % len;
        t->nd_early = ND_NONE;
        t->nd_fired = (uint8_t)(nx + 1u);
        seq_play(t, nx, period);
    }
}

/* NUDGE: step seq_idx has started: it plays now (or played early: nd_fired), or its late play is latched; and the
 * next step's early play (not inlined, as seq_nd_due) */
static __attribute__((noinline)) void seq_nd_start(track_t *t, uint32_t period, uint32_t len)
{
    uint32_t nx = (t->seq_idx + 1u) % len;
    int32_t d;
    t->nd_early = ND_NONE;
    if (t->nd_fired == t->seq_idx + 1u)
        ;                                           /* (it played early) */
    else if ((d = seq_nudge(t, &seq_steps(t)[t->seq_idx])) > 0)
        t->nd_late = (uint32_t)d * period / NUDGE_DIV + 1u;
    else
        seq_play(t, t->seq_idx, period);
    t->nd_fired = 0;
    if ((d = seq_nudge(t, &seq_steps(t)[nx])) < 0) {
        uint32_t at = step_samples(t, period, t->seq_idx), back = (uint32_t)-d * period / NUDGE_DIV;
        at = (at > back ? at - back : 0u) + 1u;
        t->nd_early = at < t->nd_late ? t->nd_late : at;   /* (never before this step's own late play) */
    }
}

static void seq_tick(track_t *t, uint32_t n)
{
    uint32_t period, len;
    if (t->seq_n && !t->seq_hold) {
        if (t->seq_off <= n)
            seq_release(t);
        else
            t->seq_off -= n;
    }
    if (!song.playing)
        return;
    period = div_samples((uint32_t)t->p[P_SDIV]);
    len = (uint32_t)t->p[P_SLEN];
    len = len ? len : 1u;
    t->seq_pos += n;
    for (;;) {
        uint32_t cur_len = step_samples(t, period, t->seq_idx);
        if (t->nd_late | t->nd_early)
            seq_nd_due(t, period, len, cur_len, n);
        if (t->seq_pos < cur_len && t->seq_pos != 0x7FFFFFFFu + n)
            break;
        t->seq_pos = t->seq_pos >= 0x7FFFFFFFu ? 0u : t->seq_pos - cur_len;   /* (the pattern loops: % len below) */
        t->seq_idx = (uint16_t)((t->seq_idx + 1u) % len);
        rec_hold(t, t->seq_idx, len);
        if (t->p[P_SQNT] && !t->nd_fired)
            seq_play(t, t->seq_idx, period);        /* QUANTIZE ON: every step on its start, as before 1.2 */
        else
            seq_nd_start(t, period, len);
    }
    if (t->rat_left) {
        if (mods_off & MODS_SEQ)
            t->rat_left = 0;                        /* (0.2.14: SEQ OFF in the middle of a ratchet: no more repeats) */
        else
            seq_ratchet(t, period);
    }
}

/* MIDI in: the track a channel plays (0..15): G_ROUTE CH1-4 (0) channels 1..4 their parts (5..16 never get
 * here: midi_event drops them), SEL (1) every channel the selected track; CH5-8 .. CH13-16 (2..4) as CH1-4 on
 * the parts' channels (midi_pch) */
static uint16_t midi_route = 32;           /* ROUT (bit 0, SEL) and the parts' channels events_block last saw (midi_route_key; 32: PARTS, 1, 2) */
static uint32_t midi_route_key(void) { return (song.g[G_ROUTE] == 1) | (uint32_t)midi_pch[0] << 1 | (uint32_t)midi_pch[1] << 5; }
static int midi_in_block(uint32_t ch)      /* ch is one of the parts' channels (not with SEL) */
{
    return song.g[G_ROUTE] != 1 && midi_part_of(ch) >= 0;
}
/* (DUELL step 5, LAYER: every channel heard enters at part 1; midi_play / midi_release give part 2 its own copy; midi_event drops part 2's own channel) */
static track_t *midi_track(uint32_t ch)
{
    if (duell_mode == DM_LAYER)
        return trk;
    return midi_in_block(ch) ? &trk[midi_part_of(ch)] : TSEL;
}

#include "midi_control.c"
#include "midi_clock.c"

/* DUELL step 5 (SPEC 5b.1): the MODE asked for (core.h duell_mode_req: the UI, the settings, a learned MODE CC: MODE has no shipped number) becomes the mode the
 * notes are routed by, at a block start (events_block) or at once (a learned MODE CC, before the next MIDI event). Every note let go
 * on every part, so none can hang across the change of routing (a LAYER note-on whose note-off would reach part 1 only, a
 * part 2 note whose channel LAYER ignores): the keys held stay silent until pressed again, MIDI's held and pedalled notes,
 * chords and bends are forgotten, the arps' and the steps' notes end, a latched chord is dropped. The mix follows with
 * its dip (fx.c dm_step), which stops what still rings at its silent point */
static __attribute__((noinline)) void mode_apply(void)
{
    uint32_t i, k, m = duell_mode_req;
    m = m < DM_N ? m : DM_SPLIT;
    if (m == duell_mode)
        return;
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        midi_forget_track(i);
        trk_all_off_1(t);
        t->nheld = t->arp_phys = t->rh_n = 0;
        arp_forget(t);
        t->seq_n = t->seq_hold = t->slide_glide = 0;
    }
    for (k = 0; k < 27u; k++)
        if (((kb_prev >> k) & 1u) && !((kb_layer >> k) & 1u)) {
            kb_note[k] = KB_SILENT;               /* (its release: nothing) */
            kb_chn[k] = 0;
        }
    memset(kb_chn2, 0, sizeof kb_chn2);
    memset(kb_sw, 0, sizeof kb_sw);               /* (item 144: no STRUM tone waits across the change) */
    memset(kb_sw2, 0, sizeof kb_sw2);
    trk[0].lay_xg = trk[1].lay_xg = 0;             /* (XFADE is LAYER's) */
    duell_mode = (uint8_t)m;
}

/* the count-in: its first beat now (accented) */
static __attribute__((noinline)) void cin_begin(void)
{
    cin_total = cin_left = (uint8_t)(4u * cin_bars);
    cin_pos = 0;
    memset(cin_n, 0, sizeof cin_n);
    click_req = 2;
}
/* n samples on: a beat ends; the last one starts the sequencer (in this block, before seq_tick: step 0 with it) */
static __attribute__((noinline)) void cin_block(uint32_t n)
{
    uint32_t b = click_beat_len();
    cin_pos += n;
    if (cin_pos < b)
        return;
    cin_pos -= b;
    cin_pos = cin_pos < b ? cin_pos : 0u;
    if (--cin_left) {
        click_req = (uint8_t)((cin_total - cin_left) % 4u ? 1u : 2u);
        return;
    }
    seq_start();
    cin_flush = 1;
}
/* the count-in's kept notes onto step 1, which has just started (events_block, after seq_tick): as if played now */
static __attribute__((noinline)) void cin_record(void)
{
    uint32_t i, k;
    cin_flush = 0;
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        for (k = 0; k < cin_n[i]; k++)
            if (rec_on(t)) {
                rec_note(t, cin_note[i][k], cin_vel[i][k]);
                if ((cin_up[i] >> k) & 1u)
                    rec_release(t, cin_note[i][k]);
            }
        cin_n[i] = 0;
    }
}
/* MIDI CLOCK OUT over USB (owner yes 2026-11-22, DUELL 1.5: "owners want to sync two units"): on the internal clock DUELL sends the MIDI clock to its
 * USB MIDI output as every clock master does: 24 pulses a quarter note (0xF8) all the time, at TEMPO, Start (0xFA) when the transport starts, with the first
 * pulse right after it (the downbeat), and Stop (0xFC) when it stops. On an external clock (USB or TRS, or AUTO locked) it sends nothing: no clock goes back to
 * where it came from. Exact over time: the samples are counted 24 times over against a beat (no rounding of the pulse length). Audio ISR (the event step). */
static uint32_t mco_pos;                          /* samples x 24 into the pulse */
static uint8_t mco_play;                          /* the transport as last sent (Start / Stop) */
static void mclk_out(uint32_t n)
{
    uint32_t beat = beat_samples();
    if (clock_src()) {                             /* an external clock: nothing sent (a Stop first if a Start was) */
        if (mco_play)
            midi_out_event(0x0Fu | 0xFCu << 8);
        mco_play = 0;
        mco_pos = 0;
        return;
    }
    if (song.playing != mco_play) {
        mco_play = song.playing;
        midi_out_event(0x0Fu | (mco_play ? 0xFAu : 0xFCu) << 8);
        if (mco_play) {                            /* the first pulse with the Start: the downbeat */
            midi_out_event(0x0Fu | 0xF8u << 8);
            mco_pos = 0;
            return;
        }
    }
    mco_pos += n * 24u;
    while (beat && mco_pos >= beat) {
        mco_pos -= beat;
        midi_out_event(0x0Fu | 0xF8u << 8);
    }
}
/* the metronome's beat: adv samples on while the transport runs (click.c sounds it in this block) */
static void click_tick(uint32_t adv)
{
    uint32_t p = div_samples(2), beat = 0;
    if (clk_pos == CLK_START) {
        clk_pos = 0;
        clk_step = 0;
        beat = 2;
    } else {
        clk_pos += adv;
        while (clk_pos >= p) {                      /* (as seq_tick: the remainder kept) */
            clk_pos -= p;
            clk_step = (clk_step + 1u) & 15u;
            if (!(clk_step & 3u))
                beat = clk_step ? 1u : 2u;
        }
    }
    if (beat && click_wanted())
        click_req = (uint8_t)beat;
}
/* the beat of the bar the click is on (0..3: 0 the accented first), -1 stopped: the count-in's, else the playing
 * transport's (clk_step, internal or external clock). It moves in the block a beat clicks in (the header's metronome,
 * ui_draw.c, swings on it; CLICK OFF it moves all the same) */
static int32_t click_beat_now(void)
{
    if (cin_left)
        return (int32_t)((uint32_t)(cin_total - cin_left) % 4u);
    if (!song.playing)
        return -1;
    return clk_pos == CLK_START ? 0 : (int32_t)(clk_step >> 2);
}

/* PLAY STOP double-pressed or held (ui_input.c): STOP ALL. The transport stopped and reset, every part's arp and pattern playback off (the
 * latched / held chords forgotten), every held and releasing voice faded out over the next block (voice_kill: ~3 ms, not the envelope's
 * release), the effects' lines flushed (delay, chorus, reverb: a ~22 ms fade, the lines cleared, the sends faded back in, fx.c snd_panic), the keys' and MIDI's held-note state cleared, and MIDI out gets All Sound Off (CC120) and All Notes
 * Off (CC123) on both parts' channels. (No MIDI clock is sent by DUELL: there is no clock out to stop.) */
static __attribute__((noinline)) void stop_all(void)
{
    uint32_t i, k, ch;
    seq_stop();
    snd_panic = 1;                                    /* the effect lines flushed with a quick fade (fx.c snd_step) */
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        midi_forget_track(i);
        if (t->atg_lat)
            atg_release(t);
        trk_all_off(t);
        for (k = 0; k < NVOICE; k++)
            if (t->v[k].active)
                voice_kill(&t->v[k]);
        t->nheld = 0;
        t->arp_phys = 0;
        t->arp_idx = 0;
        arp_forget(t);
        t->seq_n = t->seq_hold = t->slide_glide = t->rat_left = 0;
    }
    memset(kb_chn, 0, sizeof kb_chn);
    kb_mo = 0;
    memset(kb_chn2, 0, sizeof kb_chn2);
    memset(kb_sw, 0, sizeof kb_sw);               /* (item 144: the STRUM tones waiting) */
    memset(kb_sw2, 0, sizeof kb_sw2);
    memset(mchord, 0, sizeof mchord);
    for (i = 0; i < NSHOWN; i++) {
        ch = trk_midi_ch(i);
        midi_out_event(0x0Bu | (0xB0u | ch) << 8 | 120u << 16);
        midi_out_event(0x0Bu | (0xB0u | ch) << 8 | 123u << 16);
    }
}

/* DUELL 0.2.11 (SPEC 6.3): the MIDI-in ring's drain, MIDI_DRAIN events a block (a flood of note events used to start and steal
 * every voice in one block: +25 % on that half, PHYS 121 %). Real-time bytes are never held back, an All Notes Off / All Sound
 * Off never waits behind the limit (events_block) */
#ifndef MIDI_DRAIN
#define MIDI_DRAIN 16u                                 /* (a test may set another) */
#endif
#define MIDI_TAKEN 0u                                  /* a real-time byte taken ahead of its turn (no USB-MIDI packet is 0) */
static int midi_all_off(uint32_t pkt)                 /* CC 123 All Notes Off / CC 120 All Sound Off */
{
    uint32_t d1 = (pkt >> 16) & 0x7Fu;
    return ((pkt >> 8) & 0xF0u) == 0xB0u && (d1 == 123u || d1 == 120u);
}
static void midi_in_take(uint32_t at)                 /* one event of the ring (at: its slot) */
{
    uint32_t pkt = midi_in_q[at], status = (pkt >> 8) & 0xFFu;
    uint32_t source = midi_in_source[at] ? midi_in_source[at] : 1u, ms = midi_in_ms[at];
    if (pkt == MIDI_TAKEN)
        return;
    if (status >= 0xF8u) {
        if (song.g[G_CLOCK] == CLK_AUTO)
            clock_auto(source, status, ms);         /* (DUELL 0.2.14: AUTO, either port: midi_clock.c) */
        else if ((uint32_t)song.g[G_CLOCK] == source) {
            if (status == 0xF8u)
                midi_clock_pulse(ms);
            else
                midi_clock_transport(status, ms);
        }
    } else {
#if defined(DUELL_TWOCORE) && DUELL_TWOCORE && TC_MEAS
        const uint32_t cc_t0 = (status & 0xF0u) == 0xB0u ? TC_TICKS() : 0u;
#endif
        midi_event(status & 0xF0u, status & 0x0Fu, (pkt >> 16) & 0x7Fu, (pkt >> 24) & 0x7Fu);
#if defined(DUELL_TWOCORE) && DUELL_TWOCORE && TC_MEAS
        if (cc_t0)
            ev_t[3] += TC_TICKS() - cc_t0, ev_t[4] += TC_TICKS_PER_US;
#endif
    }
}

/* STRUM (item 144, chord.c): once a block, before the keys and MIDI of the block (so a tone due now starts before a release of this block ends it: never a
 * stuck note either way). Each chord with tones waiting counts down its blocks; at 0 its next tone starts (key_tone / key_tone2 / mchord_tone: through input_on,
 * so the voices' start limit, voice.c vs_*, applies as to any note) and the count starts again from the part's STRUM as it is now (turned to OFF: the rest at once).
 * The arp switched on meanwhile: the rest go to it as held notes, as a key's would. Not inlined: out of the audio ISR's loops */
static __attribute__((noinline)) void strum_block(void)
{
    uint32_t k, f;
    for (k = 0; k < 27u; k++) {
        if (kb_sw[k] && !--kb_sw[k]) {
            track_t *t = &trk[kb_trk[k] % NTRK];
            in_key = (uint8_t)(k + 1u);
            in_root = kb_note[k];
            do {
                key_tone(k, t, kb_chn[k], kb_svel[k]);
                kb_chn[k]++;
                kb_sw[k] = (uint8_t)(kb_chn[k] < kb_ctot[k] ? strum_blocks(t) : 0u);
            } while (!kb_sw[k] && kb_chn[k] < kb_ctot[k]);
            in_key = 0;
        }
        if (kb_sw2[k] && !--kb_sw2[k]) {
            in_key = (uint8_t)(k + 1u);
            in_root = (uint8_t)kb_map(&trk[1], k);
            do {
                key_tone2(k, kb_chn2[k], kb_svel[k]);
                kb_chn2[k]++;
                kb_sw2[k] = (uint8_t)(kb_chn2[k] < kb_ctot2[k] ? strum_blocks(&trk[1]) : 0u);
            } while (!kb_sw2[k] && kb_chn2[k] < kb_ctot2[k]);
            in_key = 0;
        }
    }
    for (f = 0; f < MCHORD_N; f++) {
        mchord_t *m = &mchord[f];
        if (m->id && m->wait && !--m->wait) {
            do {
                mchord_tone(m, m->n);
                m->wait = (uint8_t)(m->n < m->tot ? strum_blocks(&trk[(m->id - 1u) % NTRK]) : 0u);
            } while (!m->wait && m->n < m->tot);
        }
    }
}

/* everything that happens between two rendered blocks */
static void events_block(uint32_t n)
{
    uint32_t i, pr, pk, seq_n = n, arp_n = n, arp_gate = n;   /* arp_n: the samples the ARP's steps advance by, arp_gate: its gates */
    uint32_t clock_mode;
#if defined(DUELL_TWOCORE) && DUELL_TWOCORE && TC_MEAS
    uint32_t ev_t0 = TC_TICKS();
#endif
    if (midi_clock.mode != (uint32_t)song.g[G_CLOCK])
        clock_choice((uint32_t)song.g[G_CLOCK]);     /* (the CLK choice changed: midi_clock.c, a stop only if the active source changes) */
    clock_mode = clock_src();                        /* the ACTIVE source: 0 INT (CLK INT, or AUTO with no clock), 1 USB, 2 TRS */
    if (duell_mode_req != duell_mode)
        mode_apply();                                 /* DUELL step 5: the MODE changed (every note let go) */
    if (cin_left && !clock_mode)
        cin_block(n);
    if (transport_req == 1u) {
        if (clock_mode)
            midi_clock_transport(0xFAu, fm1_ms);
        else if (cin_left)
            ;                                       /* counting in already (the UI's PLAY stops it: seq_counting) */
        else if (cin_bars && song.rec && !song.playing)
            cin_begin();                            /* recording from stop: the count-in first */
        else
            seq_start();
        transport_req = 0;
    } else if (transport_req == 2u) {
        if (clock_mode)
            midi_clock.stopped = 1;                 /* (an external clock: the arp waits for the next Start, as for 0xFC) */
        seq_stop();
        transport_req = 0;
    } else if (transport_req == 4u) {                 /* PLAY STOP twice or held: STOP ALL */
        stop_all();
        transport_req = 0;
    } else if (transport_req == 3u) {                 /* GLO + PLAY: from the top without stopping (INT clock) */
        if (!clock_mode) {
            seq_stop();
            seq_start();
        }
        transport_req = 0;
    }
    if (midi_route != (uint16_t)midi_route_key()) {   /* ROUT or a part's channel changed: the parts' channels let go of the others */
        midi_route = (uint16_t)midi_route_key();
        if (!(midi_route & 1u))
            midi_route_block();
    }
    pr = panic_req;
    pk = panic_keep;
    panic_req = 0;
    panic_keep = 0;
#if FELUCCA_USB_HOST
    if (midi_usb_lost) {                               /* (USB HOST: the device went away or the host was switched off; its note-offs may be lost: the same release) */
        midi_usb_lost = 0;
        midi_in_overflow = 1;
    }
#endif
    if (midi_in_overflow) {                            /* a lost note-off must never leave a held note */
        mi_r = mi_w;
        memset(midi_sel_on, 0, sizeof midi_sel_on);
        memset(midi_ch, 0, sizeof midi_ch);
        memset(midi_morph_fired, 0, sizeof midi_morph_fired);   /* (DUELL 4b: the MORPH's CC triggers armed) */
        memset(midi_owners, 0, sizeof midi_owners);
        memset(mchord, 0, sizeof mchord);
        midi_hint = 0;
        for (i = 0; i < NTRK; i++) {
            trk[i].rh_n = trk[i].rskip_n = 0;
            trk[i].seq_n = trk[i].seq_hold = trk[i].slide_glide = trk[i].rat_left = 0;
        }
        pr |= (1u << NTRK) - 1u;
        pk = 0;
        RING_PUBLISH();
        midi_in_overflow = 0;
    }
    /* (LAYER: part 2 holds its own copy of the played notes and releases it by its own key / MIDI tracking: a panic of part 1,
     * e.g. an engine or preset change on part 1, must NOT end part 2's notes: the owner wants part 2 to keep playing) */
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        if ((pr >> i) & 1u) {
            midi_forget_track(i);
            strum_forget(i);                          /* (item 144: a held key's tones still waiting are dropped with the rest) */
            trk_all_off(t);
            t->m_cycle = t->m_env = t->m_env2 = 0;                            /* (item 135: the latest note's CYCLE for the per-block destinations: a new sound's first block does not read the old one's) */
            if (((pk >> i) & 1u) && (mods_keep & MODK_ARP) && arp_mode(t)) {
                /* DUELL 1.1 ARP KEEPS RUNNING, a patch load: the voices end (a new sound starts clean) and the arp's own notes get their MIDI note-offs (mo_flush), but the held and latched
                 * notes (nheld, held[], arp_phys), the step counter and the phrase (arp_ph) stay: the next arp step plays the new sound */
                mo_flush(t);
                t->arp_note = t->arp_ch[0] = t->arp_ch[1] = t->arp_ch[2] = 0;
                t->atg_note = t->atg_vel = t->atg_lat = 0;
            } else {
                t->nheld = 0;
                t->arp_phys = 0;
                arp_forget(t);
            }
        }
        engine_block(t);                              /* engine switch: fade, then switch (voice.c) */
        /* HOLD ALL left (arp off): the latched chord's voices end, normal release */
        int32_t am = arp_mode(t), ah = arp_hold(t);   /* (0.2.14: as they act now: MODULES' ARP OFF / SEQ OFF switch them as the arp's own MODE does) */
        if (t->aholdp == 2 && ah != 2 && !t->armp) {
            uint32_t j;
            for (j = 0; j < t->nheld; j++)
                trk_note_off(t, t->held[j]);
            t->nheld = 0;
        }
        /* HOLD ALL, the arp switched on or off: the latched chord changes hands (the arp plays it / the voices hold it) */
        if (ah == 2 && t->aholdp == 2 && t->armp != am) {
            uint32_t j;
            if (am)
                for (j = 0; j < t->nheld; j++)
                    trk_note_off(t, t->held[j]);
            else {
                if (t->atg_lat)
                    atg_release(t);
                if (t->arp_note)
                    arp_silence(t);
                for (j = 0; j < t->nheld; j++)
                    trk_note_on(t, t->held[j], 100);
            }
        }
        /* ARP turned off, or HOLD released with no key down: drop the latched chord */
        if ((t->armp && !am && ah != 2) || (t->aholdp && !ah && !t->arp_phys)) {
            if (t->atg_lat)
                atg_release(t);                     /* ARP TARGET: the latched root voices end */
            t->nheld = 0;
            if (!am)
                t->arp_phys = 0;
            if (t->arp_note)
                arp_silence(t);
        }
        t->armp = (int16_t)am;
        t->aholdp = (int16_t)ah;
    }
#if defined(DUELL_TWOCORE) && DUELL_TWOCORE && TC_MEAS
    { const uint32_t e_ = TC_TICKS(); ev_t[0] += e_ - ev_t0; ev_t0 = e_; }
#endif
    vs_block();                                       /* (item 144: the voices the start limit held back last block start first: voice.c) */
    strum_block();                                    /* (.. then the STRUM tones due now: chord.c) */
    keyboard_block();
#if defined(DUELL_TWOCORE) && DUELL_TWOCORE && TC_MEAS
    { const uint32_t e_ = TC_TICKS(); ev_t[1] += e_ - ev_t0; ev_t0 = e_; }
#endif
    {                                                 /* USB-MIDI (and TRS) in: DUELL 0.2.11 (SPEC 6.3) at most MIDI_DRAIN events a block, */
        uint32_t w = mi_w, end = w - mi_r > MIDI_DRAIN ? mi_r + MIDI_DRAIN : w, j;   /* the rest the next block, in order */
        for (j = end; j != w; j++)                    /* an All Notes Off / All Sound Off further on: everything up to it now (never late, never */
            if (midi_all_off(midi_in_q[j % MQ]))      /* ahead of the notes before it) */
                end = j + 1u;
        while (mi_r != end)
            midi_in_take(mi_r++ % MQ);
        for (j = mi_r; j != w; j++)                   /* what waits: its real-time bytes (clock, start, stop) now, in their order; */
            if (((midi_in_q[j % MQ] >> 8) & 0xFFu) >= 0xF8u) {   /* marked done, the next block skips them */
                midi_in_take(j % MQ);
                midi_in_q[j % MQ] = MIDI_TAKEN;
            }
    }
#if defined(DUELL_TWOCORE) && DUELL_TWOCORE && TC_MEAS
    { const uint32_t e_ = TC_TICKS(); ev_t[2] += e_ - ev_t0; ev_t0 = e_; }
#endif
    if (song.g[G_CLOCK] == CLK_AUTO && midi_clock.lock && (int32_t)(fm1_ms - midi_clock.last_ms) >= (int32_t)AUTO_DROP_MS)
        clock_unlock();                             /* AUTO: the locked port went silent: the internal clock goes on, nothing stops */
    clock_mode = clock_src();                       /* (AUTO: a port locked or let go in this block) */
    if (clock_mode) {
        /* The ARP's held notes follow the keys at once (above); only its STEPPING waits for the clock: the transport's pulses while it
         * plays, or the pulses of a clock that runs without a Start (not after a Stop). No pulses: the arp waits (the UI says NO CLOCK).
         * AUTO never stops on a missing clock: the steps run on (midi_clock_advance) and the internal clock takes over (above) */
        uint32_t fixed = song.g[G_CLOCK] != CLK_AUTO;
        seq_n = arp_n = 0;
        if (song.playing) {
            uint32_t last = midi_clock.have_pulse ? midi_clock.last_ms : midi_clock.start_ms;
            if (fixed && fm1_ms - last > 500u) {
                seq_stop();                         /* cable loss must not leave a running held note */
                midi_clock.tempo_valid = 0;
            } else
                seq_n = arp_n = arp_gate = midi_clock_advance(fm1_ms);
        } else if (!midi_clock.stopped && midi_clock.have_pulse) {
            if (fixed && (int32_t)(fm1_ms - midi_clock.last_ms) > 500) {
                midi_clock.have_pulse = 0;          /* the clock went away: a returning one starts clean */
                midi_clock.pos = midi_clock.rendered = midi_clock.rem = 0;
            } else
                arp_n = arp_gate = midi_clock_advance(fm1_ms);
        }
    }
    if (aud_req)
        seq_audition();                               /* (STEP PREVIEW: a step sounds, stopped) */
    for (i = 0; i < NSHOWN; i++)                      /* (tracks 3, 4: never step) */
        seq_tick(&trk[i], seq_n);
    if (cin_flush)
        cin_record();
    if (song.playing)
        click_tick(seq_n);
    for (i = 0; i < NSHOWN; i++)
        arp_step(&trk[i], arp_n, arp_gate);
    duck_pump(arp_n);                                 /* DUCK SRC PUMP: the arp's samples (fx.c) */
    beat_pos += arp_n;               /* the beat the ARP LED flashes on (ui_leds) */
    if (beat_pos >= beat_samples()) {
        beat_pos -= beat_samples();
        beat_pos = beat_pos < beat_samples() ? beat_pos : 0u;
        beat_n = (beat_n + 1u) & 3u;
        perf_beat++;                                  /* (PERFORM's PUMP: the beats, perform.c) */
    }
    mclk_out(arp_n);                                  /* (MIDI clock out over USB, DUELL 1.5) */
    if (song.playing)
        song.tick++;
}
#if BOARD_SMK37
#include "smk_play.c"               /* the SMK-37: pads, wheels, the outer keys (the event step's side) */
#endif
