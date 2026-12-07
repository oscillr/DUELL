/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FELUCCA: one compilation unit (the HAL is header-only). Each file uses what the files above it
 * define, so the order matters. */

/* ---------------------------------------------------- build options --- */
/* build.py: FELUCCA_<NAME>=0 / 1 in the environment overrides these. Elsewhere: FELUCCA_ICONS (icons.c, the parameter icons; on by default),
 * FELUCCA_OTA_RAMONLY (ota.c). */
#ifndef FELUCCA_FLASH
#define FELUCCA_FLASH 1          /* flash driver + storage.c: settings, projects, user presets */
#endif
#ifndef FELUCCA_OTA
#define FELUCCA_OTA 1            /* M-UPGRADE update entry and the editor SysEx; needs FELUCCA_FLASH */
#endif
#ifndef FELUCCA_OTA_DRYRUN
#define FELUCCA_OTA_DRYRUN 0     /* 1 = stage, ask "success", then undo: no record, no reset */
#endif
#ifndef FELUCCA_CDC              /* USB CDC-ACM serial console (console.c): developer builds only (memory trim 1). The product has no console: no console.c, no CDC function in the
                                  * USB descriptors, no cdc_out / cdc_in rings (2.3 KB of RAM), no MENU > USB SERIAL row. USB-MIDI, USB audio, the editor and the updater do not use it. */
#if (defined(DUELL_BENCH) && DUELL_BENCH) || (defined(DUELL_TEST_MODE) && DUELL_TEST_MODE)
#define FELUCCA_CDC 1            /* DUELL_BENCH / DUELL_TEST_MODE builds (the bench suite's runner and `memr` need the console) */
#else
#define FELUCCA_CDC 0
#endif
#endif
#ifndef FELUCCA_UAC
#define FELUCCA_UAC 1            /* USB audio input: the master output, 16-bit stereo 44.1 kHz (usb.c) */
#endif
#ifndef FELUCCA_UAC_TONE
#define FELUCCA_UAC_TONE 0       /* bench: the USB input sends test triangles instead of the music */
#endif
#ifndef FELUCCA_UART
#define FELUCCA_UART 1           /* TRS MIDI IN on UART1 / PH8 */
#endif
#ifndef FELUCCA_USB_HOST
#define FELUCCA_USB_HOST 1       /* DUELL 1.4: MENU > MIDI > USB HOST, a USB-MIDI keyboard or controller on the unit's port (usb.c, usb_host.c) */
#endif
#ifndef DUELL_RAMPLACE
#define DUELL_RAMPLACE 0         /* DUELL two-core stage 1a (developer builds, env DUELL_RAMPLACE=1 for build.py): part 2's voice code in RAM (ramplace.c) */
#endif
#ifndef FELUCCA_ID
#define FELUCCA_ID "FM-1_900"    /* package identity (build.py: the .fwsc marker string) */
#endif
#ifndef DUELL_TWOCORE
#define DUELL_TWOCORE 0          /* DUELL: the second core shares the voices of both parts (the voice split, twocore_run.c; 0 here, build.py sets 1) */
#endif
#ifndef DUELL_VELO
#define DUELL_VELO 0             /* DUELL: key velocity and aftertouch from the keys (sense.c, docs/design/VELO_STUDY.md; developer builds until the recording tunes sense_cal.h) */
#endif
#ifndef DUELL_VELO_CAPTURE
#define DUELL_VELO_CAPTURE 0     /* DUELL developer build ONLY (tools/build.py: env DUELL_VELO_CAPTURE=1 with FELUCCA_CDC=1; never with --release): the raw key readings over the USB serial console (velocap.h, velocap.c, docs/VELO_CSV.md) */
#endif
#if BOARD_SMK37 && DUELL_VELO
#error "BOARD_SMK37: the FM-1's key sensing (DUELL_VELO) does not apply; the SMK's keys have their own velocity (smk_input.h)"
#endif
#if DUELL_VELO_CAPTURE && !(DUELL_VELO && FELUCCA_CDC)
#error "DUELL_VELO_CAPTURE is a developer build: it needs DUELL_VELO and the USB serial console (FELUCCA_CDC=1, which no release build has)"
#endif
#include "duell_version.h"       /* generated from the VERSION file (tools/gen_version.py) */
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION DUELL_VERSION_STR /* "DUELL 0.MINOR.BUILD beta": shown in the splash, ABOUT, INFO, the console and the editor */
#endif
#if FELUCCA_OTA && !FELUCCA_FLASH
#error "FELUCCA_OTA needs FELUCCA_FLASH"
#endif

