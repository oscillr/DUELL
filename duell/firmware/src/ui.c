/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FELUCCA user interface.
 * Flat: SURF cards and panels on the palette's background, no rules, one type family (Inter Tight, three sizes), tracks
 * named by their numbers 1..4 on a cushion (icons.c trk_icon). Four columns <-> KNOB 1..4. Rendering is lazy:
 * every element remembers what it last drew and is redrawn only on change. */
static int project_save(uint32_t slot);
static void panel_setup(void);
static void project_load(uint32_t slot);
static int project_used(uint32_t slot);
static int up_used(uint32_t k);              /* a SAVED record in slot k: upreset.c (no record: the slot is its default sound, sl_*) */
static int up_load(uint32_t k);
static uint32_t up_count(void);
static uint32_t up_engine(uint32_t k);
static void up_name(uint32_t k, char *b);
static void up_slot_label(char *b, uint32_t k);   /* "#7" */
static void up_ui(uint32_t op, uint32_t k);
static int ps_changed(uint32_t k);               /* DUELL: the pattern slots P01..P32 (patslot.c) */
static uint32_t ps_len(uint32_t k);
static int ps_save_trk(const track_t *t, uint32_t k, const char *name);
static void ps_name(uint32_t k, char *b);
static int ps_load_trk(track_t *t, uint32_t k);
static void ps_label(char *b, uint32_t k);
static void up_auto_name(char *b, uint32_t e, uint32_t k);   /* naming (ui_name.c) */
static void up_ui_named(uint32_t op, uint32_t k, const char *name, uint32_t cat);
static uint32_t up_cat(uint32_t k);
static int project_save_as(uint32_t slot, const char *name);
static int project_name(uint32_t slot, char *b);
static int project_info(uint32_t slot, char *b);
static int project_rename(uint32_t slot, const char *name);
static void project_cur_name(char *b);
static uint32_t project_cur_slot(void);           /* .. the multi the music came from (0..15; 0xFF none) */
static int project_default(uint32_t slot);         /* .. M01..M10 not overwritten: shows its default multi */
static int erase_data_run(void);                   /* DUELL 0.2.2: MENU > SYSTEM > ERASE DATA (erase_data.c) */
static void mu_label(char *b, uint32_t k);         /* .. "M01" .. "M16" */
/* The PATCH SLOTS (upreset.c, the slot layer): ONE list of UP_SLOTS (128), slot k = its saved record, else the default sound at browse position k */
static uint32_t slot_of(const track_t *t);         /* the slot t's sound is in, UP_SLOTS = none */
static void sl_values(uint32_t k, int16_t *v);      /* (upreset.c) a slot's stored values, EXT_P_LEN of them: the footer's edited mark (ui_draw.c foot_edited) */
static uint32_t slot_home(const track_t *t);       /* .. where SAVE offers to write it */
static uint32_t sl_engine(uint32_t k);             /* slot k's engine, name, category: its record's, else its default sound's */
static void sl_name(uint32_t k, char *b);
static uint32_t sl_cat(uint32_t k);
static int sl_fac(uint32_t k, uint32_t *e, uint32_t *fk);   /* the default sound slot k falls back to (1: it has one) */
static int sl_load(uint32_t k);                    /* slot k -> the selected part (1 = loaded) */
static uint32_t up_gen;                      /* bumped on every patch store change (redraws) */
static void patch_save_do(uint32_t both);    /* SAVE held, OCT+: the sound over its slot (upreset.c) */
static char save_nm[13] __attribute__((section(".pool")));   /* 0.2.21: the SAVE dialog's RENAME (K2, ui_name.c NK_SAVE_NAME): the name the saved record gets; "" = the sound's own (cleared when SAVE is held, and after the save) */
static void patch_restore_do(uint32_t k);
static uint8_t foot_mu;                    /* DUELL 1.3.x (owner 2026-11-18): bit i: part i plays the multi's own sound, no exact patch: the footer shows the multi's name in the patch's
                                            * place (multi.c foot_mu_check at a multi load and the session's restore; cleared by a sound load or a SAVE of the part's sound) */
static void patch_restore_all_do(void);      /* SAVE > TOOLS: RESTORE ALL */
#include "favorites.c"
#include "category.c"                   /* sound categories (Discussion #90): PRESETS > LIST */
/* MENU's two-valued settings (ui_menu.c MENU_FLAGS), a bit each in a byte no engine uses (as ui_layer.c layer_seen):
 * saved with the settings; 0 in older ones = every setting's default (append-only: a new setting takes a new bit,
 * its default is 0) */
#define ui_prefs (favorites.defaults[15][30])
/* DUELL 0.2.19 BASS MONO (fx.c bass_mono) is a sound setting of the music, the page MASTER's: song.bm (core.h G_BM), kept in the autosave, the project and the multis
 * (project.c byte 65, multi.c byte 5), not in the settings record. [15][29], the retired STYLE byte, is unused again (it held BASS MONO in an early 0.2.19 build; whatever it
 * holds is ignored). ui_input copies song.bm to fx.c bm_sel every frame */
                                               /* (1: retired, was MENU > FX LATCH ON; the FX hold layer is removed in DUELL 0.2.2: keep it clear, never reused) */
#define PREF_ANIM_OFF 2u                       /* MENU > ANIM OFF (#46): values snap (no rolling digits, no glide) */
#define PREF_ACCEL 4u                          /* MENU > KNOB ACCEL ON (#52): fast turns of wide values x2..x8 */
                                               /* (8: retired in DUELL 0.2.25, was MENU > USB LEVEL FIXED: USB audio is always at the default MASTER level now; the bit stays in
                                                * the stored settings as it is, ignored: the record's size and layout do not change; never reused) */
                                               /* (16: retired, was BPM LOCK; SELECT is no tempo any more: keep it clear) */
                                               /* (32: retired, was MENU > LARGE ON; DUELL 0.2.2 removed the view: the bit is ignored, never reused) */
#define PREF_SERIAL_OFF 64u                    /* MENU > USB SERIAL OFF (#67): no serial console, the device enumerates as
                                                * audio + MIDI only (usb.c usb_cdc_switch); clear in every older setting = ON */
#define PREF_RESTORE_OFF 128u                  /* MENU > RESTORE LAST OFF (1.2, Discussion #130): no autosave written, none
                                                * restored at power-on (project.c); clear in every older setting = ON */
/* MENU > AUDIO CLICK, CLICK LEVEL, COUNT-IN (1.1, Discussion #131; click.c, seq.c): two bits each in another byte no
 * engine uses, saved with the settings: bits 0-1 CLICK (OFF REC ON), 2-3 CLICK LEVEL (stored 0 MID, 1 LOW, 2 HIGH),
 * 4-5 COUNT-IN (OFF, 1 BAR, 2 BARS); 0 in older settings = OFF / MID / OFF, so nothing clicks or counts in that did
 * not; 3 (unknown) reads as 0 (settings_persist.c puts it back). Bit 6 (1.2): was MENU > SCALE LEDS ON (Discussion #127):
 * retired in 0.2.5, whatever it holds is ignored, never reused. Bit 7 (0.2.5): MENU > SCALE LEDS OFF (ui_input.c scale_leds); clear in every
 * older setting and a new unit = AUTO, so the scale shows by itself (an old ON or OFF alike) */
#define ui_rec_prefs (favorites.defaults[15][28])
#define PREF_REC 0xFF00u                       /* (menu_items.c MENU_FLAGS: a bit of ui_rec_prefs, << 8) */
#define PREF_SCALE_LEDS_OFF (0x80u << 8)
/* 1.2: three more two-valued MENU settings, bits of another byte no engine uses, saved with the settings; 0 in older
 * settings = today's behaviour (append-only, as ui_prefs): bit 0 DISPLAY > SCOPE MIX (Discussion #165, fx.c scope_mix),
 * bit 1 CONTROL > STEP PREVIEW ON (Discussion #169, ui_input.c step_preview), bit 2 CONTROL > CHORD ENTRY ADD (#155,
 * ui_input.c seq_entry). 1.5: bit 3 SYSTEM > HELP ON (Discussion #156; removed in DUELL 0.2.2: the bit is ignored, never reused). Bit 4: CPU METER OFF (DUELL 0.2.9).
 * Bit 5: the first-start GUIDE seen (DUELL 0.2.11, ui_guide.c; no MENU row, no editor id). Bit 6: MODE RECALL ON (0.2.11, multi.c project_load;
 * 0.2.14: MENU > CONTROL > MULTI LOAD SETS MODE). Bit 7 (0.2.14): the 0.2.14 defaults applied (PREF_DEFAULTS, settings_persist.c settings_defaults).
 * DUELL 0.2.14: bit 0 (SCOPE MIX) is retired with its MENU row (the scope always draws OUT, after MASTER): ignored, kept as stored, never reused */
#define ui_prefs2 (favorites.defaults[15][24])
#define PREF_X 0xFF0000u                       /* (menu_items.c MENU_FLAGS: a bit of ui_prefs2, << 16) */
#define PREF_PREVIEW (0x02u << 16)
#define PREF_CHORD_ADD (0x04u << 16)
#define PREF_MODE_RECALL (0x40u << 16)         /* DUELL 0.2.11: CONTROL > MODE RECALL ON (multi.c project_load): a multi load also sets the MODE saved in it; clear in every older setting = OFF (a load leaves the MODE as it is) */
#define PREF_CPU_OFF (0x10u << 16)             /* DUELL 0.2.9: DISPLAY > CPU METER OFF (ui_draw.c cpu bar under the battery); clear in every older setting = ON (bit 3 was HELP: retired) */
#define PREF_DEFAULTS (0x80u << 16)            /* DUELL 0.2.14: the one-time change to 0.2.14's defaults is done (settings_persist.c settings_defaults: KNOB ACCEL ON,
                                                * CLICK REC, USB SERIAL OFF where the old default was stored); clear in every older setting and on a new unit */
#define PREF_GUIDE_SEEN (0x20u << 16)          /* DUELL 0.2.11: the first-start GUIDE was left (ui_guide.c); clear on a new unit and in every older setting (never
                                                * written before 0.2.11): the guide shows once after the splash. Not a MENU_FLAGS row: MENU > SYSTEM > GUIDE only replays it */
#if SMK_SCREEN
#define GUIDE_N 10u                            /* the SMK-37 (owner 2026-11-20): SETUP 1 (device: DUELL 1.5.5, owner 2026-12-06), SETUP 2 (mode), SETUP 3 (chords, arp: DUELL 1.5.5), GUIDE 4 (the capsule) .. 10 (ui_guide.c) */
#else
#define GUIDE_N 6u                             /* .. its pages: SETUP 1/6 (device), SETUP 2/6 (mode), SETUP 3/6 (chords, arp: DUELL 1.5.5, owner 2026-12-06), GUIDE 4/6 to 6/6 (ui_guide.c; DUELL 1.3) */
#endif
/* DUELL 0.1: MENU > CONTROL > HOME OPENS, the page the HOME button opens from another page, power-on and leaving the menu (go_main):
 * 0 MORPH (the default, every older setting), 1 MODE, 2 MIXER; [15][2], a byte no engine uses, saved with the settings;
 * an unknown code reads as MORPH. HOME tapped on HOME's own pages goes round them from MORPH as ever (home_tap).
 * DUELL 0.2.14 (owner): the OVERVIEW page is gone from HOME's round, and with it HOME OPENS' value 3 (OVERVIEW): a stored 3 reads as
 * MORPH (the unknown-code rule), kept as stored until HOME OPENS is changed. MENU > DISPLAY > OVERVIEW is gone too, and the OVERVIEW screen's
 * code (ui.home, its scope / TRACKS / LEVELS views, HOME's four cards); its settings byte [15][26] is kept as stored, read by nothing */
#define ui_home_pg (favorites.defaults[15][2])
/* DUELL: the global SCALE, ROOT and OFF-SCALE KEYS (core.h): [15][3] bit 7 the format flag (0: an older blob or a new unit = CHROMATIC, SNAP: its
 * other bits, the former SCALE LINK and a global scale of 0.2.1 builds, are not read), bit 6 PLAY (0 SNAP), bits 0-3 the scale (0 = CHROMATIC);
 * [15][4] the global root 0..11 (0 = C) */
#define ui_scale_set (favorites.defaults[15][3])
#define ui_root_set (favorites.defaults[15][4])
enum { HP_MORPH, HP_MAC1, HP_MAC2, HP_PERF, HP_COUNT };   /* (owner 2026-11-15: MACROS 1/2 and 2/2 can be the start page too; stored as HP_MAC1_CODE, HP_MAC2_CODE) */   /* (owner 2026-11-15: HP_MODE gone with the MODE page; stored codes: 0 MORPH, HP_PERF_CODE PERFORM, anything else MORPH) */   /* (0.2.14: 3 was OVERVIEW, retired; 0.2.25 layout round: 2 was MIXER, which is GLO's first page now, not HOME's: both read as MORPH) */
/* DUELL 1.3 (owner 2026-11-13): HOME OPENS PERFORM, the menu's third value, stored as 4 (a stored 2 or 3, the retired MIXER and OVERVIEW, still reads as MORPH) */
#define HP_PERF_CODE 4u
#define HP_MAC1_CODE 5u                                /* (owner 2026-11-15; codes 1 .. 3 were MODE, MIXER, OVERVIEW: never reused, they read as MORPH) */
#define HP_MAC2_CODE 6u
static uint32_t home_pg(void) { return ui_home_pg == HP_PERF_CODE ? HP_PERF : ui_home_pg == HP_MAC1_CODE ? HP_MAC1 : ui_home_pg == HP_MAC2_CODE ? HP_MAC2 : HP_MORPH; }
/* DUELL 0.1: the very first start. project.c persist_boot raises it when the flash holds no valid settings (a new unit, stock firmware's
 * data or garbage in the sector, a flash erase) and main.c drops it again when an autosave was restored; ui_input.c first_boot_poll then
 * makes the start state: MODE LAYER and default multi M01 loaded (VIOLET is the theme of a settings record that is not valid:
 * panel.c settings_init). Valid settings (any DUELL, Felucca blob) never raise it, so the next start is an ordinary one */
static uint8_t first_boot_pending;
enum { RP_CLICK, RP_LEVEL, RP_COUNTIN };
static uint32_t rp_get(uint32_t f)                     /* a field as the MENU steps it: 0..2 */
{
    uint32_t v = (ui_rec_prefs >> (2u * f)) & 3u;
    v = v == 3u ? 0u : v;
    return f == RP_LEVEL ? (v == 0u ? 1u : v == 1u ? 0u : 2u) : v;   /* (LEVEL: LOW MID HIGH, MID stored as 0) */
}
static void rp_apply(void)                             /* the settings into click.c / seq.c (every frame: ui_input) */
{
    click_mode = (uint8_t)rp_get(RP_CLICK);
    click_lvl = (uint8_t)rp_get(RP_LEVEL);
    cin_bars = (uint8_t)rp_get(RP_COUNTIN);
}
static void rp_put(uint32_t f, uint32_t v)
{
    uint32_t st = f == RP_LEVEL ? (v == 1u ? 0u : v == 0u ? 1u : 2u) : v % 3u;
    ui_rec_prefs = (uint8_t)((ui_rec_prefs & ~(3u << (2u * f))) | st << (2u * f));
    rp_apply();
}
/* (favorites.default[15][29]: the retired MENU > STYLE byte, FLAT or LINE; DUELL 0.2.2: FLAT only, the byte was ignored; unused) */
/* DUELL 4b: the MORPH's settings (SPEC 3.4 AMOUNT, 3.4a TARGET), kept with the settings (not the patch, not a project) in
 * two bytes no engine uses: [15][12] bit 7 ALGORITHM on BOTH (1.3.x, owner 2026-11-18: saved, read at power-on;
 * ui_input.c morph_settings), bits 0-6 part 1's AMOUNT, [15][13] bits 0-6 part 2's
 * AMOUNT, bit 7 the selected part is PART 2 (1.3.x); an AMOUNT as 1 + its percent, 0 = the default (MORPH_AMOUNT_DEF, 15 % since 2026-10-11, 25 % before: every older setting, and the default
 * state writes nothing). An unknown code (> 101) reads as the default. The ends, seeds and faders are not kept
 * (ui_input.c morph_settings) */
#define ui_morph_set (&favorites.defaults[15][12])
/* DUELL 3.5: the MORPH SET page's SMART / ARP / PITCH (morph.c MC_WILD, MC_ARP, MC_PIT: bit 0 WILD = SMART off, bit 1 ARP ON,
 * bit 2 PITCH ON) in [15][8], a byte no engine uses: 0 = SMART, ARP OFF, PITCH OFF (the default: every older setting) */
#define ui_morph_cfg (favorites.defaults[15][8])
/* DUELL step 5: the output MODE (core.h DM_*, SPEC 5b.1) in a byte no engine uses, kept with the settings: 0 SPLIT (the
 * default: every older setting), 1 STEREO, 2 LAYER; an unknown code reads as SPLIT and is kept as saved until the mode is
 * changed (ui_input.c mode_settings) */
#define ui_mode_set (favorites.defaults[15][9])
/* the MODE page's KNOB 3..4 (core.h mix_xf, mix_split), two more bytes no engine uses, kept with the settings and in
 * each MULTI: [15][6] XFADE (0..100 %), [15][7] SPLIT (0 = OFF, else the note + 1). [15][5] was BALANCE's (int8): item 157, a SPARE byte,
 * neither read nor written (the settings record keeps its size and layout). 0 in every older setting = XFADE 0, SPLIT OFF (nothing changes);
 * an out-of-range byte reads as 0 / OFF and is kept as saved until the value is changed (ui_input.c mode_settings) */
#define ui_mix_xf (favorites.defaults[15][6])
#define ui_mix_split (favorites.defaults[15][7])
/* DUELL step 6: GLO > MIDI's parts' MIDI channels (seq.c midi_pch), kept with the settings in two more bytes no engine uses: [15][0] part 1,
 * [15][1] part 2; 0 (every older setting) = the default, channel 1 for part 1 and 2 for part 2, else the channel 1..16 (an unknown code
 * reads as the default and is kept as saved until changed: ui_input.c midi_ch_get). Not in the MULTIs (the device's, like the clock) */
#define ui_midi_p1 (favorites.defaults[15][0])
#define ui_midi_p2 (favorites.defaults[15][1])
/* DUELL 0.2.22: GLO > SIDECHAIN's MIDI setup (fx.c sc_midi, core.h SC_CH_DEF), the device's like the channels above: [15][14] part 1's channel, [15][15] its note, [15][16] part 2's channel, [15][17] its note
 * (bytes of the FX layer's old key map, retired in 0.2.2 and unused since; a value out of range reads as the default). 0 = the default (every older setting); a channel is stored 1 + 0..15, a note 1 + 0..127 (0 = ANY).
 * Not in a patch, a multi or the project: a load never touches them (ui_input.c sc_get / sc_put / sc_sync) */
