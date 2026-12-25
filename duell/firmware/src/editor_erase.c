/* SPDX-License-Identifier: GPL-3.0-only */
enum { ED_ERASE_ALL = 80 };
static int ed_erase_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    static const uint8_t TOKEN[9] = {'E', 'R', 'A', 'S', 'E', ' ', 'A', 'L', 'L'};
    uint32_t i, rc = 0;
    if (cmd != ED_ERASE_ALL)
        return 0;
    if (n != sizeof TOKEN)
        rc = 1;
    for (i = 0; !rc && i < sizeof TOKEN; i++)
        if (a[i] != TOKEN[i])
            rc = 1;
    if (!rc)
        rc = (uint32_t)erase_data_run();
    ed_b(rc);
    return 1;
}
