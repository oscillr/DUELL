/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */
#define VN_N 16u
static struct {
    uint32_t ts[VN_N];
    uint8_t key[VN_N], vel[VN_N];
    uint16_t fl[VN_N], ce[VN_N];
    volatile uint32_t wr, rd;
    uint32_t lost;
    uint32_t sent, dropped_seen, due_ms, rr, was_open;
} vn VC_BSS;

static void velocap_note(uint32_t key, uint32_t vel)
{
    uint32_t f = 0, c = 0, i;
    if (!vc.on)
        return;
    if (key >= VC_NKEY || vn.wr - vn.rd >= VN_N) {
        vn.lost += key < VC_NKEY;
        return;
    }
    sense_cal_get(key, &f, &c);
    i = vn.wr % VN_N;
    vn.ts[i] = fm1_an.us;
    vn.key[i] = (uint8_t)key;
    vn.vel[i] = (uint8_t)vel;
    vn.fl[i] = (uint16_t)f;
    vn.ce[i] = (uint16_t)c;
    VC_BARRIER();
    vn.wr++;
}

static char *vc_dec(char *d, uint32_t v)
{
    char b[10];
    uint32_t n = 0;
    do
        b[n++] = (char)('0' + v % 10u);
    while ((v /= 10u) != 0u);
    while (n)
        *d++ = b[--n];
    return d;
}
static char *vc_f(char *d, char tag, uint32_t a, uint32_t b, uint32_t c, uint32_t e, uint32_t f, uint32_t nf)
{
    uint32_t v[5], i;
    v[0] = a, v[1] = b, v[2] = c, v[3] = e, v[4] = f;
    *d++ = 'V';
    *d++ = 'C';
    *d++ = ',';
    *d++ = tag;
    for (i = 0; i < nf; i++) {
        *d++ = ',';
        d = vc_dec(d, v[i]);
    }
    *d++ = '\r';
    *d++ = '\n';
    return d;
}
static int vc_emit(const char *b, const char *e)
{
    uint32_t n = (uint32_t)(e - b);
    if (CO_N - (co_w - co_r) < n)
        return 0;
    while (b < e) {
        cdc_out[co_w % CO_N] = (uint8_t)*b++;
        RING_PUBLISH();
        co_w++;
    }
    return 1;
}

static void velocap_con(const char *p)
{
    if (con_word(&p, "on")) {
        uint32_t k;
        for (k = 0; k < VC_NKEY; k++)
            vc.pn[k] = vc.post[k] = 0;
        vc.rd = vc.wr;
        vn.rd = vn.wr;
        vc.on = 1;
        con_puts("OK velocap on\r\n");
    } else if (con_word(&p, "off")) {
        vc.on = 0;
        con_puts("OK velocap off\r\n");
    } else
        con_puts(vc.on ? "OK velocap is on\r\n" : "OK velocap is off\r\n");
}

static void velocap_drain(void)
{
    char b[72], *e;
    uint32_t guard;
    if (!cdc.dtr || !vc.on) {
        vc.rd = vc.wr;
        vn.rd = vn.wr;
        vn.was_open = 0;
        return;
    }
    if (!vn.was_open) {
        vn.was_open = 1;
        vn.rr = 1;
        vn.due_ms = fm1_ms + 5000u;
        vn.dropped_seen = vc.dropped;
    }
    if (vn.rr) {
        for (guard = 0; vn.rr && guard < 8u; guard++) {
            uint32_t f = 0, c = 0, k = vn.rr - 1u;
            sense_cal_get(k, &f, &c);
            e = vc_f(b, 'R', k, f, c, 0, 0, 3);
            if (!vc_emit(b, e))
                return;
            vn.rr = vn.rr < VC_NKEY ? vn.rr + 1u : 0u;
        }
        if (vn.rr)
            return;
    }
    if (vc.dropped != vn.dropped_seen) {
        uint32_t d = vc.dropped, n = d - vn.dropped_seen;
        char *p = b;
        const char *s = "VC,dropped ";
        while (*s)
            *p++ = *s++;
        p = vc_dec(p, n);
        *p++ = '\r';
        *p++ = '\n';
        if (!vc_emit(b, p))
            return;
        vn.dropped_seen = d;
    }
    for (guard = 0; vn.rd != vn.wr && guard < 8u; guard++) {
        uint32_t i = vn.rd % VN_N;
        e = vc_f(b, 'N', vn.ts[i], vn.key[i], vn.vel[i], vn.fl[i], vn.ce[i], 5);
        if (!vc_emit(b, e))
            return;
        vn.rd++;
    }
    for (guard = 0; vc.rd != vc.wr && guard < 64u; guard++) {
        uint32_t i = vc.rd % VC_N, w = vc.w[i];
        char *p = vc_f(b, 'V', vc.ts[i], w >> 11, w & 1023u, (w >> 10) & 1u, 0, 4);
        if (!vc_emit(b, p))
            return;
        vc.sent++;
        VC_BARRIER();
        vc.rd++;
    }
    if ((int32_t)(fm1_ms - vn.due_ms) >= 0) {
        vn.due_ms = fm1_ms + 5000u;
        vn.rr = 1;
        e = vc_f(b, 'S', vc.sent, vc.dropped, vc.peak, vn.lost, 0, 4);
        vc_emit(b, e);
    }
}