#define ui_sc_set (&favorites.defaults[15][14])
static const char *const DM_NAME[DM_N] = {"DUEL", "STEREO", "LAYER"};
static void draw_gaps(uint32_t y, uint32_t h);        /* (ui_draw.c) */

static uint8_t sync_reload;                  /* engine / preset / project / user preset loaded: editor RELOAD push */

#define ACC T_THEME                /* values, curves */
#define VAL(c) val_col(c)        /* the knob just turned: accent (DUELL 1.5.5: one function, not the test at every card; the flash was full) */
#define RATIO(d, v) ((d)->max > (d)->min ? ((int32_t)(v) - (d)->min) * 1000 / ((d)->max - (d)->min) : -1)
/* layout: header 0..24, four cards 28..72 (57 px at x 3 + 59 c),
 * the panel 76..198 (a SURF area; the graphs live in it), footer 202..240; BG between them */
#define Y_HEAD 0
#define H_HEAD 24
#define Y_LABEL 28                    /* the cards */
#define Y_SEP_END 72
#define CARD_W 57
#define CARD_H 44
#define CARD_X(c) (3 + 59 * (int32_t)(c))
/* DUELL 1.1 GRID layout (PAGES_V1_filter.png, env-lfo, engine; grid_on, ui_draw.c): the picture on top (rows 28..105), the four cards as a 2 x 2 grid of big values under it (rows 108..213),
 * the footer's second row only below them. The old layout (the pages not redrawn yet) keeps the four small cards and the tall panel. */
static uint8_t grid_on;                       /* 1 template 1 (part pages), 2 MODULES / MIDI, 3 MODE, 4 MATRIX, 5 template 2 (ENGINE), 6 MIDI LEARN, 7 template 4 (MIXER), 8 unused (template 3, the list pages, is removed: they are template 9 area pages), 9 template 5 (SENDS), 10 template 7 (STEP: the big roll and four compact cards), 11 SEQUENCER HELP (item 118), 12 MODULES, 13 a module switched OFF, 14 template 8 (the CELL pages, item 156), 15 the ENGINE page of LOFI / NOISE: template 2's K1 row and template 8's cells (item 165), 16 template 9 (the AREA page: the knob-1 line, the big area rows 48 .. 149, one card row; ui_tokens.h UT_A_*, ui_draw.c area_rect; PERFORM through perf_pg, the QUICK SEQ layer, ARP 1/3 and 2/3, PARAMETER LOCKS, SEQUENCER, GLOBAL SCALE, CHORD, PATCHES, MULTIS, PATTERNS), 17 TOOLS (no cards, three rows drawn whole by ui_graph.c graph_tools in their own strips in screen rows) */
static uint8_t perf_pg;                       /* item 120: the PERFORM page is on screen (set by ui_draw_page): its map starts at row 74 and is 112 rows tall, the footer's two hint lines take the rows under it */
#define Y_GRAPH (grid_on == 16 ? UT_A_GR_Y : perf_pg ? 74 : grid_on == 6 ? 86 : grid_on == 5 || grid_on == 15 ? UT_T2_GR_Y : grid_on ? 27 : 76)   /* the panel (15: the engine list in the top cell's place, item 165; 16: the area page's big area, tested before perf_pg: PERFORM is an area page now) */
#define H_GRAPH (grid_on == 16 ? UT_A_GR_H : perf_pg ? 112 : grid_on == 7 ? UT_T4_MUTE_Y + UT_T4_MUTE_H - 27 : grid_on == 6 ? 112 : grid_on == 5 ? UT_T2_GR_H : grid_on == 15 ? UT_T8E_H : grid_on == 3 ? 120 : grid_on ? 76 : 122)
#define Y_FOOT 202
#define H_FOOT 38

static struct {
    uint8_t page;                /* index into PAGES */
    uint8_t fam_last[FAM_COUNT]; /* last page used per family */
    uint8_t bank;                /* SEQ: 16-step bank (follows the cursor) */
    uint8_t cursor;              /* SEQ: step being edited (STEP page KNOB 1 moves it) */
    uint8_t entry_open;          /* SEQ: keys held since the first press of this entry */
    uint8_t hot_col, hot_t;      /* column whose knob was just turned (drawn white) */
    uint8_t menu;                /* 0 off, 1 a section's rows, 2 about + credits, 3 info (1.2), 4 MIDI LEARN (DUELL 1.3), 5 BENCH, 6 the list of sections (DUELL 1.3: HOME held opens it) */
    uint8_t guide;               /* DUELL 0.2.11: the GUIDE's page shown (1..GUIDE_N), over everything but UPDATE MODE; 0 = none (ui_guide.c) */
    uint8_t guide_menu;          /* .. opened from MENU > SYSTEM > GUIDE (the bit untouched, back to the menu at its end) */
    uint8_t menu_sel;            /* MENU: the row (menu_items.c MI_*; its tab MI_TAB), kept while the device runs */
    uint8_t menu_row[8];         /* MENU: the row last picked in each section, from its first (opening the section comes back to it) */
    uint16_t menu_scroll;        /* continuous ABOUT + CREDITS position, pixels */
    uint32_t menu_sig, home_t0;  /* HOME press time (btn_hold) */
    uint8_t force;               /* full redraw pending */
    uint8_t msg_t;               /* transient message frames */
    uint8_t bpm_t;               /* frames after GLO + F4 TAP set the tempo (ui_input.c; the header shows no tempo any more) */
    uint8_t act;                 /* action pages: the column whose action OCT+ does, + 1; 0 = none (act_col) */
    uint32_t rec_t0;             /* REC press time: a tap arms (btn_hold, no hold: held, REC opens its layer) */
    uint32_t save_t0;           /* SAVE press time (btn_hold: held = UNDO) */
    uint32_t fx_t0;             /* FX press time (btn_hold: held 0.7 s = PERFORM on / off, ui_perform.c perf_input) */
    uint8_t perf;               /* DUELL 0.2.5: PERFORM is on (its page shown over ui.page: cur_page) */
    uint32_t perf_seen;         /* .. the PERFORM keys seen held last pass (a new press: its message) */
    uint8_t perf_rolls[2];      /* .. ROLL A / B presses done (perf_roll_n's count) */
    uint8_t confirm;             /* the OCT- / OCT+ dialog: CF_*, 0 = none */
    uint8_t confirm_trk;         /* the track it clears, the slot it overwrites */
    uint8_t svs;                 /* SAVE held (CF_SAVE_OVER): the slot the sound is written to (K1 picks it in the dialog) */
    uint8_t ppick;               /* SAVE > PATTERNS: the pattern picked (pat_count list index) */
    uint16_t ev_row;             /* SEQ > PARAMETER LOCKS (ui_events.c ev_*): the row selected (0 PLAY / CLEAR, 1 QUANTIZE, the
                                  * last + ADD; 1.2: up to EV_ROWS, past 255) */
    uint8_t ev_step, ev_id;      /* .. + ADD: the step and the parameter (or EV_CHANCE, EV_RATCH, EV_NUDGE, EV_VEL) it
                                  * adds on */
    uint16_t ev_keep;            /* .. the CHANCE / RATCH / NUDGE row being edited (its EVC code, 0 none): listed at its default */
    uint8_t ev_vel;              /* .. 1.5: the VEL rows shown (+ ADD VEL's SHOW / HIDE; off when the page is entered) */
    uint8_t uboot;               /* main.c: seconds left before UPDATE MODE (OCT- + OCT+ held), 0 = none */
    uint32_t ly_t0;              /* the layer button's press time | 1, LY_* bits (ui_layer.c layer_gesture) */
    uint8_t ly;                  /* the layer whose button is down (LAYER_*), 0 = none */
    uint8_t layer;               /* the layer whose map is shown (LAYER_*), 0 = none */
    uint8_t lock;                /* #83: the layer locked open by a double tap (LAYER_*), 0 = none (ui_layer.c) */
    uint16_t pg_down;            /* page buttons down (panel ids) that act when let go */
    uint32_t layer_sig;          /* drawn-state cache of the map */
    char msg[48];
    char msg2[48];               /* a second message, shown when the first is over */
    uint32_t enc_t[NE];
    /* drawn-state cache */
    char col[4][64];
    uint32_t graph_sig, head_sig, foot_sig, frame;
    /* rolling digits (ui_draw.c roll_*): the four card values and the header BPM */
    struct {
        char from[7];            /* the value rolling out; "" = idle */
        uint8_t t0;              /* (ui.frame) of the value's last change */
        int8_t dir;              /* +1: it went up (the old digit leaves upward), -1: down */
        uint8_t sig;             /* a card: what its value is of (label, unit, track, engine, palette) */
    } roll[5];
    struct {                     /* DUELL 4b, the twist gestures (ui_input.c morph_gesture): 0 MORPH ROLL, 1 UNDO, 2 GLO MUTE 1, 3 GLO MUTE 2 */
        int8_t acc[4];           /* detents turned in this gesture, signed (a reversal starts anew) */
        uint8_t fired[4];        /* the gesture fired: its further detents do nothing until the knob rests */
        uint32_t t[4];           /* fm1_ms of its last detent */
    } mg;
    uint8_t tap_n;               /* TEMPO's TAP (ui_input.c tempo_tap): the taps counted (at most 4), their fm1_ms times (a rest of 2 s starts anew) */
    uint32_t tap_t[4];
    uint8_t mset_seen[3], mset_ok, mset_dirty;   /* 4b: the MORPH settings bytes as last synced (morph_settings) */
    uint32_t mset_t;             /* .. fm1_ms of the last change not saved yet */
    uint8_t mix_seen[2], mix_ok; /* .. and the two of KNOB 2..3 (XFADE, SPLIT; item 158: left-aligned) */
    uint8_t play_go; uint32_t play_t0, play_last;  /* PLAY STOP: its press time | 1 while down and not fired; the last press (double press: ui_input.c play_hold) */
    uint8_t mode_seen, mode_ok;  /* DUELL step 5: the MODE's settings byte as last synced (mode_settings; its save: mset_*) */
    struct {                     /* MIDI LEARN (midi_learn.c; here, not loose globals: the audio ISR's data keeps its
                                  * layout and its cost, tests/target_budget.py) */
        uint8_t on;              /* MIDI LEARN is on */
        uint8_t pick, trk, id;   /* a parameter picked (1): its track and P_* id */
        volatile uint8_t io[2];  /* midi_control.c ml_arm, ml_heard */
    } ml;
} ui;
static __attribute__((noinline)) uint16_t val_col(uint32_t c) { return c == ui.hot_col && ui.hot_t ? T_ACCENT : T_THEME; }   /* VAL: a card's value colour */

enum { CF_NONE, CF_CLEAR_SEQ, CF_CLEAR_TRK, CF_OVR_PROJ, CF_OVR_USER, CF_LOAD_PAT,
       CF_INIT_SOUND, CF_CLEAR_MOTION, CF_RESTORE_ALL, CF_OVR_PSLOT,
       CF_SAVE_OVER, CF_ERASE_ALL, CF_HOLD_PSLOT, CF_HOLD_MULTI, CF_ML_CLEAR };   /* (CF_ML_CLEAR, owner 2026-11-15: SETTINGS > MIDI > MIDI LEARN's CLEAR ALL asks, as TOOLS' RESTORE ALL) */   /* ui.confirm: TOOLS' clears; SAVE over a used slot (CF_OVR_PROJ: a MULTI); a
                          * pattern over the user's steps; SAVE > TOOLS' RESTORE ALL (CF_RESTORE_ALL); PATTERNS: SAVE over a used
                          * one; CF_ERASE_ALL: MENU > SYSTEM > ERASE DATA (opened in the menu, drawn over it; erase_data.c); SAVE held: the sound over a patch slot (CF_SAVE_OVER, confirm_trk the part, 2 both; ui.svs the slot, K1 picks it);
                          * (PATCHES' RESTORE, the pattern slot's ERASE and MULTI's ERASE are removed, with their dialogs);
                          * SAVE held on PATTERNS / MULTIS: the slot picked over itself under its own name (CF_HOLD_PSLOT / CF_HOLD_MULTI) */

/* MENU > DISPLAY > SCREEN OFF (1.1.5): after a while with no input on the panel the screen goes dark (the backlight
 * stays on: lcd.c lcd_power)
 * (a picture held for hours can stay faintly on the panel); the sound, the sequencer, MIDI and USB go on, the LEDs
 * stay as they are. NEVER (the default since 1.1.5.1), 5, 15, 30, 60 minutes, kept in a byte no engine uses, saved
 * with the settings (SCR_CODE). 1.1.5 stored value ^ 3, 0 (its default and every older setting) being 30 MIN; 1.1.5.1
 * reads that 0 as NEVER (the new default: the panel went dark for good on 1.1.5, see lcd.c lcd_power) and keeps the
 * other codes, 30 MIN now 4. Unknown codes read as NEVER.
 * Input is the panel's only: a button or key held or pressed, a knob turned (not MIDI, the editor or MASTER, an
 * analogue pot). The press, key or turn that wakes it is swallowed: no note (seq.c kb_asleep), no button, no
 * value, until everything is let go and the knobs rest for SCR_EAT_MS. A dialog, the count-in and the UPDATE MODE
 * countdown keep it on (and wake it); the crash screen, UPDATE and UBOOT wake it at once (lcd_wake_now).
 * Off: lcd_power(0) (DISPOFF, SLPIN) and nothing is drawn. Waking, a frame at a time (never a wait in
 * the loop): 120 ms after the SLPIN, SLPOUT (lcd_power(1)); 120 ms after that one frame redraws everything
 * (ui.force), then DISPON (lcd_power(2)) */
#define ui_scr (favorites.defaults[15][27])
/* MENU > ANIM IDLE (1.2, Discussion #135; menu_items.c, ui_input.c idle_leds): bit 0, the LEDs' idle animation, in a
 * byte no engine uses, kept with the settings; 0 in every older setting = off. The other bits: 0 (room for a delay) */
#define ui_idle (favorites.defaults[15][10])
/* DUELL 0.2.14 GLO > MODULES (core.h MODS_*): bits 1..4 of the same byte, ARP SEQ SENDS PART FX, a SET bit = that module OFF. Every older
 * record has them clear (settings_persist.c settings_defaults clears bits 1..7 of an older record once: nothing wrote them before), so a
 * new unit, ERASE DATA and any older setting read all four ON. A device setting: no patch, multi or project holds it. Bits 5..7 stay free.
 * mods_apply copies them to the audio side every frame (ui_input; an import or an editor restore takes effect there too); a change made
 * on the page is saved ~2 s later (morph_settings' timer, ui.mset_dirty) */
#define MODS_SHIFT 1u
/* DUELL 0.2.14 MENU > CONTROL > PERF LEAVE (FADE / KEEP): bit 5 of the same byte, set = KEEP. FADE (the default, a clear bit: a new unit, ERASE DATA and every
 * older record, settings_defaults clears bits 1..7 once): leaving PERFORM, and a sound / multi load, glide PERFORM's live SPACE and KILL back to neutral
 * (ui_perform.c perf_fade_*); KEEP: they stay as they are. A device setting, never in a patch or multi */
#define PERF_KEEP_BIT 0x20u
/* DUELL 1.1 MENU > DISPLAY > NOTES LEFT (ON / OFF): bit 0 of the settings record's byte [15][23] (an unused byte, see settings_persist.c), set = OFF; a clear bit (a new unit,
 * ERASE DATA, every older record) = ON, the default. ui_draw.c draws the notes left of each part in the header's left corner while it is ON. A device setting, never in a patch or multi */
#define ui_notes_off (favorites.defaults[15][23])
#define NOTES_OFF_BIT 0x01u
static uint32_t notes_show_on(void) { return (ui_notes_off & NOTES_OFF_BIT) == 0u; }
#if DUELL_VELO
#define KEYVEL_ON_BIT 0x40u         /* DUELL (job D): MENU > CONTROL > KEY VELOCITY ON (sense.c sense_enable); bit 6 of the same byte, set = ON: a clear bit (a new unit, ERASE DATA, every older record) = OFF, the default (0.2.31, owner 2026-10-21; before: the bit meant OFF, default ON) */
/* DUELL 1.0 (owner, 2026-10-21): MENU > CONTROL > AFTERTOUCH ON / OFF, on its own line (sense.c sense_at_enable): bit 7 of the same byte, set = OFF; a clear bit (a new unit, ERASE DATA,
 * every older record) = ON, the default (0.2.32, owner 2026-10-22; KEY VELOCITY stays OFF by default). Aftertouch is the matrix source AT; with the line OFF the keys send no channel pressure, KEY VELOCITY is unaffected */
#define AFTERT_OFF_BIT 0x80u
static uint32_t keyvel_on(void) { return (ui_idle & KEYVEL_ON_BIT) != 0u; }
static uint32_t aftert_on(void) { return (ui_idle & AFTERT_OFF_BIT) == 0u; }
/* DUELL 1.1 (owner): the two lines are OFF plus 5 ON types, SOFTER SOFT NORMAL HARD HARDER (sense_cal.h SC_TYPE_EXP_Q8). The ON / OFF stays in the two bits above, unchanged, so an
 * older record reads as before: OFF stays OFF, ON becomes NORMAL (today's curve exactly). The type is in the byte [15][22] (unused until now; 0 = NORMAL, the default): bits 0..2 the
 * KEY VELOCITY type + 1, bits 3..5 the AFTERTOUCH type + 1 (stored 0 = NORMAL, 1..5 = SOFTER .. HARDER; anything above 5 reads as NORMAL: settings_persist.c clears it). A device
 * setting, never in a patch or multi. The menu value is 0 = OFF, 1..5 = SOFTER .. HARDER */
#define ui_sense_type (favorites.defaults[15][22])
static uint32_t keyvel_type(void) { uint32_t t = ui_sense_type & 7u; return t && t <= SC_TYPE_N ? t - 1u : SC_TYPE_NORMAL; }
static uint32_t aftert_type(void) { uint32_t t = (ui_sense_type >> 3) & 7u; return t && t <= SC_TYPE_N ? t - 1u : SC_TYPE_NORMAL; }
#endif
static uint32_t perf_keep(void) { return (ui_idle & PERF_KEEP_BIT) != 0u; }
#if SMK_SCREEN
/* DUELL 1.5.5 (owner 2026-12-06) the SMK-37's MENU > PLAYING > PAD WAIT and PAD STRENGTH (smk_input.h smk__pad): the settings record's byte [15][5]
 * (the retired BALANCE's spare, settings_persist.c). Bit 7 set = these settings; an older record's byte (bit 7 clear) reads as the defaults.
 * Bits 0..3 PAD WAIT 0..11 = 5..60 ms, bits 4..6 PAD STRENGTH 0..5 = OFF, 5..25 %; the defaults (5 ms, OFF) are the minimums. A device setting */
