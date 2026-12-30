/* SPDX-License-Identifier: GPL-3.0-only */
static char wv_uname[3][9] = {"USR1", "USR2", "USR3"};
static const char *const N_WV_TABLE[] = {"SAWSQ", "PWM", "HARM", "ODD", "ORGAN", "VOWEL", "BRASS", "BOWED", "RESO", "COMB", "DIGI",
                                         "GLASS", "CHIME", "ROUGH",
                                         "BAND", "DUAL", "THIN", "PIPE", "REESE", "HOOVR", "GROWL", "WOBBL", "YELL", "METAL", "STAIR", "AIR",
                                         wv_uname[0], wv_uname[1], wv_uname[2]};
#define WV_NT NELEM(N_WV_TABLE)
#define WV_NTF 26u
#define WV_NU 3u
#define WV_F 19u
#define WV_NL 5u
#define WV_H 64u
#define WV_FS 646u
#define WV_FUND 645u
#define WV_NPT 165u
#define WV_FADE 4u
#define WV_GSTEP 8192
#define WV_RMS 6350
#define WV_FPMAX (((int32_t)(WV_F - 1u) << 16) - 1)
#define WV_FPQ ((int32_t)(((WV_F - 1u) << 26) / (127u << 8)))
#define WV_SAFE 38196000u
static const uint16_t WV_LO[WV_NL] = {0, 257, 386, 515, 580};
static const uint16_t WV_N[WV_NL] = {256, 128, 128, 64, 64};
static const uint8_t WV_SH[WV_NL] = {24, 25, 25, 26, 26};

typedef struct {
    uint8_t want, have;
    uint8_t fade, rsv;
} wv_hdr_t;
typedef struct {
    wv_hdr_t h;
    int8_t tab[WV_F * WV_FS];
} wv_mem_t;
ENG_MEM_FITS("WAVE", sizeof(wv_mem_t));

static uint32_t wv_gen[NLIVE];

#define WT_VER 1u
typedef struct {
    uint8_t ver, nf, nh, flags;
    char name[8];
    uint8_t amp[WV_F * WV_H];
} wt_obj_t;
_Static_assert(sizeof(wt_obj_t) == 1228u, "user wavetable object layout");
static const wt_obj_t *wt_get(uint32_t u);
static uint8_t wt_used;
static uint8_t wv_uver[WV_NU];
static uint8_t wv_bver[NLIVE];
static const uint32_t WV_AMP[16] = {65536, 62757, 60097, 57549, 55109, 52773, 50535, 48393, 46341, 44376, 42495, 40693, 38968, 37316,
                                    35734, 34219};
static int32_t wt_q16(uint32_t b) { return b ? (int32_t)(WV_AMP[(255u - b) & 15u] >> ((255u - b) >> 4)) : 0; }
static int wt_obj_ok(const uint8_t *b, uint32_t len)
{
    uint32_t i, on = 0;
    if (len != sizeof(wt_obj_t) || b[0] != WT_VER || b[1] != WV_F || b[2] != WV_H || b[3])
        return 0;
    for (i = 0; i < 8u; i++)
        if (b[4u + i] && (b[4u + i] < 32u || b[4u + i] > 126u))
            return 0;
    for (i = 12u; i < len; i++)
        on |= b[i];
    return on != 0u;
}
static void wt_names(void)
{
    uint32_t u, i;
    for (u = 0; u < WV_NU; u++) {
        const wt_obj_t *o = (wt_used >> u & 1u) ? wt_get(u) : 0;
        const char *src = o ? o->name : "";
        for (i = 0; i < 9u; i++)
            wv_uname[u][i] = 0;
        if (!(wt_used >> u & 1u)) {
            memcpy(wv_uname[u], "EMPTY", 5);
        } else if (!src[0]) {
            memcpy(wv_uname[u], "USR", 3);
            wv_uname[u][3] = (char)('1' + u);
        } else {
            for (i = 0; i < 8u; i++)
                wv_uname[u][i] = src[i];
        }
    }
}
static int32_t wv_sin(uint32_t turn16) { return sine_i(turn16 << 16); }
static int32_t wv_exp2(int32_t x16)
{
    uint32_t i = (uint32_t)x16 >> 16, f = (uint32_t)x16 & 0xFFFFu;
    uint32_t m = 65536u + ((f * (43024u + ((f * 22512u) >> 16))) >> 16);
    return (int32_t)(m << i);
}
static int32_t wv_step(int32_t c16, uint32_t j)
{
    int32_t d = c16 - (int32_t)(j - 1u) * 65536;
    return d < 0 ? 0 : d > 65536 ? 65536 : d;
}

static struct {
    uint8_t on, part, table, frame;
    uint32_t gen;
    int32_t a[WV_H + 1u];
    int32_t oe[2u * WV_NPT];
    int8_t out[WV_FS];
} wvj;

static void wt_changed(uint32_t u)
{
    wv_uver[u]++;
    wt_names();
    if (wvj.on && wvj.table >= WV_NTF)
        wvj.on = 0;
}

