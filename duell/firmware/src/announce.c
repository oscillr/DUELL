/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
#ifndef ANN_NAME
#define ANN_NAME "FM-1"
#endif
#ifndef ANN_WORDS_URL
#define ANN_WORDS_URL ""
#endif
#ifndef ANN_DATA
#define ANN_DATA
#endif
#ifndef ANN_MAX
#define ANN_MAX 240u
#endif
#define ANN_VER 1u
#define ANN_H0 0x7Du
#define ANN_H1 0x53u
#define ANN_H2 0x52u
#define ANN_NOW 1u
#define ANN_KEEP 2u
#define ANN_GONE_MS 5000u
enum { ANN_HELLO = 1, ANN_BYE = 2, ANN_WHERE = 3, ANN_SAY = 16 };

static int ann_wire_send(const uint8_t *p, uint32_t n);

#if BENCH_TRIM
static int ann_on(void) { return 0; }
static void ann_say(const char *a, const char *b, uint32_t flags) { (void)a, (void)b, (void)flags; }
static void ann_later(const char *s, uint32_t flags, uint32_t quiet_ms, uint32_t now) { (void)s, (void)flags, (void)quiet_ms, (void)now; }
static int ann_where(void) { return 0; }
static void ann_tick(uint32_t now) { (void)now; }
static int ann_frame(const uint8_t *p, uint32_t n, uint32_t now) { (void)p, (void)n, (void)now; return 0; }
#else

static struct {
    uint8_t on, where;
    uint32_t heard;
    char later[ANN_MAX + 1];
    uint8_t later_flags, later_set;
    uint32_t later_t, later_first, later_quiet;
} ann ANN_DATA;

static int ann_on(void) { return ann.on; }

static void ann_send(uint32_t cmd, uint32_t flags, const char *a, const char *b)
{
    char w[ANN_MAX + 2];
    uint8_t f[8 + ANN_MAX];
    uint32_t n = 0, k = 0, i, two = cmd == ANN_HELLO;
    for (; a; a = b, b = 0) {
        while (*a && k < ANN_MAX)
            w[k++] = *a++;
        if (*a) {
            while (k && w[k - 1] != ' ')
                k--;
            while (k && w[k - 1] == ' ')
                k--;
            break;
        }
        if (two && b)
            w[k++] = 1;
    }
    w[k] = 0;
    f[n++] = 0xF0;
    f[n++] = ANN_H0;
    f[n++] = ANN_H1;
    f[n++] = ANN_H2;
    f[n++] = (uint8_t)cmd;
    f[n++] = (uint8_t)(flags & 0x7Fu);
    for (i = 0; w[i]; i++)
        f[n++] = w[i] == 1 && two ? 0 : (uint8_t)w[i] & 0x7Fu;
    f[n++] = 0xF7;
    ann_wire_send(f, n);
}

static void ann_say(const char *a, const char *b, uint32_t flags)
{
    if (!ann.on || !a || !*a)
        return;
    if (ann.later_set && !(flags & ANN_NOW))
        ann_send(ANN_SAY, ann.later_flags, ann.later, 0);
    ann.later_set = 0;
    ann_send(ANN_SAY, flags, a, b);
}

static void ann_later(const char *s, uint32_t flags, uint32_t quiet_ms, uint32_t now)
{
    uint32_t i;
    if (!ann.on)
        return;
    for (i = 0; s[i] && i < ANN_MAX; i++)
        ann.later[i] = s[i];
    ann.later[i] = 0;
    if (!ann.later_set)
        ann.later_first = now;
    ann.later_set = 1;
    ann.later_flags = (uint8_t)flags;
    ann.later_t = now;
    ann.later_quiet = quiet_ms;
}

static int ann_where(void)
{
    int w = ann.where;
    ann.where = 0;
    return w && ann.on;
}

static void ann_tick(uint32_t now)
{
    if (ann.on && now - ann.heard > ANN_GONE_MS) {
        ann.on = 0;
        ann.later_set = 0;
    }
    if (ann.later_set && (now - ann.later_t >= ann.later_quiet || now - ann.later_first >= 4u * ann.later_quiet)) {
        ann.later_set = 0;
        ann_send(ANN_SAY, ann.later_flags, ann.later, 0);
    }
}

static int ann_frame(const uint8_t *p, uint32_t n, uint32_t now)
{
    if (n < 4u || p[0] != ANN_H0 || p[1] != ANN_H1 || p[2] != ANN_H2)
        return 0;
    switch (p[3]) {
    case ANN_HELLO:
        if (!ann.on)
            ann.where = 1;
        ann.on = 1;
        ann.heard = now;
        ann_send(ANN_HELLO, ANN_VER, ANN_NAME, ANN_WORDS_URL);
        break;
    case ANN_BYE:
        ann.on = 0;
        ann.later_set = 0;
        break;
    case ANN_WHERE:
        ann.where = 1;
        break;
    default:
        break;
    }
    return 1;
}
#endif