#define ui_pad_set (favorites.defaults[15][5])
static uint32_t pad_wait_get(void) { return (ui_pad_set & 0x80u) && (ui_pad_set & 15u) < 12u ? ui_pad_set & 15u : 0u; }
static uint32_t pad_str_get(void) { return (ui_pad_set & 0x80u) && ((ui_pad_set >> 4) & 7u) < 6u ? (ui_pad_set >> 4) & 7u : 0u; }
static void pad_set_put(uint32_t w, uint32_t s) { ui_pad_set = (uint8_t)(0x80u | (w < 12u ? w : 0u) | (s < 6u ? s : 0u) << 4); }
#endif
/* DUELL 1.3 MACROS' device settings (MENU > CONTROL, menu_items.c; the editor's MENU settings): the row favorites.default[13], the favourites row of engine 13 (SLICE, retired in
 * 0.2.9: no sound, no favourite since; favorites.c never hands it out for a shown engine). [0] the tag MAC_TAG: without it (a new unit, ERASE DATA, every older record, whatever
 * SLICE's old stars left there) every pick reads its default; [1..4] PERFORM KNOB 1..4 (MAC_MORPH .. MAC_KILL, MAC_DEPTH), [5..8] QUICK MACRO KNOB 1..4 (MAC_MORPH .. MAC_KILL),
 * [9] the MIDI PRESET (midi_control.c MPRE_*). A value out of range reads its default. Defaults: PERFORM as it always was, K1 MORPH, K2 SPACE, K3 KILL, K4 DEPTH; QUICK MACRO
 * TIMBRE, FILTER, CHARACTER, MOTION (owner 2026-11-12); MIDI PRESET STANDARD. A device setting: no patch, multi or project holds it.
 * NOT BUILT in this round: the MENU rows that would edit each macro's targets (macro.c's const tables are the device's one set) */
#define ui_mac_set (favorites.defaults[13])
#define MAC_TAG 0xD4u                                   /* (0xD4 since 2026-11-13: PERFORM K1 is DEPTH; a record of the 0xD3 layout reads the defaults) */
static const uint8_t MAC_PICK_DEF[8] = {MAC_DEPTH, MAC_MORPH, MAC_SPACE, MAC_KILL, MAC_TIMBRE, MAC_FILTER, MAC_CHARACTER, MAC_MOTION};   /* owner 2026-11-13: PERFORM K1 is DEPTH, fixed (the depth of the 16 buttons under it); K2 K3 K4 the three picks */
static uint32_t mac_pick(uint32_t k)                     /* k 0..3: PERFORM KNOB k + 1; 4..7: QUICK MACRO KNOB k - 3 */
{
    uint32_t v = ui_mac_set[0] == MAC_TAG ? ui_mac_set[1u + (k & 7u)] : MAC_PICK_DEF[k & 7u];
    if ((k & 7u) == 0u)
        return MAC_DEPTH;                                /* (PERFORM K1: DEPTH, never a pick) */
    return v <= (uint32_t)MAC_KILL ? v : MAC_PICK_DEF[k & 7u];
}
static void mac_tag(void)                                 /* (the first change: the row gets the defaults and its tag) */
{
    uint32_t k;
    if (ui_mac_set[0] == MAC_TAG)
        return;
    for (k = 0; k < 8u; k++)
        ui_mac_set[1u + k] = MAC_PICK_DEF[k];
    ui_mac_set[9] = MPRE_STANDARD;
    ui_mac_set[0] = MAC_TAG;
}
static void mac_pick_put(uint32_t k, uint32_t v)
{
    mac_tag();
    ui_mac_set[1u + (k & 7u)] = (uint8_t)v;
}
static uint32_t mac_preset_get(void) { return ui_mac_set[0] == MAC_TAG && ui_mac_set[9] < MPRE_N ? ui_mac_set[9] : MPRE_STANDARD; }
static void mac_preset_put(uint32_t v)
{
    mac_tag();
    ui_mac_set[9] = (uint8_t)(v < MPRE_N ? v : MPRE_STANDARD);
}
#if SMK_SCREEN
/* SMK-37 device settings (owner 2026-11-18), in the same row's free bytes [10..27] (favorites.defaults[13]: SLICE's retired favourites row, the MACROS' settings use [0..9]): [10] the tag SMK_SET_TAG
 * (without it, a new unit, ERASE DATA, every older record: the defaults), [11] VOLUME + 1 (0 = 100 %), [12..27] PERFORM's eight knobs, two bytes each (smk_pf_*). A device setting: no patch,
 * multi or project holds it. Written with the other settings once it has rested (ui.mset_dirty) */
#define smk_set (&favorites.defaults[13][10])
#define SMK_SET_TAG 0xE7u
enum { SPK_NONE, SPK_TRACK, SPK_GLOBAL, SPK_MACRO };   /* a PERFORM knob's kind (byte 0 bits 0..1; bit 2 the part; byte 1 the parameter id, the global id or the macro) */
static const uint8_t SMK_PF_DEF[8][2] = {             /* (owner 2026-11-18) K1 SPACE, K2 ENV MACRO 1, K3 MULTI CUTOFF 1, K4 MULTI RES 1, K5 KILL, K6 ENV MACRO 2, K7 MULTI CUTOFF 2, K8 MULTI RES 2 */
    {SPK_MACRO, MAC_SPACE}, {SPK_MACRO, MAC_ENVELOPE}, {SPK_TRACK, P_FREEA}, {SPK_TRACK, P_FREEB},
    {SPK_MACRO, MAC_KILL}, {SPK_MACRO | 4u, MAC_ENVELOPE}, {SPK_TRACK | 4u, P_FREEA}, {SPK_TRACK | 4u, P_FREEB}};
static void smk_set_tag(void)
{
    uint32_t k;
    if (smk_set[0] == SMK_SET_TAG)
        return;
    smk_set[1] = 0;
    for (k = 0; k < 8u; k++) {
        smk_set[2u + 2u * k] = SMK_PF_DEF[k][0];
        smk_set[3u + 2u * k] = SMK_PF_DEF[k][1];
    }
    smk_set[0] = SMK_SET_TAG;
}
static void smk_set_dirty(void)
{
    ui.mset_dirty = 1;
    ui.mset_t = fm1_ms;
}
static uint32_t smk_volume(void)                      /* 0 .. 100 % */
{
    uint32_t v = smk_set[0] == SMK_SET_TAG ? smk_set[1] : 0u;
    return v && v <= 101u ? v - 1u : 100u;
}
static void smk_volume_put(uint32_t v)
{
    smk_set_tag();
    smk_set[1] = (uint8_t)((v > 100u ? 100u : v) + 1u);
    smk_set_dirty();
}
/* PERFORM knob k (0..7): its kind, part and id; an entry out of range reads as its default */
static uint32_t smk_pf_get(uint32_t k, uint32_t *part, uint32_t *id)
{
    uint32_t a = SMK_PF_DEF[k & 7u][0], b = SMK_PF_DEF[k & 7u][1];
    if (smk_set[0] == SMK_SET_TAG) {
        a = smk_set[2u + 2u * (k & 7u)];
        b = smk_set[3u + 2u * (k & 7u)];
        if (((a & 3u) == SPK_TRACK && b >= EXT_P_LEN) || ((a & 3u) == SPK_MACRO && b > MAC_KILL) || a > 7u) {
            a = SMK_PF_DEF[k & 7u][0];
            b = SMK_PF_DEF[k & 7u][1];
        }
    }
    *part = (a >> 2) & 1u;
    *id = b;
    return a & 3u;
}
static void smk_pf_put(uint32_t k, uint32_t kind, uint32_t part, uint32_t id)
{
    smk_set_tag();
    smk_set[2u + 2u * (k & 7u)] = (uint8_t)((kind & 3u) | (part & 1u) << 2);
    smk_set[3u + 2u * (k & 7u)] = (uint8_t)id;
    smk_set_dirty();
}
#endif
/* every pass (ui_input): the MIDI PRESET to the MIDI side (an import or an editor restore takes effect here too), the macros' sets to the audio side (macro.c) */
static void mac_settings(void)
{
    midi_preset = (uint8_t)mac_preset_get();
    mac_poll();
    morph_route_poll();                                 /* (1.3: the MORPH routes' blend in the main loop, morph.c) */
}
static uint32_t mods_get(void) { return ((uint32_t)ui_idle >> MODS_SHIFT) & MODS_ALL; }
/* DUELL 1.1 (owner, ARP_SEQ_RUN_SWITCH_V1.md): the ARP and SEQ cards have OFF, FOLLOWS PATCH (the default) and KEEPS RUNNING. OFF is the MODULES bit above; KEEPS RUNNING is a bit of its own in the byte
 * [15][23] (bit 1 ARP, bit 2 SEQ; bit 0 is NOTES LEFT): set = KEEPS RUNNING while the module is not OFF. The document proposed the bits 6 and 7 of [15][10], but they are KEY VELOCITY and AFTERTOUCH
 * (below, DUELL_VELO builds). A clear bit (a new unit, ERASE DATA, every older record) = FOLLOWS PATCH. A device setting: no patch, multi or project holds it */
#define ui_runkeep (favorites.defaults[15][23])
#define RUNKEEP_SHIFT 1u
static uint32_t mods_keep_get(void) { return ((uint32_t)ui_runkeep >> RUNKEEP_SHIFT) & 3u; }
/* DUELL 1.5.5 (owner 2026-12-06): MENU > MODULES > CHORDS (ON / OFF; core.h chords_off): bit 3 of the same byte [15][23], set = OFF; a clear bit (every older record) = ON. The first-start
 * guide sets it (ui_guide.c: SETUP 3, OFF recommended for the SMK-37 and every MIDI device); the SMK-37's new unit starts OFF (settings_persist.c settings_defaults). A device setting */
#define CHORDS_OFF_BIT 0x08u
static uint32_t chords_on_get(void) { return (ui_runkeep & CHORDS_OFF_BIT) == 0u; }
static void mods_apply(void)
{
    chords_off = (uint8_t)!chords_on_get();
    mods_off = (uint8_t)mods_get();
    mods_keep = (uint8_t)(mods_keep_get() & ~(mods_get() & 3u));   /* (OFF wins: a module that is OFF keeps nothing) */
}
/* the card k's value (0 ARP, 1 SEQ): 0 OFF, 1 FOLLOWS PATCH, 2 KEEPS RUNNING */
static uint32_t mods_run_get(uint32_t k)
{
    if ((mods_get() >> k) & 1u)
        return 0;
    return (mods_keep_get() >> k) & 1u ? 2u : 1u;
}
static void mods_put(uint32_t bit, uint32_t off)       /* bit: MODS_*; off 1 / 0 */
{
    uint32_t m = off ? mods_get() | bit : mods_get() & ~bit;
    if (m == mods_get())
        return;
    ui_idle = (uint8_t)((ui_idle & ~(MODS_ALL << MODS_SHIFT)) | m << MODS_SHIFT);
    mods_apply();
    ui.mset_dirty = 1;
    ui.mset_t = fm1_ms;
    ui.force = 1;
}
static void mods_run_put(uint32_t k, uint32_t v)       /* k 0 ARP, 1 SEQ; v as mods_run_get */
{
    uint8_t kb = (uint8_t)(1u << (RUNKEEP_SHIFT + k)), nb = (uint8_t)(v == 2u ? ui_runkeep | kb : ui_runkeep & ~kb);
    if (nb != ui_runkeep) {
        ui_runkeep = nb;
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    }
    mods_put(1u << k, v == 0u);
    mods_apply();
    ui.force = 1;
}
static void chords_put(uint32_t on)
{
    uint8_t nb = (uint8_t)(on ? ui_runkeep & ~CHORDS_OFF_BIT : ui_runkeep | CHORDS_OFF_BIT);
    if (nb == ui_runkeep)
        return;
    ui_runkeep = nb;
    mods_apply();
    ui.mset_dirty = 1;
    ui.mset_t = fm1_ms;
    ui.force = 1;
}
static void ui_message(const char *s);
/* a part's chord set to a chord (a CHORD page's knob on the unit or the SMK-37, or the editor) while CHORDS is OFF: CHORDS goes back ON, so the chord plays at once (owner 2026-12-06) */
static void chords_wake(uint32_t id, int32_t v)
{
    if (id == P_CHRD && v && !chords_on_get()) {
        chords_put(1);
        ui_message("MODULES: CHORDS ON");
    }
}
/* the page's cards, K1..K4 = bits 0..3 (MODS_ARP SEQ SENDS PFX): names, icons. A module OFF hides its cards (ui_draw.c card_hidden_vp); MODS_FULL
 * is the header's line for the PLAY button, which still runs the clock */
static const char *const MODS_NAME[4] = {"ARP", "SEQ", "SENDS", "PART FX"};
static const char *const MODS_FULL[4] = {"MODULES: ARP OFF", "MODULES: SEQ OFF", "MODULES: SENDS OFF", "MODULES: PART FX OFF"};
static uint32_t mods_idx(uint32_t bit) { return bit == MODS_ARP ? 0u : bit == MODS_SEQ ? 1u : bit == MODS_SENDS ? 2u : 3u; }
/* the module a parameter belongs to (MODS_*; 0: none): glob a song.g id, else a part's. SENDS: the three sends and the CHORUS, DELAY 1/2,
 * 2/2 and REVERB pages' globals; PART FX: DIST, INSERT, EQ, DUCK (its MIDI channel and note are the device's: GLO > SIDECHAIN); ARP: the arp's nine; SEQ: the
 * steps' DIV and SWING (they only time the playback; LEN and GATE also serve the editing and STEP PREVIEW) */
static uint32_t mods_of(uint32_t glob, uint32_t id)
{
    if (glob) {
        switch (id) {
        case G_CRATE: case G_CDEPTH: case G_DTIME: case G_DFDBK: case G_DCOLOR: case G_DMIX: case G_PINGSPREAD:
        case G_DMRATE: case G_DMDEP: case G_DMODE: case G_RTYPE: case G_RSIZE: case G_RDAMP: case G_RLOCUT: case G_SHPITCH: case G_SHMOD: case G_CHS:
            return MODS_SENDS;
        default:
            return 0;
        }
    }
    switch (id) {
    case P_CHOR: case P_DLY: case P_REV:
        return MODS_SENDS;
    case P_DIST: case P_ITYPE: case P_IA: case P_IB: case P_IC: case P_IMIX:
    case P_EQLF: case P_EQLG: case P_EQMF: case P_EQMQ: case P_EQMG: case P_EQHF: case P_EQHG:
    case P_DKSRC: case P_DKRATE: case P_DKTHR: case P_DKDEP: case P_DKATK: case P_DKRLS: case P_DKCRV:
        return MODS_PFX;
    case P_AMODE: case P_ARATE: case P_AOCT: case P_AGATE: case P_ASWING: case P_APROB: case P_AHOLD: case P_AORDER: case P_ATGT:
        return MODS_ARP;
    case P_SDIV: case P_SSWING:
        return MODS_SEQ;
    default:
        return 0;
    }
}
/* the module that hides a card now (MODS_*; 0: a live card): t the part (0: id is a song.g id). The arp's cards: every one with ARP OFF, or
 * with SEQ OFF on a part whose MODE is SEQUENCER (its arp plays the steps); HOLD only while it holds ARP (no chord to keep: no latch; OFF
 * and ALL act as ever) */
static uint32_t mods_fade(const track_t *t, uint32_t id)
{
    uint32_t b = mods_of(!t, id);
    if (b == MODS_ARP) {
        if (id == P_AHOLD && t->p[P_AHOLD] != 1)
            return 0;
        if (mods_off & MODS_ARP)
            return MODS_ARP;
        return (mods_off & MODS_SEQ) && t->p[P_AMODE] == AM_SEQ_ID ? MODS_SEQ : 0u;
    }
    return mods_off & b;
}
/* .. of a card's value pointer (a part's p[] or song.g[]): the module that hides it, or 0 */
static uint32_t mods_fade_vp(const int16_t *vp)
{
    uint32_t k;
    if (!vp)
        return 0;
    if (vp >= song.g && vp < song.g + G_COUNT)
        return mods_fade(0, (uint32_t)(vp - song.g));
    for (k = 0; k < NLIVE; k++)
        if (vp >= trk[k].p && vp < trk[k].p + P_COUNT)
            return mods_fade(&trk[k], (uint32_t)(vp - trk[k].p));
    return 0;
}
/* DUELL 1.1 item 125: the module (MODS_*) whose switch in GLO > MODULES is OFF and whose function page pg is: such a page shows only a notice (ui_graph.c graph_off) and every knob of it jumps to MODULES
 * (ui_input.c off_knob); 0 for every other page and while the module is on. ARP: the ARP pages; SEQ: STEP, PARAMETER LOCKS, PATTERNS (SEQUENCER HELP stays); SENDS: CHORUS, DELAY 1/2, 2/2, REVERB, SHIMMER,
 * the part's SEND FX; PART FX: the part's FX, INSERT, EQ, DUCK pages (the quick layers ARP and SEQ: off_layer, ui_draw.c) */