/* FM-1 Big Screen (Patrick F. Kellogg, MIT: fm1bs_mirror.c, fm1bs_panel.c, screen_mirror.c; owner 2026-12-06): while an app asks
 * (F0 7D 'F' 'S' 00 F7, about once a second: FM-1 Live, FM-1 Big Screen), the screen goes out over USB SysEx. On the FM-1 the panel's
 * lights go with it, and the app may turn the knobs, set MASTER and press buttons and keys as a finger would (nothing blocked, owner
 * 2026-12-06). On the SMK-37 the screen only: the protocol knows the FM-1's panel (14 buttons, 27 keys), not the SMK's.
 * Silent with nobody asking: a DAW on the same port never sees a byte. FM1_BIG_SCREEN=0 leaves it out; it needs FELUCCA_OTA (its SysEx). */
#ifndef FM1_BIG_SCREEN
#define FM1_BIG_SCREEN FELUCCA_OTA
#endif
#if FM1_BIG_SCREEN
#include <stdint.h>
#if BOARD_SMK37
#define FM1BS_NO_PANEL 1                      /* the screen only (above) */
#else
#define FM1BS_MASTER 1
#define FM1BS_GLOW(c) (fm1_led_dim[c] | fm1_led_breath[c] | fm1_led_mid[c])   /* the softer lights, sent apart from the lit ones */
#define FM1BS_HELD 1
static volatile uint8_t fm1bs_held_raw[16];   /* the app's presses, per column, ORed into the key scan (hal/fm1_input.h) */
static int32_t fm1bs_master = -1, fm1bs_master_pot = -1;   /* MASTER from the app until the real knob moves (fm1bs_panel.c) */
#endif
#define FM1BS_BUFFER sizeof(project_t)        /* the screen's send buffer: project.c's 3 KB proj_scratch, lent between its uses (owner 2026-12-07, "borrow the
                                                 * 3 KB buffer": the slower mirror's 256 B broke big drawings on a slow link; the RAM keeps its 4 KB margin) */
#define SM_BUFFER_AT (void *)&proj_scratch_mem
#define FM1BS_CHUNK 40u                       /* a row converted 40 pixels at a time (fm1bs_mirror.c), not the whole 240 at once: 80 B of RAM; at most 3 messages, inside the 256 B buffer */
#define FM1BS_NAME DUELL_VERSION_STR          /* (the firmware's name) */
#define FM1BS_SOUND ""                        /* the sound's name to the app: none (owner 2026-12-07: FM-1 Live wrote the name it was given over the screen's header) */
/* The MORPH lines (owner 2026-12-07: their motion over USB made the app slow and looked bad): the app gets the picture
 * once, when the page opens or the whole screen is redrawn; after that it stays still there, and moves on the unit only.
 * fm1bs_still: the picture of page pg is about to be drawn (force: a whole-screen draw); fm1bs_quiet keeps it from the app */
static uint8_t fm1bs_quiet;
static const void *fm1bs_still_pg;
#define FM1BS_QUIET fm1bs_quiet
/* The screen reader (announce.c) drops a message that finds no room in the USB queue, and the screen kept it full: FM-1 Live's
 * Play page (the knob's name and value, huge) got almost nothing (owner's test 2026-12-07). While a reader listens, the screen
 * leaves room for one whole SAY (ANN_MAX) */
#if DUELL_PANEL_OUT
#define FM1BS_KEEP (ann_on() || po_on() ? (ANN_MAX + 9u) / 3u + 1u : 0u)   /* (and PANEL OUT's, smaller) */
#else
#define FM1BS_KEEP (ann_on() ? (ANN_MAX + 9u) / 3u + 1u : 0u)
#endif
static void fm1bs_still(const void *pg, int force) { fm1bs_quiet = !force && pg && fm1bs_still_pg == pg; fm1bs_still_pg = pg; }
static void fm1bs_service(void);   /* fm1bs_mirror.c */
static void fm1bs_redraw(void);   /* the whole screen again: at the end of this file */
#endif

