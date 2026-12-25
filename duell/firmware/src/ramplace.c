/* SPDX-License-Identifier: GPL-3.0-only */
#include "unpack.h"
extern uint32_t _data_start[], _data_end[];
extern uint32_t _rx_start[], _rx_end[], _rz_start[], _rz_end[];

#define RP_VAR __attribute__((section(".bss.ramplace")))
static uint8_t rp_boot_copies RP_VAR;
static uint8_t rp_state RP_VAR;
static uint32_t rp_about_t RP_VAR;

#define RP_N 4u
static const up_sec_t rp_sec[RP_N] = {
    {(uint8_t *)_data_start, (uint8_t *)_data_end},
    {(uint8_t *)_rt_start, (uint8_t *)_rt_end},
    {(uint8_t *)_rx_start, (uint8_t *)_rx_end},
    {(uint8_t *)_rz_start, (uint8_t *)_rz_end},
};

static __attribute__((noinline)) uint32_t rp_bad(uint32_t i)
{
    const uint32_t *sum = (const uint32_t *)(const void *)_etext;
    uint32_t bad = 0, k;
    for (k = i; k < RP_N; k++)
        if (up_sum((const uint32_t *)(const void *)rp_sec[k].d, (const uint32_t *)(const void *)rp_sec[k].e) != sum[k])
            bad |= 1u << (k - i);
    return bad;
}

static uint32_t ramplace_check(void) { return rp_bad(2); }

static __attribute__((noinline)) void ramplace_boot(void)
{
    uint32_t k, i;
    for (k = 0; k < 3u; k++) {
        up_run(rp_sec, RP_N, (const uint8_t *)_etext + 4u * RP_N, (uint16_t *)(void *)_ustack_lo);
        for (i = 0; i < RP_N; i++)
            up_calls(rp_sec[i].d, rp_sec[i].e, (uint32_t)(uintptr_t)rp_sec[i].d);
        rp_state = (uint8_t)rp_bad(0);
        if (!rp_state)
            return;
        rp_boot_copies++;
    }
    bootguard.pending = 0;
    fm1_enter_uboot();
}

static uint32_t ramplace_bytes(void)
{
    return (uint32_t)((uintptr_t)_rx_end - (uintptr_t)_rx_start) + (uint32_t)((uintptr_t)_rz_end - (uintptr_t)_rz_start);
}