static uint32_t off_module(const page_t *pg)
{
    uint32_t b = 0;
    if (pg->scope == SC_PERF)
        return 0;
    if (pg->scope == SC_FXSUM)
        b = MODS_SENDS;
    else if (pg->fam == FAM_GLO && pg->scope == SC_GLOBAL)
        b = mods_of(1, pg->id[0]) == MODS_SENDS ? MODS_SENDS : 0u;
    else if (pg->fam == FAM_FX && pg->scope == SC_TRACK)
        b = MODS_PFX;
    else if (pg->fam == FAM_ARP)
        b = MODS_ARP;
    else if (pg->fam == FAM_SEQ && pg->graph != GR_SEQHELP)
        b = MODS_SEQ;
    else if (pg->graph == GR_PATS)
        b = MODS_SEQ;
    return mods_off & b;
}
#define SCR_DEF 0u                                     /* NEVER (1.1.5.1; 1.1.5: 30 MIN) */
static const uint8_t SCR_CODE[5] = {0, 2, 1, 4, 7};    /* the stored byte of NEVER 5 15 30 60 MIN (1.1.5: 3 2 1 0 7) */
static const uint8_t SCR_DEC[8] = {0, 2, 1, 0, 3, 0, 0, 4};   /* .. and back (3: 1.1.5's NEVER; 5, 6 unknown) */
#define SCR_EAT_MS 300u
static const uint8_t SCR_MIN[5] = {0, 5, 15, 30, 60};  /* NEVER, minutes */
enum { SCR_ON, SCR_OFF, SCR_WAKE, SCR_SLPOUT, SCR_SHOW };
static struct {
    uint8_t st;                  /* SCR_*: SCR_WAKE asked, SCR_SLPOUT sent, SCR_SHOW the frame that redraws */
    uint8_t eat;                 /* the wake gesture: panel input swallowed (ui_input) */
    uint32_t idle;               /* fm1_ms of the last panel input (or blocker) */
    uint32_t t;                  /* fm1_ms of the last panel command (SLPIN, SLPOUT) */
    uint32_t eat_t;              /* fm1_ms of the last swallowed knob detent */
} scrn;
static uint32_t scr_get(void)                          /* the MENU's value: 0 NEVER .. 4 60 MIN */
{
    return ui_scr < NELEM(SCR_DEC) ? SCR_DEC[ui_scr] : SCR_DEF;
}
static void scr_put(uint32_t v)                        /* (the time counts from the change: the editor's too) */
{
    ui_scr = SCR_CODE[v < NELEM(SCR_MIN) ? v : SCR_DEF];
    scrn.idle = fm1_ms;
}
static void scr_wake(void)
{
    if (scrn.st == SCR_OFF)
        scrn.st = SCR_WAKE;
    scrn.eat = 1;
}
static void scr_wake_now(void)                         /* main.c: the crash screen, UPDATE, UBOOT */
{
    if (scrn.st != SCR_ON)
        lcd_wake_now();
    scrn.st = SCR_ON;
    scrn.idle = fm1_ms;
}
/* ui_input, every pass: 1 = the pass is swallowed (the screen dark or waking, or the wake gesture going on) */
static int scr_input(uint32_t pressed, uint32_t notes)
{
    uint32_t held = fm1_in.buttons | fm1_in.notes, k;
    int32_t moved = 0;
    if (pressed | notes | held | panel_moved)
        scrn.idle = fm1_ms;
    panel_moved = 0;
    if (scrn.st == SCR_ON && !scrn.eat)
        return 0;
    for (k = 0; k < NE; k++)                           /* (every knob's turns go) */
        moved |= panel_enc(k);
    panel_moved = 0;
    if (moved)
        scrn.eat_t = scrn.idle = fm1_ms;
    if (pressed | notes | held | (uint32_t)moved)
        scr_wake();
    if (scrn.st != SCR_ON || held || (int32_t)(fm1_ms - scrn.eat_t) < (int32_t)SCR_EAT_MS)
        return 1;
    scrn.eat = 0;                                       /* all let go, the knobs at rest: input again */
    kb_asleep = 0;
    return 0;
}
/* ui_draw, every frame: 1 = draw it */
static int scr_frame(void)
{
    uint32_t lim = SCR_MIN[scr_get()] * 60000u;
    if (ui.confirm || ui.uboot || seq_counting()) {    /* (never dark under these) */
        scrn.idle = fm1_ms;
        if (scrn.st == SCR_OFF)
            scr_wake();
    }
    switch (scrn.st) {
    case SCR_ON:
        if (!lim || (int32_t)(fm1_ms - scrn.idle) < (int32_t)lim)   /* (signed: robust to a wrap) */
            return 1;
        lcd_power(0);
        scrn.st = SCR_OFF;
        scrn.t = fm1_ms;
        scrn.eat = 1;
        kb_asleep = 1;
        break;
    case SCR_WAKE:
        if (fm1_ms - scrn.t >= 120u) {
            lcd_power(1);
            scrn.st = SCR_SLPOUT;
            scrn.t = fm1_ms;
        }
        break;
    case SCR_SLPOUT:
        if (fm1_ms - scrn.t >= 120u) {
            scrn.st = SCR_SHOW;
            ui.force = 1;
            return 1;
        }
        break;
    case SCR_SHOW:
        return 1;
    }
    ui.msg_t = 0;                                      /* (dark: what would have shown is over; a clean page back) */
    ui.msg2[0] = 0;
    ui.hot_t = ui.bpm_t = 0;
    return 0;
}
static void scr_shown(void)                            /* after the frame: the redrawn page on */
{
    if (scrn.st != SCR_SHOW)
        return;
    lcd_power(2);
    scrn.st = SCR_ON;
    scrn.idle = fm1_ms;
}

static const page_t *page_over;   /* a quick layer's own four knobs (ui_layer.c), while it edits or draws them */
#if SMK_SCREEN
static const page_t *smk_pg_over;                      /* SMK-37: a page shown or edited in the current page's place for a moment (a G1 page's right half; the MORPH picture of a fader) */
static const page_t *cur_page(void) { return smk_pg_over ? smk_pg_over : page_over ? page_over : ui.perf ? &PERF_PAGE : &PAGES[ui.page]; }
#else
static const page_t *cur_page(void) { return page_over ? page_over : ui.perf ? &PERF_PAGE : &PAGES[ui.page]; }
#endif
/* PERFORM (ui_perform.c) ends: every way off its page (another page, HOME, the menu's HOME) comes here; FILTER back to its
 * neutral place (SPACE and DEPTH stay) */
/* DUELL 0.2.14 PERF LEAVE (MENU > CONTROL; ui.c perf_keep): FADE (default) glides PERFORM's two live values, SPACE (perf_space) and KILL (perf_filt),
 * to 0 when PERFORM is left and when a sound or multi is loaded: one step (1 of 200) every 4 ms, so at most 0.4 s from the ends, in a smooth
 * line (SPACE's own glide in fx.c and KILL's ramps in perform.c follow it: no click). SPACE is also the MIXER's third card: it is faded only
 * if PERFORM moved it (perf_sp_live: turned while PERFORM was on; a multi load always), so a SPACE set on the MIXER alone stays when PERFORM
 * is merely opened and left. At 0 both stages are idle again: the output is bit for bit the patch's own. KEEP: nothing happens. DEPTH
 * (it sounds only with a key held) and MORPH (the sound's own fader) are no live values of this kind and are left as they are */
static uint8_t perf_fading, perf_sp_live;
static uint32_t perf_ft;
static void perf_fade_begin(uint32_t all)
{
    if (perf_keep())
        return;
    if (all)
        perf_sp_live = 1;
    if (perf_filt || (perf_sp_live && perf_space)) {
        if (!perf_fading)
            perf_ft = fm1_ms;
        perf_fading = 1;
    } else {
        perf_sp_live = 0;
    }
}
static int8_t perf_toward0(int8_t v, int32_t n) { return (int8_t)(v > 0 ? (v > n ? v - n : 0) : (v < -n ? v + n : 0)); }
static void perf_fade_step(void)
{
    int32_t n;
    if (!perf_fading)
        return;
    if (perf_keep()) {                                  /* (switched to KEEP meanwhile: stays where it is) */
        perf_fading = 0;
        return;
    }
    n = (int32_t)((fm1_ms - perf_ft) / 4u);
    if (!n)
        return;
    perf_ft += (uint32_t)n * 4u;
    if (n > 200)
        n = 200;
    perf_filt = perf_toward0(perf_filt, n);
    if (perf_sp_live)
        perf_space = perf_toward0(perf_space, n);
    if (!perf_filt && (!perf_sp_live || !perf_space)) {
        perf_fading = 0;
        perf_sp_live = 0;
    }
}

/* DUELL 1.3 MACROS: a sound load of a part (load_begin), a multi load (multi.c, both parts): that part's five per-part macros go back to their middle EVERY time, whatever
 * PERF LEAVE says, so the sound that loads plays exactly as saved (owner 2026-11-13: "the macros should reset at each time, because those are modifying the actual patch").
 * At once, not in a glide: the load changes the sound anyway */
static void mac_neutral(uint32_t mask)
{
    uint32_t pi, m;
    for (pi = 0; pi < NLIVE; pi++)
        if ((mask >> pi) & 1u)
            for (m = 0; m < MAC_NPART; m++)
                mac_v[pi][m] = 0;
}
static void perf_off(void)
{
    if (!ui.perf)
        return;
    ui.perf = 0;
    perf_fade_begin(0);                                /* (FADE: SPACE, if PERFORM moved it, and KILL glide to neutral; KEEP: they stay) */
    ui.force = 1;
}
static void perf_cards(void);                         /* (ui_perform.c: the PERFORM page's parts, drawn by ui_draw.c and ui_graph.c) */
static void perf_enter(void);                         /* (ui_perform.c: HOME OPENS PERFORM, go_main_to) */
static void graph_perf(void);
static void space_turn(uint32_t role, int32_t s);      /* (ui_perform.c: SPACE, PERFORM's K2 and the MIXER's K3) */
static void space_card(uint32_t col);
static uint32_t perf_sig(void);
static int perf_foot(char *l, char *r);
static uint32_t perf_key_leds(uint32_t *mid);
static void perf_input(uint32_t pressed, uint32_t now, uint32_t lay);   /* (ui_perform.c: ui_input's) */
static void perf_knob(uint32_t slot, int32_t s);
static void mac_cc(uint32_t m, uint32_t pi, uint32_t value);   /* (ui_perform.c: DUELL 1.3 MACROS) */
static void mac_knob(uint32_t m, uint32_t role, int32_t s);
static void mac_reset(uint32_t m);
static void mac_card(uint32_t col, uint32_t m);
static uint32_t mac_sig(void);
static void perf_presets(int32_t s);
static void presets_turn(int32_t s);


/* the quick layers (ui_layer.c): a button held, the keys and KNOB 1..4 are its shortcuts, its map over the page */
enum { LAYER_NONE, LAYER_RES, LAYER_GLO, LAYER_EDIT, LAYER_SEQ, LAYER_REC,
       LAYER_LFO, LAYER_ENV, LAYER_ARP,               /* DUELL 0.2.9: the QUICK EDIT layers of LFO, ENV, ARP (the keys stay notes) */
       LAYER_MACRO,                                   /* DUELL 1.3: QUICK MACRO, SEL held (ui_layer.c; the keys stay notes) */
       LAYER_N };
static uint32_t off_layer(uint32_t l) { return l == LAYER_ARP ? (mods_off & MODS_ARP) : l == LAYER_SEQ ? (mods_off & MODS_SEQ) : 0u; }
static void draw_layer(void);
static int glo_pg(void);                              /* (ui_layer.c: GLO's main page shown) */
static uint32_t midi_ch_get(uint32_t k);              /* (ui_input.c: part k's MIDI channel, 0..15) */
static void midi_ch_put(uint32_t k, uint32_t ch);
static const char *layer_head(void);
static int layer_locked(void);
static void layer_foot_title(char *nm, char *ct);   /* the footer's page name and number for a layer (ui_layer.c) */
static uint32_t layer_leds(uint32_t *br);
static uint32_t layer_btn(void);

/* FILTER the multimode filter's (every engine with ufilt; the engines' own filter pages are gone: cloud job J); OPERATOR, OP ENV, OPERATOR 2 an FM6 track's (its patch's
 * operators, ui_fm6op.c). (DUELL: DIGITAL's OP ENV pages and DRUM's LANES are gone, their ids hold DUELL's parameters; 0.2.9: SLICE's
 * SLICES page is gone with the engine) */
static int page_twin_sub(uint32_t i)   /* TWIN MOD or TWIN CHAIN (cloud job H): the pages that exist only while filter 2's TYPE is not OFF */
{
    return PAGES[i].scope == SC_TRACK && (PAGES[i].id[0] == XW_BASE + X_KTRK2 || PAGES[i].id[0] == XW_BASE + X_ROUTE);
}
static int page_empty(const page_t *pg);              /* (ui_draw.c, item 158: a CELL page with no card to show) */
static int page_visible(uint32_t i)
{
    if (page_empty(&PAGES[i]))                        /* item 158 (owner: no empty pages): a page that would show no card at all is not in the page order (DUCK 2/2 with SOURCE OFF;
                                                       * DUCK 1/2 and 2/2 of the part the other part ducks): the steps, SELECT and the footer's count skip it, as a hidden control */
        return 0;
    if (PAGES[i].scope == SC_GLOBAL && PAGES[i].id[0] == G_SHPITCH)   /* SHIMMER (0.2.19): SHIM's PITCH and MOD, shown only while the reverb TYPE is SHIM (the page cycle skips it) */
        return song.g[G_RTYPE] == 3;
    if ((PAGES[i].id[0] == P_FREEA && PAGES[i].id[3] == P_FREED) || (PAGES[i].scope == SC_TRACK && PAGES[i].id[0] == P_KTRK))   /* MULTI FILTER 1/2, 2/2 (DUELL 0.2.2, 0.2.21): the multimode filter's, on every engine that has it (ufilt) */
        return ENGINES[TSEL->eng_req % NENGINES]->ufilt;
    if (page_twin_sub(i))   /* TWIN MOD, TWIN CHAIN (cloud job H): filter 2's, skipped by the page buttons and SELECT while its TYPE is OFF
                                                         * (twin_on; TWIN FILTER, the page with the TYPE switch, is always there); the footer's page count counts the visible ones only (ui_graph.c page_parts) */
        return twin_on(TSEL);
    if (PAGES[i].scope == SC_ENGINE && PAGES[i].id[0] == P_E7) {   /* T0227: EDIT 2 holds the engine's eighth card: only where the engine has one (ANALOG, TRIO, NOISE, PHASE, WAVE, WHEEL: none) */
        uint32_t id = pg_id(&PAGES[i], 0);
        const char *l = ENGINES[TSEL->eng_req % NENGINES]->edit[(id - P_E0) & 7u].label;
        return l && l[0] && l[0] != '-';
    }
#if SMK_SCREEN
    if (PAGES[i].scope == SC_TRACK && PAGES[i].id[0] == P_ATGT)   /* SMK-37: ARP 3/3|CHORD is always there (CHORD's three); TARGET hides where the engine has none */
        return 1;
    if (PAGES[i].scope == SC_TRACK && PAGES[i].id[0] == XW_BASE + X_SUBWAVE) {   /* SMK-37: SUB OSC alone only where the engine has no eighth control (else EDIT 2|SUB OSC) */
        const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
        const char *l = e->edit[(e->uiord ? e->uiord[7] : 7u) & 7u].label;
        return !(l && l[0] && l[0] != '-');
    }
#endif
    if (PAGES[i].scope == SC_TRACK && PAGES[i].id[0] == P_ATGT)   /* ARP 3/3 (ARP TARGET; owner 2026-10-28): only where the engine has more than ALL (ANALOG, TRIO, FM6: its atgt kind); the page counter, SELECT and the footer skip it */
        return ENGINES[eng_idx(TSEL->eng_req)]->atgt != ATG_NONE;
    if (PAGES[i].graph >= GR_FMOP && PAGES[i].graph <= GR_FMENV)
        return TSEL->eng_req % NENGINES == ENGI_FM6;
#if BOARD_SMK37
    if (PAGES[i].scope == SC_MACRO)
        return 0;                                       /* SMK-37 (owner 2026-11-18): no MACROS pages; PERFORM's eight knobs are the macros (MENU > PERFORM > PERFORM KNOB 1 .. 8) */
    if ((PAGES[i].fam == FAM_ENV || PAGES[i].fam == FAM_LFO) && (PAGES[i].graph == GR_MOD) != (cur_page()->graph == GR_MOD))
        return 0;                                       /* SMK-37 (owner 2026-11-18): MATRIX is its own round (KNOB BANK + FADER BANK), not in ENV's or LFO's */
#endif
    if (PAGES[i].graph == GR_MOD && PAGES[i].id[1] == P_M5SRC)   /* MATRIX 5-8 (0.2.24, owner): only while slots 1..4 are all in use (the matrix stays packed: mod.c mod_compact) */
        return TSEL->p[P_M4SRC] != 0;
    return 1;
}

static uint32_t page_first(uint32_t fam)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == fam)
            return i;
    return 0;
}

/* DUELL 1.4: the screen reader's protocol (announce.c, MPL-2.0, Charles Vestal's fm1-base; unchanged copy). The firmware build hooks it to USB
 * (felucca.c, ANN_HOOKED); every other build that has the UI (host tests, the emulator until it hooks it) gets a send that never sends */
#ifndef ANN_HOOKED
static int ann_wire_send(const uint8_t *p, uint32_t n) { (void)p; (void)n; return -1; }
#endif
#include "announce.c"

/* transient message in the top bar, right of the transport and the BPM: a + b. DUELL 1.4: also said to a listening screen reader (at once,
 * cutting off what it was saying; a leading icon byte is not text) */
static void ui_say(const char *a, const char *b)
{
    uint32_t n;
    {
        const char *t = a;
        while (*t && (uint8_t)*t < 0x20u)
            t++;
        ann_say(t, b, ANN_NOW);
    }
    str_cpy(ui.msg, a, sizeof ui.msg);
    n = str_len(ui.msg);
    str_cpy(ui.msg + n, b, sizeof ui.msg - n);
    ui.msg_t = 40;
    ui.msg2[0] = 0;
}

static void ui_message(const char *s) { ui_say(s, ""); }
/* item 152 A: a redraw of the SAME page and layout whose values changed (a patch load, the TYPE, the fader's colour): force = 2. Everything is drawn again but the BG
 * between the strips and cards is NOT filled first (ui_draw.c draw_frame): that fill went to the panel before the cards and the picture landed on it, and the whole
 * body blinked on every change. Any other reason (a page, a layer, a dialog, a theme with a new background) sets force = 1 and still fills; 1 wins over 2 */
static void ui_refresh(void)
{
    if (!ui.force)
        ui.force = 2;
}
/* a message led by an icon: its first byte (ui_draw.c draw_head draws the icon, then the words) */
#define MSG_NOFILE "\x01"                      /* the no-file icon (ICON_X_NOFILE) */
/* a part on a retired engine (DUELL 0.2.9: a stored SAMPLE / GRAIN / SLICE sound, silent; ui_input.c gone_notice): NO ENGINE (fits the
 * header's 130 px after the icon, as the NO SAMPLE it replaces) */
#define MSG_NO_ENGINE MSG_NOFILE "NO ENGINE"
/* item 157: a message drawn as the page title (ui_draw.c head_title_msg: T Bold 15, the title's baseline), marked by its first byte: MIDI program change of
 * a sound into part 1 / part 2 ("#NN NAME" in the part's colour, with the part's arrow), or plain (the title's white, no arrow: a multi's LOADED) */