static uint64_t wv_isqrt(uint64_t v)
{
    uint64_t r = 0, b = (uint64_t)1 << 62;
    while (b > v)
        b >>= 2;
    while (b) {
        if (v >= r + b) {
            v -= r + b;
            r = (r >> 1) + b;
        } else {
            r >>= 1;
        }
        b >>= 2;
    }
    return r;
}
static const uint16_t WV_DB[9] = {0, 5843, 8250, 11654, 16462, 23253, 32846, 46395, 65535};
static const uint8_t WV_ORG_K[7] = {1, 2, 3, 4, 5, 6, 8};
static const uint8_t WV_ORG[5][7] = {{8, 0, 0, 0, 0, 0, 0}, {8, 8, 0, 0, 0, 0, 0}, {8, 8, 8, 0, 0, 0, 0}, {8, 8, 8, 8, 0, 0, 0},
                                     {8, 8, 8, 8, 8, 8, 8}};
static const uint16_t WV_VOW[5][3] = {{730, 1090, 2440}, {530, 1840, 2480}, {270, 2290, 3010}, {570, 840, 2410}, {300, 870, 2240}};
static const uint16_t WV_VOW_BW[3] = {90, 110, 170};
static const uint16_t WV_VOW_A[3] = {65535, 39000, 23000};
static const uint8_t WV_CHIME[10] = {1, 3, 5, 9, 13, 19, 25, 32, 40, 49};
static const uint8_t WV_PIPE[10] = {1, 2, 3, 4, 6, 8, 12, 16, 24, 32};
static const uint32_t WV_MEMB[8] = {65536, 104464, 139985, 150471, 173867, 191234, 206832, 229442};
static const uint16_t WV_GRL[5][3] = {{300, 870, 2240}, {440, 1020, 2240}, {570, 840, 2410}, {730, 1090, 2440}, {660, 1720, 2410}};
static const uint16_t WV_YEL[5][3] = {{730, 1090, 3000}, {660, 1720, 3000}, {530, 1840, 3000}, {390, 1990, 3000}, {270, 2290, 3000}};
static const uint16_t WV_FBW[2][3] = {{60, 80, 120}, {90, 110, 300}};
static const uint8_t WV_FG[2][4] = {{4, 64, 48, 24}, {3, 32, 64, 96}};
static const uint8_t WV_STEPS[WV_F] = {64, 48, 40, 32, 26, 22, 19, 16, 14, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3};
static int32_t wv_res(int64_t d16, int64_t w16)
{
    int64_t w2;
    w16 = w16 < 65536 ? 65536 : w16;
    w2 = w16 * w16;
    return (int32_t)((w2 * 65536) / (w2 + d16 * d16));
}

static void wv_fm(uint32_t c, uint32_t m, int32_t i16, int32_t *a)
{
    int32_t *td = wvj.oe;
    uint32_t it = (uint32_t)(((int64_t)i16 * 10430) >> 16), n, k;
    for (n = 1; n < 128u; n++) {
        uint32_t ph = c * n * (1u << 24) + (uint32_t)(int32_t)SINE[(m * n * 4u) & 1023u] * it * 2u;
        td[n] = sine_i(ph);
    }
    for (k = 1; k <= WV_H; k++) {
        int64_t acc = 0;
        uint32_t i;
        for (n = 1, i = 4u * k; n < 128u; n++, i += 4u * k)
            acc += (int64_t)td[n] * SINE[i & 1023u];
        a[k] = (int32_t)(acc >> 20);
    }
}

