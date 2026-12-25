/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
enum { ED_FM6_GET = 68, ED_FM6_PUT, ED_FM6_LIST, ED_FM6_ERASE };
enum { ED_FM6B_BEGIN = 74, ED_FM6B_WRITE, ED_FM6B_END, ED_FM6B_LIST };
enum { ED_FM6_TRACK, ED_FM6_BANK, ED_FM6_DEFAULT, ED_FM6_USER };
#define ED_FM6_NOBANK 3u

static void ed_fm6_name(const uint8_t *pk)
{
    char s[11];
    uint32_t i, n = 0;
    for (i = 0; i < 10u; i++) {
        s[i] = (char)(pk[118 + i] >= 32u && pk[118 + i] <= 126u ? pk[118 + i] : ' ');
        if (s[i] != ' ')
            n = i + 1u;
    }
    s[n] = 0;
    ed_str(s, 10);
}

static int ed_fm6_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint8_t pk[FM6_PACKED];
    uint32_t i, rc;
    switch (cmd) {
    case ED_FM6_GET:
        rc = n != 2u || a[0] > ED_FM6_USER ? 1u : 0u;
        if (!rc) {
            if (a[0] == ED_FM6_TRACK && a[1] < NTRK)
                fm6_pack(fm6_patch[a[1]], pk);
            else if (a[0] == ED_FM6_BANK)
                rc = ED_FM6_NOBANK;
            else if (a[0] == ED_FM6_DEFAULT && a[1] < FM6_NDEFAULT)
                memcpy(pk, FM6_DEFAULT[a[1]], FM6_PACKED);
            else if (a[0] == ED_FM6_USER && a[1] < UP_SLOTS)
                rc = upf_get(a[1], pk) ? 2u : 0u;
            else
                rc = 1;
        }
        ed_b(n ? a[0] : 127u); ed_b(n > 1u ? a[1] : 127u); ed_b(rc);
        for (i = 0; !rc && i < FM6_PACKED; i++)
            ed_b(pk[i]);
        return 1;
    case ED_FM6_PUT:
        rc = n != 2u + FM6_PACKED ? 1u : 0u;
        if (!rc && a[0] == ED_FM6_TRACK && a[1] < NTRK) {
            uint8_t v[FP_SIZE + 1u];
            fm6_unpack(a + 2, v);
            fm6_set_patch(a[1], v);
            fm6_adopt(a[1]);
            fm6_env_look(a[1], FM6_LOOK_NEW);
            ui.force = 1;
        } else if (!rc && a[0] == ED_FM6_BANK) {
            rc = ED_FM6_NOBANK;
        } else if (!rc && a[0] == ED_FM6_USER && a[1] < UP_SLOTS && upf_fm6(a[1])) {
            int r = 2;
            if (!ed_flash_stop())
                r = upf_put(a[1], a + 2);
            rc = r == 0 || r == 3 ? 0u : 2u;
        } else {
            rc = 1;
        }
        ed_b(n ? a[0] : 127u); ed_b(n > 1u ? a[1] : 127u); ed_b(rc);
        return 1;
    case ED_FM6_LIST:
        if (n)
            return 0;
        ed_b(FM6_NDEFAULT); ed_b(0);
        for (i = 0; i < FM6_NDEFAULT; i++) {
            ed_b(1);
            ed_fm6_name(FM6_DEFAULT[i]);
        }
        return 1;
    case ED_FM6_ERASE:
        rc = n != 1u ? 1u : ED_FM6_NOBANK;
        ed_b(n ? a[0] : 127u); ed_b(rc);
        return 1;
    case ED_FM6B_BEGIN:
        ed_b(n ? 1u : ed_flash_stop() ? 3u : fvb_begin());
        return 1;
    case ED_FM6B_WRITE:
        ed_b(n ? a[0] : 127u);
        ed_b(n != 1u + FM6_PACKED ? 1u : ed_flash_stop() ? 3u : fvb_write(a[0], a + 1));
        return 1;
    case ED_FM6B_END:
        rc = n != 15u || a[14] > 15u ? 1u : ed_flash_stop() ? 3u :
             fvb_end(a, (uint32_t)a[10] | (uint32_t)a[11] << 7 | (uint32_t)a[12] << 14 | (uint32_t)a[13] << 21 |
                            (uint32_t)a[14] << 28);
        ed_b(rc);
        for (i = 0, n = 0; i < FM6_NBANK; i++)
            n += (fm6_bank_used >> i) & 1u;
        ed_b(n);
        return 1;
    case ED_FM6B_LIST: {
        const fvb_info_t *in;
        char nm[11];
        if (n)
            return 0;
        in = fvb_info();
        for (i = 0; i < 10u; i++)
            nm[i] = in ? in->name[i] : 0;
        for (nm[10] = 0, i = 10; i && (nm[i - 1] == ' ' || !nm[i - 1]); i--)
            nm[i - 1] = 0;
        ed_b(FM6_NBANK); ed_b(in != 0);
        ed_str(nm, 10);
        for (i = 0; i < FM6_NBANK; i++) {
            uint32_t u = fm6_bank_read && !fm6_bank_read(i, pk);
            ed_b(u);
            if (u)
                ed_fm6_name(pk);
            else
                ed_b(0);
        }
        return 1;
    }
    }
    return 0;
}