#define MSG_PC1 "\x02"
#define MSG_PC2 "\x03"
#define MSG_TITLE "\x04"
/* (owner 2026-11-25) ALGORITHM's position as the title too, with a triangle (the arrow's head) pointing at the part: PART 1 (left, part 1's colour), PART 2
 * (right, part 2's), BOTH (white, a triangle each side in its part's colour) */
#define MSG_AL1 "\x05"
#define MSG_AL2 "\x06"
#define MSG_ALB "\x07"

/* Main loop only, with interrupts enabled. PLAY may be consumed between reads;
 * take one coherent snapshot before a flash operation. */
static int transport_busy(void)
{
    int busy;
    fm1_irq_off();
    busy = song.playing || transport_req == 1u || seq_counting();   /* (a count-in: as playing) */
    fm1_irq_on();
    return busy;
}


/* parameter locks: the parameter of the engine's control k (HOME's four, ENGINES[].knob) if it can be locked, 0xFF = none.
 * DUELL 1.0 (change list B.8): the page remembered for the old hold-a-step gesture (ui.plk_src) is removed with the gesture;
 * PARAMETER LOCKS' + ADD starts on this (ui_events.c ev_fix) */
static uint32_t lock_id(uint32_t k)
{
    uint32_t id = ENGINES[TSEL->eng_req % NENGINES]->knob[k & 3u];
    return id < 256u && motion_param(id) && mod_lock_ok(TSEL, id) ? id : 0xFFu;   /* (1.1: only what the matrix offers for this part now) */
}

static uint8_t pl_pend_on;                       /* PATCHES: a cursor place waits for its load (K1 accelerated, pl_step below) */
static void ev_enter(void);
static void page_entered(void)
{
    const page_t *pg;
    perf_off();                                  /* (a page entered: PERFORM is over) */
    pg = cur_page();
    if (pg->graph == GR_EVENTS)      /* PARAMETER LOCKS: + ADD on the SEQ cursor's step */
        ev_enter();
    song.seq_mode = pg->fam == FAM_SEQ;
    ui.entry_open = 0;
    ui.hot_t = 0;                                /* clear the previous page's emphasis */
    ui.act = 0;
    pl_pend_on = 0;
    ui.force = 1;
}

static int step_on(const step_t *st) { return st->time == ST_NOTE && st->n; }

static void step_clear(step_t *st)
{
    st->n = 0;
    st->time = ST_REST;
    st->flags = 0;
    st->vel = 0;
    st->probability = 0;
}

/* LEN (1.5, Discussions #178, #173): a NOTE step's length on the piano roll is the step and the TIE steps after it
 * (inside LEN, no wrap); SEQ > STEP's KNOB 3 on a note sets it (ui_input.c step_edit). Longer: the steps after it
 * become clean TIEs (a REST or an empty step; it stops at the next step holding notes, a REST's kept ones too,
 * which stays, and at LEN);
 * shorter: its last TIEs become RESTs (step_clear). The steps' locks stay. Returns the length it got */
static uint32_t note_len(const track_t *t, uint32_t i)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), n = 1;
    while (i + n < len && t->step[i + n].time == ST_TIE)
        n++;
    return n;
}
static uint32_t note_set_len(track_t *t, uint32_t i, uint32_t want)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), n = note_len(t, i);
    for (; n > want && n > 1u; n--)
        step_clear(&t->step[i + n - 1u]);
    for (; n < want && i + n < len && !t->step[i + n].n; n++) {
        step_clear(&t->step[i + n]);
        t->step[i + n].time = ST_TIE;
    }
    return n;
}

/* SEQ cursor: wraps inside the pattern length, the bank follows, a step entry ends */
static void cursor_set(int32_t c)
{
    int32_t len = TSEL->p[P_SLEN] > 0 ? TSEL->p[P_SLEN] : 1;
    ui.cursor = (uint8_t)((c % len + len) % len);
    ui.bank = (uint8_t)(ui.cursor / 16u);
    ui.entry_open = 0;
}

static void cursor_fix(void)                           /* LEN got shorter: onto the last step */
{
    if (ui.cursor >= (uint32_t)TSEL->p[P_SLEN])
        cursor_set(TSEL->p[P_SLEN] - 1);
}

static void note_name(char *b, uint32_t n)
{
    str_cpy(b, N_NOTE[n % 12u], 4);
    fmt_int(b + str_len(b), (int32_t)(n / 12u) - 1);
}

/* a page button tapped (1.2, Discussion #153: SEQ STEP <-> PARAMETER LOCKS, GLO: CLOCK (DUELL: no SONG page, no song mode),
 * SAVE USER -> PRESETS -> PATTERNS -> PROJECT -> TOOLS (1.5, #173; DUELL: PATCHES PATTERNS MULTIS TOOLS, SPEC 3.6)
 * to 1.4.1 the last); HOME: home_tap). From another
 * family the family's page shown last (SAVE: USER); one that is not the family's any more (a page that moved, as GLOBAL
 * and SYSTEM in 1.2), or not shown for this track, gives the family's first */
static uint32_t page_next(int32_t dir)              /* the family's next (dir > 0) / previous visible page, wrapping */
{
    uint32_t n, i = ui.page, fam = cur_page()->fam;
    for (n = 0; n < NPAGES; n++) {
        i = dir > 0 ? (i + 1u) % NPAGES : (i + NPAGES - 1u) % NPAGES;
        if (PAGES[i].fam == fam && page_visible(i)) break;
    }
    return i;
}
static void open_family(uint32_t fam)
{
    if (cur_page()->fam == fam) {          /* same button again: next page */
        ui.page = (uint8_t)page_next(1);
    } else if (fam == FAM_SAVE) {
        /* DUELL 0.2.2: SAVE opens the page that fits: PATTERNS from the sequencer (SEQ's pages), else by the output MODE:
         * LAYER the MULTIS, SPLIT and STEREO the PATCHES; TOOLS never. SELECT moves between the four */
        uint32_t i, want = cur_page()->fam == FAM_SEQ ? GR_PATS : duell_mode_req == DM_LAYER ? GR_SLOTS : GR_BROWSE;
        for (i = 0; i < NPAGES; i++)
            if (PAGES[i].graph == want) break;
        ui.page = (uint8_t)i;
    } else {
        uint32_t i = ui.fam_last[fam];
        ui.page = (uint8_t)(i && i < NPAGES && PAGES[i].fam == fam && page_visible(i) ? i : page_first(fam));
    }
    ui.fam_last[fam] = ui.page;
    page_entered();
}

/* DUELL 3.5: the main page. HOME's round is MORPH, MORPH SET, MODE (FAM_TRK's pages, in PAGES order; 0.2.14: no OVERVIEW; 0.2.25: the MIXER is GLO's); power-on, a tap of HOME from another page and leaving the menu open the page
 * MENU > CONTROL > HOME OPENS says (ui_home_pg; MORPH unless changed) */
static void go_main_to(uint32_t want)
{
    uint32_t i;
#if BOARD_SMK37
    for (i = 0; i < NPAGES && (PAGES[i].fam != FAM_TRK || PG_SAVE(&PAGES[i])); i++)   /* SMK-37 (owner 2026-11-18): PATCH opens MORPH, not the SAVE pages in its round */
        ;
    ui.page = (uint8_t)(i < NPAGES ? i : page_first(FAM_TRK));
#else
    ui.page = (uint8_t)page_first(FAM_TRK);
#endif
    for (i = 0; (want == HP_MAC1 || want == HP_MAC2) && i < NPAGES; i++)   /* (owner 2026-11-15: HOME OPENS MACROS 1/2 or 2/2) */
        if (PAGES[i].fam == FAM_TRK && page_visible(i) && PAGES[i].graph == (want == HP_MAC1 ? GR_MAC1 : GR_MAC2)) {
            ui.page = (uint8_t)i;
            break;
        }
    ui.fam_last[FAM_TRK] = ui.page;
    ui.entry_open = 0;
    ui.hot_t = 0;
    song.seq_mode = 0;
    page_entered();
    if (want == HP_PERF)                              /* DUELL 1.3: HOME OPENS PERFORM: over MORPH (FX tapped there goes back to MORPH) */
        perf_enter();
}
static void go_main(void) { go_main_to(home_pg()); }

/* The SELECT knob (SPEC 1.2): the previous / next sub-page of the screen shown, wrapping: the family's pages, the order
 * its button's taps go round (open_family). HOME's round: its pages, round (SELECT right from MODE goes to MORPH, left from MORPH to MODE) */
static void page_select(int32_t dir)
{
    uint32_t i;
    if (ui.perf)                                      /* PERFORM: one page, no other to turn to (a stray turn never ends it) */
        return;
    if (cur_page()->fam == FAM_TRK) {
        uint8_t pg[8];
        uint32_t m = 0, at = 0;
        for (i = 0; i < NPAGES && m < sizeof pg; i++)
            if (PAGES[i].fam == FAM_TRK && page_visible(i))
                pg[m++] = (uint8_t)i;
        if (!m)
            return;
        for (i = 0, at = 0u; i < m; i++)
            if (pg[i] == ui.page)
                at = i;
        at = (at + (dir > 0 ? 1u : m - 1u)) % m;
        ui.page = pg[at];
        ui.fam_last[FAM_TRK] = ui.page;
        page_entered();
        return;
    }
    i = page_next(dir);
    if (i != ui.page) {
        ui.page = (uint8_t)i;
        ui.fam_last[PAGES[i].fam] = ui.page;
        page_entered();
    }
}

/* HOME tapped: from another page MORPH; then (DUELL 1.3) MACROS 1/2, MACROS 2/2, then MORPH SET, MODE, MIXER, and MORPH again (0.2.14: no OVERVIEW after MIXER). HOME's
 * pages are FAM_TRK's, in PAGES order, always from the first (none remembered). Held: the menu (ui_input) */
static void home_tap(void)
{
    uint32_t i = ui.page + 1u;
    if (cur_page()->fam != FAM_TRK) {
        go_main();
#if BOARD_SMK37
    } else if (1) {                                   /* SMK-37 (owner 2026-11-18): MORPH, MACROS 1/2, MACROS 2/2, PATCHES, PATTERNS, MULTIS, TOOLS, round (SELECT's order) */
        (void)i;
        page_select(1);
#endif
    } else if (i < NPAGES && PAGES[i].fam == FAM_TRK) {
        open_family(FAM_TRK);                         /* (on HOME's page again: the next one) */
    } else {
        go_main_to(HP_MORPH);                         /* (the last page, MIXER: round to MORPH) */
    }
}

/* ------------------------------------------------------- track setup --- */
static int seq_is_empty(const track_t *t)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++)
        if (t->step[i].n)
            return 0;
    return 1;
}

/* One-step UNDO of a load. A sound load (a default or user preset, an engine jump, TOOLS INIT, the
 * editor's PRESET / G_ENGSEL / UP_LOAD) changes the sound only; a pattern load (SAVE > PATTERNS) changes
 * the steps and the pattern parameters only. Each first copies the track as it was; SAVE held 0.7 s
 * swaps back what the loads changed (held again: the loads again), so steps recorded after a sound
 * load, or a sound edited after a pattern load, stay as they are. One copy for all tracks: the last
 * load wins. Loads in a row on one track with nothing changed in between (the PRESETS knob through the
 * list, one pattern after the other, an editor audition) keep the copy from before the first, so the
 * undo goes back past the whole browse. Not snapshotted: power-on, projects.
 * 1.1.5: a lock or automation edit by hand (a step held and a knob turned, a step's locks cleared, SEQ > PARAMETER LOCKS)
 * takes the copy too (UNDO_MOT: SAVE held puts the track's motion back, the sound and the steps stay; motion_undo_take).
 * A sound load keeps the track's motion on the parameters every engine has (load_end, motion.c motion_sound_loaded);
 * a pattern load drops it all (the steps it was on are gone) */
enum { UNDO_SOUND = 1, UNDO_PAT = 2, UNDO_MOT = 4, UNDO_ENG = 8 /* (0.2.24: with UNDO_SOUND: an engine change, no sound load: no PERFORM fade, no pending place) */ };
static struct {
    uint8_t trk;                 /* track + 1, 0 = nothing to undo */
    uint8_t keep;                /* the track is as the last load left it (undo.after): a next load keeps the copy */
    uint8_t what;                /* UNDO_SOUND | UNDO_PAT: what the loads since the copy changed (undo_swap) */
    uint8_t eng, preset, user, patn;
    uint8_t fm6_slot;            /* the track's FM6 patch and its SLOT (eng_fm6.c): an edited or a project's */
    uint8_t fm6[FP_SIZE + 1u];   /* patch is the track's own, not a default one */
    int16_t p[P_COUNT];
    step_t step[NSTEP];
    motion_store_t motion_backup; /* one track only, swaps with the shared event pool on undo */
    uint32_t after;              /* track_sig right after the last load */
    uint32_t pat;                /* pat_sig[] of the copy */
    uint32_t from_h;             /* pat_from_h[], pat_from[] of the copy (the header's slot letter) */
    uint8_t from;
    uint32_t t_ms;               /* time of the last load (the editor's SETs after it belong to it) */
} undo __attribute__((section(".pool")));   /* (main loop only: off the audio code's .bss) */
static uint8_t undo_depth;       /* loads nest (an engine jump loads its first preset): the outer one counts;
                                  * felucca_init / project_load raise it to take no copy at all */
static uint32_t pat_sig[NTRK];   /* steps_sig of the pattern the last pattern load put into each track: such
                                  * steps, untouched, are replaced by the next pattern without asking */
static uint8_t pat_last[NTRK];   /* that pattern's list index + 1, 0 = none */
/* the header's slot mark (ui_draw.c head_slot): the MULTI each track's working pattern came from (the last MULTI load or
 * save: 1..16 = M01..M16, shown as its number; 0 none: power-on, a PATTERNS pattern, the editor's restore) and pat_from_sig() of
 * it then: an edit since shows the letter with a mark */
static uint8_t pat_from[NTRK];
static uint32_t pat_from_h[NTRK];
static uint8_t load_from;        /* a sound load (the outer one): the engine before it (load_end) */
static uint8_t load_mo;          /* .. the track's motion paused while the sound changes: bit 0 set, bit 1 it was ON */

static uint32_t fnv(uint32_t h, const void *p, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    while (n--)
        h = (h ^ *b++) * 16777619u;
    return h;
}
static uint32_t steps_sig(const track_t *t) { return fnv(2166136261u, t->step, sizeof t->step); }
static uint32_t track_sig(const track_t *t)      /* the sound (an FM6 track's patch too), the steps */
{
    uint8_t id[3] = {t->eng_req, t->preset, t->user};
    uint32_t h = fnv(fnv(steps_sig(t), t->p, P_COUNT * sizeof t->p[0]), id, 3), k = trk_index(t);
    h = fnv(h, fm6_patch[k], sizeof fm6_patch[k]); /* (a patch the editor sent between two loads) */
    for (uint32_t j = 0; j < motion.count; j++)
        if (MOTION_TRK(&motion.event[j]) == k) h = fnv(h, &motion.event[j], sizeof motion.event[j]);
    return h ^ ((motion.on >> k) & 1u);
}
static uint32_t motion_sig(const track_t *t)     /* the track's motion only (the sound moves while it plays) */
{
    uint32_t h = 2166136261u, k = trk_index(t);
    for (uint32_t j = 0; j < motion.count; j++)
        if (MOTION_TRK(&motion.event[j]) == k) h = fnv(h, &motion.event[j], sizeof motion.event[j]);
    return h ^ ((motion.on >> k) & 1u);
}
/* the track's pattern as a PROJECT slot holds it: the steps, LEN DIV SWING GATE, QUANTIZE, the automation */
static uint32_t pat_from_sig(const track_t *t)
{
    int16_t q = t->p[P_SQNT];
    uint32_t h = fnv(fnv(steps_sig(t), &t->p[P_SLEN], 4u * sizeof t->p[0]), &q, sizeof q);
    return h ^ motion_sig(t);
}
static void pat_from_set(uint32_t slot)             /* every track's pattern is slot's now (1..16), 0 none */
{
    for (uint32_t k = 0; k < NTRK; k++) {
        pat_from[k] = (uint8_t)slot;
        pat_from_h[k] = pat_from_sig(&trk[k]);
    }
}

/* load_begin, the copy taken: a pattern load drops the track's motion (its steps go); a sound load pauses it (PLAY
 * OFF while the sound changes under it) and load_end keeps what still means the same (motion_sound_loaded) */
static void load_motion_hold(track_t *t, uint32_t what)
{
    if (what & UNDO_PAT) {
        motion_reset(t);
        load_mo = 0;
        return;
    }
    load_from = t->eng_req;
    load_mo = (uint8_t)(1u | (motion_enabled(t) ? 2u : 0u));
    motion_set_enabled(t, 0);
}

static void load_begin(track_t *t, uint32_t what)
{
    uint32_t i = trk_index(t);
    if (what & UNDO_SOUND)
        foot_mu &= (uint8_t)~(1u << i);                 /* (1.3.x: a sound loaded: the footer names it again) */
    if ((what & UNDO_SOUND) && !(what & UNDO_ENG)) {
        pl_pend_on = 0;                           /* (and no cursor place waits for a load) */
        perf_fade_begin(0);                       /* (0.2.14 PERF LEAVE FADE: a sound load takes PERFORM's SPACE and KILL back to neutral; 0.2.24: not an engine change) */
        mac_neutral(1u << i);                     /* (DUELL 1.3: and the part's MACROS) */
    }
    what &= (uint32_t)~UNDO_ENG;
    if (undo_depth++)
        return;
    motion_restore(t);
    if (undo.keep && undo.trk == i + 1u && !(undo.what & UNDO_MOT) && track_sig(t) == undo.after) {
        undo.what |= (uint8_t)what;               /* browsing on: the copy from before the first load stays */
        load_motion_hold(t, what);
        return;
    }
    undo.trk = (uint8_t)(i + 1u);
    undo.what = (uint8_t)what;
    undo.eng = t->eng_req;
    undo.preset = t->preset;
    undo.user = t->user;
    memcpy(undo.p, t->p, sizeof undo.p);
    memcpy(undo.step, t->step, sizeof undo.step);
    memcpy(undo.fm6, fm6_patch[i], FP_SIZE);
    undo.fm6_slot = fm6_slot[i];
    undo.pat = pat_sig[i];
    undo.from = pat_from[i];
    undo.from_h = pat_from_h[i];
    undo.patn = pat_last[i];
    motion_snapshot_track(t, &undo.motion_backup);
    load_motion_hold(t, what);
}