static void wv_recipe(uint32_t tb, int32_t x, int32_t *a)
{
    uint32_t k, j, seg = (uint32_t)x * 4u, i4 = seg >> 16 > 3u ? 3u : seg >> 16;
    int32_t f4 = seg >> 16 > 3u ? 65536 : (int32_t)(seg & 0xFFFFu);
    for (k = 0; k <= WV_H; k++)
        a[k] = 0;
    switch (tb) {
    case 4:
        for (j = 0; j < 7u; j++) {
            int32_t u = WV_DB[WV_ORG[i4][j]], w = WV_DB[WV_ORG[i4 + 1u][j]];
            a[WV_ORG_K[j]] = u + (int32_t)(((int64_t)(w - u) * f4) >> 16);
        }
        return;
    case 10:
        wv_fm(1, 1, x * 7, a);
        return;
    case 11:
        wv_fm(1, 7, 13107 + x * 3, a);
        return;
    case 12: {
        int32_t r = 19661 + (int32_t)(((int64_t)x * 36045) >> 16), v = 65536;
        for (j = 0; j < 10u; j++, v = (int32_t)(((int64_t)v * r) >> 16))
            a[WV_CHIME[j]] = v;
        return;
    }
    case 17: {
        int32_t c = 65536 + x * 9;
        for (j = 0; j < 10u; j++) {
            int32_t g = (int32_t)(((int64_t)(65536 - (int32_t)j * 4500) * wv_step(c, j + 1u)) >> 16);
            for (k = 1; k <= 3u && WV_PIPE[j] * k <= WV_H; k++)
                a[WV_PIPE[j] * k] += g / (int32_t)(k * k);
        }
        return;
    }
    case 23: {
        uint32_t s = (uint32_t)wv_exp2(65536 + x * 2);
        int32_t lv = 52429;
        a[1] = 65536;
        for (j = 0; j < 8u; j++, lv = (lv * 4) / 5) {
            uint32_t p = (uint32_t)(((uint64_t)WV_MEMB[j] * s) >> 16), h = p >> 16;
            int32_t fr = (int32_t)(p & 0xFFFFu), sv = j & 1u ? -lv : lv;
            if (h <= WV_H)
                a[h] += (int32_t)(((int64_t)sv * (65536 - fr)) >> 16);
            if (h + 1u <= WV_H)
                a[h + 1u] += (int32_t)(((int64_t)sv * fr) >> 16);
        }
        return;
    }
    default:
        break;
    }
    for (k = 1; k <= WV_H; k++) {
        int32_t v = 65536 / (int32_t)k;
        switch (tb) {
        case 0:
            if (!(k & 1u))
                v = (int32_t)(((int64_t)v * (65536 - x)) >> 16);
            break;
        case 1: {
            uint32_t w = 32768u - (uint32_t)(((int64_t)x * 29491) >> 16);
            v = (wv_sin((k * w) >> 1) * 2) / (int32_t)k;
            break;
        }
        case 2:
            v = (int32_t)(((int64_t)v * wv_step(wv_exp2(x * 6), k)) >> 16);
            break;
        case 3:
            v = k & 1u ? (int32_t)(((int64_t)v * wv_step(wv_exp2(x * 5), (k + 1u) >> 1)) >> 16) : 0;
            break;
        case 5: {
            int64_t sum = 0;
            for (j = 0; j < 3u; j++) {
                int32_t fq = WV_VOW[i4][j] + (int32_t)(((int64_t)(WV_VOW[i4 + 1u][j] - WV_VOW[i4][j]) * f4) >> 16);
                int64_t c16 = (int64_t)fq * 501, w16 = (int64_t)WV_VOW_BW[j] * 501, d = ((int64_t)k << 16) - c16, w2;
                w16 = w16 < 65536 ? 65536 : w16;
                w2 = w16 * w16;
                sum += ((int64_t)WV_VOW_A[j] * (int32_t)((w2 * 65536) / (w2 + d * d))) >> 16;
            }
            v = (int32_t)(sum * 8 / (8 + (int32_t)k));
            break;
        }
        case 6: {
            int64_t K = (int64_t)wv_exp2(x * 3) * 3 / 2, K2 = K * K;
            v = (int32_t)((K2 * 65536) / (K2 + ((int64_t)k * k << 32)));
            break;
        }
        case 7: {
            uint32_t b = (uint32_t)(((uint64_t)65536 << 16) / (4u * 65536u + 12u * (uint32_t)x));
            v = (wv_sin((k * b) >> 1) * 2) / (int32_t)k;
            break;
        }
        case 8: {
            int64_t c = wv_exp2(65536 + x * 5), r = ((int64_t)k << 32) / c, om = 65536 - ((r * r) >> 16);
            int64_t den = om * om + (r / 6) * (r / 6);
            uint64_t sq = wv_isqrt((uint64_t)den);
            v = (int32_t)((((int64_t)1 << 32) / (int64_t)(sq ? sq : 1)) / (int32_t)k);
            break;
        }
        case 9: {
            uint32_t t = (uint32_t)(((uint64_t)65536 << 16) / (3u * (uint32_t)wv_exp2(x * 3)));
            int32_t g = 65536 + ((wv_sin(k * t + 16384u) * 58982) >> 15);
            v = (int32_t)(((int64_t)v * g) / 124518);
            break;
        }
        case 13: {
            uint32_t h = k * 2654435761u, r = 13107u + (((h >> 16) * 52429u) >> 16);
            int64_t is = ((int64_t)1 << 32) / (int64_t)wv_isqrt((uint64_t)k << 32);
            int32_t rnd = (int32_t)((((int64_t)x * r >> 16) * is) >> 16);
            v = (int32_t)(((int64_t)v * (65536 - x)) >> 16) + ((h >> 15) & 1u ? -rnd : rnd);
            break;
        }
        case 14: {
            int32_t c = wv_exp2(65536 + x * 3), hw = c / 5 < 98304 ? 98304 : c / 5, d = ((int32_t)k << 16) - c;
            d = d < 0 ? -d : d;
            v = d < hw ? 32768 + wv_sin((uint32_t)(((int64_t)d << 15) / hw) + 16384u) : 0;
            v += k == 1u ? 26214 : 0;
            break;
        }
        case 15: {
            int32_t ca = wv_exp2(65536 + x * 4), cb = wv_exp2(327680 - x * 4);
            int64_t kk = (int64_t)k << 16;
            v = (16384 + 3 * wv_res(kk - ca, ca / 5) + 3 * wv_res(kk - cb, cb / 5)) / (int32_t)k;
            break;
        }
        case 16: {
            int64_t r = ((int64_t)k << 32) / wv_exp2((x * 5) >> 1), r2 = (r * r) >> 16, r4 = (r2 * r2) >> 16;
            v = (int32_t)(((int64_t)v * (((8192 + r4) * 65536) / (65536 + r4))) >> 16);
            break;
        }
        case 18: {
            int32_t g = 65536 + 4 * wv_sin(((k * (uint32_t)x) >> 1) + 16384u);
            v = (int32_t)(((int64_t)v * g) / 196608);
            break;
        }
        case 19: {
            uint32_t w = 32768u - (((uint32_t)x * 26214u) >> 16), m, o;
            for (v = 0, o = 0; o < 3u; o++)
                if (!(k & ((1u << o) - 1u))) {
                    m = k >> o;
                    v += (int32_t)(((int64_t)(65536 - (int32_t)o * 16384) * ((32768 + wv_sin((m * w) >> 1) * 2) / (int32_t)m)) >> 16);
                }
            break;
        }
        case 20:
        case 22: {
            const uint16_t(*fq)[3] = tb == 20u ? WV_GRL : WV_YEL;
            uint32_t y = tb == 22u;
            int64_t sum = (int64_t)WV_FG[y][0] << 12, sc = y ? 501 : 1002;
            for (j = 0; j < 3u; j++) {
                int32_t f = fq[i4][j] + (int32_t)(((int64_t)(fq[i4 + 1u][j] - fq[i4][j]) * f4) >> 16);
                sum += ((int64_t)WV_FG[y][j + 1u] * wv_res(((int64_t)k << 16) - f * sc, (int64_t)WV_FBW[y][j] * sc)) >> 4;
            }
            v = (int32_t)(sum / (int32_t)k);
            break;
        }
        case 21: {
            int64_t r = ((int64_t)k << 32) / wv_exp2(32768 + x * 3), om = 65536 - ((r * r) >> 16);
            int64_t den = ((om * om) >> 16) + ((r / 3) * (r / 3) >> 16);
            v = (int32_t)((((int64_t)1 << 32) / (den ? den : 1)) / (int32_t)k);
            break;
        }
        case 24: {
            uint32_t s = WV_STEPS[((uint32_t)x * (WV_F - 1u) + 32768u) >> 16], r = k % s;
            v = r == 1u || r == s - 1u ? ((k + 1u) / s & 1u ? -v : v) : 0;
            break;
        }
        default: {
            uint32_t h = (k * 2654435761u) ^ (k * 2246822507u >> 13), r;
            int64_t is = ((int64_t)1 << 33) / (int64_t)wv_isqrt((uint64_t)k << 32);
            int32_t g = 3277 + (int32_t)(((int64_t)x * 36045) >> 16), rnd;
            h *= 2246822507u;
            r = 19661u + (((h >> 16) * 45875u) >> 16);
            rnd = (int32_t)((((int64_t)g * r >> 16) * is) >> 16);
            v = k == 1u ? 65536 : k == 2u ? 13107 : k == 3u ? 6554 : (h >> 15) & 1u ? -rnd : rnd;
            break;
        }
        }
        a[k] = v;
    }
}

