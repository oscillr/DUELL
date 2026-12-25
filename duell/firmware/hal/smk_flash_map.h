/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca.
 * The SMK-37 flash facts (protected ranges, store windows) follow the fm1-to-smk37 kit and OberVave's
 * fm1_flash_map.h (zvenson/obervave, from genkigenki/sloop-fm1 branch smk37, M. Geisler), GPL-3.0. */
#pragma once
#include <stdint.h>

#define SMK_HEAD_HI      0x00004000u
#define SMK_CAL_LO       0x000C0000u
#define SMK_CAL_HI       0x000C2000u
#define SMK_USRRES_LO    0x000F4000u
#define SMK_USRRES_HI    0x000FE000u
#define SMK_KEYMAC_LO    0x000FF000u

#define SMK_APP_LO       0x00004000u
#define SMK_APP_HI       0x0009D000u
#define SMK_VM_LO        0x0009D000u
#define SMK_VM_HI        0x000BB000u
#define SMK_OTA_LO       0x000BB000u
#define SMK_OTA_HI       0x000C0000u
#define SMK_USR_LO       0x000C2000u
#define SMK_USR_HI       0x000F4000u

#define SMK_PATSLOT_AT   0x0009D000u
#define SMK_VBANK_AT     0x000A3000u
#define SMK_PATCHX_LO_AT 0x000A4000u
#define SMK_PATCHX_LO_N  11u
#define SMK_SETTINGS_AT  0x000C2000u
#define SMK_AUTOSAVE_AT  0x000C4000u
#define SMK_WTAB_AT      0x000C6000u
#define SMK_MULTI_AT     0x000CC000u
#define SMK_PATCH_AT     0x000DC000u
#define SMK_PATCHX_HI_AT 0x000E8000u
#define SMK_PATCHX_HI_N  5u

#define SMK_IN(off, n, lo, hi) ((uint32_t)(off) >= (lo) && (uint32_t)(off) <= (hi) && \
                                (uint32_t)(n) <= (hi) - (uint32_t)(off))
#define SMK_HITS(off, n, lo, hi) ((uint32_t)(off) < (hi) && \
                                  ((uint32_t)(off) >= (lo) || (uint32_t)(n) > (lo) - (uint32_t)(off)))
#define SMK_PROTECTED(off, n) (SMK_HITS(off, n, 0u, SMK_HEAD_HI) || SMK_HITS(off, n, SMK_CAL_LO, SMK_CAL_HI) || \
                               SMK_HITS(off, n, SMK_USRRES_LO, SMK_USRRES_HI) || (uint32_t)(off) >= SMK_KEYMAC_LO || \
                               (uint32_t)(n) > SMK_KEYMAC_LO - (uint32_t)(off))
#define SMK_STORE_OK(off, n) (SMK_IN(off, n, SMK_PATSLOT_AT, SMK_PATCHX_LO_AT + SMK_PATCHX_LO_N * 0x2000u) || \
                              SMK_IN(off, n, SMK_SETTINGS_AT, SMK_PATCHX_HI_AT + SMK_PATCHX_HI_N * 0x2000u))

#define SMK_WIN_SAFE(lo, hi) ((lo) % 0x1000u == 0u && (hi) % 0x1000u == 0u && (lo) < (hi) && \
                              (lo) >= SMK_HEAD_HI && (hi) <= SMK_KEYMAC_LO && \
                              ((hi) <= SMK_CAL_LO || (lo) >= SMK_CAL_HI) && \
                              ((hi) <= SMK_USRRES_LO || (lo) >= SMK_USRRES_HI))
_Static_assert(SMK_WIN_SAFE(SMK_VM_LO, SMK_VM_HI), "SMK: VM store overlaps a protected range");
_Static_assert(SMK_WIN_SAFE(SMK_OTA_LO, SMK_OTA_HI), "SMK: staging overlaps a protected range");
_Static_assert(SMK_WIN_SAFE(SMK_USR_LO, SMK_USR_HI), "SMK: USR store overlaps a protected range");
_Static_assert(SMK_WIN_SAFE(SMK_APP_LO, SMK_APP_HI) && SMK_APP_HI <= SMK_VM_LO, "SMK: app area");
_Static_assert(SMK_VM_HI <= SMK_OTA_LO && SMK_OTA_HI <= SMK_CAL_LO, "SMK: windows overlap");
_Static_assert(SMK_PATSLOT_AT == SMK_VM_LO && SMK_PATSLOT_AT + 3u * 0x2000u <= SMK_VBANK_AT, "SMK: pattern slots");
_Static_assert(SMK_VBANK_AT + 0x1000u <= SMK_PATCHX_LO_AT, "SMK: voice bank");
_Static_assert(SMK_PATCHX_LO_AT + SMK_PATCHX_LO_N * 0x2000u <= SMK_VM_HI, "SMK: patch chunks 6..16 outside the VM store");
_Static_assert(SMK_SETTINGS_AT == SMK_USR_LO && SMK_SETTINGS_AT + 0x2000u <= SMK_AUTOSAVE_AT, "SMK: settings");
_Static_assert(SMK_AUTOSAVE_AT + 0x2000u <= SMK_WTAB_AT, "SMK: autosave");
_Static_assert(SMK_WTAB_AT + 3u * 0x2000u <= SMK_MULTI_AT, "SMK: wavetables");
_Static_assert(SMK_MULTI_AT + 8u * 0x2000u <= SMK_PATCH_AT, "SMK: multis");
_Static_assert(SMK_PATCH_AT + 6u * 0x2000u <= SMK_PATCHX_HI_AT, "SMK: patch chunks 0..5");
_Static_assert(SMK_PATCHX_HI_AT + SMK_PATCHX_HI_N * 0x2000u <= SMK_USR_HI, "SMK: patch chunks 17..21 outside the USR store");
_Static_assert(SMK_PATCHX_LO_N + SMK_PATCHX_HI_N == 16u, "SMK: all 16 extension chunks (22 chunks in all, 128 patches)");
_Static_assert(!SMK_PROTECTED(SMK_PATSLOT_AT, SMK_PATCHX_LO_AT + SMK_PATCHX_LO_N * 0x2000u - SMK_PATSLOT_AT) &&
               !SMK_PROTECTED(SMK_SETTINGS_AT, SMK_PATCHX_HI_AT + SMK_PATCHX_HI_N * 0x2000u - SMK_SETTINGS_AT),
               "SMK: an object touches a protected range");