static void load_end(track_t *t)
{
    if (--undo_depth)
        return;
    if (load_mo & 1u) {                           /* DUELL 1.1: a sound load: the routes of the retired DEST cards move into the matrix (same sound), then the empty slots show the preselected pairs at amount 0 (mod.c) */
        (void)mod_legacy_move(t);
        mod_preselect(t);
    }
    mod_compact(t);                               /* (0.2.24: a sound with gaps in its matrix is packed as it loads, before the morph's ends are taken: sound-identical) */
    if (load_mo & 1u) {                           /* a sound load: the motion on the common parameters stays */
        morph_rebase(t);                          /* DUELL: the MORPH's ends belong to the sound before (morph.c) */
        (void)motion_sound_loaded(t, load_from, t->eng_req);
        if ((load_mo & 2u) && motion_count(t))
            motion_set_enabled(t, 1);
        load_mo = 0;
    }
    motion_rebase(t);
    undo.after = track_sig(t);
    undo.keep = 1;
    undo.t_ms = fm1_ms;
}

/* the editor's SET right after a load on the selected track (an audition: G_ENGSEL, then the patch's
 * values): part of that load, the copy from before it stays */
static void load_extend(track_t *t)
{
    if (undo.keep && undo.trk == trk_index(t) + 1u && !(undo.what & UNDO_MOT) && fm1_ms - undo.t_ms < 1500u) {
        undo.after = track_sig(t);
        undo.t_ms = fm1_ms;
    }
}

/* 1.1.5: a lock / automation edit by hand on track t is about to happen: the undo copy of the track as it is (as
 * ui_tools.c tl_undo_take, UNDO_MOT: the swap puts back its motion only). A knob turned on (the same tag, not 0:
 * the same knob of the same gesture), on the same track, nothing else changed and less than 1.5 s apart, shares the
 * copy from before its first detent; tag 0 (an add, a delete, a clear, a kind) always takes its own.
 * motion_undo_done after each */
static uint32_t undo_mot_tag;
/* what an edit's copy compares (undo.after): the motion; with the steps (UNDO_PAT: step_undo_take) the steps too */
static uint32_t edit_sig(const track_t *t) { return undo.what & UNDO_PAT ? motion_sig(t) ^ steps_sig(t) : motion_sig(t); }
static void edit_undo_take(track_t *t, uint32_t tag, uint32_t what)
{
    uint32_t i = trk_index(t);
    if (tag && tag == undo_mot_tag && undo.keep && undo.trk == i + 1u && undo.what == what &&
        edit_sig(t) == undo.after && fm1_ms - undo.t_ms < 1500u)
        return;
    undo_mot_tag = tag;
    undo.trk = (uint8_t)(i + 1u);
    undo.what = (uint8_t)what;
    undo.eng = t->eng_req;
    undo.preset = t->preset;
    undo.user = t->user;
    memcpy(undo.p, t->p, sizeof undo.p);
    memcpy(undo.step, t->step, sizeof undo.step);
    memcpy(undo.fm6, fm6_patch[i], FP_SIZE);
    undo.fm6_slot = fm6_slot[i];
    undo.pat = pat_sig[i];
    undo.from = pat_from[i];
    undo.from_h = pat_from_h[i];
    undo.patn = pat_last[i];
    motion_snapshot_track(t, &undo.motion_backup);
    undo.keep = 0;
}
static void motion_undo_take(track_t *t, uint32_t tag) { edit_undo_take(t, tag, UNDO_MOT); }
/* 1.2: a step's CHANCE / RATCH edited on SEQ > PARAMETER LOCKS (ui_events.c): the swap puts back the steps (and LEN DIV
 * SWING GATE, as copied) and the motion, the sound stays. motion_undo_done after each, as for a lock */
static void step_undo_take(track_t *t, uint32_t tag) { edit_undo_take(t, tag, UNDO_MOT | UNDO_PAT); }
static void motion_undo_done(track_t *t)
{
    undo.after = edit_sig(t);
    undo.keep = 1;
    undo.t_ms = fm1_ms;
}

static int param_kept(uint32_t i);
/* The global SCALE / ROOT / OFF-SCALE KEYS (core.h) <-> their settings bytes (ui_scale_set, ui_root_set). Every frame (ui_input.c), and at once
 * after a menu change: a RAM value changed since the last sync (the SCL pages, the quick layer) is written to the bytes and saved ~2 s later
 * (morph_settings' timer); a byte changed from outside (power-on, a settings import) is read. An unknown value reads as the default */
static uint32_t scale_pack(void)
{
    return 0x80u | ((uint32_t)scale_g & 15u) | (offscale_g == OS_PLAY ? 0x40u : 0u) | (uint32_t)(root_g % 12) << 8;
}
static uint32_t scale_last = 0xFFFFFFFFu;
static void scale_sync(void)
{
    uint32_t ram = scale_pack(), by = (ui_scale_set & 0x80u) ? (ui_scale_set & 0xCFu) | (uint32_t)ui_root_set << 8 : 0x80u;   /* (unflagged: the defaults) */
    if (ram != scale_last && scale_last != 0xFFFFFFFFu) {           /* changed here */
        scale_gen++;
        ui_scale_set = (uint8_t)(ram & 0xFFu);
        ui_root_set = (uint8_t)(ram >> 8);
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    } else if (by != ram || scale_last == 0xFFFFFFFFu) {            /* changed outside, or the first look */
        scale_g = (int16_t)(by & 15u);
        offscale_g = (uint8_t)((by & 0x40u) ? OS_PLAY : OS_SNAP);
        root_g = (int16_t)((by >> 8) % 12u);
        scale_gen++;
    }
    scale_last = scale_pack();
}
/* GLO > SIDECHAIN: the MIDI setup of the ducker (fx.c sc_midi) <-> its settings bytes (ui.c ui_sc_set): i = 0 part 1's channel (0..15), 1 its note (0 ANY .. 127), 2 part 2's channel, 3 its note */
static uint32_t sc_get(uint32_t i)
{
    uint32_t b = ui_sc_set[i & 3u];
    if (i & 1u)
        return b >= 1u && b <= 128u ? b - 1u : SC_NOTE_DEF;
    return b >= 1u && b <= 16u ? b - 1u : SC_CH_DEF;
}
static void sc_put(uint32_t i, uint32_t v)
{
    if (v > ((i & 1u) ? 127u : 15u) || ui_sc_set[i & 3u] == (uint8_t)(v + 1u))
        return;
    ui_sc_set[i & 3u] = (uint8_t)(v + 1u);
    sc_midi[i & 3u] = (uint8_t)v;
    ui.mset_dirty = 1;
    ui.mset_t = fm1_ms;
}
/* COMP (DUELL 0.2.21, the master compressor; fx.c comp_stage): song.cp[] (THRESH, RATIO, ATTACK, RELEASE; core.h G_CT .. G_CL) <-> the settings record's word cmp_set (settings_persist.c:
 * the retired `rsv` field), a DEVICE setting: no multi, no project, no patch holds it, and a load never touches it. The word is 0xC8 << 24 | thr | ratio << 6 | atk << 10 (7 bits) | rel << 17 (7 bits) (0.2.24: fine times; the 0.2.21..0.2.23 tag 0xC7 reads as the defaults);
 * anything without the tag (0, as every older record has, and a unit that never set it) is the defaults (RATIO 1:1); a field out of its range reads as its default. The RAM values
 * are written to the word only when they change here (a changed word is saved ~2 s later, morph_settings' timer), so an untouched unit never writes the record for it; a word changed
 * from outside (power-on, a backup restore) is read. Every frame (ui_input.c); the audio side gets cmp_cfg */
static uint32_t cmp_pack(void)
{
    return 0xC8000000u | (uint32_t)song.cp[0] | (uint32_t)song.cp[1] << 6 | (uint32_t)song.cp[2] << 10 | (uint32_t)song.cp[3] << 17;
}
static uint32_t cmp_norm(uint32_t w)
{
    uint32_t t = w & 63u, r = w >> 6 & 15u, a = w >> 10 & 127u, l = w >> 17 & 127u;
    if ((w >> 24) != 0xC8u)
        t = CMP_THR_DEF, r = 0, a = CMP_ATK_DEF, l = CMP_REL_DEF;
    t = t < CMP_THR_N ? t : (uint32_t)CMP_THR_DEF;
    r = r < 9u ? r : 0u;
    a = a < CMP_ATK_N ? a : (uint32_t)CMP_ATK_DEF;
    l = l < CMP_REL_N ? l : (uint32_t)CMP_REL_DEF;
    return 0xC8000000u | t | r << 6 | a << 10 | l << 17;
}
static uint32_t cmp_last = 0xFFFFFFFFu;
static void cmp_sync(void)
{
    uint32_t ram, by = cmp_norm(cmp_set);
    song.cp[0] = (int16_t)clamp(song.cp[0], 0, (int32_t)CMP_THR_N - 1);      /* (an editor or a stray write: in range) */
    song.cp[1] = (int16_t)clamp(song.cp[1], 0, 8);
    song.cp[2] = (int16_t)clamp(song.cp[2], 0, (int32_t)CMP_ATK_N - 1);
    song.cp[3] = (int16_t)clamp(song.cp[3], 0, (int32_t)CMP_REL_N - 1);
    ram = cmp_pack();
    if (cmp_last != 0xFFFFFFFFu && ram != cmp_last) {              /* changed here */
        cmp_set = ram;
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    } else if (by != ram || cmp_last == 0xFFFFFFFFu) {             /* changed outside, or the first look */
        song.cp[0] = (int16_t)(by & 63u);
        song.cp[1] = (int16_t)(by >> 6 & 15u);
        song.cp[2] = (int16_t)(by >> 10 & 127u);
        song.cp[3] = (int16_t)(by >> 17 & 127u);
    }
    cmp_last = cmp_pack();
    cmp_cfg = (uint32_t)song.cp[0] | (uint32_t)song.cp[1] << 8 | (uint32_t)song.cp[2] << 16 | (uint32_t)song.cp[3] << 24;
}
/* WIDTH (DUELL 0.2.23; fx.c width_stage): song.ms[] (WIDTH 0..200 %; core.h G_WD) <-> the settings record's bytes
 * favorites.default[15][18..21] (ui_ms_set; bytes of the FX layer's key map, retired in 0.2.2, that nothing has read since): [18] the tag MS_TAG, [19] WIDTH, [20] (0.2.25: the SATURATOR's DRIVE of 0.2.23 / 0.2.24, removed: never read, written 0), [21] BASS MONO + 1 (0.2.24; 0 = the default, ON at 200 Hz). DEVICE settings like COMP: no
 * multi, project or patch holds them and a load never touches them. Without the tag (every older record: 0, or what the old key map left) the bytes are the defaults (WIDTH 100 %:
 * the stage off); a value out of range reads as its default. As cmp_sync: written only when changed here (saved ~2 s later), read when changed from outside (power-on,
 * a backup restore), every frame (ui_input.c); the audio side gets wd_sel */
#define ui_ms_set (&favorites.defaults[15][18])
#define MS_TAG 0xB7u
static uint32_t ms_last = 0xFFFFFFFFu;
static uint32_t ms_pack(void) { return (uint32_t)song.ms[0] | (uint32_t)song.bm << 16 | (uint32_t)song.ms[1] << 24; }
static void ms_sync(void)
{
    uint8_t *b = ui_ms_set;
    uint32_t w = b[0] == MS_TAG && b[1] <= 200u ? b[1] : (uint32_t)WD_DEF, ram;
    uint32_t aw = b[0] == MS_TAG && (b[2] & 0x80u) && (b[2] & 0x7Fu) <= 100u ? b[2] & 0x7Fu : (uint32_t)AW_DEF;   /* 1.4 ANALOG WARMTH: [20] = 0x80 | value, 0 while at its default AW_DEF (17 %, owner 2026-11-25; the removed saturator's DRIVE there never had bit 7: the default) */
    uint32_t m = b[0] == MS_TAG && b[3] >= 1u && b[3] <= BM_N + 1u ? b[3] - 1u : (uint32_t)BM_DEF;   /* 0.2.24 BASS MONO, a device setting: [21] = setting + 1, 0 (and no tag) = the default, ON at 200 Hz */
    song.ms[0] = (int16_t)clamp(song.ms[0], 0, 200);                  /* (an editor or a stray write: in range) */
    song.bm = (int16_t)clamp(song.bm, 0, (int32_t)BM_N);
    song.ms[1] = (int16_t)clamp(song.ms[1], 0, 100);
    ram = ms_pack();
    if (ms_last != 0xFFFFFFFFu && ram != ms_last) {                   /* changed here */
        b[0] = (uint8_t)MS_TAG, b[1] = (uint8_t)song.ms[0], b[2] = (uint8_t)(song.ms[1] != AW_DEF ? 0x80u | (uint32_t)song.ms[1] : 0u), b[3] = (uint8_t)(song.bm + 1);
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    } else if (ram != (w | m << 16 | aw << 24) || ms_last == 0xFFFFFFFFu) {   /* changed outside, or the first look */
        song.ms[0] = (int16_t)w;
        song.bm = (int16_t)m;
        song.ms[1] = (int16_t)aw;
    }
    ms_last = ms_pack();
    wd_sel = (uint8_t)song.ms[0];
    aw_sel = (uint8_t)song.ms[1];
}
/* param_kept for the sound loaded into track t: a load never touches the global scale (core.h), and no patch holds one */
static int param_kept_on(const track_t *t, uint32_t i) { (void)t; return param_kept(i); }
static void ds_seq_back(track_t *t);              /* (upreset.c: a patch's lent sequencer pattern back) */

/* What the loads changed (undo.what) and the copy change places, so again = the loads again. DUELL save flow
 * (2026-10-11): SAVE held is SAVE OVER now (ui_input.c patch_save_ask); this stays the EDIT layer's OCT- (ui_layer.c). The sound: engine, preset and its parameters (not param_kept); the pattern: the steps and LEN
 * DIV SWING GATE. The mix (LEVEL PAN MUTE) stays: no load changes it */
static void undo_swap(void)
{
    track_t *t;
    uint32_t i;
    char b[4] = {'T', 0, 0, 0};
    if (!undo.trk) {
        ui_message("NOTHING TO UNDO");
        return;
    }
    t = &trk[(undo.trk - 1u) % NTRK];
    motion_restore(t);
    motion_store_t current_motion;
    motion_snapshot_track(t, &current_motion);
    if (motion_replace_track(t, &undo.motion_backup) != 0) {
        ui_message("PARAMETER LOCKS FULL");
        return;
    }
    undo.motion_backup = current_motion;
    fm1_irq_off();                                /* the audio ISR must not see half a sound */
    if (undo.what & UNDO_SOUND) {
        uint8_t e = t->eng_req, pr = t->preset, u = t->user;
        panic_req |= (uint8_t)(1u << trk_index(t));
        t->eng_req = undo.eng;
        t->preset = undo.preset;
        t->user = undo.user;
        undo.eng = e;
        undo.preset = pr;
        undo.user = u;
        for (i = 0; i < P_COUNT; i++)
            if (!param_kept_on(t, i)) {
                int16_t v = t->p[i];
                t->p[i] = undo.p[i];
                undo.p[i] = v;
            }
        duck_set_part(trk_index(t));                    /* (DUCK SRC PART on one part only, params.c) */
    }
    if (undo.what & UNDO_PAT) {
        uint32_t ps = pat_sig[trk_index(t)];
        uint8_t pn = pat_last[trk_index(t)];
        pat_sig[trk_index(t)] = undo.pat;
        undo.pat = ps;
        pat_last[trk_index(t)] = undo.patn;
        undo.patn = pn;
        pn = pat_from[trk_index(t)];
        ps = pat_from_h[trk_index(t)];
        pat_from[trk_index(t)] = undo.from;
        pat_from_h[trk_index(t)] = undo.from_h;
        undo.from = pn;
        undo.from_h = ps;
        for (i = P_SLEN; i <= P_SGATE; i++) {
            int16_t v = t->p[i];
            t->p[i] = undo.p[i];
            undo.p[i] = v;
        }
        for (i = 0; i < NSTEP; i++) {
            step_t s = t->step[i];
            t->step[i] = undo.step[i];
            undo.step[i] = s;
        }
    }
    fm1_irq_on();
    if (undo.what & UNDO_SOUND) {                 /* FM6: the track's patch as it was (edited, a project's, a
                                                   * converted DIGITAL sound), not a default one */
        uint32_t tr = trk_index(t);
        uint8_t v[FP_SIZE + 1u], sl = fm6_slot[tr];
        memcpy(v, fm6_patch[tr], FP_SIZE);
        fm6_set_patch(tr, undo.fm6);
        fm6_slot[tr] = undo.fm6_slot;             /* (fm6_poll: the patch stays) */
        fm6_env_look(tr, FM6_LOOK_KEEP);          /* (DUELL 1.1: the undo brings the knobs back with the patch) */
        fm6_own_ok &= (uint8_t)~(1u << tr);
        memcpy(undo.fm6, v, FP_SIZE);
        undo.fm6_slot = sl;
    }
    undo.keep = 0;                                /* the next load copies the track as it is now */
    if (undo.what & UNDO_SOUND)
        morph_rebase(t);                          /* DUELL: another sound, the MORPH starts from it (morph.c) */
    if (t == TSEL)
        sync_reload = 1;
    b[1] = (char)('1' + trk_index(t));
    ui_say("UNDO/REDO ", b);
    ui.force = 1;
}

/* one step of the pattern tables' format (a note 0 = rest; flags 1 accent, 2 slide, 4 tie): PATTERNS[] (the slots' defaults, patslot.c), user presets */
static void pat_make_step(step_t *s, uint8_t n, uint8_t fl)
{
    s->note[0] = n;
    s->note[1] = s->note[2] = s->note[3] = 0;
    s->n = n ? 1 : 0;
    s->time = (fl & 4u) ? ST_TIE : n ? ST_NOTE : ST_REST;
    s->flags = n ? (fl & (SF_ACCENT | SF_SLIDE | SF_RATCH)) : 0;
    s->vel = n ? 96 : 0;
    s->probability = 0;
}
/* a 16-step pattern (user presets' format) into steps 1..16, the rest empty, LEN 16 */
static void load_pat16(track_t *t, const uint8_t *note, const uint8_t *flags)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++)
        pat_make_step(&t->step[i], i < 16u ? note[i] : 0, i < 16u ? flags[i] : 0);
    t->p[P_SLEN] = 16;
}

