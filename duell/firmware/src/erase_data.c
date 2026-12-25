/* SPDX-License-Identifier: GPL-3.0-only */
#if FELUCCA_FLASH
#ifndef ERASE_FEED
#define ERASE_FEED() ((void)0)
#endif
#define ERASE_RESTART_MS 700u
static uint32_t erase_at;

static int erase_busy(void) { return erase_at != 0u; }
static int erase_restart_due(void) { return erase_at && (int32_t)(fm1_ms - (erase_at & ~1u)) >= 0; }

static int erase_data_run(void)
{
    static const uint8_t ORDER[] = {OBJ_AUTOSAVE, OBJ_PATSLOT0, OBJ_PATSLOT0 + 1, OBJ_PATSLOT0 + 2,
                                    OBJ_MULTI0, OBJ_MULTI0 + 1, OBJ_MULTI0 + 2, OBJ_MULTI0 + 3,
                                    OBJ_MULTI0 + 4, OBJ_MULTI0 + 5, OBJ_MULTI0 + 6, OBJ_MULTI0 + 7,
                                    OBJ_PATCH0, OBJ_PATCH0 + 1, OBJ_PATCH0 + 2, OBJ_PATCH0 + 3, OBJ_PATCH0 + 4, OBJ_PATCH0 + 5,
                                    OBJ_PATCHX0, OBJ_PATCHX0 + 1, OBJ_PATCHX0 + 2, OBJ_PATCHX0 + 3, OBJ_PATCHX0 + 4,
                                    OBJ_PATCHX0 + 5, OBJ_PATCHX0 + 6, OBJ_PATCHX0 + 7, OBJ_PATCHX0 + 8, OBJ_PATCHX0 + 9,
                                    OBJ_PATCHX0 + 10, OBJ_PATCHX0 + 11, OBJ_PATCHX0 + 12, OBJ_PATCHX0 + 13, OBJ_PATCHX0 + 14,
                                    OBJ_PATCHX0 + 15,
                                    OBJ_WTAB0, OBJ_WTAB0 + 1, OBJ_WTAB0 + 2,
                                    OBJ_SETTINGS};
    uint32_t i, failed = 0;
    if (transport_busy())
        return 3;
    if (!flash_ok || erase_at)
        return 4;
    persist_pending = 0;
    ps_dirty = 0;
    as.wrote = 1;
    as.last = fm1_ms;
    as.err = 0;
    for (i = 0; i < sizeof ORDER; i++) {
        if (ORDER[i] == OBJ_SETTINGS && !st_blank(FVB_HOME) && st_erase(FVB_HOME))
            failed = 1;
        if (st_wipe(ORDER[i]))
            failed = 1;
        ERASE_FEED();
    }
    if (failed) {
        persist_t pr;
        if (st_load(OBJ_SETTINGS, &pr, sizeof pr) != (int)sizeof pr)
            failed = 2;
    }
    erase_at = (fm1_ms + ERASE_RESTART_MS) | 1u;
    return failed ? 4 : 0;
}
#else
static int erase_busy(void) { return 0; }
static int erase_restart_due(void) { return 0; }
static int erase_data_run(void) { return 4; }
#endif