/* ------------------------------------------------------------- HAL --- */
#include <stdint.h>
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#if BOARD_SMK37
#include "smk_input.h"            /* the SMK-37's keys, buttons, encoders, pads, faders, wheels and button LEDs (fm1_adc.h's names too) */
#include "fm1_timer.h"
#include "fm1_audio.h"
#else
#include "fm1_input.h"
#include "fm1_timer.h"
#include "fm1_audio.h"
#include "fm1_adc.h"
#ifdef FM1BS_MASTER
/* MASTER set from the app (fm1bs_panel.c) until the real knob moves */
static int32_t fm1bs_adc_read(uint32_t ch)
{
    int32_t v = fm1_adc_read(ch);
    if (ch != FM1_ADC_MASTER || fm1bs_master < 0 || v < 0)
        return v;
    if (fm1bs_master_pot < 0)
        fm1bs_master_pot = v;
    else if (v > fm1bs_master_pot + 24 || v < fm1bs_master_pot - 24) {
        fm1bs_master = -1;
        return v;
    }
    return fm1bs_master;
}
#define fm1_adc_read fm1bs_adc_read
#endif
#endif
#define FM1_LCD_BL_LATE 1        /* item 163: the backlight on only after the panel's first black frame (lcd.c lcd_init); the loader keeps 0 */
#include "fm1_lcd_hw.h"
#if DUELL_TWOCORE
#include "fm1_core1.h"           /* the second core's start, entry and waiting loop; the hal of twocore.h */
#endif
#ifndef BOARD_SMK37               /* a hal without DUELL's board switches (an imitated FM-1, e.g. the Firmware Hub's VIBE FM converter): the FM-1 */
#define BOARD_SMK37 0
#endif
#ifndef SMK_SCREEN                /* (hal/fm1_cc.h sets both on the unit) */
#define SMK_SCREEN BOARD_SMK37
#endif
#include "felucca_tables.h"      /* generated by build.py (tools/gen_tables.py) */

/* ----------------------------------------------------- base, display --- */
#include "libc.c"
#include "lcd.c"
#include "gfx.c"

/* ----------------------------------------------------------- sound --- */
#include "core.h"
#if DUELL_TWOCORE
#include "twocore.c"             /* the hand-over's words and core 0's side (docs/TWOCORE_STAGE1.md) */
#endif
#if DUELL_VELO
#include "sense.c"               /* key velocity and aftertouch: the state machine, the mapping, the calibration (plain C; the scan tick calls it) */
#endif
#if DUELL_RAMPLACE
#include "ramplace.c"            /* the RAM ranges' start-up copy and check (main.c, ABOUT: ui_menu.c) */
#endif
#include "engines.c"             /* dsp.c, the eng_*.c files, the default patterns */
#include "params.c"
#include "mod.c"               /* the modulation matrix, used by voice.c and fx.c */
#include "morph.c"               /* DUELL MORPH: the ends, the fader's blend (its hook: fx.c mix_block, voice.c) */
#include "voice.c"
#include "slicer.c"              /* the 2.9 ms gain ramp (SL_*); the SLICER insert and the FX layer's buffer are removed */
#include "fx.c"
#include "budget.c"             /* the NOTES budget (reads the master and bus settings of fx.c)*/