/* default pattern k (PATTERNS[k]) into track t: the steps, LEN and DIV (a part's power-on pattern: TRK_DEF; all are 0 = none today) */
static void pat_load_def(track_t *t, uint32_t k)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++)
        pat_make_step(&t->step[i], i < NPAT_STEPS ? PATTERNS[k].note[i] : 0, i < NPAT_STEPS ? PATTERNS[k].flags[i] : 0);
    t->p[P_SLEN] = PATTERNS[k].len;
    t->p[P_SDIV] = PATTERNS[k].div;
}

static void track_defaults_steps(track_t *t)
{
    uint32_t i;
    motion_reset(t);
    for (i = 0; i < NSTEP; i++)
        step_clear(&t->step[i]);
}

/* SAVE > PATTERNS: ONE list of DUELL's 32 pattern slots ("P01".."P32") for the whole device, all overwritable, none empty
 * (patslot.c). The 32 default patterns (PATTERNS[]: engines.c, SPEC 3.7) are installed in the slots as ordinary content
 * ("P03 OFFBEAT"); no second list exists (the arp's SEQ mode plays the part's own steps, which came from a slot or were played).
 * SAVE writes the selected part's pattern into the slot, ERASE gives the slot's default back. The patterns inside user
 * sounds are not listed (a sound still carries one). A slot holds all 64 steps with its LEN, DIV, SWING, GATE and QUANTIZE. The notes are
 * loaded as they are: the defaults are C4 (60) + an offset, so they also serve the SEQUENCER arp as it is;
 * SCL TRANS / OCT transpose what plays */
static uint32_t pat_count(void) { return PS_SLOTS; }

static void pat_label(uint32_t n, char *tag, char *name)   /* tag: 4 bytes ("P03"), name: 13 ("OFFBEAT"; "SAVED" if it has none) */
{
    ps_label(tag, n % PS_SLOTS);
    ps_name(n % PS_SLOTS, name);
    if (!name[0])
        str_cpy(name, "SAVED", 13);
}

static void pat_load(track_t *t, uint32_t n)
{
    load_begin(t, UNDO_PAT);
    ps_load_trk(t, n);
    pat_sig[trk_index(t)] = steps_sig(t);
    pat_last[trk_index(t)] = (uint8_t)(n + 1u);
    pat_from[trk_index(t)] = 0;                     /* (a phrase: no PROJECT slot) */
    load_end(t);
    ui.force = 1;
}

/* a pattern load would throw away steps of the user's (recorded, edited, from a project): ask first */
static int pat_needs_confirm(const track_t *t)
{
    return !seq_is_empty(t) && steps_sig(t) != pat_sig[trk_index(t)];
}

static uint32_t pat_pick(void)                   /* ui.ppick inside the list (user presets may be gone) */
{
    uint32_t n = pat_count();
    return ui.ppick < n ? ui.ppick : n - 1u;
}

/* SAVE > PATTERNS LOAD: slot n into track t, "LOADED P03 OFFBEAT" */
static void pat_load_ui(track_t *t, uint32_t n)
{
    char tag[4], nm[13], b[20];
    pat_label(n, tag, nm);
    pat_load(t, n);
    str_cpy(b, tag, sizeof b);
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), nm, sizeof b - str_len(b));
    ui_say("LOADED ", b);
}

/* SAVE > PATTERNS SAVE: the selected part's pattern into the slot picked under the name the NAME screen gave it
 * (ui_name.c NK_PATTERN; "SAVED P03"; "PATTERN LIST FULL" when it does not fit the slot's object); ERASE: the slot's default back
 * ("ALREADY DEFAULT" when it holds it). Both
 * at once, while playing too: the flash write follows when nothing plays (patslot.c ps_poll) */
static void pslot_save_ui(uint32_t k, const char *name)
{
    char l[4];
    ps_label(l, k);
    switch (ps_save_trk(TSEL, k, name)) {
    case 0:
        break;
    case 2:
        ui_message("PATTERN LIST FULL");
        return;
    default:
        ui_message("SAVE ERROR");
        return;
    }
    pat_last[song.sel] = (uint8_t)(pat_pick() + 1u);   /* (the part now plays what the slot holds) */
    pat_sig[song.sel] = steps_sig(TSEL);
    ui_say("SAVED ", l);
    ui.force = 1;
}
/* the track's settings, not the sound's: what a sound load (default or user preset, an engine jump,
 * TOOLS INIT) leaves alone. The mix (LEVEL, PAN, MUTE: the MIXER; 0.2.19: LEVEL is the player's mixer level, the sound's loudness is P_TRIM, which a load sets), the arpeggiator (ARP, ARP 2),
 * the chord keys (CHRD, VOIC; not id 27, KEY TRK, nor id 28, TRANSPOSE, which are the sound's), the pattern parameters (LEN, DIV, SWING, GATE; 1.2: QUANTIZE). (DUELL: the SLICER
 * insert's ids were kept too; it is removed, its ids P_FREEA..D are not) */
static int param_kept(uint32_t i)
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE || (i >= P_AMODE && i <= P_SGATE && i != P_KTRK && i != P_RES2 && i != P_DRV2 && i != P_TRANS) ||   /* (DUELL 1.1, owner 2026-10-27: TRANSPOSE, id 28, is the PATCH's: a load sets it, a save stores it, undo swaps it) */   /* (0.2.21: id 27, once QNT, is the multimode filter's KEY TRK: part of the sound; ids 25 and 26, once ROOT and SCALE, are the TWIN FILTER's RES 2 and DRIVE: part of the sound too) */
           i == P_CHRD || i == P_VOIC || i == P_SQNT;
}

/* DUELL patches and the arp: every patch sets the part's arp (DUELL 1.0, owner: a patch restores its own arp state, OFF as well; there are no default and user kinds):
 * a default sound's arp pairs, or the defaults (OFF) when it has none; a stored patch's AK block (upreset.c up_load), or the defaults. The load keeps the
 * part's own arp settings (P_AMODE .. P_AORDER) aside; the next patch loaded gives them back first, unless the arp was changed since (then the change
 * stays: the player's) and then sets its own. The global GLO > MODULES ARP switch still kills every arp. */
_Static_assert(P_AORDER == P_AMODE + 7, "the arp's eight ids in a row");
static uint8_t ds_lent[NTRK];
static int16_t ds_arp_was[NTRK][8], ds_arp_set[NTRK][8];
/* ov: a stored patch's own arp (upreset.c: its AK block, the eight values, or the defaults); 0: the default sound s's (its pairs, else the defaults) */
/* DUELL 1.1 (owner, ARP_SEQ_RUN_SWITCH_V1.md, option B): with MODULES ARP on KEEPS RUNNING, a patch without an arp of its own (MODE OFF, or a default sound without DSF_ARP; INIT too) leaves the part's arp
 * exactly as it is: no give-back of the lent one, no new one, and the chord keys and the sequencer pattern stay as well (ds_keys, ds_seq_back and ds_seq_lend skip while ds_kept is set).
 * A patch with an arp of its own takes over as ever. FOLLOWS PATCH (the default): everything as before. ds_arp is the first of the four calls of a load and sets ds_kept for the others */
static uint8_t ds_kept;
static int ds_has_arp(const ds_sound_t *s, const int16_t *ov) { return ov ? ov[0] != 0 : s && (s->flags & DSF_ARP) != 0u; }
/* DUELL 1.3.x (owner 2026-11-18, "HOLD stays"): HOLD is the player's switch (REC): no patch or multi load changes it. On stays on, as the new
 * sound's arp needs it (ARP with its arp running, ALL without: the same as REC sets it, ui_input.c rec_hold_tap); off stays off */
static void hold_keep(track_t *t, int32_t h)
{
    t->p[P_AHOLD] = (int16_t)(h ? (arp_mode(t) != AM_OFF ? 1 : 2) : 0);
}
static void ds_arp(track_t *t, const ds_sound_t *s, const int16_t *ov)
{
    uint32_t k = trk_index(t) % NTRK, i;
    int16_t *a = &t->p[P_AMODE];
    int32_t h = t->p[P_AHOLD];
    ds_kept = (uint8_t)(((mods_keep & MODK_ARP) != 0u) && !ds_has_arp(s, ov));
    if (ds_kept)
        return;
    if (ds_lent[k]) {
        a[P_AHOLD - P_AMODE] = ds_arp_set[k][P_AHOLD - P_AMODE];   /* (1.3.x: HOLD switched since is no change of the arp: the part's own still comes back) */
        if (!memcmp(a, ds_arp_set[k], sizeof ds_arp_set[k]))
            memcpy(a, ds_arp_was[k], sizeof ds_arp_was[k]);
        ds_lent[k] = 0;
    }
    if (ov || s) {
        memcpy(ds_arp_was[k], a, sizeof ds_arp_was[k]);
        for (i = 0; i < 8u; i++)
            a[i] = TP[P_AMODE + i].def;
        if (ov)
            memcpy(a, ov, sizeof ds_arp_set[k]);
        else
            ds_put(s, t->p, 1);
        memcpy(ds_arp_set[k], a, sizeof ds_arp_set[k]);
        ds_lent[k] = 1;
    }
    hold_keep(t, h);                                    /* (1.3.x: HOLD as the player left it) */
}

/* the same for the chord keys (P_CHRD, P_VOIC; DSF_KEYS): a pad may set chord keys. No scale: it is the instrument's (core.h) */
static const uint8_t DS_KEYID[2] = {P_CHRD, P_VOIC};
static uint8_t ds_klent[NTRK];
static int16_t ds_key_was[NTRK][2], ds_key_set[NTRK][2];
static void ds_keys(track_t *t, const ds_sound_t *s, const int16_t *ov)   /* ov: a patch's own CHRD VOIC (as ds_arp) */
{
    uint32_t k = trk_index(t) % NTRK, i;
    if (ds_kept)                                        /* (ARP KEEPS RUNNING and this patch has no arp: the chord keys stay) */
        return;
    if (ds_klent[k]) {
        for (i = 0; i < 2u; i++)
            if (t->p[DS_KEYID[i]] == ds_key_set[k][i])
                t->p[DS_KEYID[i]] = ds_key_was[k][i];
        ds_klent[k] = 0;
    }
    if (ov || s) {
        for (i = 0; i < 2u; i++) {
            ds_key_was[k][i] = t->p[DS_KEYID[i]];
            t->p[DS_KEYID[i]] = TP[DS_KEYID[i]].def;
        }
        if (ov)
            for (i = 0; i < 2u; i++)
                t->p[DS_KEYID[i]] = ov[i];
        else
            ds_put(s, t->p, 2);
        for (i = 0; i < 2u; i++)
            ds_key_set[k][i] = t->p[DS_KEYID[i]];
        ds_klent[k] = 1;
    }
}

/* the engine's default sound pi (sounds.c; pi modulo its count), or INIT for an engine that has none: the sound only
 * (not the steps, not param_kept: the mixer LEVEL stays; but the default sound's TRIM, its loudness, and its arp: ds_arp) */
static void apply_preset_to(track_t *t, uint32_t pi)
{
    uint32_t en = t->eng_req % NENGINES, n = ds_count(en), i;
    const engine_t *e = ENGINES[en];
    const ds_sound_t *s;
    load_begin(t, UNDO_SOUND);
    panic_req |= (uint8_t)(1u << trk_index(t));       /* MONO/POLY may change: release what sounds */
    panic_keep |= (uint8_t)(1u << trk_index(t));      /* (a sound load: ARP KEEPS RUNNING may keep the arp's note list, seq.c) */
    t->user = 0;
    if (t == TSEL)
        sync_reload = 1;
    t->preset = (uint8_t)(n ? pi % n : 0u);
    s = ds_get(en, t->preset);
    for (i = 0; i < P_E0; i++)                        /* INIT: the sound's parameters to their defaults (a preset */
        if (!param_kept_on(t, i))                     /* sounds the same after any edit) */
            t->p[i] = TP[i].def;
    ext_defaults(t);                                  /* .. the extension slots too (ext.h: TWIN, SUB, CYCLE values; a default sound's pairs on top) */
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = e->edit[i].def;
    if (s)
        ds_put(s, t->p, 0);
    ds_arp(t, s, 0);
    ds_keys(t, s, 0);
    if (!ds_kept && !(mods_keep & MODK_SEQ))
        ds_seq_back(t);                               /* (a lent sequencer pattern back: upreset.c; not while the arp or SEQ KEEPS RUNNING) */
    fm6_track_loaded(t);                              /* FM6: the sound's patch (its SLOT) */
    load_end(t);
}

/* INIT: the engine's defaults and its first preset (power-on, INIT SOUND; up to 0.2.23 every engine change did this). With the audio IRQ off: the ISR sees the old engine with
 * its values or the new one with its own (voice.c engine_block), never one with the other's */
static void init_engine_of(track_t *t, uint32_t ei)
{
    const engine_t *e = ENGINES[ei % NENGINES];
    uint32_t i;
    /* a retired engine (core.h ENGI_RETIRED: INIT on such a part, the editor's ENG): ANALOG, its first preset */
    if (!eng_ok(ei % NENGINES))
        ei = 0u;
    e = ENGINES[ei % NENGINES];
    load_begin(t, UNDO_SOUND);
    fm1_irq_off();
    t->eng_req = (uint8_t)(ei % NENGINES);
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = e->edit[i].def;
    apply_preset_to(t, 0);
    fm1_irq_on();
    load_end(t);
}
/* DUELL 0.2.24 (owner): an ENGINE CHANGE (the ENGINE page's K1, the editor's engine list) keeps the sound's common settings: everything below P_E0 (the envelopes, the multimode
 * filter and KEY TRK, the LFOs, the matrix, the sends, INSERT, SAT (DIST), EQ, DUCK, LEVEL / PAN / TRIM, the arp, CHORD) and the slot the sound came from stay as they are; only the
 * engine and its own eight (P_E0..P_E7) change. The eight: the new engine's defaults, except a slot whose label and format match one of the old engine's (a number: CUT, RES, DTN,
 * DRV ..., clamped to the new range; a list: the same list only): that value carries over. Switching back to the engine this part came from in this session puts its eight back as they were
 * (eng_prev: 18 bytes a part). The voices are released (an engine's voice state is its own); FM6 loads the patch its SLOT names. No PERFORM fade (UNDO_ENG: not a sound load) */
static struct { uint8_t eng, ok; int16_t e[8]; } eng_prev[NLIVE];
static int eng_slot_match(const param_desc_t *a, const param_desc_t *b)
{
    if (!a->label || !b->label || a->label[0] == '-' || !str_eq(a->label, b->label) || a->fmt != b->fmt || a->names != b->names)
        return 0;
    return !a->names || (a->min == b->min && a->max == b->max);   /* (a number: clamped to the new range; a list: the same list only) */
}
static void set_engine_of(track_t *t, uint32_t ei)
{
    uint32_t k = trk_index(t) % NLIVE, i, j, old;
    const engine_t *e, *oe;
    int16_t was[8];
    if (!eng_ok(ei % NENGINES))
        ei = 0u;
    ei %= NENGINES;
    old = t->eng_req % NENGINES;
    if (ei == old)
        return;
    e = ENGINES[ei];
    oe = ENGINES[old];
    load_begin(t, UNDO_SOUND | UNDO_ENG);
    {                                                   /* T0227 (owner): the patch stays the one it came from: a default sound's slot becomes the part's slot (t->user), so the
                                                         * name and the slot shown (footer, PATCHES, SAVE's offer) do not turn into the new engine's first sound when preset goes to 0 */
        uint32_t sl = slot_of(t);
        if (!t->user && sl < UP_SLOTS)
            t->user = (uint8_t)(sl + 1u);
    }
    fm1_irq_off();
    memcpy(was, &t->p[P_E0], sizeof was);
    t->eng_req = (uint8_t)ei;
    for (i = 0; i < 8u; i++) {
        int16_t v = e->edit[i].def;
        if (eng_prev[k].ok && eng_prev[k].eng == ei) {       /* back to the engine of before: its own eight as they were */
            v = eng_prev[k].e[i];
        } else {
            for (j = 0; j < 8u; j++)
                if (eng_slot_match(&e->edit[i], &oe->edit[j])) {   /* the same control on both engines: carried over */
                    v = (int16_t)clamp(was[j], e->edit[i].min, e->edit[i].max);
                    break;
                }
        }
        t->p[P_E0 + i] = v;
    }
    eng_prev[k].eng = (uint8_t)old;
    eng_prev[k].ok = 1;
    memcpy(eng_prev[k].e, was, sizeof was);
    panic_req |= (uint8_t)(1u << trk_index(t));        /* (the voices: an engine's state is its own) */
    t->preset = 0;
    if (t == TSEL)
        sync_reload = 1;
    {
        int16_t env[4] = {t->p[P_ATK], t->p[P_DEC], t->p[P_SUS], t->p[P_REL]};
        fm6_track_loaded(t);                            /* FM6: the patch its SLOT names (nothing on the others) */
        if (ei == ENGI_FM6)                             /* (owner 2026-11-29, a user's report: an engine change keeps the AMP ENV, FM6 too: its carriers follow the knobs as they were;
                                                         * only loading an FM6 sound shows its own envelope) */
            t->p[P_ATK] = env[0], t->p[P_DEC] = env[1], t->p[P_SUS] = env[2], t->p[P_REL] = env[3];
    }
    fm1_irq_on();
    load_end(t);
}

static void apply_preset(uint32_t pi) { apply_preset_to(TSEL, pi); }
static void set_engine(uint32_t ei) { set_engine_of(TSEL, ei); }

static void track_defaults(track_t *t)
{
    uint32_t i;
    for (i = 0; i < P_E0; i++)
        t->p[i] = TP[i].def;
    ext_defaults(t);
    track_defaults_steps(t);
}

/* INIT (the SOUND INIT dialog, the INIT page): the engine's defaults and its first preset, then KEY TRK at the new-sound default (0.2.22: a default BASS sound sets 0 itself) */
static void init_sound(void)
{
    init_engine_of(TSEL, TSEL->eng_req);
    TSEL->p[P_KTRK] = TP[P_KTRK].def;
    TSEL->p[P_E2FLT] = 40;                       /* DUELL 1.1 (owner): a NEW / INIT sound has the FILTER ENV to MULTI CUTOFF depth +40 (inaudible at the open cutoff, it works as soon as the cutoff is turned down); a loaded sound keeps its own, so no stored sound changes */
}

/* switch engine (0.2.24: the common settings stay, the engine's own eight to its defaults / carried over). Item 157 (owner): no header message,
 * on no page (it was "ENGINE <name>"): the ENGINE page's card and the footer show the engine */
static void select_engine(uint32_t e)
{
    set_engine(e);
    ui_refresh();
}

