/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Host mode additions Copyright (C) 2026 Adrien Tibi (Recursive Field Instruments); see LICENSING.md.
 * Written against the public JieLi AC79 SDK (Apache-2.0). */
/* DUELL 1.4: the two host-mode lines of felucca-bsp's chip/fm1_usb.h (https://github.com/hugelton/felucca-bsp, 2bd9dbe), unchanged, for
 * firmware/src/usb_host.c (FELUCCA_USB_HOST). Included by usb.c after fm1_usb.h (its registers and FM1_INLINE).
 *   fm1_usb_host_attach(ep0) / fm1_usb_line()   host PHY setup / D+ and D- levels */
#pragma once

/* Host (A-device) on USB0, the sequence of the AC79 SDK's usb_h_sie_init(0): D+ / D- digital inputs with their
 * pull-downs (USB_IO_CON0 DPDIE DMDIE DPPD DMPD, no pull-ups), PHY on, SIE out of reset, VBUS valid, CID 0
 * (A-device). The caller waits >= 20 ms after fm1_usb_reset and again after this before touching the SIE, then
 * writes DEVCTL = 3 (session + host request). Nothing here drives VBUS: the port needs power from outside. */
FM1_INLINE void fm1_usb_host_attach(void *ep0)
{
    uint32_t n;
    FM1_CLK_CON1 &= ~3u;                                /* USB clock = PLL48M */
    FM1_USB_EP0_ADR = (uint32_t)(uintptr_t)ep0;
    for (n = 1; n <= 3u; n++)
        FM1_USB_EP_RADR(n) = (uint32_t)(uintptr_t)ep0;
    FM1_USB_EP4_RADR = (uint32_t)(uintptr_t)ep0;
    FM1_USB_CON0 = 0;
    FM1_USB_CON1 = 0;
    FM1_USB_IO_CON0 = 0;
    FM1_USB_IO_CON0 |= (1u << 10) | (1u << 9) | (1u << 5) | (1u << 4);
    FM1_USB_IO_CON0 &= ~((1u << 11) | (1u << 8));
    FM1_USB_CON0 |= 0x25u;                              /* PHY_ON | USB_NRST | VBUS */
}

/* D+ / D- single-ended levels (CON0 bit 17 / 16): both 0 = nothing attached, else a device pulls one up */
FM1_INLINE uint32_t fm1_usb_line(void) { return (FM1_USB_CON0 >> 16) & 3u; }
