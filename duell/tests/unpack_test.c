/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "unpack.h"

#define EDGE 64u
#define MAXS 8u
static uint32_t nt, at[MAXS], len[MAXS];
static uint8_t *mem[MAXS];
static up_sec_t t[MAXS];
static uint16_t probs[UP_PROBS + 16u];

static uint8_t *slurp(const char *name, size_t *n)
{
    FILE *f = fopen(name, "rb");
    uint8_t *b = calloc(1, 1u << 20);
    if (!f || !b)
        exit(2);
    *n = fread(b, 1, (1u << 20) - 65536u, f);
    fclose(f);
    return b;
}

static void run(const uint8_t *blob, uint32_t k)
{
    uint32_t i;
    for (i = 0; i < nt; i++)
        memset(mem[i], (int)k, len[i] + 2u * EDGE);
    memset(probs, (int)(k ^ 0x5Au), sizeof probs);
    up_run(t, nt, blob + 4u * nt, probs);
    for (i = 0; i < nt; i++)
        up_calls(t[i].d, t[i].e, at[i]);
}

static int sums_ok(const uint8_t *blob)
{
    uint32_t i, s;
    for (i = 0; i < nt; i++) {
        memcpy(&s, blob + 4u * i, 4);
        if (up_sum((const uint32_t *)(void *)t[i].d, (const uint32_t *)(void *)t[i].e) != s)
            return 0;
    }
    return 1;
}

static int edges_ok(uint32_t k)
{
    uint32_t i, j;
    for (i = 0; i < nt; i++)
        for (j = 0; j < EDGE; j++)
            if (mem[i][j] != (uint8_t)k || t[i].e[j] != (uint8_t)k)
                return 0;
    for (j = UP_PROBS; j < UP_PROBS + 16u; j++)
        if (probs[j] != (uint16_t)((uint8_t)(k ^ 0x5Au) * 0x101u))
            return 0;
    return 1;
}

int main(int argc, char **argv)
{
    size_t nb, nw;
    uint8_t *blob, *want, *w;
    uint32_t i, k, bad = 0, total = 0, seed = 1;
    if (argc < 3)
        return 2;
    blob = slurp(argv[1], &nb);
    want = slurp(argv[2], &nw);
    memcpy(&nt, want, 4);
    if (!nt || nt > MAXS)
        return 2;
    for (i = 0; i < nt; i++) {
        memcpy(&at[i], want + 4u + 8u * i, 4);
        memcpy(&len[i], want + 8u + 8u * i, 4);
        mem[i] = malloc(len[i] + 2u * EDGE);
        t[i].d = mem[i] + EDGE;
        t[i].e = t[i].d + len[i];
        total += len[i];
    }
    for (k = 0; k < 256u; k += 85u) {
        run(blob, k);
        for (w = want + 4u + 8u * nt, i = 0; i < nt; w += len[i++])
            if (memcmp(t[i].d, w, len[i])) {
                printf("section %u differs\n", (unsigned)i);
                return 1;
            }
        if (!sums_ok(blob) || !edges_ok(k)) {
            printf("%s\n", sums_ok(blob) ? "written beside a section" : "a sum is wrong");
            return 1;
        }
    }
    for (k = 0; k < 200u; k++) {
        uint32_t b;
        uint8_t m;
        seed = seed * 1664525u + 1013904223u;
        b = 4u * nt + (uint32_t)(((uint64_t)seed * (nb - 12u - 4u * nt)) >> 32);
        m = (uint8_t)(1u << (k & 7u));
        blob[b] ^= m;
        run(blob, 0);
        if (!edges_ok(0)) {
            printf("a damaged stream (byte %u) wrote beside a section\n", (unsigned)b);
            return 1;
        }
        bad += !sums_ok(blob);
        blob[b] ^= m;
    }
    if (bad != 200u) {
        printf("only %u of 200 damaged streams show in the sums\n", (unsigned)bad);
        return 1;
    }
    printf("unpack.h on the computer: %u B in %u sections exact, 200 of 200 damaged streams found\n", (unsigned)total, (unsigned)nt);
    return 0;
}