static int32_t wv_q8(int32_t y, uint64_t g)
{
    uint64_t m = (uint64_t)(y < 0 ? -(int64_t)y : y) * g;
    int32_t q = (int32_t)((m + 0x80000000ull) >> 32);
    q = q > 127 ? 127 : q;
    return y < 0 ? -q : q;
}

static void wv_user(uint32_t u, uint32_t f, int32_t *a)
{
    uint32_t k;
    for (k = 0; k <= WV_H; k++)
        a[k] = 0;
    const wt_obj_t *o = u < WV_NU && (wt_used >> u & 1u) ? wt_get(u) : 0;
    if (o) {
        const uint8_t *amp = o->amp;
        for (k = 1; k <= WV_H; k++)
            a[k] = wt_q16(amp[f * WV_H + k - 1u]);
    } else
        a[1] = 65536;
}

static void wv_frame(uint32_t tb, uint32_t f, int8_t *out)
{
    int32_t *a = wvj.a, *oe = wvj.oe, big = 0;
    uint32_t l, k, n, at = 0, top = 0;
    uint64_t pk = 0, ss = 0, g;
    if (tb >= WV_NTF)
        wv_user(tb - WV_NTF, f, a);
    else
        wv_recipe(tb, (int32_t)((f * 65536u) / (WV_F - 1u)), a);
    for (k = 1; k <= WV_H; k++)
        big = a[k] > big ? a[k] : -a[k] > big ? -a[k] : big;
    for (k = 1; k <= WV_H; k++) {
        a[k] = big ? (int32_t)(((int64_t)a[k] * 1023 + (a[k] < 0 ? -big / 2 : big / 2)) / big) : 0;
        ss += (uint64_t)((int64_t)a[k] * a[k]);
        top = a[k] ? k : top;
    }
    for (l = 0; l < WV_NL; l++) {
        uint32_t N = WV_N[l], H = WV_H >> l < top ? WV_H >> l : top, q = N / 4u, m = 1024u / N;
        for (n = 0; n <= q; n++, at++) {
            int32_t o = 0, e = 0;
            uint32_t s = 2u * n * m, i;
            for (k = 1, i = n * m; k <= H; k += 2, i += s)
                o += a[k] * SINE[i & 1023u];
            for (k = 2, i = s; k <= H; k += 2, i += s)
                e += a[k] * SINE[i & 1023u];
            oe[2u * at] = o;
            oe[2u * at + 1u] = e;
            {
                uint64_t u = (uint64_t)(o < 0 ? -(int64_t)o : o) + (uint64_t)(e < 0 ? -(int64_t)e : e);
                pk = u > pk ? u : pk;
            }
        }
    }
    {
        uint64_t rms = wv_isqrt(ss * 32767ull * 32767ull / 2u);
        g = rms ? ((uint64_t)WV_RMS << 32) / (rms * 100u) : 0;
        if (pk && (uint64_t)127 << 32 < g * pk)
            g = ((uint64_t)127 << 32) / pk;
    }
    out[WV_FUND] = (int8_t)wv_q8((a[1] * 32767) >> 1, g);
    for (l = 0, at = 0; l < WV_NL; l++) {
        uint32_t N = WV_N[l], q = N / 4u;
        int8_t *s = out + WV_LO[l];
        for (n = 0; n <= q; n++, at++) {
            int32_t o = oe[2u * at], e = oe[2u * at + 1u], u = wv_q8(o + e, g), w = wv_q8(o - e, g);
            s[n] = (int8_t)u;
            s[N / 2u - n] = (int8_t)w;
            s[N / 2u + n] = (int8_t)-w;
            s[N - n] = (int8_t)-u;
        }
    }
}

