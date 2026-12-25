/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */
#ifndef UNPACK_H
#define UNPACK_H
#define UP_LC 2u
#define UP_LIT 1846u
#define UP_PROBS (UP_LIT + (0x300u << (UP_LC + 1u)))

typedef struct { uint8_t *d, *e; } up_sec_t;
typedef struct {
    const uint8_t *s;
    uint32_t range, code;
    uint16_t *p;
} up_t;

static __attribute__((noinline)) uint32_t up_bit(up_t *u, uint32_t i)
{
    uint16_t *p = u->p + i;
    uint32_t v = *p, b;
    if (u->range < 1u << 24) {
        u->range <<= 8;
        u->code = u->code << 8 | *u->s++;
    }
    b = (u->range >> 11) * v;
    if (u->code < b) {
        u->range = b;
        *p = (uint16_t)(v + ((2048u - v) >> 5));
        return 0;
    }
    u->range -= b;
    u->code -= b;
    *p = (uint16_t)(v - (v >> 5));
    return 1;
}

static __attribute__((noinline)) uint32_t up_tree(up_t *u, uint32_t i, uint32_t n)
{
    uint32_t m = 1;
    while (n--)
        m = m << 1 | up_bit(u, i + m);
    return m;
}

static __attribute__((noinline)) uint32_t up_len(up_t *u, uint32_t c, uint32_t ps)
{
    if (!up_bit(u, c))
        return up_tree(u, c + 2u + (ps << 3), 3) - 8u;
    if (!up_bit(u, c + 1u))
        return up_tree(u, c + 130u + (ps << 3), 3);
    return up_tree(u, c + 258u, 8) - 256u + 16u;
}

static __attribute__((noinline)) uint8_t *up_at(const up_sec_t *t, uint32_t pos)
{
    uint32_t n;
    while (pos >= (n = (uint32_t)(t->e - t->d))) {
        pos -= n;
        t++;
    }
    return t->d + pos;
}

static void up_run(const up_sec_t *t, uint32_t nt, const uint8_t *s, uint16_t *p)
{
    up_t u;
    uint32_t i, pos = 0, total = 0, st = 0, r0 = 0, r1 = 0, r2 = 0, r3 = 0;
    for (i = 0; i < nt; i++)
        total += (uint32_t)(t[i].e - t[i].d);
    for (i = 0; i < UP_PROBS; i++)
        p[i] = 1024;
    u.p = p;
    u.s = s;
    u.range = 0xFFFFFFFFu;
    for (u.code = 0, i = 0; i < 4u; i++)
        u.code = u.code << 8 | *u.s++;
    while (pos < total) {
        uint32_t ps = pos & 1u, n, k;
        if (!up_bit(&u, (st << 4) + ps)) {
            uint32_t off = 0, mb = 0, m = 1;
            k = UP_LIT + 0x300u * ((ps << UP_LC) + (pos ? *up_at(t, pos - 1u) >> (8u - UP_LC) : 0u));
            if (st >= 7u) {
                off = 0x100;
                mb = *up_at(t, pos - r0 - 1u);
            }
            do {
                uint32_t b, y;
                mb <<= 1;
                b = mb & off;
                y = up_bit(&u, k + off + b + m);
                m = m << 1 | y;
                off = y ? b : off ^ b;
            } while (m < 0x100u);
            *up_at(t, pos++) = (uint8_t)m;
            st = st < 4u ? 0 : st < 10u ? st - 3u : st - 6u;
            continue;
        }
        if (!up_bit(&u, 192u + st)) {
            r3 = r2;
            r2 = r1;
            r1 = r0;
            n = up_len(&u, 818u, ps);
            st = st < 7u ? 7u : 10u;
            r0 = up_tree(&u, 432u + ((n < 3u ? n : 3u) << 6), 6) - 64u;
            if (r0 >= 4u) {
                uint32_t nb = (r0 >> 1) - 1u, b, m = 1;
                b = (2u | (r0 & 1u)) << nb;
                if (r0 < 14u) {
                    k = 688u + b - r0 - 1u;
                } else {
                    uint32_t x = 0;
                    for (nb -= 4u, i = nb; i; i--) {
                        if (u.range < 1u << 24) {
                            u.range <<= 8;
                            u.code = u.code << 8 | *u.s++;
                        }
                        u.range >>= 1;
                        x <<= 1;
                        if (u.code >= u.range) {
                            u.code -= u.range;
                            x |= 1u;
                        }
                    }
                    b += x << 4;
                    nb = 4;
                    k = 802u;
                }
                for (i = 0; i < nb; i++) {
                    uint32_t y = up_bit(&u, k + m);
                    m = m << 1 | y;
                    b += y << i;
                }
                r0 = b;
            }
        } else {
            if (!up_bit(&u, 204u + st)) {
                if (!up_bit(&u, 240u + (st << 4) + ps)) {
                    st = st < 7u ? 9u : 11u;
                    n = 0u - 1u;
                    goto copy;
                }
            } else {
                if (!up_bit(&u, 216u + st)) {
                    k = r1;
                } else {
                    if (!up_bit(&u, 228u + st)) {
                        k = r2;
                    } else {
                        k = r3;
                        r3 = r2;
                    }
                    r2 = r1;
                }
                r1 = r0;
                r0 = k;
            }
            n = up_len(&u, 1332u, ps);
            st = st < 7u ? 8u : 11u;
        }
    copy:
        if (r0 >= pos)
            return;
        for (n += 2u; n && pos < total; n--, pos++)
            *up_at(t, pos) = *up_at(t, pos - r0 - 1u);
    }
}

static void up_calls(uint8_t *d, uint8_t *e, uint32_t addr)
{
    uint16_t *w = (uint16_t *)(void *)d, *z = (uint16_t *)(void *)e - 1;
    for (; w < z; w++, addr += 2u)
        if ((*w & 0xFFC0u) == 0xEA80u) {
            w++;
            *w = (uint16_t)(*w - (addr >> 1));
            addr += 2u;
        }
}

static uint32_t up_sum(const uint32_t *d, const uint32_t *e)
{
    uint32_t h = 2166136261u;
    while (d < e)
        h = (h ^ *d++) * 16777619u;
    return h;
}
#endif
