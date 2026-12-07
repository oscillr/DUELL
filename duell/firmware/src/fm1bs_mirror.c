/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Patrick F. Kellogg
 *
 * FM-1 Big Screen, added to a Felucca-family firmware by aikellogg.com/#/make-big-screen (unofficial build).
 * While an app asks (F0 7D 'F' 'S' 00/01 F7, about once a second), every rectangle sent to the LCD (lcd.c) also goes
 * out over USB MIDI SysEx, so FM-1 Big Screen (github.com/pfkellogg/fm1-mirror) shows the screen big. screen_mirror.c
 * makes the messages; this is the glue: the hello from usb.c sysex_byte, sending through usb.c's SysEx ring without
 * ever waiting on it, and the main loop's poll. The firmware's name goes out as the sound's name. With nobody asking it
 * does nothing. USB only.
 *
 * Big Knobs (host -> FM-1): F0 7D 'F' 'S' 04 e n F7 turns encoder e (0 SELECT, 1 ALGORITHM, 2..5 KNOB 1..4, 6 PRESETS)
 *   n clicks (7-bit signed: 1..63 clockwise, 127..65 = -1..-63), as if turned by hand;
 *   F0 7D 'F' 'S' 06 lo hi F7 sets MASTER (0..1023, lo + hi * 128) until the real knob moves.
 * Remote panel (host -> FM-1): F0 7D 'F' 'S' 07 id down F7 presses (down 1) or lets go (0) button or key id (0..13 the
 *   buttons, 14..40 the keys F3..G5: FM1_KEYMAP's ids), as a finger would: into the scan before its debounce, so holds
 *   and combinations work. Everything held is let go when the app stops asking.
 * Key Lights (FM-1 -> host): F0 7D 'F' 'S' 05 k0 k1 k2 k3 b0 b1 [g0 g1 g2 g3 h0 h1] F7, while an app asks: the lit
 *   LEDs, keys (bit k = key k, F3 .. G5, 7 bits a byte, k0 first) and buttons (bit i = button id i, 0..13); then, where
 *   the firmware has them (FM1BS_GLOW), the softer glows the same way (dim, breathing, mid-level LEDs that aren't fully
 *   lit). When they change, at most every 20 ms, and once a second.
 */
#ifndef FM1BS_SOUND
#define FM1BS_SOUND FM1BS_NAME                   /* a firmware with no sound name for us: its own name */
#endif
#ifndef FM1BS_BUFFER
#define FM1BS_BUFFER 6144u
#endif
#define SM_BUFFER FM1BS_BUFFER
#include "screen_mirror.c"

#ifndef FM1BS_CHUNK
#define FM1BS_CHUNK 240u
#endif
static uint16_t fm1bs_row[FM1BS_CHUNK];         /* a row (OSCILL/R, DUELL: or a piece of one, FM1BS_CHUNK pixels), back in RGB565 order (the LCD's buffers are byte-swapped) */
static uint8_t fm1bs_lost;                      /* rows dropped: the whole screen again when there's room */
static uint32_t fm1bs_full_at;                  /* the last whole-screen redraw asked for (at most twice a second) */
#ifdef SM_BUFFER_AT
static uint8_t fm1bs_busy;                      /* (DUELL) the buffer is lent out (fm1bs_take): no writing into it until fm1bs_service */
/* the firmware takes the buffer's RAM back for a moment: what was queued is dropped, the whole screen again later */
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

/* One SysEx message into usb.c's ring, or -2 (busy) when it has no room for all of it: never waits */
static int fm1bs_wire_send(const uint8_t *m, unsigned n)
{
    if (!usb.config)
        return -1;
#ifndef FM1BS_KEEP
#define FM1BS_KEEP 0u                            /* (DUELL: room left in the queue for another sender, the screen reader) */
#endif
    if (SXQ - (so_w - so_r) < (n + 2u) / 3u + 1u + FM1BS_KEEP)
        return -2;
    return ota_wire_send(m, n) ? -1 : 0;
}

/* lcd.c: a rectangle about to go to the LCD; px (byte-swapped, stride pixels a row) or, for a fill, NULL and the
 * colour c */
#ifndef FM1BS_RECT_MS
#define FM1BS_RECT_MS 400u   /* longest a single rectangle may hold the screen (a firmware drawing big areas at once: more) */
#endif
static void fm1bs_lcd(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px, uint32_t stride, uint16_t c)
{
    uint32_t r, i, start = fm1_ms;
#ifdef FM1BS_QUIET
    if (FM1BS_QUIET)                             /* (DUELL: a picture kept from the app, the MORPH lines) */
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
        if (fm1_ms - start > FM1BS_RECT_MS) {          /* the host isn't keeping up: never hold the screen longer */
            fm1bs_lost = 1;
            return;
        }
        for (uint32_t i0 = 0; i0 < w; i0 += FM1BS_CHUNK) {   /* (OSCILL/R: the row in pieces of FM1BS_CHUNK pixels) */
            uint32_t n = w - i0 < FM1BS_CHUNK ? w - i0 : FM1BS_CHUNK;
            for (i = 0; i < n; i++)
                fm1bs_row[i] = px ? (uint16_t)((px[r * stride + i0 + i] >> 8) | (px[r * stride + i0 + i] << 8)) : c;
            while (!sm_rows(fm1bs_row, x + i0, y + r, n, 1)) {   /* full: send some, briefly; else the whole screen later */
                sm_poll(fm1_ms, fm1bs_wire_send);
                if (fm1_ms - t0 > 60u) {
                    fm1bs_lost = 1;
                    return;
                }
            }
        }
    }
}

#ifndef FM1BS_NO_PANEL                           /* (OSCILL/R: a firmware may leave the panel out: DUELL on the SMK-37) */
#define FM1BS_SEND fm1bs_wire_send
#define FM1BS_LISTENING sm_name_live
#include "fm1bs_panel.c"                         /* Big Knobs, Key Lights, the remote presses */
#endif

static int fm1bs_sysex(const uint8_t *m, unsigned n)
{
#ifndef FM1BS_NO_PANEL
    if (fm1bs_panel_sysex(m, n))
        return 1;
#endif
    return sm_sysex(m, n);
}

/* main loop: send what's queued; a new viewer (or rows dropped) gets the whole screen redrawn */
static void fm1bs_service(void)
{
    static uint32_t named_at;
#ifdef SM_BUFFER_AT
    fm1bs_busy = 0;                              /* (the main loop's top: no one is using the lent RAM now) */
#endif
    sm_poll(fm1_ms, fm1bs_wire_send);
    if (fm1_ms - named_at >= 100u) {
        named_at = fm1_ms;
#ifndef FM1BS_NO_NAME
        sm_name(FM1BS_SOUND, fm1_ms, fm1bs_wire_send);   /* the sound playing (or the firmware's name) */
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
