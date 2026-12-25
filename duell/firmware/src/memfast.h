/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MEMFAST_H
#define MEMFAST_H
typedef volatile uint32_t __attribute__((may_alias)) mf_word_t;

static inline void *mf_memset(void *d, int c, unsigned n)
{
    unsigned char *p = d, b = (unsigned char)c;
    uint32_t w = b * 0x01010101u;
    while (n && ((uint32_t)(uintptr_t)p & 3u)) {
        *p++ = b;
        n--;
    }
    if (n >= 4u) {
        mf_word_t *q = (mf_word_t *)p;
        for (; n >= 16u; n -= 16u, q += 4) {
            q[0] = w;
            q[1] = w;
            q[2] = w;
            q[3] = w;
        }
        for (; n >= 4u; n -= 4u)
            *q++ = w;
        p = (unsigned char *)q;
    }
    while (n--)
        *p++ = b;
    return d;
}

static inline void *mf_memcpy(void *d, const void *s, unsigned n)
{
    unsigned char *p = d;
    const unsigned char *q = s;
    if (n >= 8u && !(((uint32_t)(uintptr_t)p ^ (uint32_t)(uintptr_t)q) & 3u)) {
        while ((uint32_t)(uintptr_t)p & 3u) {
            *p++ = *q++;
            n--;
        }
        {
            mf_word_t *a = (mf_word_t *)p;
            const mf_word_t *b = (const mf_word_t *)q;
            for (; n >= 16u; n -= 16u, a += 4, b += 4) {
                uint32_t w0 = b[0], w1 = b[1], w2 = b[2], w3 = b[3];
                a[0] = w0;
                a[1] = w1;
                a[2] = w2;
                a[3] = w3;
            }
            for (; n >= 4u; n -= 4u)
                *a++ = *b++;
            p = (unsigned char *)a;
            q = (const unsigned char *)b;
        }
    }
    while (n--)
        *p++ = *q++;
    return d;
}
#endif