/* ------------------------------------------------- MIDI, sequencer --- */
#define SXQ 128u                 /* DUELL 1.4: the SysEx send queue holds a whole screen reader SAY ((ANN_MAX + 9) / 3 packets; the loader keeps 64).
                                  * FM-1 Big Screen shares it (~25 KB/s; Patrick's 512 gives ~67 KB/s but its 1.5 KB of RAM is not there: owner 2026-12-06, "slower mirror") */
#include "usb.c"
/* DUELL 1.4: the screen reader (announce.c, included by ui.c; fm1-reader INTEGRATION.md section 2). The unit sends nothing until a reader page
 * says HELLO over USB, and stops 5 s after the last one */
#define ANN_HOOKED 1
#define ANN_NAME DUELL_VERSION_STR       /* the HELLO answer */
#include "ann_words.h"                             /* ANN_WORDS_URL: the link to the words file (tools/gen_words.py from firmware/words.tsv) */
static int ann_wire_send(const uint8_t *p, uint32_t n)   /* one whole message, never waits: no room (nobody reading), not sent */
{
#if FELUCCA_OTA
    if (!usb.config || SXQ - (so_w - so_r) < (n + 2u) / 3u)
        return -1;
    return ota_wire_send(p, n);
#else
    (void)p;
    (void)n;
    return -1;
#endif
}
#if FELUCCA_OTA && !BOARD_SMK37
/* DUELL 1.5.6 (owner 2026-12-07): PANEL OUT (PolarPatch, MIT, panel_out.c as published): the buttons and keys
 * held, the octave and each knob turned, to an app that draws the FM-1's panel (FM-1 Live). Silent until an app asks; it only reports.
 * The FM-1's panel only (its button ids are the protocol's) */
#define DUELL_PANEL_OUT 1
#define PO_NAME DUELL_VERSION_STR
static int po_wire_send(const uint8_t *p, uint32_t n) { return ann_wire_send(p, n) ? -1 : 0; }   /* (no room: not sent, again next pass) */
#include "panel_out.c"
#else
#define DUELL_PANEL_OUT 0
#endif
#if FELUCCA_UART
#include "midi_uart.c"
#endif
#include "seq.c"
#include "audio.c"

/* -------------------------------------------------------------- UI --- */
#include "panel.c"
#include "ui.c"
#include "menu_items.c"          /* MENU's rows and settings (ui_menu.c, editor_menu.c) */
#include "icons.c"               /* parameter icons (FELUCCA_ICONS), used by ui_draw.c */
#include "ui_graph.c"
#include "twin_graph.c"            /* the TWIN FILTER's graph for the pages (cloud job E): uses ui_graph.c's filter helpers */
#include "ui_draw.c"
#include "ui_menu.c"
#include "ui_input.c"
#include "ui_layer.c"              /* the quick layers (FX GLO SCL EDIT REC held; SEQ TOOLS: ui_tools.c) */
#if BOARD_SMK37
#include "smk_ui.c"                /* the SMK-37's controls: K1..K8, PATCH, < >, CHORD, KNOB BANK, faders, button and pad LEDs */
#endif

/* --------------------------------------------- storage, update, editor --- */
#if FELUCCA_FLASH
#if defined(DUELL_RAMPLACE) && DUELL_RAMPLACE && !BOARD_SMK37   /* (the SMK-37: no key LEDs to keep through an erase) */
#define FL_LED_STEPS 1                  /* (2026-11-07) the LEDs keep their picture through an erase (hal/fm1_flash.h fl_erase4k_led; in range Z, tools/ram_fns_z.py) */
#endif
#include "fm1_flash.h"
#if FL_LED_STEPS && !defined(FL_LED_FR)   /* a flash hal without the LED-keeping erase (the Hub's VIBE FM converter): the panel drops out for an erase, as before */
#undef FL_LED_STEPS
#define FL_LED_STEPS 0
#endif
#include "storage_hw.c"
#include "storage.c"
#endif
#define ERASE_FEED() fm1_wdt_feed()   /* erase_data.c (via project.c): the watchdog fed between the erases */
#include "upreset.c"             /* user presets (RAM mirror; flash with FELUCCA_FLASH) */
#include "project.c"
#if FELUCCA_OTA
#define OTA_SCRATCH (proj_wire_u.raw)        /* (2026-11-08) the update's staging buffers share the main loop's scratch (ota.c ota_stage) */
_Static_assert(sizeof proj_wire_u.raw >= 0x800u, "the update's staging buffers fit the scratch");
#include "ota.c"
#include "ota_hw.c"
#include "editor.c"              /* web editor SysEx (needs the OTA SysEx plumbing) */
static void ann_poll(void)       /* DUELL 1.4: a screen reader's SysEx (announce.c), taken before the editor and the updater look */
{
    const uint8_t *p;
    uint32_t n;
    if (ota_frame_get(&p, &n) && (ann_frame(p, n, fm1_ms)
#if DUELL_PANEL_OUT
                                  || po_frame(p, n, fm1_ms)          /* (PANEL OUT's HELLO, BYE, STATE) */
#endif
                                  ))
        ota_frame_done();
}
#endif
#if FELUCCA_CDC
#include "console.c"
#if DUELL_VELO_CAPTURE
#include "velocap.c"            /* developer capture build: the readings' main-loop side (never in a release or normal build) */
#endif
#endif
#include "master.c"              /* the MASTER pot (#137: read before the audio starts) */
#include "bootguard.h"          /* the boot guard's rules (main.c; tests/bootguard_test.c runs the same lines) */
#if FM1_BIG_SCREEN
#include "fm1bs_mirror.c"        /* FM-1 Big Screen (MIT) */
#endif
#include "main.c"

/* ------------------------------------------------- DUELL BENCH (bench builds only) --- */
/* MENU > SYSTEM > BENCH (DUELL_BENCH=1, docs/BENCH_GUIDE.md). Last in the unit and in sections of their own (the linker scripts put them after
 * everything else), so the normal build's data, its hot RAM block and the RAM ranges keep their places and every function its size (only the
 * code after the UI hooks moves a few bytes); a normal build has none of it */
#if DUELL_BENCH
/* every function, table and variable of the bench in a section of its own (clang 4 has no '#pragma clang section'): the linker scripts put them
 * after everything else, and a global with a section is never merged with the others (LLVM's GlobalMerge), so the normal code and data keep
 * their shape */
#define BENCH_FN __attribute__((section(".bench_text"), noinline))   /* (never inlined into the normal code: its functions keep their size) */
#define BENCH_RO __attribute__((section(".bench_rodata")))
#define BENCH_BSS __attribute__((section(".bench_bss")))
#include "bench.c"
#endif
#if FM1_BIG_SCREEN
static void fm1bs_redraw(void) { ui.force = 1; }   /* FM-1 Big Screen: a new viewer gets the whole screen */
#endif