#if defined(FM1_IRQ_TARGET) || defined(HOST_IRQ_HOOK)
#define WV_LOCK() fm1_irq_off()
#define WV_UNLOCK() fm1_irq_on()
#else
#define WV_LOCK() ((void)0)
#define WV_UNLOCK() ((void)0)
#endif

static int wave_service(void)
{
    uint32_t p, ok;
    wv_mem_t *w;
    if (!wvj.on) {
        for (p = 0; p < NLIVE && !wvj.on; p++) {
            w = (wv_mem_t *)ENG_MEM(p);
            if (eng_mem_owner[p] == ENGI_WAVE + 1u && w->h.want && !w->h.have && !w->h.fade) {
                wvj.on = 1;
                wvj.part = (uint8_t)p;
                wvj.table = (uint8_t)(w->h.want - 1u);
                wvj.frame = 0;
                wvj.gen = wv_gen[p];
                if (wvj.table >= WV_NTF && wvj.table - WV_NTF < WV_NU)
                    wv_bver[p] = wv_uver[wvj.table - WV_NTF];
            }
        }
        if (!wvj.on)
            return 0;
    }
    p = wvj.part;
    w = (wv_mem_t *)ENG_MEM(p);
    wv_frame(wvj.table, wvj.frame, wvj.out);
    WV_LOCK();
    ok = eng_mem_owner[p] == ENGI_WAVE + 1u && wv_gen[p] == wvj.gen && w->h.want == wvj.table + 1u && !w->h.have;
    if (ok)
        memcpy(w->tab + wvj.frame * WV_FS, wvj.out, WV_FS);
    if (ok && wvj.frame + 1u == WV_F)
        w->h.have = w->h.want;
    WV_UNLOCK();
    if (!ok || ++wvj.frame == WV_F)
        wvj.on = 0;
    return 1;
}

static uint32_t wv_table_of(int32_t v) { return v < 0 ? 0u : (uint32_t)v >= WV_NT ? WV_NT - 1u : (uint32_t)v; }

static void wave_block(track_t *t)
{
    uint32_t p = TRK_IX(t), tb;
    wv_mem_t *w = (wv_mem_t *)ENG_MEM(p);
    if (!w)
        return;
    tb = wv_table_of(t->p[P_E0]) + 1u;
    if (w->h.fade && !--w->h.fade) {
        w->h.have = 0;
        wv_gen[p]++;
    }
    if (tb > WV_NTF && w->h.want == tb && w->h.have == tb && !w->h.fade && wv_bver[p] != wv_uver[tb - 1u - WV_NTF])
        w->h.fade = WV_FADE;
    if (w->h.want != tb) {
        w->h.want = (uint8_t)tb;
        if (w->h.have == tb)
            w->h.fade = 0;
        else if (w->h.have && !w->h.fade)
            w->h.fade = WV_FADE;
        else if (!w->h.have)
            wv_gen[p]++;
    }
}

static __attribute__((unused)) void wave_build_now(track_t *t)
{
    uint32_t i;
    if (TRK_IX(t) >= NLIVE || t->engine != ENGI_WAVE)
        return;
    for (i = 0; i < 64u; i++) {
        wv_mem_t *w = (wv_mem_t *)ENG_MEM(TRK_IX(t));
        wave_block(t);
        while (wave_service())
            ;
        if (w->h.have && w->h.have == w->h.want)
            return;
    }
}

#define WV_DF 8u

static int32_t wv_s7(const int16_t *p) { return p[P_E5] ? (int32_t)(WV_DF << 16) : 0; }
static uint8_t wv_stk[NLIVE][NVOICE], wv_stn[NLIVE][NVOICE];
static void wave_note_on(track_t *t, voice_t *v)
{
    const wv_mem_t *w = (const wv_mem_t *)ENG_MEM(TRK_IX(t));
    uint32_t k;
    for (k = 0; k < 8u; k++)
        v->s[k] = 0;
    v->s[0] = -1;
    v->s[1] = w && w->h.have && w->h.have == w->h.want ? 32767 : 0;
    v->s[7] = wv_s7(t->p);
    v->ph[1] = v->ph[0] + 0x55555555u;
    v->ph[2] = 0;
    v->s[4] = (int32_t)v->ph[0];
    v->s[5] = (int32_t)v->ph[1];
    if (TRK_IX(t) < NLIVE && VOX_IX(t, v) < NVOICE)
        wv_stn[TRK_IX(t)][VOX_IX(t, v)] = 0;
}

