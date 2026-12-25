/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Host mode additions Copyright (C) 2026 Adrien Tibi (Recursive Field Instruments); see LICENSING.md.
 * Written against the public JieLi AC79 SDK (Apache-2.0). */
/* DUELL 1.4: the two host-mode lines of felucca-bsp's chip/fm1_usb.h (https://github.com/hugelton/felucca-bsp, 2bd9dbe), unchanged, for */
#pragma once

FM1_INLINE void fm1_usb_host_attach(void *ep0)
{
    uint32_t n;
    FM1_CLK_CON1 &= ~3u;
    FM1_USB_EP0_ADR = (uint32_t)(uintptr_t)ep0;
    for (n = 1; n <= 3u; n++)
        FM1_USB_EP_RADR(n) = (uint32_t)(uintptr_t)ep0;
    FM1_USB_EP4_RADR = (uint32_t)(uintptr_t)ep0;
    FM1_USB_CON0 = 0;
    FM1_USB_CON1 = 0;
    FM1_USB_IO_CON0 = 0;
    FM1_USB_IO_CON0 |= (1u << 10) | (1u << 9) | (1u << 5) | (1u << 4);
    FM1_USB_IO_CON0 &= ~((1u << 11) | (1u << 8));
    FM1_USB_CON0 |= 0x25u;
}

FM1_INLINE uint32_t fm1_usb_line(void) { return (FM1_USB_CON0 >> 16) & 3u; }
