/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */

#ifndef FELUCCA_FLASH
#define FELUCCA_FLASH 1
#endif
#ifndef FELUCCA_OTA
#define FELUCCA_OTA 1
#endif
#ifndef FELUCCA_OTA_DRYRUN
#define FELUCCA_OTA_DRYRUN 0
#endif
#ifndef FELUCCA_CDC
#if (defined(DUELL_BENCH) && DUELL_BENCH) || (defined(DUELL_TEST_MODE) && DUELL_TEST_MODE)
#define FELUCCA_CDC 1
#else
#define FELUCCA_CDC 0
#endif
#endif
#ifndef FELUCCA_UAC
#define FELUCCA_UAC 1
#endif
#ifndef FELUCCA_UAC_TONE
#define FELUCCA_UAC_TONE 0
#endif
#ifndef FELUCCA_UART
#define FELUCCA_UART 1
#endif
#ifndef FELUCCA_USB_HOST
#define FELUCCA_USB_HOST 1
#endif
#ifndef DUELL_RAMPLACE
#define DUELL_RAMPLACE 0
#endif
#ifndef FELUCCA_ID
#define FELUCCA_ID "FM-1_900"
#endif
#ifndef DUELL_TWOCORE
#define DUELL_TWOCORE 0
#endif
#ifndef DUELL_VELO
#define DUELL_VELO 0
#endif
#ifndef DUELL_VELO_CAPTURE
#define DUELL_VELO_CAPTURE 0
#endif
#if BOARD_SMK37 && DUELL_VELO
#error "BOARD_SMK37: the FM-1's key sensing (DUELL_VELO) does not apply; the SMK's keys have their own velocity (smk_input.h)"
#endif
#if DUELL_VELO_CAPTURE && !(DUELL_VELO && FELUCCA_CDC)
#error "DUELL_VELO_CAPTURE is a developer build: it needs DUELL_VELO and the USB serial console (FELUCCA_CDC=1, which no release build has)"
#endif
#include "duell_version.h"
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION DUELL_VERSION_STR
#endif
#if FELUCCA_OTA && !FELUCCA_FLASH
#error "FELUCCA_OTA needs FELUCCA_FLASH"
#endif

#ifndef FM1_BIG_SCREEN
#define FM1_BIG_SCREEN FELUCCA_OTA
#endif
#if FM1_BIG_SCREEN
#include <stdint.h>
#if BOARD_SMK37
#define FM1BS_NO_PANEL 1
#else
#define FM1BS_MASTER 1
#define FM1BS_GLOW(c) (fm1_led_dim[c] | fm1_led_breath[c] | fm1_led_mid[c])
#define FM1BS_HELD 1
static volatile uint8_t fm1bs_held_raw[16];
static int32_t fm1bs_master = -1, fm1bs_master_pot = -1;
#endif
#define FM1BS_BUFFER sizeof(project_t)
#define SM_BUFFER_AT (void *)&proj_scratch_mem
#define FM1BS_CHUNK 40u
#define FM1BS_NAME DUELL_VERSION_STR
#define FM1BS_SOUND ""
static uint8_t fm1bs_quiet;
static const void *fm1bs_still_pg;
#define FM1BS_QUIET fm1bs_quiet
static void fm1bs_still(const void *pg, int force) { fm1bs_quiet = !force && pg && fm1bs_still_pg == pg; fm1bs_still_pg = pg; }
static void fm1bs_service(void);
static void fm1bs_redraw(void);
#endif

#include <stdint.h>
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#if BOARD_SMK37
#include "smk_input.h"
#include "fm1_timer.h"
#include "fm1_audio.h"
#else
#include "fm1_input.h"
#include "fm1_timer.h"
#include "fm1_audio.h"
#include "fm1_adc.h"
#ifdef FM1BS_MASTER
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
#define FM1_LCD_BL_LATE 1
#include "fm1_lcd_hw.h"
#if DUELL_TWOCORE
#include "fm1_core1.h"
#endif
#ifndef BOARD_SMK37
#define BOARD_SMK37 0
#endif
#ifndef FM1_IN_LOCK
#define fm1__lock() 0u
#define fm1__unlock(v) ((void)(v))
#endif
#ifndef SMK_SCREEN
#define SMK_SCREEN BOARD_SMK37
#endif
#include "felucca_tables.h"