static void wv_read(const int8_t *tab, uint32_t lo, uint32_t sh, const uint32_t *rp, int32_t fp, int32_t dfp, int32_t *dst,
                    uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        uint32_t ph = rp[i], wq = ((uint32_t)fp >> 4) & 0xFFFu;
        const int8_t *a = tab + ((uint32_t)fp >> 16) * WV_FS + lo + (ph >> sh);
        int32_t fr = (int32_t)((ph >> (sh - 12u)) & 0xFFFu);
        int32_t x0 = a[0], x1 = a[1], y0 = a[WV_FS], y1 = a[WV_FS + 1u];
        int32_t l = (x0 << 12) + (x1 - x0) * fr, h = (y0 << 12) + (y1 - y0) * fr;
        dst[i] = (l + ((((h - l) >> 6) * (int32_t)wq) >> 6)) >> 4;
        fp += dfp;
    }
}
static void wv_read_sine(const int8_t *tab, const uint32_t *rp, int32_t fp, int32_t dfp, int32_t *dst, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        const int8_t *a = tab + ((uint32_t)fp >> 16) * WV_FS + WV_FUND;
        int32_t f0 = a[0], fa = (f0 << 12) + (a[WV_FS] - f0) * (int32_t)(((uint32_t)fp >> 4) & 0xFFFu);
        dst[i] = (sine_i(rp[i]) * (fa >> 6)) >> 12;
        fp += dfp;
    }
}
static void wv_lvl(const int8_t *tab, uint32_t l, const uint32_t *rp, int32_t fp, int32_t dfp, int32_t *dst, uint32_t n)
{
    if (l < WV_NL)
        wv_read(tab, WV_LO[l], WV_SH[l], rp, fp, dfp, dst, n);
    else
        wv_read_sine(tab, rp, fp, dfp, dst, n);
}
static void wv_osc(const int8_t *tab, uint32_t l, int32_t lw, const uint32_t *rp, int32_t fp, int32_t dfp, int32_t *dst,
                   uint32_t n)
{
    wv_lvl(tab, l, rp, fp, dfp, dst, n);
    if (lw) {
        int32_t tmp[CTL];
        uint32_t i;
        wv_lvl(tab, l + 1u, rp, fp, dfp, tmp, n);
        for (i = 0; i < n; i++)
            dst[i] += ((tmp[i] - dst[i]) * lw) >> 12;
    }
}

typedef struct { uint32_t b, k1, k2, slope, ob, ok1, ok2, mv; } wv_warp_t;
static void wv_warp_set(wv_warp_t *wp, int32_t bend)
{
    uint32_t s = (uint32_t)wv_exp2(bend * 217706 / 127), b = (0x80000000u / s) << 4;
    wp->b = b;
    wp->k1 = 0x80000000u / b;
    wp->k2 = 0x80000000u / (1048576u - b);
    wp->slope = s;
}
static void wv_warp(const wv_warp_t *wp, uint32_t *rp, uint32_t n)
{
    uint32_t i, b = wp->b, k1 = wp->k1, k2 = wp->k2;
    for (i = 0; i < n; i++) {
        uint32_t p = rp[i] >> 12;
        rp[i] = p < b ? p * k1 : 0x80000000u + (p - b) * k2;
    }
}
static __attribute__((noinline)) void wv_warp_mv(const wv_warp_t *wp, uint32_t *rp, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        uint32_t p = rp[i] >> 12, y = p < wp->b ? p * wp->k1 : 0x80000000u + (p - wp->b) * wp->k2,
                 o = p < wp->ob ? p * wp->ok1 : 0x80000000u + (p - wp->ob) * wp->ok2;
        rp[i] = o + (uint32_t)((((int64_t)y - (int64_t)o) * (int32_t)(i + 1u)) / (int32_t)n);
    }
}

static uint32_t wv_phases(uint32_t *php, uint32_t *spp, uint32_t inc, uint32_t r16, uint32_t *rp, uint8_t *ev, uint16_t *et,
                          uint32_t n, uint32_t *pe)
{
    uint32_t ph = *php, sp = *spp, i, ne = 0;
    if (r16 <= 65536u && sp == ph) {
        for (i = 0; i < n; i++) {
            rp[i] = ph;
            ph += inc;
        }
        *php = ph;
        *spp = ph;
        return 0;
    } else {
        uint64_t s64 = ((uint64_t)inc * r16) >> 16;
        uint32_t sinc = s64 > 0x7FFFFFFFu ? 0x7FFFFFFFu : (uint32_t)s64;
        for (i = 0; i < n; i++) {
            rp[i] = sp;
            ph += inc;
            sp += sinc;
            if (ph < inc) {
                uint32_t s0 = (uint32_t)(((uint64_t)ph * r16) >> 16);
                if (!ne)
                    *pe = sp - s0;
                sp = s0;
                ev[ne] = (uint8_t)(i + 1u);
                et[ne++] = (uint16_t)(ph / ((inc >> 15) | 1u) > 32767u ? 32767u : ph / ((inc >> 15) | 1u));
            }
        }
    }
    *php = ph;
    *spp = sp;
    return ne;
}
static int32_t wv_read1(const int8_t *tab, uint32_t l, uint32_t ph, int32_t fp)
{
    uint32_t r = ph;
    int32_t s;
    wv_lvl(tab, l, &r, fp, 0, &s, 1);
    return s;
}
static __attribute__((noinline)) void wv_blep(int32_t *s, uint32_t n, const uint8_t *ev, const uint16_t *et, uint32_t ne, int32_t end, int32_t *owe)
{
    uint32_t j;
    s[0] += *owe;
    *owe = 0;
    for (j = 0; j < ne; j++) {
        int32_t t = et[j], u = 32768 - t, d = -end, k = ev[j];
        s[k - 1] += (int32_t)(((int64_t)d * ((t * t) >> 15)) >> 16);
        if ((uint32_t)k < n)
            s[k] -= (int32_t)(((int64_t)d * ((u * u) >> 15)) >> 16);
        else
            *owe = -(int32_t)(((int64_t)d * ((u * u) >> 15)) >> 16);
    }
}