/* PATCHES (SPEC 3.6, 0.2.17): ONE list of 128 SLOTS, in slot order #1..#128. A slot is its saved record, else the default sound at that
 * browse position (upreset.c, the slot layer sl_*): there is no other kind of entry, no empty place and no tail. The PRESETS knob, the
 * PATCHES page and MIDI program change all step this list. A part whose sound is in no slot (an engine
 * change, a multi, the editor; or its slot was overwritten) is at no place of it: total is returned (the browser shows "--", a step goes
 * to the first / last entry) */

/* PATCHES > TYPE (KNOB 2): ALL, FAV (favorites.filter, as up to 1.1.5), one category (1.2, Discussion #90: BASS ..
 * OTHER, category.c) or one engine (DUELL: a filter only; the part's engine is not changed): the list mode 0 ALL, 1 FAV,
 * 1 + CAT_* a category, 1 + CAT_N + n the engine at place n of ENGINE_ORDER. The category is kept with the settings in a
 * byte no engine uses (ui_lcat: 0 = none; firmware before reads ALL there, and favorites.filter stays 0 / 1 for it, the
 * editor and backups); the PRESETS knob and page browse that list. The filters look at what the slots hold now */
#define ui_lcat (favorites.defaults[15][11])
#define LIST_N (1u + CAT_N + NENG_SHOWN)                 /* ALL FAV BASS LEAD PAD PLUCK KEYS PERC FX OTHER, then one per engine */
static uint32_t list_mode(void) { return favorites.filter ? 1u : ui_lcat && ui_lcat < LIST_N - 1u ? 1u + ui_lcat : 0u; }
static void list_set(uint32_t m)
{
    pl_pend_on = 0;
    favorites.filter = m == 1u;
    ui_lcat = (uint8_t)(m >= 2u && m < LIST_N ? m - 1u : 0u);
}
static const char *list_name(uint32_t m)
{
    return m == 0u ? "ALL" : m == 1u ? "FAV" : m <= CAT_N ? CAT_NAME[m - 1u] : eng_shown(ENGINES[eng_vis(m - CAT_N - 1u)]->name);
}
/* FAV is the slot's flag (favorites.c: the bits of the 128 slots): it stays through a save and a restore */
static int list_fav(uint32_t k) { return favorite_has(NENGINES, k); }
static int list_keep(uint32_t k)
{
    uint32_t m = list_mode();
    if (m > CAT_N)                                       /* one engine: only its sounds (a filter, nothing is loaded) */
        return sl_engine(k) == eng_vis(m - CAT_N - 1u);
    return m == 1u ? list_fav(k) : m ? sl_cat(k) == m - 1u : 1;
}
/* the category of the sound track t plays: its slot's, else its default sound's (the editor's default) */
static uint32_t track_cat(const track_t *t)
{
    uint32_t s = slot_of(t);
    return s < UP_SLOTS ? sl_cat(s) : preset_cat(t->eng_req % NENGINES, t->preset);
}

/* place of the selected part's slot in the list shown (*total its length); total when its sound is in no slot or not in this TYPE */
static uint32_t preset_pos(uint32_t *total)
{
    uint32_t s = slot_of(TSEL), k, n = 0, pos = 0xFFFFFFFFu;
    for (k = 0; k < UP_SLOTS; k++) {
        if (!list_keep(k)) continue;
        if (k == s) pos = n;
        n++;
    }
    *total = n;
    return pos == 0xFFFFFFFFu ? n : pos;
}
static uint32_t preset_at(uint32_t n)                    /* place n of the list shown -> its slot; UP_SLOTS past the end */
{
    uint32_t k;
    for (k = 0; k < UP_SLOTS; k++)
        if (list_keep(k) && !n--) return k;
    return UP_SLOTS;
}
static void preset_go(uint32_t n);
/* PATCHES (SPEC 3.6): the cursor is the place of the slot the selected part plays; K1 steps on and loads it. */
/* DUELL 0.2.16 (KNOB ACCEL ON): K1 on PATCHES steps the cursor by the turn speed (accel, ui_input.c: x2..x8 over this list of 128 places) and loads
 * ONLY THE SOUND IT ENDS ON: an accelerated step moves the cursor (pl_pend) and loads nothing; the load follows PL_SETTLE_MS after the last step
 * (pl_poll, every frame), so a fast turn never loads the sounds it passes. A single step (a slow turn, KNOB ACCEL OFF) loads at once as before. */
#define PL_SETTLE_MS 150u
static uint16_t pl_pend;                                 /* its place index */
static uint32_t pl_pend_t;                               /* the fm1_ms it loads at */
static int32_t accel(uint32_t role, int32_t s, int32_t range);   /* (ui_input.c) */
static uint32_t pl_cursor(uint32_t *total)               /* place index, 0xFFFFFFFF = the sound is not in this TYPE */
{
    uint32_t n, pos = preset_pos(&n);
    *total = n;
    if (pl_pend_on && pl_pend < n)
        return pl_pend;
    return pos < n ? pos : 0xFFFFFFFFu;
}
static void pl_go(uint32_t i)                            /* place i (< total): its slot loads */
{
    pl_pend_on = 0;
    preset_go(i);
}
static void pl_commit(void)                              /* the waiting place loads now */
{
    uint32_t total;
    if (!pl_pend_on)
        return;
    (void)pl_cursor(&total);
    if (pl_pend < total)
        pl_go(pl_pend);
    pl_pend_on = 0;
}
static void pl_poll(void)                                /* every frame */
{
    if (!pl_pend_on)
        return;
    if (cur_page()->graph != GR_BROWSE || ui.menu)       /* the page was left: the cursor place is dropped, nothing loads */
        pl_pend_on = 0;
    else if ((int32_t)(fm1_ms - pl_pend_t) >= 0)
        pl_commit();
}
/* K1 / PRESETS: role = the knob's accel role, or 0xFF for no acceleration. steps = the signed detents of this read. KNOB ACCEL OFF (or role 0xFF): one place
 * per read in the direction of the turn, loaded at once, round the ends, exactly as before. */
static void pl_step(uint32_t role, int32_t steps)
{
    uint32_t total, cur = pl_cursor(&total);
    int32_t s = steps > 0 ? 1 : -1, t;
    if (!total) {
        ui_message(list_mode() == 1u ? "NO FAVORITES" : "NO SOUNDS IN LIST");
        return;
    }
    if (role != 0xFFu && (ui_prefs & PREF_ACCEL))
        s = accel(role, steps, (int32_t)total);
    if (s == 1 || s == -1 || cur >= total) {
        pl_go(cur >= total ? (s > 0 ? 0u : total - 1u) : (cur + (s > 0 ? 1u : total - 1u)) % total);
        return;
    }
    t = (int32_t)cur + s;                                /* a faster step: no wrap, no load until the turn settles */
    t = t < 0 ? 0 : t >= (int32_t)total ? (int32_t)total - 1 : t;
    pl_pend_on = 1;
    pl_pend = (uint16_t)t;
    pl_pend_t = fm1_ms + PL_SETTLE_MS;
    ui_refresh();
}
/* the slot the cursor is on (also a place a fast turn waits on, pl_pend); UP_SLOTS: none (the list shown is empty, or the part's sound is in no slot of it) */
static uint32_t pl_cursor_slot(void)
{
    uint32_t total, cur = pl_cursor(&total);
    return cur < total ? preset_at(cur) : UP_SLOTS;
}

/* FAV of the selected part's slot (a sound in no slot has no flag: the card says NO SLOT) */
static int preset_favorite(void)
{
    uint32_t s = slot_of(TSEL);
    return s < UP_SLOTS && list_fav(s);
}
static void preset_mark(int on)
{
    uint32_t s = slot_of(TSEL);
    if (s >= UP_SLOTS) {
        ui_message("NO SLOT");
        return;
    }
    if (favorite_set(NENGINES, s, on)) {
        ui_refresh();
        settings_save();
    }
}

/* the pattern the selected track's sound suggests: its slot in the SAVE > PATTERNS list (a default preset's PAT(n) =
 * slot n), or -1 (a user sound's own pattern is not in the list) */
static int32_t preset_pat_hint(void)
{
    return -1;                                          /* (DUELL's default sounds suggest no pattern: sounds.c) */
}

static void preset_hinted(void)                     /* after a sound load: SAVE > PATTERNS starts at the suggested pattern */
{
    int32_t h;
    if ((h = preset_pat_hint()) >= 0)
        ui.ppick = (uint8_t)h;
    ui_refresh();
}

static void preset_go(uint32_t n)                    /* load place n of the list shown into the selected track (the sound only) */
{
    uint32_t k = preset_at(n);
    if (k < UP_SLOTS)
        sl_load(k);
    preset_hinted();
}

/* DUELL (SPEC 4.2a): a PROGRAM CHANGE midi_control.c midi_pc queued, run here in the main loop. A multi: the MULTI page's
 * LOAD (project_load: both parts, each MORPH at A with its End B, every note off, playing goes on), an empty slot nothing.
 * A sound for part pi: program n = patch slot n (#n + 1), bank 0 and bank 1 alike (0.2.17: one list of slots; the banks were two lists before);
 * whatever TYPE the PATCHES page shows (a program number must not move with a browsing filter); loaded as the PRESETS knob loads it
 * (load_begin / load_end: the part's notes off, an engine change fades, the MORPH at A from the new sound), the part's other settings kept,
 * the selection too (the load's functions work on the selected part: it is pointed at pi for the load only).
 * Item 157 (owner): the header says what was loaded, in the title's place, face and baseline (ui_draw.c head_title_msg), for the 40 frames of every
 * message, on every page: a sound "#NN NAME" in the part's colour with an arrow (part 1: at its left, pointing left; part 2: at its right, pointing
 * right); a multi "LOADED M05" (multi.c project_load, pc_multi) in the title's white. Never an engine name */
static uint8_t pc_multi;                             /* 1 while pc_recall runs a multi load (multi.c: its LOADED message in the title's face) */
static void sound_label(const track_t *t, char *b);  /* (ui_draw.c: "#12 FOLD BASS") */
static void pc_recall(uint32_t pi, uint32_t prog, uint32_t bank)
{
    uint32_t was = song.sel;
    if (pi == PCQ_MULTI) {
        if (prog < MU_SLOTS && project_used(prog)) {
            pc_multi = 1;
            project_load(prog);
            pc_multi = 0;
        }
        return;
    }
    if (pi >= NSHOWN || bank > 1u || prog >= UP_SLOTS)
        return;
    song.sel = (uint8_t)pi;
    if (sl_load(prog)) {
        char b[24];
        sound_label(TSEL, b);
        ui_say(pi ? MSG_PC2 : MSG_PC1, b);
    }
    song.sel = (uint8_t)was;
    sync_reload = 1;
    ui_refresh();
}
static void pc_poll(void)                            /* every main-loop pass: the recalls waiting, in order */
{
    while (pcq_r != pcq_w) {
        uint32_t q = pcq_buf[pcq_r % PCQ_N];
        pcq_r = (uint8_t)(pcq_r + 1u);
        pc_recall(q & 0xFFu, (q >> 8) & 0x7Fu, q >> 16);
    }
}

static void preset_step(int32_t direction)
{
    uint32_t total, cur = preset_pos(&total);
    if (!total) { ui_message(list_mode() == 1u ? "NO FAVORITES" : "NO SOUNDS IN LIST"); return; }
    preset_go(cur >= total ? (direction > 0 ? 0 : total - 1) :
              (cur + (direction > 0 ? 1u : total - 1u)) % total);
}

/* Seven display rows. FAV and a category use a bounded window, not a repeating carousel.
 * Return total for an empty row; a current sound not in the list shows the start. */
static uint32_t preset_visible(uint32_t cur, uint32_t total, uint32_t row)
{
    uint32_t first, last;
    if (!total || row >= 7u) return total;
    if (!list_mode())
        return (cur + total * 4u + row - 3u) % total;
    first = cur < total && cur > 3u ? cur - 3u : 0u;
    last = total > 7u ? total - 7u : 0u;
    if (first > last) first = last;
    return first + row < total ? first + row : total;
}

/* select track i (KNOB 1 on TRACKS, the editor): its sound, pages and pattern from now on */
#if SMK_SCREEN
static int smk_twin_page(const page_t *pg);            /* (smk_screen.c) */
static int smk_stack_page(const page_t *pg);
/* the SMK-37's stacked pages (owner 2026-11-18: SEQUENCER, PARAMETER LOCKS, PATCHES, PATTERNS, TOOLS show both parts, part 1 above, part 2 below): each part keeps its own
 * step cursor, lock row and pattern pick; the live ui fields are the selected part's, the other part's wait here (smk_screen.c smk_stack_draw shows them) */
typedef struct {
    uint8_t cursor, bank, ev_step, ev_id, ev_vel, ppick;
    uint16_t ev_row, ev_keep;
} smk_sq_t;
static smk_sq_t smk_sq[2];
static void smk_sq_put(smk_sq_t *q)
{
    q->cursor = ui.cursor; q->bank = ui.bank; q->ev_step = ui.ev_step; q->ev_id = ui.ev_id;
    q->ev_vel = ui.ev_vel; q->ppick = ui.ppick; q->ev_row = ui.ev_row; q->ev_keep = ui.ev_keep;
}
static void smk_sq_get(const smk_sq_t *q)
{
    ui.cursor = q->cursor; ui.bank = q->bank; ui.ev_step = q->ev_step; ui.ev_id = q->ev_id;
    ui.ev_vel = q->ev_vel; ui.ppick = q->ppick; ui.ev_row = q->ev_row; ui.ev_keep = q->ev_keep;
}
#endif
static void track_select(uint32_t i)
{
    if (i >= NSHOWN || i == song.sel)             /* (tracks 3, 4: hidden) */
        return;
#if SMK_SCREEN
    pl_commit();                                  /* (a patch waiting to load is the part's being left) */
    smk_sq_put(&smk_sq[song.sel & 1u]);
    song.sel = (uint8_t)i;
    ui.entry_open = 0;
    ui.hot_t = 0;
    smk_sq_get(&smk_sq[i & 1u]);
    sync_reload = 1;
    if (!smk_twin_page(cur_page()) && !smk_stack_page(cur_page()) && !cur_page()->g8)
        ui.force = 1;                             /* (a page that shows both parts redraws what changed only: the whole screen drawn again flickered, owner 2026-11-19) */
    return;
#endif
    song.sel = (uint8_t)i;
    ui.entry_open = 0;
    ui.hot_t = 0;
    ui.ev_keep = 0;                              /* (PARAMETER LOCKS: a row kept at its default was the other track's) */
    ui.cursor = 0;
    ui.bank = 0;
    sync_reload = 1;
    ui.force = 1;
}

#include "ui_events.c"                            /* SEQ > PARAMETER LOCKS: locks, events, CHANCE, RATCH as a list (an action page) */
#include "midi_learn.c"                           /* MIDI LEARN (1.5): GLO + D4, a knob, a CC */

/* ---------------------------------------------------- action pages --- */
/* Pages whose purpose is an action (SAVE > USER, PATTERNS, PROJECT, TOOLS, SEQ > PARAMETER LOCKS): the knobs pick,
 * OCT+ does it, OCT- cancels the picked action or goes HOME (ui_input.c). There OCT- / OCT+ do not
 * shift the octave */
static int go_id(uint32_t id) { return id == G_LOAD || id == G_SAVE || id == G_CLRSEQ || id == G_INITSND; }

static uint32_t act_cols(void)                   /* the columns that are actions, a bit each; 0 = not such a page */
{
    const page_t *pg = cur_page();
    uint32_t c, m = 0;
    if (pg->graph == GR_EVENTS) return 16u;     /* PARAMETER LOCKS: no knob is an action; OCT+ by the row (ev_oct) */
    if (pg->graph == GR_TOOLS) return up_count() ? 7u : 3u;   /* CLEAR (the pattern), INIT (the sound), RESTORE (all slots; none when none holds a saved sound) */
    if (pg->graph == GR_PATS)
        return 6u;                               /* LOAD SAVE (K2, K3: a pattern slot P1..P16) */
    if (pg->graph == GR_SLOTS)
        return 6u;                               /* LOAD SAVE (K2, K3: a multi M01..M16) */
    if (pg->scope == SC_GLOBAL)
        for (c = 0; c < 4u; c++)
            if (go_id(pg->id[c]))
                m |= 1u << c;
    return m;
}

/* the action OCT+ does: its column + 1, 0 = none picked yet (PATTERNS: LOAD until another is picked) */
static uint32_t act_col(void)
{
    if (cur_page()->graph == GR_EVENTS) return 5u;
    return cur_page()->graph == GR_PATS && !ui.act ? 2u : ui.act;
}

static const char *act_name(uint32_t c)          /* column c's action (the footer hint) */
{
    uint32_t id = cur_page()->id[c & 3u];
    if (cur_page()->graph == GR_EVENTS) return ev_act_name();
    if (cur_page()->graph == GR_TOOLS) {
        static const char *const actions[] = {"CLEAR", "INIT", "RESTORE", ""};
        return actions[c & 3u];
    }
    if (cur_page()->graph == GR_PATS || cur_page()->graph == GR_SLOTS)
        return c == 2u ? "SAVE" : "ON";   /* K2 LOAD, K3 SAVE */
    return id == G_CLRSEQ ? "CLEAR" : id == G_INITSND ? "INIT" : id == G_LOAD ? "ON" : "SAVE";
}

/* the picked action would do something now (OCT+ breathes): another pattern, a saved slot, stopped for
 * a flash write, steps to clear */
static int act_ready(void)
{
    uint32_t c = act_col(), s = song.sel, id;
    if (!c--)
        return 0;
    if (cur_page()->graph == GR_EVENTS) return ev_act_ready();
    if (cur_page()->graph == GR_TOOLS)                  /* one case per column: CLEAR PAT, INIT, RESTORE ALL */
        return c == 0u ? !seq_is_empty(TSEL) || motion_count(TSEL) : c == 1u ? 1 : up_count() > 0u;
    if (cur_page()->graph == GR_PATS) {                 /* LOAD: another pattern; SAVE: any slot */
        if (c == 2u) return 1;
        return pat_last[s] != pat_pick() + 1u || steps_sig(TSEL) != pat_sig[s];
    }
    if (cur_page()->graph == GR_SLOTS)                  /* MULTI: LOAD a used one (playing too), SAVE stopped */
        return c == 2u ? !song.playing : project_used((uint32_t)song.g[G_SLOT] - 1u);
    id = cur_page()->id[c & 3u];
    if (id == G_LOAD)
        return project_used((uint32_t)song.g[G_SLOT] - 1u);
    if (id == G_SAVE)
        return !song.playing;
    if (id == G_CLRSEQ)
        return !seq_is_empty(TSEL);
    return 1;
}
