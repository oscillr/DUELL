/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#ifndef DUELL_UP_XB_H
#define DUELL_UP_XB_H

typedef struct { uint8_t wid; int16_t val; } xb_edit_t;
#define XB_MAX 32
#define XB_VER 1u
#define XB_T_EXT 1u
#define XB_T_EDIT 2u
#define XB_ERR 0xFFFFFFFFu
#define XB_BLOCK_MAX (1u + 1u + (2u + 2u * NX) + (2u + 2u * XB_MAX))

#define XB_DEFS {64u, 65u, 64u, 64u, 64u, 64u, 64u, 65u, 64u, 64u, 64u, 74u, 134u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 191u, 191u, 64u, 64u, 64u, 64u,  64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u,  64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u}
_Static_assert(NX == 51, "up_xb.h: XB_DEFS lists the 51 slots");
static uint8_t xb_def(uint32_t k) { static const uint8_t D[NX] = XB_DEFS; return D[k]; }
static void xb_defaults(uint8_t *xv)
{
    uint32_t k;
    for (k = 0; k < NX; k++)
        xv[k] = xb_def(k);
}

static uint32_t xb_pack(const xb_edit_t *e, uint32_t n, uint8_t *out)
{
    uint32_t i, w = 0;
    for (i = 0; i < n && w < 2u * XB_MAX; i++) {
        int32_t v = e[i].val < -64 ? -64 : e[i].val > 127 ? 127 : e[i].val;
        if (e[i].wid == 127u)
            continue;
        out[w++] = e[i].wid;
        out[w++] = (uint8_t)(v + 64);
    }
    return w;
}
static uint32_t xb_unpack(const uint8_t *in, uint32_t len, xb_edit_t *e)
{
    uint32_t n = len / 2u, i, j;
    if ((len & 1u) || n > XB_MAX)
        return XB_ERR;
    for (i = 0; i < n; i++) {
        if (in[2u * i] == 127u || in[2u * i + 1u] > 191u)
            return XB_ERR;
        for (j = 0; j < i; j++)
            if (in[2u * j] == in[2u * i])
                return XB_ERR;
    }
    for (i = 0; i < n; i++) {
        e[i].wid = in[2u * i];
        e[i].val = (int16_t)((int32_t)in[2u * i + 1u] - 64);
    }
    return n;
}

static uint32_t xb_block_build(const uint8_t *xv, const xb_edit_t *e, uint32_t ne, uint8_t *out)
{
    uint32_t k, at = 2u, n1 = 0, n2;
    uint8_t tmp[2u * XB_MAX];
    out[1] = (uint8_t)XB_VER;
    for (k = 0; k < NX; k++)
        n1 += xv[k] != xb_def(k);
    if (n1) {
        out[at++] = (uint8_t)XB_T_EXT;
        out[at++] = (uint8_t)(2u * n1);
        for (k = 0; k < NX; k++)
            if (xv[k] != xb_def(k)) {
                out[at++] = (uint8_t)XWID(k);
                out[at++] = xv[k];
            }
    }
    n2 = xb_pack(e, ne, tmp);
    if (n2) {
        out[at++] = (uint8_t)XB_T_EDIT;
        out[at++] = (uint8_t)n2;
        for (k = 0; k < n2; k++)
            out[at++] = tmp[k];
    }
    if (at == 2u)
        return 0;
    out[0] = (uint8_t)(at - 1u);
    return at;
}
static uint32_t xb_block_ok(const uint8_t *b, uint32_t avail)
{
    uint32_t end, at = 2u, seen = 0;
    xb_edit_t tmp[XB_MAX];
    if (avail < 2u || b[0] < 1u || 1u + (uint32_t)b[0] > avail || b[1] != XB_VER)
        return 0;
    end = 1u + b[0];
    while (at < end) {
        uint32_t tag, n;
        if (at + 2u > end)
            return 0;
        tag = b[at];
        n = b[at + 1u];
        at += 2u;
        if (at + n > end)
            return 0;
        if (tag == XB_T_EXT || tag == XB_T_EDIT) {
            uint32_t i;
            if ((seen >> tag & 1u) || (n & 1u))
                return 0;
            seen |= 1u << tag;
            if (tag == XB_T_EDIT) {
                if (xb_unpack(b + at, n, tmp) == XB_ERR)
                    return 0;
            } else {
                for (i = 0; i < n / 2u; i++)
                    if (b[at + 2u * i + 1u] > 191u)
                        return 0;
            }
        }
        at += n;
    }
    return end;
}
static uint32_t xb_block_read(const uint8_t *b, uint8_t *xv, xb_edit_t *e)
{
    uint32_t end = 1u + b[0], at = 2u, ne = 0;
    while (at + 2u <= end) {
        uint32_t tag = b[at], n = b[at + 1u], i;
        at += 2u;
        if (tag == XB_T_EXT)
            for (i = 0; i < n / 2u; i++) {
                uint32_t w = b[at + 2u * i];
                if (w >= XW_BASE && w < XW_BASE + NX)
                    xv[w - XW_BASE] = b[at + 2u * i + 1u];
            }
        else if (tag == XB_T_EDIT)
            ne = xb_unpack(b + at, n, e);
        at += n;
    }
    return ne;
}
#endif