#ifdef WV_TEST_HOOKS
static uint8_t wv_test_l0, wv_test_noblep;
#endif
static uint32_t wv_level(uint64_t ie, int32_t *lw)
{
    uint32_t l = 0;
    uint64_t hi, lo;
#ifdef WV_TEST_HOOKS
    if (wv_test_l0) {
        *lw = 0;
        return 0;
    }
#endif
    while (l < WV_NL && ie > (uint64_t)WV_SAFE << l)
        l++;
    hi = (uint64_t)WV_SAFE << l;
    lo = hi - (hi * 4799u >> 14);
    *lw = l < WV_NL && ie > lo ? (int32_t)((uint32_t)(ie - lo) / ((uint32_t)(hi - lo) >> 12)) : 0;
    if (*lw > 4096)
        *lw = 4096;
    return l;
}

static void wv_line(const wv_mem_t *w, voice_t *v, uint32_t k, uint32_t inc, uint32_t r16, const wv_warp_t *wp, uint32_t l,
                    int32_t lw, int32_t fp, int32_t dfp, int32_t *dst, uint32_t n)
{
    uint32_t rp[CTL], ne, pe = 0, sp = (uint32_t)v->s[4u + k];
    uint8_t ev[CTL];
    uint16_t et[CTL];
    ne = wv_phases(&v->ph[k], &sp, inc, r16, rp, ev, et, n, &pe);
    v->s[4u + k] = (int32_t)sp;
    if (wp) {
        if (wp->mv)
            wv_warp_mv(wp, rp, n);
        else
            wv_warp(wp, rp, n);
    }
    wv_osc(w->tab, l, lw, rp, fp, dfp, dst, n);
    if ((ne || v->s[2u + k])
#ifdef WV_TEST_HOOKS
        && !wv_test_noblep
#endif
    ) {
        if (wp)
            wv_warp(wp, &pe, 1);
        wv_blep(dst, n, ev, et, ne, ne ? wv_read1(w->tab, l, pe, fp + dfp * (int32_t)ev[0]) : 0, &v->s[2u + k]);
    }
}

static __attribute__((noinline)) uint32_t wv_speed(uint32_t inc, int32_t sync, int32_t bend, int32_t was, uint32_t *r16, wv_warp_t *wp, int32_t *lw)
{
    uint64_t ie = inc;
    if (sync > 0) {
        *r16 = (uint32_t)wv_exp2(sync * 3 * 65536 / 127);
        ie = (ie * *r16) >> 16;
    }
    wp->mv = was != bend;
    if (wp->mv) {
        wv_warp_set(wp, was);
        wp->ob = wp->b;
        wp->ok1 = wp->k1;
        wp->ok2 = wp->k2;
    }
    if (bend > 0 || wp->mv) {
        wv_warp_set(wp, bend);
        ie = (ie * wp->slope) >> 16;
    }
    return wv_level(ie, lw);
}
static __attribute__((noinline)) void wv_dmix(int32_t *s1, const int32_t *s2, int32_t d0, int32_t d1, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t wq = (d0 << 12) + (((d1 - d0) * (int32_t)i << 12) / (int32_t)CTL);
        s1[i] += (((s2[i] - s1[i]) >> 1) * wq) >> 15;
    }
}

static void wave_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = m->p;
    const wv_mem_t *w = (const wv_mem_t *)ENG_MEM(TRK_IX(t));
    int32_t g0 = v->s[1], g1, pq, fp1, fp0, dfp, lw, dtn = p[P_E5], bend = p[P_E2], sync = p[P_E3];
    int32_t d0 = (int32_t)((uint32_t)v->s[7] >> 16 & 15u), d1, was = (v->s[7] & 255) ? (v->s[7] & 255) - 1 : bend;
    uint32_t i, l, inc = m->inc, r16 = 65536u;
    int32_t s1[CTL], s2[CTL];
    wv_warp_t wp;
    vmod_t mg;
    if (n > CTL)
        n = CTL;
    if (!w || !w->h.have) {
        v->s[1] = 0;
        return;
    }
    g1 = w->h.have == w->h.want ? g0 + WV_GSTEP : g0 - WV_GSTEP;
    g1 = g1 < 0 ? 0 : g1 > 32767 ? 32767 : g1;
    v->s[1] = g1;
    if (!g0 && !g1)
        return;
    pq = clamp((p[P_E1] << 8) + (m->shape - (64 << 8)), 0, 127 << 8);
    fp1 = (pq * WV_FPQ) >> 10;
    fp1 = fp1 > WV_FPMAX ? WV_FPMAX : fp1;
    fp0 = v->s[0] < 0 ? fp1 : v->s[0];
    dfp = (fp1 - fp0) / (int32_t)CTL;
    v->s[0] = fp0 + dfp * (int32_t)n;
    l = wv_speed(inc, sync, bend, was, &r16, &wp, &lw);
    wv_line(w, v, 0, inc, r16, bend > 0 || wp.mv ? &wp : 0, l, lw, fp0, dfp, s1, n);
    d1 = dtn ? (d0 < (int32_t)WV_DF ? d0 + 1 : (int32_t)WV_DF) : (d0 ? d0 - 1 : 0);
    v->s[7] = d1 << 16 | (bend + 1);
    if (dtn || d0) {
        wv_line(w, v, 1, cents_inc(m->pitch16, dtn, m->fine), r16, bend > 0 || wp.mv ? &wp : 0, l, lw, fp0, dfp, s2, n);
        if (d0 + d1 == 2 * (int32_t)WV_DF)
            for (i = 0; i < n; i++)
                s1[i] = (s1[i] + s2[i]) >> 1;
        else
            wv_dmix(s1, s2, d0, d1, n);
    } else {
        v->ph[1] += inc * n;
        v->s[5] = (int32_t)v->ph[1];
    }
    if (bend > 0 || sync > 0 || v->s[6]) {
        int32_t dc = v->s[6];
        for (i = 0; i < n; i++) {
            dc += ((s1[i] << 8) - dc) >> 10;
            s1[i] -= dc >> 8;
        }
        v->s[6] = !bend && !sync && dc > -1024 && dc < 1024 ? 0 : dc;
    }
    mg = *m;
    mg.amp0 = mulq15(m->amp0, g0);
    mg.amp1 = mulq15(m->amp1, g1);
    AMP_RAMP(&mg);
    for (i = 0; i < n; i++)
        out[i] += voice_amp_r(s1[i], AMP_NEXT());
}