#include "libc.c"
#include "lcd.c"
#include "gfx.c"

#include "core.h"
#if DUELL_TWOCORE
#include "twocore.c"
#endif
#if DUELL_VELO
#include "sense.c"
#endif
#if DUELL_RAMPLACE
#include "ramplace.c"
#endif
#include "engines.c"
#include "params.c"
#include "mod.c"
#include "morph.c"
#include "voice.c"
#include "slicer.c"
#include "fx.c"
#include "budget.c"

#define SXQ 128u
#include "usb.c"
#define ANN_HOOKED 1
#define ANN_NAME DUELL_VERSION_STR
#include "ann_words.h"
static int ann_wire_send(const uint8_t *p, uint32_t n)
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
#define DUELL_PANEL_OUT 1
#define PO_NAME DUELL_VERSION_STR
static int po_wire_send(const uint8_t *p, uint32_t n) { return ann_wire_send(p, n) ? -1 : 0; }
#include "panel_out.c"
#else
#define DUELL_PANEL_OUT 0
#endif
#if FM1_BIG_SCREEN
#if DUELL_PANEL_OUT
#define FM1BS_KEEP (ann_on() || po_on() ? (ANN_MAX + 9u) / 3u + 1u : 0u)
#else
#define FM1BS_KEEP (ann_on() ? (ANN_MAX + 9u) / 3u + 1u : 0u)
#endif
#endif
#if FELUCCA_UART
#include "midi_uart.c"
#endif
#include "seq.c"
#include "audio.c"

#include "panel.c"
#include "ui.c"
#include "menu_items.c"
#include "icons.c"
#include "ui_graph.c"
#include "twin_graph.c"
#include "ui_draw.c"
#include "ui_menu.c"
#include "ui_input.c"
#include "ui_layer.c"
#if BOARD_SMK37
#include "smk_ui.c"
#endif

#if FELUCCA_FLASH
#if defined(DUELL_RAMPLACE) && DUELL_RAMPLACE && !BOARD_SMK37
#define FL_LED_STEPS 1
#endif
#include "fm1_flash.h"
#if FL_LED_STEPS && !defined(FL_LED_FR)
#undef FL_LED_STEPS
#define FL_LED_STEPS 0
#endif
#include "storage_hw.c"
#include "storage.c"
#endif
#define ERASE_FEED() fm1_wdt_feed()
#include "upreset.c"
#include "project.c"
#if FELUCCA_OTA
#define OTA_SCRATCH (proj_wire_u.raw)
_Static_assert(sizeof proj_wire_u.raw >= 0x800u + 640u, "the update's staging buffers fit the scratch");
#include "ota.c"
#include "ota_hw.c"
#include "editor.c"
static void ann_poll(void)
{
    const uint8_t *p;
    uint32_t n;
    if (ota_frame_get(&p, &n) && (ann_frame(p, n, fm1_ms)
#if DUELL_PANEL_OUT
                                  || po_frame(p, n, fm1_ms)
#endif
                                  ))
        ota_frame_done();
}
#endif
#if FELUCCA_CDC
#include "console.c"
#if DUELL_VELO_CAPTURE
#include "velocap.c"
#endif
#endif
#include "master.c"
#include "bootguard.h"
#if FM1_BIG_SCREEN
#include "fm1bs_mirror.c"        /* FM-1 Big Screen (MIT) */
#endif
#include "main.c"

#if DUELL_BENCH
#define BENCH_FN __attribute__((section(".bench_text"), noinline))
#define BENCH_RO __attribute__((section(".bench_rodata")))
#define BENCH_BSS __attribute__((section(".bench_bss")))
#include "bench.c"
#endif
#if FM1_BIG_SCREEN
static void fm1bs_redraw(void) { ui.force = 1; }
#endif
