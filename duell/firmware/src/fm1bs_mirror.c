/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Patrick F. Kellogg
 *
 * FM-1 Big Screen, added to a Felucca-family firmware by aikellogg.com/#/make-big-screen (unofficial build).
 * While an app asks (F0 7D 'F' 'S' 00/01 F7, about once a second), every rectangle sent to the LCD (lcd.c) also goes
 * out over USB MIDI SysEx, so FM-1 Big Screen (github.com/pfkellogg/fm1-mirror) shows the screen big. screen_mirror.c */
#ifndef FM1BS_SOUND
#define FM1BS_SOUND FM1BS_NAME
#endif
#ifndef FM1BS_BUFFER
#define FM1BS_BUFFER 6144u
#endif
#define SM_BUFFER FM1BS_BUFFER
#include "screen_mirror.c"

#ifndef FM1BS_CHUNK
#define FM1BS_CHUNK 240u
#endif
static uint16_t fm1bs_row[FM1BS_CHUNK];
static uint8_t fm1bs_lost;
static uint32_t fm1bs_full_at;
#ifdef SM_BUFFER_AT
static uint8_t fm1bs_busy;
static void fm1bs_take(void)
{
    fm1bs_busy = 1;
    sm_length = sm_sent = 0;
    fm1bs_lost = 1;
}
#define FM1BS_BUSY fm1bs_busy
#else
#define FM1BS_BUSY 0
#endif

static int fm1bs_wire_send(const uint8_t *m, unsigned n)
{
    if (!usb.config)
        return -1;
#ifndef FM1BS_KEEP
#define FM1BS_KEEP 0u
#endif
    if (SXQ - (so_w - so_r) < (n + 2u) / 3u + 1u + FM1BS_KEEP)
        return -2;
    return ota_wire_send(m, n) ? -1 : 0;
}

#ifndef FM1BS_RECT_MS
#define FM1BS_RECT_MS 400u
#endif
static void fm1bs_lcd(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px, uint32_t stride, uint16_t c)
{
    uint32_t r, i, start = fm1_ms;
#ifdef FM1BS_QUIET
    if (FM1BS_QUIET)
        return;
#endif
    if (!sm_on() || fm1bs_lost || FM1BS_BUSY || x >= 240u || y >= 240u)
        return;
    if (x + w > 240u)
        w = 240u - x;
    if (y + h > 240u)
        h = 240u - y;
    for (r = 0; r < h; r++) {
        uint32_t t0 = fm1_ms;
        if (fm1_ms - start > FM1BS_RECT_MS) {
            fm1bs_lost = 1;
            return;
        }
        for (uint32_t i0 = 0; i0 < w; i0 += FM1BS_CHUNK) {
            uint32_t n = w - i0 < FM1BS_CHUNK ? w - i0 : FM1BS_CHUNK;
            for (i = 0; i < n; i++)
                fm1bs_row[i] = px ? (uint16_t)((px[r * stride + i0 + i] >> 8) | (px[r * stride + i0 + i] << 8)) : c;
            while (!sm_rows(fm1bs_row, x + i0, y + r, n, 1)) {
                sm_poll(fm1_ms, fm1bs_wire_send);
                if (fm1_ms - t0 > 60u) {
                    fm1bs_lost = 1;
                    return;
                }
            }
        }
    }
}

#ifndef FM1BS_NO_PANEL
#define FM1BS_SEND fm1bs_wire_send
#define FM1BS_LISTENING sm_name_live
#include "fm1bs_panel.c"
#endif

static int fm1bs_sysex(const uint8_t *m, unsigned n)
{
#ifndef FM1BS_NO_PANEL
    if (fm1bs_panel_sysex(m, n))
        return 1;
#endif
    return sm_sysex(m, n);
}

static void fm1bs_service(void)
{
    static uint32_t named_at;
#ifdef SM_BUFFER_AT
    fm1bs_busy = 0;
#endif
    sm_poll(fm1_ms, fm1bs_wire_send);
    if (fm1_ms - named_at >= 100u) {
        named_at = fm1_ms;
#ifndef FM1BS_NO_NAME
        sm_name(FM1BS_SOUND, fm1_ms, fm1bs_wire_send);
#endif
    }
#ifndef FM1BS_NO_PANEL
    fm1bs_panel_service();
#endif
    if (sm_take_full_request() || (fm1bs_lost && sm_on() && fm1_ms - fm1bs_full_at >= 500u)) {
        fm1bs_lost = 0;
        fm1bs_full_at = fm1_ms;
        fm1bs_redraw();
    }
}