static const char *const N_WV_STEPS[19] = {"OFF", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16", "17", "18", "19"};
static __attribute__((noinline)) void wave_steps(track_t *t, voice_t *v, vmod_t *m)
{
    uint32_t ti = TRK_IX(t), vi = VOX_IX(t, v);
    int32_t n1 = clamp(t->p[P_E6], 1, 18), base = t->p[P_E1] << 8, tgt, u, k, d;
    if (ti >= NLIVE || vi >= NVOICE)
        return;
    tgt = clamp(base + (m->shape - (64 << 8)), 0, 127 << 8);
    u = tgt * n1;
    k = wv_stk[ti][vi];
    d = u - k * (127 << 8);
    if (wv_stn[ti][vi] != n1 || 4 * (d < 0 ? -d : d) > 3 * (127 << 8)) {
        k = (u + (127 << 7)) / (127 << 8);
        wv_stk[ti][vi] = (uint8_t)k;
        wv_stn[ti][vi] = (uint8_t)n1;
    }
    m->shape = (64 << 8) + k * (127 << 8) / n1 - base;
}

static const preset_t WAVE_PRESETS[] = {
    {"SAW PAD", {0, 10, 0, 0, 0, 9, 0, 0}, {40, 90, 100, 70}, 0, 0, FX(0, 40, 20, 50), PAT(5)},
    {"PWM STRING", {1, 40, 0, 0, 0, 0, 0, 0}, {30, 90, 100, 60}, 0, 0, FX(0, 50, 20, 60), PAT(5)},
    {"HARM KEYS", {2, 70, 0, 0, 0, 0, 0, 0}, {0, 80, 40, 50}, 0, 0, FX(0, 20, 20, 40), PAT(7)},
    {"ODD BASS", {3, 50, 0, 0, 0, 0, 0, 0}, {0, 70, 90, 30}, 0, 1, FX(0, 0, 10, 10), PAT(2)},
    {"ORGAN", {4, 64, 0, 0, 0, 0, 0, 0}, {0, 127, 127, 20}, 0, 0, FX(0, 30, 0, 30), PAT(6)},
    {"VOWEL PAD", {5, 50, 0, 0, 0, 8, 0, 0}, {50, 90, 100, 70}, 0, 0, FX(0, 40, 20, 60), PAT(5)},
    {"SYNC LEAD", {0, 20, 0, 70, 0, 0, 0, 0}, {0, 80, 100, 40}, 0, 1, FX(0, 20, 30, 30), PAT(4)},
    {"BENT DIGI", {10, 60, 60, 0, 0, 0, 0, 0}, {0, 90, 60, 50}, 0, 0, FX(0, 20, 30, 40), PAT(7)},
    {"ALL ON", {11, 80, 50, 60, 0, 12, 0, 0}, {10, 90, 100, 60}, 0, 0, FX(0, 30, 20, 40), PAT(5)},
};

static const uint8_t WAVE_UIORD[8] = {0, 1, 6, 3, 5, 2, 4, 7};

static const engine_t ENG_WAVE = {
    .name = "WAVE",
    .page_title = {"TABLE", "OSC"},
    .edit = {
        {"TABLE", F_ENUM, 0, WV_NT - 1, 0, N_WV_TABLE, 0},
        {"POS", F_PCT, 0, 127, 0, 0, 0},
        {"BEND", F_PCT, 0, 127, 0, 0, 0},
        {"SYNC", F_WSYNC, 0, 127, 0, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
        {"DTN", F_INT, 0, 127, 0, 0, "ct"},
        {"STEPS", F_ENUM, 0, 18, 0, N_WV_STEPS, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
    },
    .presets = WAVE_PRESETS,
    .npresets = NELEM(WAVE_PRESETS),
    .note_on = wave_note_on,
    .render = wave_render,
    .block = wave_block,
    .knob = {P_E1, P_E2, P_E3, P_REL},
    .uiord = WAVE_UIORD,
    .keep = 0xF3,
    .mem = sizeof(wv_hdr_t),
    .ufilt = 1,
};
