/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static const char *const N_LWAVE[] = {"SIN", "TRI", "SAW", "SQR", "S&H"};
static const char *const N_LSYNC[] = {"OFF", "4BAR", "2BAR", "1/1", "1/2", "1/4", "1/8", "8T", "1/16", "16T", "1/32",
                                       "4T", "2T", "32T", "2D", "4D", "8D", "16D"};
static const uint8_t LSYNC_DIV[18] = {0, 9, 8, 7, 6, 0, 1, 4, 2, 5, 3, 10, 11, 12, 13, 14, 15, 16};
static const char *const N_DKSRC[] = {"PUMP", "PART", "MIDI", "OFF"};
static const char *const N_DKCRV[] = {"LIN", "EXP"};
static const char *const N_LTRIG[] = {"NOTE", "FREE", "EACH"};
static const char *const N_LPOL[] = {"BI", "UNI"};
static const char *const N_AMODE[] = {"OFF", "UP", "DN", "UPDN", "RND", "ORD", "REPEAT",
                                       "DNUP", "UP+8", "CONV", "DIVG", "PINKY", "THUMB", "WALK", "CHORD", "SEQ"};
static const char *const N_DIV[] = {"1/4", "1/8", "1/16", "1/32", "8T", "16T", "1/2", "1/1", "2BAR", "4BAR",
                                     "4T", "2T", "32T", "2D", "4D", "8D", "16D"};
static const char *const N_SCALE[] = {"CHR", "MAJ", "MIN", "DOR", "MIX", "PEN", "MPEN", "HARM",
                                    "PHRY", "LYD", "LOC", "MEL", "BLUES", "WHOLE", "DIMHW", "DIMWH"};
static const char *const N_HOLD[] = {"OFF", "ARP", "ALL"};
static const char *const N_ONOFF[] = {"OFF", "ON"};
static const char *const N_DMODE[] = {"DIGI", "PING", "RAND", "OCT+"};
static const char *const N_DMODE_FULL[] = {"DIGITAL", "PING-PONG", "RANDOM", "OCTAVE UP"};
static const char *const N_SLOPE[] = {"-", "12dB", "24dB"};
static const char *const N_TWTYPE[] = {"OFF", "LP", "BP", "HP", "NOTCH", "LADDER", "COMB"};
static const char *const N_TWROUTE[] = {"SERIES", "PARAL"};
static const char *const N_SUBOCT[] = {"-2", "-1", "0"};
static const char *const N_SUBWAVE[] = {"SINE", "TRI", "SQUARE", "PULSE"};
static const char *const N_CYMODE[] = {"LOOP", "ONCE"};
#define ESYNC_N 25u
static const char *const ESYNC_NAMES[ESYNC_N + 1u] = {
    "0", "1/64T", "1/64", "1/32T", "1/64D", "1/32", "1/16T", "1/32D", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D",
    "1/4", "1/2T", "1/4D", "1/2", "1/1T", "1/2D", "1/1", "1/1D", "2BAR", "3BAR", "4BAR", 0};
static const uint16_t ESYNC_UNITS[ESYNC_N] = {0, 4, 6, 8, 9, 12, 16, 18, 24, 32, 36, 48, 64, 72,
                                              96, 128, 144, 192, 256, 288, 384, 576, 768, 1152, 1536};
static const param_desc_t ESYNC_DESC[6] = {
    {"ATK", F_INT, 0, 127, 10, ESYNC_NAMES, 0},
    {"DEC", F_INT, 0, 127, 70, ESYNC_NAMES, 0},
    {"REL", F_INT, 0, 127, 60, ESYNC_NAMES, 0},
    {"ATK2", F_INT, 0, 127, 10, ESYNC_NAMES, 0},
    {"DEC2", F_INT, 0, 127, 70, ESYNC_NAMES, 0},
    {"REL2", F_INT, 0, 127, 60, ESYNC_NAMES, 0},
};
static const param_desc_t FM6_ENV_DESC[4] = {
    {"ATK", F_N99, 0, 127, 10, 0, 0},
    {"DEC", F_N99, 0, 127, 70, 0, 0},
    {"SUS", F_N99, 0, 127, 90, 0, 0},
    {"REL", F_N99, 0, 127, 60, 0, 0},
};
static uint32_t esync_idx(int32_t v) { return (uint32_t)(v & 127) * ESYNC_N >> 7; }
static const char *const N_CHRD[] = {"OFF", "DIA3", "DIA7", "MAJ", "MIN", "DOM7", "MAJ7", "MIN7", "SUS4", "POW"};
static const char *const N_OFFSCALE[] = {"SNAP", "PLAY"};
static const char *const N_VOIC[] = {"CLOSE", "OPEN", "INV1", "INV2", "+OCT"};
static const char *const N_VOICE[] = {"POLY", "MONO", "LEG"};
static const char *const N_UNI[] = {"OFF", "2x", "3x", "5x", "4x"};
static const char *const N_UNI_STK[] = {"OFF", "OFF", "OFF", "5x", "4x"};
static const char *const N_UNI_PHY[] = {"OFF", "OFF", "OFF", "3x", "3x"};
static const char *const N_GLMODE[] = {"RATE", "TIME"};
static const char *const N_PRIO[] = {"LAST", "LOW", "HIGH"};
static const char *const N_ORDER[] = {"NOTE", "PLAY", "NOTE", "PLAY", "NOTE", "PLAY", "NOTE", "PLAY"};
static const char *const N_ADIR[] = {"FWD", "FWD", "REV", "REV", "PING", "PING", "RND", "RND"};
static const char *const N_CLOCK[] = {"INT", "USB", "TRS", "AUTO"};
static const char *const N_ROUTE[] = {"OWN CH", "SELECTED"};
static const char *const N_NOTE[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const N_BM[] = {"OFF", "40Hz", "50Hz", "63Hz", "80Hz", "100Hz", "125Hz", "160Hz", "200Hz", "250Hz", "315Hz", "400Hz"};
static const char *const N_CRAT[] = {"OFF", "1.5:1", "2:1", "3:1", "4:1", "6:1", "8:1", "12:1", "INF"};
static const char *const N_SHP[] = {"UP", "DOWN"};
static const char *const N_RTYPE[] = {"ROOM", "SPRING", "HALL", "SHIM", "RESO", "PLATE"};
static const char *const N_GO[] = {"--", "GO"};
static const char *const N_ITYPE[] = {"OFF", "SOFT\nCLIP", "HARD\nCLIP", "FOLD", "FUZZ", "BIT\nCRUSHER", "PHASER", "FLANGER", "CHORUS", "TAPE", "VINYL"};
static const char *const N_IRATE[] = {"689", "919", "1.1k", "1.4k", "1.8k", "2.2k", "2.8k", "3.7k", "4.4k", "5.5k",
                                      "7.4k", "8.8k", "11k", "15k", "22k", "44k", 0};
static const char *const N_MSRC[] = {"OFF", "LFO1", "AENV", "VEL", "KEY", "RAND", "MODW", "AT", "EXPR", "S&H", "SLEW",
                                     "ENV2", "LFO2",
                                     "MORPH", "DUCK",
                                     "CYCLE",
                                     "BREATH", "FOOT",
                                     "BEND", "SUS"};
static const char *const N_MDST[] = {"OFF", "PITCH", "CUT", "SHP", "AMP", "PAN", "SAT", "CHO", "DLY", "REV", "RAT1",
                                     "VIB", "E1", "E2", "E3", "E4", "E5", "E6", "E7", "E8", "DEP1",
                                     "RAT2", "DEP2",
                                     "TRIM", "INS A", "INS B", "INS C", "IMIX", "EQLOW", "EQMID", "EQHI", "DUCK",
                                     "ATK2", "DEC2", "SUS2", "REL2", "E2FLT", "E2SHP", "FRES",
                                     "CRT", "CDP", "FDBK", "DMDEP", "DMRAT", "RSIZE", "RDAMP",
                                     "FMODE",
                                     "AATK", "ADEC", "ASUS", "AREL",
                                     "CUT2", "FRES2", "FDRV", "FBLND", "SUBLV", "SPACE", "MORPH", "DRIFT", "OMIX", "ODRV", "NLVL", "NCOL"};          
static const char *const N_ENGNAME[] = {"ANALOG", "-"  , "PHASE", "LOFI", "-"  , "VOICE",
                                             "-"  , "WHEEL", "-"  , "PHYS", "-"  , "NOISE", "FM6",
                                             "-",
                                             "WAVE",
};

static const char *const N_ATG_NONE[] = {"ALL", "ALL", "ALL", "ALL", "ALL", "ALL", "ALL", "ALL", "ALL"};
static const char *const N_ATG_ANALOG[] = {"ALL", "OSC1", "OSC2", "OSC3", "1+2", "2+3", "1+3", "ALL", "ALL"};
static const char *const N_ATG_FM6[] = {"ALL", "OP1", "OP2", "OP3", "OP4", "OP5", "OP6", "ODD", "EVEN"};

#define PD(l, f, mn, mx, df) {l, f, mn, mx, df, 0, 0}
#define PFREE {"-", F_INT, 0, 0, 0, 0, 0}
#define PE(l, n, df) {l, F_ENUM, 0, (int16_t)(sizeof(n) / sizeof(n[0]) - 1), df, n, 0}

static const char *const N_ANALOG_WAVE[] = {"SAW", "SQUARE", "TRIANGLE", "SINE", "PULSE", "WAVEFOLD", "SAW\n& TRI", "PULSE\n& SAW", "NOISE"};
static const char *const N_ANALOG_SR[] = {"OFF", "SYNC", "RING", "RING SYNC"};
_Static_assert(NELEM(N_ANALOG_WAVE) == AW_N && NELEM(N_ANALOG_SR) == 4, "eng_analog.c: ANALOG's waves and their names");
static const param_desc_t TP[P_COUNT] = {
    [P_LEVEL] = PD("LVL", F_DB, 0, 127, 112),
    [P_ATK] = PD("ATK", F_TIME, 0, 127, 10),
    [P_DEC] = PD("DEC", F_TIME, 0, 127, 70),
    [P_SUS] = PD("SUS", F_PCT, 0, 127, 90),
    [P_REL] = PD("REL", F_TIME, 0, 127, 60),
    [P_ED_FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_ED_PIT] = PD("PIT", F_ENVPIT, -64, 63, 0),
    [P_ED_SHP] = PD("SHP", F_BIPCT, -64, 63, 0),
    [P_EQLG] = PD("LOW", F_EQDB, -12, 12, 0),
    [P_LRATE] = PD("RATE", F_LFOHZ, 0, 127, 60),
    [P_LWAVE] = PE("WAVE", N_LWAVE, 0),
    [P_LPHASE] = PD("PHS", F_PHASE, 0, 127, 0),
    [P_LFADE] = PD("FADE", F_FADE, 0, 127, 0),
    [P_LD_PIT] = PD("PIT", F_ENVPIT, -64, 63, 0),
    [P_LD_FLT] = PD("FLT", F_ENVCUT, -64, 63, 0),
    [P_LD_SHP] = PD("SHP", F_BIPCT, -64, 63, 0),
    [P_LD_AMP] = PD("AMP", F_AMPDB, 0, 127, 0),
    [P_AMODE] = PE("MODE", N_AMODE, 0),
    [P_ARATE] = PE("RATE", N_DIV, 2),
    [P_AOCT] = PD("OCT", F_INT, 1, 4, 1),
    [P_AGATE] = PD("GATE", F_PCT, 1, 127, 64),
    [P_ASWING] = PD("SWG", F_PCT, 50, 75, 50),
    [P_APROB] = PD("PROB", F_CHANCE, 0, 127, 127),
    [P_AHOLD] = PE("HOLD", N_HOLD, 0),
    [P_AORDER] = PE("ORD", N_ORDER, 0),
    [P_RES2] = PD("RES", F_PCT, -64, 127, 0),
    [P_DRV2] = PD("DRIVE", F_TWDRVDB, 0, 127, 0),
    [P_KTRK] = PD("KTRK", F_KTRK, -63, 63, 32),
    [P_TRANS] = PD("TRN", F_SEMI, -24, 24, 0),
    [P_SLEN] = PD("LEN", F_STEPS, 1, NSTEP, 16),
    [P_SDIV] = PE("DIV", N_DIV, 2),
    [P_SSWING] = PD("SWG", F_PCT, 50, 75, 50),
    [P_SGATE] = PD("GATE", F_PCT, 1, 127, 64),
    [P_DIST] = PD("SAT", F_SATDB, 0, 127, 0),
    [P_CHOR] = PD("CHO", F_PCT, 0, 127, 0),
    [P_DLY] = PD("DLY", F_PCT, 0, 127, 0),
    [P_REV] = PD("REV", F_PCT, 0, 127, 0),
    [P_VOICE] = PE("VCE", N_VOICE, 0),
    [P_GLIDE] = PD("GLD", F_GLRATE, 0, 127, 0),
    [P_GLMODE] = PE("GLMOD", N_GLMODE, 0),
    [P_PRIO] = PE("PRIO", N_PRIO, 0),
    [P_TWTYPE] = PE("TYPE", N_TWTYPE, 0),
    [P_DETUNE] = PD("DTUNE", F_UDET, 0, 127, 40),
    [P_PAN] = PD("PAN", F_PAN, -64, 63, 0),
    [P_MUTE] = PE("MUTE", N_ONOFF, 0),
    [P_FREEA] = PD("CUT", F_FILT, 0, UF_STEPS, UF_STEPS),
    [P_FREEB] = PD("RES", F_PCT, 0, 127, 0),
    [P_FREEC] = PD("MODE", F_FMODE, 0, UF_HP, 0),
    [P_FREED] = {"SLOPE", F_ENUM, 1, 2, 1, N_SLOPE, 0},
#define MSLOT(k) [P_M##k##SRC] = PE("SRC" #k, N_MSRC, 0), [P_M##k##DST] = PE("DST" #k, N_MDST, 0), \
                 [P_M##k##AMT] = PD("AMT" #k, F_BIPCT, -64, 63, 0)
    MSLOT(1), MSLOT(2), MSLOT(3), MSLOT(4), MSLOT(5), MSLOT(6), MSLOT(7), MSLOT(8),
#undef MSLOT
    [P_E2ATK] = PD("ATK2", F_TIME, 0, 127, 10),
    [P_E2DEC] = PD("DEC2", F_TIME, 0, 127, 70),
    [P_E2SUS] = PD("SUS2", F_PCT, 0, 127, 90),
    [P_E2REL] = PD("REL2", F_TIME, 0, 127, 60),
    [P_L2RATE] = PD("RATE2", F_LFOHZ, 0, 127, 60),
    [P_L2WAVE] = PE("WAVE2", N_LWAVE, 0),
    [P_L2PHASE] = PD("PHS2", F_PHASE, 0, 127, 0),
    [P_L2FADE] = PD("FADE2", F_FADE, 0, 127, 0),
    [P_CHRD] = PE("CHRD", N_CHRD, 0),
    [P_VOIC] = PE("VOIC", N_VOIC, 0),
    [P_L2SYNC] = PE("SYNC2", N_LSYNC, 0),
    [P_L2TRIG] = PE("TRIG2", N_LTRIG, 1),
    [P_L2POL] = PE("POL2", N_LPOL, 0),
    [P_ATGT] = PE("TRGT", N_ATG_FM6, 0),
    [P_EQLF] = PD("LO HZ", F_EQLO, -24, 24, 0),
    [P_EQMG] = PD("MID", F_EQDB, -12, 12, 0),
    [P_EQMF] = PD("MD HZ", F_EQMID, -24, 24, 0),
    [P_EQMQ] = PD("Q", F_EQQ, -12, 12, 0),
    [P_LSYNC] = PE("SYNC", N_LSYNC, 0),
    [P_LTRIG] = PE("TRIG", N_LTRIG, 1),
    [P_LPOL] = PE("POL", N_LPOL, 0),
    [P_SQNT] = PE("QNTZ", N_ONOFF, 1),
    [P_SPRD] = PD("SPRD", F_PCT, 0, 127, 0),
    [P_ITYPE] = PE("INSRT", N_ITYPE, 0),
    [P_IA] = PD("INS A", F_PCT, 0, 127, 64),
    [P_IB] = PD("INS B", F_PCT, 0, 127, 96),
    [P_IC] = PD("INS C", F_PCT, 0, 127, 96),
    [P_IMIX] = PD("MIX", F_PCT, 0, 127, 127),
    [P_BLEND] = PD("BLEND", F_BIPCT, -64, 63, 0),
    [P_ESYNC] = PE("ESYNC", N_ONOFF, 0),
    [P_EQHG] = PD("HIGH", F_EQDB, -12, 12, 0),
    [P_EQHF] = PD("HI HZ", F_EQHI, -24, 12, 0),
    [P_DKCRV] = PE("CURVE", N_DKCRV, 1),
    [P_CUT2] = {"CUTOFF", F_INT, -63, 82, 0, 0, 0},
    [P_DKDEP] = PD("DEPTH", F_DKDEP, 0, 100, 0),
    [P_DKATK] = {"ATK", F_INT, 1, 100, 5, 0, "ms"},
    [P_TRIM] = PD("TRIM", F_DB, 0, 127, 104),
    [P_DKRLS] = PD("RLS", F_DKRLS, 0, 67, 36),
    [P_DKSRC] = PE("SRC", N_DKSRC, 3),
    [P_DKRATE] = PE("RATE", N_DIV, 0),
    [P_DKTHR] = PD("THR", F_DKTHR, 0, 100, 30),
    [P_E2FLT] = PD("FLT", F_ENVCUT, -64, 63, 0),
    [P_E2SHP] = PD("SHP", F_BIPCT, -64, 63, 0),
    [P_L2PIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [P_L2FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_L2SHP] = PD("SHP", F_BIPCT, -64, 63, 0),
};

static const param_desc_t XTP[NX] = {
    [X_ROUTE] = PE("ROUTE", N_TWROUTE, 0),
    [X_LINK] = PE("LINK", N_ONOFF, 1),
    [X_KTRK2] = PD("KTRK2", F_KTRK, -63, 63, 0),
    [X_ENV2] = PD("ENV2", F_ENVCUT, -64, 63, 0),
    [X_LFO1] = PD("LFO1", F_ENVCUT, -64, 63, 0),
    [X_LFO2] = PD("LFO2", F_ENVCUT, -64, 63, 0),
    [X_SUBLVL] = PD("LEVEL", F_SUBDB, 0, 127, 0),
    [X_SUBOCT] = PE("OCTAVE", N_SUBOCT, 1),
    [X_SUBWAVE] = PE("WAVE", N_SUBWAVE, 0),
    [X_DRIFT] = PD("ANALOG DRIFT", F_PCT, 0, 127, 0),
    [X_CYMODE] = PE("MODE", N_CYMODE, 0),
    [X_CYRISE] = PD("RISE", F_TIME, 0, 127, 10),
    [X_CYFALL] = PD("FALL", F_TIME, 0, 127, 70),
    [X_CYCURVE] = PD("CURVE", F_BIPCT, -64, 63, 0),
    [X_CYSYNC] = PE("SYNC", N_ONOFF, 0),
    [X_ESAT] = PD("SATN", F_BIPCT, -64, 63, 0),
    [X_E2BLD] = PD("FBLND", F_BIPCT, -64, 63, 0),
    [X_E2DRV] = PD("FDRV", F_BIPCT, -64, 63, 0),
    [X_E2RES] = PD("MRES", F_BIPCT, -64, 63, 0),
    [X_CYCUT2] = PD("TCUT", F_ENVCUT, -64, 63, 0),
    [X_CYPAN] = PD("PAN", F_BIPCT, -64, 63, 0),
    [X_CYPIT] = PD("PIT", F_ENVPIT, -64, 63, 0),
    [X_L2RES2] = PD("TRES", F_BIPCT, -64, 63, 0),
    [X_L2FMODE] = PD("MMODE", F_BIPCT, -64, 63, 0),
    [X_L2BLD] = PD("FBLND", F_BIPCT, -64, 63, 0),
    [X_LFO1LVL] = PD("LVL", F_PCT, 0, 127, 127),
    [X_LFO2LVL] = PD("LVL", F_PCT, 0, 127, 127),
    [X_STRUM] = {"STRUM", F_INT, 0, 100, 0, 0, "ms"},
    [X_SUBCLEAN] = PD("CLEAN", F_PCT, 0, 127, 0),
    [X_BGUARD] = PE("BASS GUARD", N_ONOFF, 0),
    [X_NONE] = PFREE,
    [X_OW1] = PE("WAV1", N_ANALOG_WAVE, 0),
    [X_OW2] = PE("WAV2", N_ANALOG_WAVE, 0),
    [X_OW3] = PE("WAV3", N_ANALOG_WAVE, 0),
    [X_OSYNC] = PE("SYNC/RING", N_ANALOG_SR, 0),
    [X_ODRV] = PD("DRV", F_ADRVDB, 0, 127, 0),
    [X_NCOL] = PD("COLOR", F_PCT, 0, 127, 0),
    [X_NLVL] = PD("LEVEL", F_SUBDB, 0, 127, 0),
#define MSLOT(k) [X_M##k##SRC] = PE("SRC" #k, N_MSRC, 0), [X_M##k##DST] = PE("DST" #k, N_MDST, 0), [X_M##k##AMT] = PD("AMT" #k, F_BIPCT, -64, 63, 0)
    MSLOT(9), MSLOT(10), MSLOT(11), MSLOT(12),
#undef MSLOT
    [X_UNI] = PE("UNISON", N_UNI, 0),
};
static uint32_t stk_eng(uint32_t eng) { return eng != ENGI_PHYS && eng != ENGI_FM6 && eng != 7u  ; }
static uint32_t uni_of(const int16_t *p, uint32_t eng)
{
    uint32_t u = (uint32_t)p[XW_BASE + X_UNI];
    if (u >= UNI_5X && p[P_VOICE] == V_POLY)
        u = UNI_3X;
    return u >= UNI_5X || stk_eng(eng) ? u : UNI_OFF;
}
static int voice_old(int32_t mode) { return mode == V_UNI_OLD; }
static const param_desc_t XTP_UNI[3] = {
    {"UNISON", F_ENUM, 0, UNI_3X, 0, N_UNI, 0},
    {"UNISON", F_ENUM, 0, UNI_4X, 0, N_UNI_STK, 0},
    {"UNISON", F_ENUM, 0, UNI_4X, 0, N_UNI_PHY, 0},
};
static const param_desc_t XTP_SYNC[2] = {
    {"RISE", F_INT, 0, 127, 10, ESYNC_NAMES, 0},
    {"FALL", F_INT, 0, 127, 70, ESYNC_NAMES, 0},
};
enum { TT_OFF, TT_LP, TT_BP, TT_HP, TT_NOTCH, TT_LADDER, TT_COMB };
static int32_t res_law1(int32_t slope) { return slope == 2; }
static int32_t res_law2(int32_t type) { return type >= TT_LADDER ? 3 : 2; }
static int32_t res_new(int32_t v, int32_t law)
{
    int32_t k, i, b = 0, bd = 0x7FFFFFFF;
    if (v <= 0 || law == 3)
        return v;
    v = v > 127 ? 127 : v;
    k = law == 1 ? 3135 - ((v * 2731) >> 7) : law ? 8192 - v * 7168 / 127 : 8192 - v * 7600 / 127;
    for (i = 0; i < 128; i++) {
        int32_t d = res_k(i * 256, law == 1) - k;
        d = d < 0 ? -d : d;
        if (d < bd)
            bd = d, b = i;
    }
    return b;
}
static int32_t res_old(int32_t v, int32_t law)
{
    int32_t i;
    if (v <= 0 || law == 3)
        return v;
    for (i = 0; i < 127 && res_new(i, law) < v; i++)
        ;
    return i;
}
static const param_desc_t XTP_COMB[4] = {
    PD("ENV2", F_COMBST, -64, 63, 0), PD("LFO1", F_COMBST, -64, 63, 0), PD("LFO2", F_COMBST, -64, 63, 0), PD("TCUT", F_COMBST, -64, 63, 0),
};
static const param_desc_t TWD_OFFSET = {"OFFSET", F_DSEMI, -TW_OFF_MAX, TW_OFF_MAX, 0, 0, 0};
static const param_desc_t TWD_CUTOFF = {"CUTOFF", F_FILT, 0, UF_STEPS, UF_STEPS, 0, 0};
static const param_desc_t TWD_TUNE = {"TUNE", F_SEMI, -24, 24, 0, 0, 0};
static const param_desc_t TWD_RES = {"RES", F_PCT, 0, 127, 0, 0, 0};
static const param_desc_t TWD_FDBK = {"FDBK", F_BIPCT, -64, 63, 0, 0, 0};
static const param_desc_t SCALE_D = PE("SCALE", N_SCALE, 0);
static const param_desc_t ROOT_D = PD("ROOT", F_NOTE, 0, 11, 0);
static const param_desc_t XFREE_D = PFREE;
static const param_desc_t *xdesc(const track_t *t, uint32_t k)
{
    if (k >= NX)
        return &XFREE_D;
    if (t && XV(t, X_CYSYNC) && (k == X_CYRISE || k == X_CYFALL))
        return &XTP_SYNC[k - X_CYRISE];
    if (t && t->p[P_TWTYPE] == 6) {
        if (k == X_ENV2 || k == X_LFO1 || k == X_LFO2)
            return &XTP_COMB[k == X_ENV2 ? 0 : k == X_LFO1 ? 1 : 2];
        if (k == X_CYCUT2)
            return &XTP_COMB[3];
    }
    if (t && k == X_UNI && (t->p[P_VOICE] == V_POLY || !stk_eng(eng_idx(t->eng_req))))
        return &XTP_UNI[stk_eng(eng_idx(t->eng_req)) ? 0 : eng_idx(t->eng_req) == ENGI_PHYS ? 2 : 1];
    return &XTP[k];
}
static const param_desc_t *tw_desc(const track_t *t, uint32_t id)
{
    int comb = t->p[P_TWTYPE] == TT_COMB;
    if (id == P_CUT2)
        return comb ? &TWD_TUNE : XV(t, X_LINK) ? &TWD_OFFSET : &TWD_CUTOFF;
    return comb ? &TWD_FDBK : &TWD_RES;
}
static void ext_defaults(track_t *t)
{
    uint32_t k;
    for (k = 0; k < NX; k++)
        XV(t, k) = XTP[k].def;
}

#define PU(l, f, df, n, u) {l, f, 0, 127, df, n, u}
static const param_desc_t INS_DESC[7][3] = {
    {PU("DRIVE", F_DRVDB, 64, 0, 0), PU("TONE", F_CUTOFF, 96, 0, 0), PU("LEVEL", F_DB, 96, 0, 0)},
    {PU("BITS", F_INT, 99, N_IBITS, 0), PU("RATE", F_INT, 96, N_IRATE, "Hz"), PU("LPF", F_CUTOFF, 96, 0, 0)},
    {PU("RATE", F_LFOHZ, 64, 0, 0), PU("DEPTH", F_PHSW, 96, 0, 0), PU("FDBK", F_PHFB, 96, 0, 0)},
    {PU("WOW", F_WOW, 47, 0, 0), PU("SAT", F_TSATDB, 71, 0, 0), PU("TONE", F_CUTOFF, 110, 0, 0)},
    {PU("DUST", F_DUST, 47, 0, 0), PU("NOISE", F_PCT, 47, 0, 0), PU("WARP", F_WARP, 17, 0, 0)},
    {PU("RATE", F_LFOHZ, 64, 0, 0), PU("DEPTH", F_FLSW, 96, 0, 0), PU("FDBK", F_FLFB, 96, 0, 0)},
    {PU("RATE", F_LFOHZ, 64, 0, 0), PU("DEPTH", F_CHOINS, 96, 0, 0), PU("FDBK", F_CHFB, 96, 0, 0)},
};
#undef PU
static const param_desc_t *ins_desc(int32_t type, uint32_t k)
{
    if (type <= 0 || type >= (int32_t)NELEM(N_ITYPE))
        return &TP[P_IA + k];
    return &INS_DESC[type < 5 ? 0 : type == 5 ? 1 : type == 6 ? 2 : type == 7 ? 5 : type == 8 ? 6 : type - 6][k];
}

static const param_desc_t GP[G_COUNT + 8u] = {
    [G_BPM] = PD("TEMPO", F_BPM, 40, 240, 120),
    [G_SWING] = PD("SWG", F_PCT, 50, 75, 50),
    [G_CLOCK] = PE("CLK", N_CLOCK, CLK_AUTO),
    [G_TUNE] = PD("TUNE", F_TUNEHZ, TUNE_MIN, TUNE_MAX, TUNE_DEF),
    [G_DTIME] = PE("TIME", N_DIV, 1),
    [G_DFDBK] = PD("FDBK", F_DLYFB, 0, 120, 60),
    [G_DCOLOR] = PD("COLR", F_COLOR, 0, 127, 70),
    [G_DMIX] = PD("MIX", F_PCT, 0, 127, 90),
    [G_RSIZE] = PD("SIZE", F_RS_ROOM, 0, 127, 90),
    [G_RDAMP] = PD("DAMP", F_DAMP_ROOM, 0, 127, 60),
    [G_CRATE] = PD("CRT", F_LFOHZ, 0, 127, 49),
    [G_CDEPTH] = PD("CDP", F_CHOBUS, 0, 127, 84),
    [G_DMRATE] = PD("MRATE", F_LFOHZ, 0, 80, 44),
    [G_DMDEP] = PD("MDEPTH", F_DMDEP, 0, 100, 0),
    [G_ROUTE] = PE("ROUT", N_ROUTE, 0),
    [G_DMODE] = PE("MODE", N_DMODE, DMD_DIGITAL),
    [G_SLOT] = PD("SLOT", F_INT, 1, 16, 1),
    [G_SHMOD] = PD("MOD", F_SHIMCT, 0, 100, 0),
    [G_LOAD] = PE("LOAD", N_GO, 0),
    [G_SAVE] = PE("SAVE", N_GO, 0),
    [G_ENGSEL] = PE("ENG", N_ENGNAME, 0),
    [G_RLOCUT] = PD("LOCUT", F_LOCUT, 0, 127, 75),
    [G_CLRSEQ] = PE("CLRSQ", N_GO, 0),
    [G_INITSND] = PE("INIT", N_GO, 0),
    [G_RTYPE] = PE("TYPE", N_RTYPE, 2),
    [G_PINGSPREAD] = PD("SPREAD", F_PCT, 0, 100, 100),
    [G_SHPITCH] = PE("PITCH", N_SHP, SHP_UP),
    [G_CT] = PD("THRESH", F_CTHR, 0, CMP_THR_N - 1u, CMP_THR_DEF),
    [G_CR] = PD("RATIO", F_CRAT, 0, 8, 0),
    [G_CA] = PD("ATTACK", F_CATK, 0, CMP_ATK_N - 1u, CMP_ATK_DEF),
    [G_CL] = PD("RELEASE", F_CREL, 0, CMP_REL_N - 1u, CMP_REL_DEF),
    [G_AW] = PD("ANALOG WARMTH", F_PCT, 0, 100, AW_DEF),
    [G_CHS] = PE("HISS", N_ONOFF, 1),
    [G_WD] = PD("WIDTH", F_PCT, 0, 200, WD_DEF),
    [G_BM] = PD("BMONO", F_BMONO, 0, BM_N, BM_DEF),
};

static uint32_t dly_mode_ui(void)
{
    uint32_t m = (uint32_t)song.g[G_DMODE];
    return m >= DMD_N ? (uint32_t)DMD_DIGITAL : m;
}
static uint32_t dly_modes_here(void) { return 1; }
static uint32_t dly_ev_ui(void) { uint32_t m = dly_mode_ui(); return m == DMD_RAND || m == DMD_OCTUP; }
static const param_desc_t DMD_CHANCE = PD("CHANCE", F_PCT, 0, 100, 0);
static const param_desc_t RSIZE_D[4] = {
    PD("SIZE", F_RS_SPR, 0, 127, 90), PD("SIZE", F_RS_HALL, 0, 127, 90), PD("SIZE", F_RS_PLATE, 0, 127, 90), PD("SIZE", F_PCT, 0, 127, 90),
};
static const param_desc_t RDAMP_D[3] = {
    PD("DAMP", F_DAMP_SPR, 0, 127, 60), PD("DAMP", F_DAMP_HALL, 0, 127, 60), PD("DAMP", F_DAMP_PLATE, 0, 127, 60),
};
static const param_desc_t *glob_desc(uint32_t id)
{
    int32_t ty = song.g[G_RTYPE];
    if (id == G_RSIZE && ty >= 1 && ty <= 5)
        return &RSIZE_D[ty == 1 ? 0 : ty == 2 ? 1 : ty == 5 ? 2 : 3];
    if (id == G_RDAMP && (ty == 1 || ty == 2 || ty == 5))
        return &RDAMP_D[ty == 1 ? 0 : ty == 2 ? 1 : 2];
    return id == G_DMDEP && dly_ev_ui() ? &DMD_CHANCE : &GP[id];
}
static const char *dly_mode_why(uint32_t id)
{
    uint32_t m = dly_mode_ui();
    if (id == G_PINGSPREAD && duell_mode_req == DM_SPLIT)
        return "DUEL";
    if (id == G_DMRATE && dly_ev_ui())
        return N_DMODE[m];
    if (id == G_PINGSPREAD && m == DMD_DIGITAL)
        return N_DMODE[DMD_DIGITAL];
    return 0;
}

static const char *dly_mode_full(void)
{
    uint32_t m = (uint32_t)song.g[G_DMODE];
    return N_DMODE_FULL[m >= DMD_N ? (uint32_t)DMD_DIGITAL : m];
}

static uint8_t dmd_auto;
static uint32_t dly_mode_changed(int32_t was)
{
    uint32_t ev_now = song.g[G_DMODE] == DMD_RAND || song.g[G_DMODE] == DMD_OCTUP, ev_was = was == DMD_RAND || was == DMD_OCTUP;
    if (ev_now && !ev_was && song.g[G_DMDEP] == 0) {
        song.g[G_DMDEP] = DMD_CHANCE_DEF;
        dmd_auto = 1;
        return 1;
    }
    if (!ev_now && ev_was && dmd_auto && song.g[G_DMDEP] == DMD_CHANCE_DEF)
        song.g[G_DMDEP] = 0;
    if (!ev_now)
        dmd_auto = 0;
    return 0;
}

static const uint8_t ATG_BITS[ATG_KINDS][9] = {
    {0},
    {0, 1, 2, 4, 3, 6, 5},
    {0, 1u << 5, 1u << 4, 1u << 3, 1u << 2, 1u << 1, 1u, (1u << 5) | (1u << 3) | (1u << 1), (1u << 4) | (1u << 2) | 1u},
};
static const param_desc_t ATG_DESC[ATG_KINDS] = {
    {"TRGT", F_ENUM, 0, 0, 0, N_ATG_NONE, 0},
    {"TRGT", F_ENUM, 0, 6, 0, N_ATG_ANALOG, 0},
    {"TRGT", F_ENUM, 0, 8, 0, N_ATG_FM6, 0},
};
static uint32_t atgt_bits(const track_t *t)
{
    uint32_t k = ENGINES[t->engine]->atgt, v = (uint32_t)t->p[P_ATGT];
    if (!arp_mode(t) || k >= ATG_KINDS || v > (uint32_t)ATG_DESC[k].max)
        return 0;
    return ATG_BITS[k][v];
}

static const param_desc_t ADIR_DESC = PE("DIR", N_ADIR, 0);
static const param_desc_t GLIDE_TIME_D = PD("GLD", F_GLTIME, 0, 127, 0);
#define MXD(k, f) {"AMT" #k, f, -64, 63, 0, 0, 0}
#define MXROW(f) {MXD(1, f), MXD(2, f), MXD(3, f), MXD(4, f), MXD(5, f), MXD(6, f), MXD(7, f), MXD(8, f), MXD(9, f), MXD(10, f), MXD(11, f), MXD(12, f)}
enum { MXU_PITCH, MXU_CUT, MXU_COMB, MXU_AMP, MXU_LEVEL, MXU_E2, MXU_N };
static const param_desc_t MX_DESC[MXU_N][NMSLOT] = {MXROW(F_ENVPIT), MXROW(F_ENVCUT), MXROW(F_COMBST), MXROW(F_MXAMP), MXROW(F_MXLVL), MXROW(F_MXE2)};
#undef MXROW
#undef MXD
static uint32_t mslot_of(uint32_t w), mslot_v(uint32_t w);
static const param_desc_t *mx_amt_desc(const track_t *t, uint32_t k, int32_t src, int32_t dst);
static const param_desc_t *track_desc(const track_t *t, uint32_t id)
{
    if (mslot_of(id) && mslot_v(id) == 2u)
        return mx_amt_desc(t, mslot_of(id) - 1u, t->p[id - 2u], t->p[id - 1u]);
    if (id == P_GLIDE && t->p[P_GLMODE])
        return &GLIDE_TIME_D;
    if (id == P_AORDER && t->p[P_AMODE] == AM_SEQ_ID)
        return &ADIR_DESC;
    if (id >= P_COUNT)
        return id >= XW_BASE ? xdesc(t, id - XW_BASE) : &XFREE_D;
    if (id == P_CUT2 || id == P_RES2)
        return tw_desc(t, id);
    if (id == P_ATGT) {
        uint32_t k = ENGINES[eng_idx(t->eng_req)]->atgt;
        return &ATG_DESC[k < ATG_KINDS ? k : 0];
    }
    if (id >= P_E0 && id <= P_E7) {
        const engine_t *e = ENGINES[eng_idx(t->eng_req)];
        const param_desc_t *d = e->desc ? e->desc(t, id - P_E0) : 0;
        return d ? d : &e->edit[id - P_E0];
    }
    if (id >= P_IA && id <= P_IC)
        return ins_desc(t->p[P_ITYPE], id - P_IA);
    if (eng_idx(t->eng_req) == ENGI_FM6 && (id == P_ATK || id == P_DEC || id == P_SUS || id == P_REL))
        return &FM6_ENV_DESC[id == P_ATK ? 0 : id == P_DEC ? 1 : id == P_SUS ? 2 : 3];
    if (t->p[P_ESYNC] && (id == P_ATK || id == P_DEC || id == P_REL))
        return &ESYNC_DESC[id == P_ATK ? 0 : id == P_DEC ? 1 : 2];
    if (t->p[P_ESYNC] && (id == P_E2ATK || id == P_E2DEC || id == P_E2REL))
        return &ESYNC_DESC[id == P_E2ATK ? 3 : id == P_E2DEC ? 4 : 5];
    return &TP[id];
}

static const param_desc_t *param_desc_of(uint32_t e, uint32_t id)
{
    return id >= XW_BASE ? xdesc(0, id - XW_BASE) : id >= P_COUNT ? &XFREE_D : id >= P_E0 ? &ENGINES[e]->edit[id - P_E0] : &TP[id];
}

static int32_t param_fit(const param_desc_t *d, int32_t v)
{
    v = clamp(v, d->min, d->max);
    if (d->names == N_FM6_PATCH)
        return v > (int32_t)FM6_OWN ? (int32_t)FM6_OWN : v;
    return v;
}

static int enum_skip(const param_desc_t *d, int32_t v)
{
    return (d->names == N_FM6_PATCH && !fm6_slot_ok(v)) || ((d->names == N_UNI_STK || d->names == N_UNI_PHY) && (v == UNI_2X || v == UNI_3X)) || (d->names == N_UNI_PHY && v == UNI_4X);
}
static int32_t enum_step(const param_desc_t *d, int32_t from, int32_t v)
{
    int32_t dir = v > from ? 1 : -1, w = v;
    while (w != from && enum_skip(d, w))
        w = w + dir > d->max || w + dir < d->min ? from : w + dir;
    while (w == from && v != from && enum_skip(d, v))
        v -= dir;
    return w == from ? v : w;
}

static const uint8_t DIV_ORDER[17] = {9, 8, 7, 13, 6, 14, 11, 0, 15, 10, 1, 16, 4, 2, 5, 3, 12};
static const uint8_t LSYNC_ORDER[18] = {0, 1, 2, 3, 14, 4, 15, 12, 5, 16, 11, 6, 17, 7, 8, 9, 10, 13};
static const uint8_t MSRC_ORDER[20] = {0, 2, 11, 15, 1, 12, 3, 4, 5, 6, 7, 8, 9, 10, 13, 14, 16, 17, 18, 19};
static const uint8_t MDST_ORDER[63] = {0,
                                       1, 11, 58,
                                       2, 38, 46, 51, 52, 53, 54,
                                       4, 23, 5,
                                       3, 59, 60, 12, 13, 14, 15, 16, 17, 18, 19, 55, 61, 62,
                                       47, 48, 49, 50,
                                       32, 33, 34, 35, 36, 37,
                                       10, 20, 21, 22,
                                       24, 25, 26, 27,
                                       31,
                                       6, 28, 29, 30,
                                       7, 39, 40,
                                       8, 41, 42, 43,
                                       9, 45, 44,
                                       56,
                                       57};
_Static_assert(sizeof MDST_ORDER == NELEM(N_MDST) && sizeof MSRC_ORDER == NELEM(N_MSRC), "the matrix lists' knob order: every value once");
static const uint8_t AMODE_ORDER[16] = {0, 15, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14};
static const uint8_t CLK_ORDER[4] = {CLK_AUTO, 0, 1, 2};
static const uint8_t DKSRC_ORDER[4] = {3, 0, 1, 2};
static const uint8_t CHRD_ORDER[10] = {0, 3, 4, 5, 6, 7, 8, 9, 1, 2};
_Static_assert(sizeof CHRD_ORDER == NELEM(N_CHRD), "CHRD_ORDER: every chord once");
static const uint8_t UNI_ORDER[5] = {UNI_OFF, UNI_2X, UNI_3X, UNI_4X, UNI_5X};
static const uint8_t *enum_order(const param_desc_t *d)
{
    return d->names == N_UNI || d->names == N_UNI_STK || d->names == N_UNI_PHY ? UNI_ORDER : d->names == N_DIV ? DIV_ORDER : d->names == N_LSYNC ? LSYNC_ORDER
           : d->names == N_AMODE ? AMODE_ORDER : d->names == N_CLOCK ? CLK_ORDER : d->names == N_DKSRC ? DKSRC_ORDER : d->names == N_CHRD ? CHRD_ORDER : d->names == N_MSRC ? MSRC_ORDER : d->names == N_MDST ? MDST_ORDER : 0;
}
static int32_t enum_rank(const param_desc_t *d, int32_t v)
{
    const uint8_t *o = enum_order(d);
    int32_t r;
    if (d->names == N_ORDER)
        return v & 1 ? 7 : 0;
    if (d->names == N_ADIR)
        return ((v >> 1) * 7 + 1) / 3;
    for (r = 0; o && r < d->max - d->min; r++)
        if (o[r] == v - d->min)
            break;
    return o ? r + d->min : v;
}
static int32_t enum_count(const param_desc_t *d) { return d->names == N_ORDER ? 2 : d->names == N_ADIR ? 4 : d->max - d->min + 1; }
static int32_t enum_place(const param_desc_t *d, int32_t v) { return clamp(enum_rank(d, v) - d->min, 0, d->max - d->min) * enum_count(d) / (d->max - d->min + 1); }
static int32_t param_turn(const param_desc_t *d, int32_t v, int32_t steps)
{
    const uint8_t *o = enum_order(d);
    if (d->names == N_ORDER)
        return steps ? (v & ~1) | (steps > 0) : v;
    if (d->names == N_ADIR)
        return (v & 1) | clamp((v >> 1) + steps, 0, 3) << 1;
    if (o) {
        int32_t r = clamp(enum_rank(d, v) - d->min + steps, 0, d->max - d->min);
        while (r && enum_skip(d, o[r] + d->min))
            r += steps > 0 ? 1 : -1;
        return o[r] + d->min;
    }
    if (d->names == ESYNC_NAMES) {
        int32_t k = clamp((int32_t)esync_idx(v) + steps, 0, ESYNC_N - 1);
        return (k * 128 + ESYNC_N - 1) / ESYNC_N;
    }
    return enum_step(d, v, clamp(v + steps, d->min, d->max));
}

static uint8_t fmt_named;

static const uint16_t RS_MS10[4][17] = {
    {69, 72, 76, 80, 85, 91, 101, 109, 121, 133, 146, 162, 188, 211, 250, 299, 363},
    {37, 40, 44, 54, 58, 70, 76, 89, 103, 108, 125, 147, 161, 196, 229, 279, 337},
    {50, 67, 76, 92, 114, 132, 149, 160, 183, 219, 259, 319, 376, 430, 479, 550, 595},
    {60, 72, 88, 100, 114, 132, 150, 166, 189, 216, 249, 284, 319, 358, 400, 457, 515},
};
static void cmp_fmt_time(char *val, uint32_t x)
{
    uint32_t w = x / 1000u, f = x % 1000u / 10u, n;
    fmt_int(val, (int32_t)w);
    if (f) {
        n = str_len(val);
        val[n++] = '.';
        val[n++] = (char)('0' + f / 10u);
        if (f % 10u)
            val[n++] = (char)('0' + f % 10u);
        val[n] = 0;
    }
}
static const uint16_t SUB_CURVE[18];
static uint32_t ru_log2(uint32_t x)
{
    uint32_t n = 31u - (uint32_t)__builtin_clz(x), m = x << (31u - n), f = 0, k;
    for (k = 0; k < 16u; k++) {
        uint64_t q = (uint64_t)m * m;
        f <<= 1;
        if (q >> 63) {
            f |= 1u;
            m = (uint32_t)(q >> 32);
        } else {
            m = (uint32_t)(q >> 31);
        }
    }
    return (n << 16) | f;
}
static uint32_t ru_pow2(uint32_t x)
{
    static const uint16_t P[9] = {16384, 17867, 19484, 21247, 23170, 25268, 27554, 30048, 32768};
    uint32_t i = (x >> 13) & 7u, f = x & 8191u;
    return (P[i] + (((uint32_t)(P[i + 1] - P[i]) * f) >> 13)) << (x >> 16);
}
static int32_t ru_db10(uint32_t num, uint32_t den)
{
    int32_t d = (int32_t)ru_log2(num) - (int32_t)ru_log2(den);
    return (int32_t)(((int64_t)d * 61651 + (d < 0 ? -(1 << 25) : 1 << 25)) / (1 << 26));
}
static void ru_num(char *val, int32_t x, uint32_t dec, int plus)
{
    uint32_t a = (uint32_t)(x < 0 ? -x : x), one = dec > 1u ? 100u : dec ? 10u : 1u;
    if (dec && a >= 100u * one) {
        a = (a + one / 2u) / one;
        dec = 0, one = 1u;
    }
    if (x < 0 && a)
        *val++ = '-';
    else if (x > 0 && plus && a)
        *val++ = '+';
    fmt_int(val, (int32_t)(a / one));
    if (dec) {
        val += str_len(val);
        *val++ = '.';
        if (dec > 1u)
            *val++ = (char)('0' + a / 10u % 10u);
        *val++ = (char)('0' + a % 10u);
        *val = 0;
    }
}
static void ru_time(char *val, const char **unit, uint32_t ms10)
{
    if (ms10 < 100u) {
        ru_num(val, (int32_t)ms10, 1, 0);
        *unit = "ms";
    } else if (ms10 < 10000u) {
        fmt_int(val, (int32_t)((ms10 + 5u) / 10u));
        *unit = "ms";
    } else {
        if (ms10 >= 100000u)
            ru_num(val, (int32_t)((ms10 + 500u) / 1000u), 1, 0);
        else
            ru_num(val, (int32_t)((ms10 + 50u) / 100u), 2, 0);
        *unit = "s";
    }
}
static void ru_hz(char *val, const char **unit, uint32_t hz)
{
    if (hz < 1000u) {
        fmt_int(val, (int32_t)hz);
        *unit = "Hz";
    } else {
        if (hz < 9950u)
            ru_num(val, (int32_t)((hz + 50u) / 100u), 1, 0);
        else
            fmt_int(val, (int32_t)((hz + 500u) / 1000u));
        *unit = "kHz";
    }
}
static uint32_t ru_pole_hz(int32_t a, uint32_t fs)
{
    uint32_t r = 0, b, s, lo = 0, hi = 1u << 30, m;
    if (a <= 0)
        return 0;
    for (b = 1u << 15; b; b >>= 1)
        if ((r | b) * (r | b) <= (uint32_t)a << 15)
            r |= b;
    s = ((uint32_t)(32768 - a) << 14) / (r ? r : 1u);
    if (s >= 32767u)
        return 0;
    while (hi - lo > 1024u) {
        m = lo + (hi - lo) / 2u;
        if (osc_sine(m) < (int32_t)s)
            lo = m;
        else
            hi = m;
    }
    return (uint32_t)(((uint64_t)lo * fs) >> 31);
}
static void ru_pct(char *val, const char **unit, uint32_t num, uint32_t den)
{
    fmt_int(val, (int32_t)((num * 100u + den / 2u) / den));
    *unit = "%";
}
static void ru_word(char *val, const char *w) { str_cpy(val, w, PV_LEN); fmt_named = 1; }
static void ru_unit(char *val, const char **unit, int32_t x, uint32_t dec, int plus, const char *u)
{
    if (plus && dec == 1u && ((x >= 100 && (u[0] == 'd' || u[0] == 'o')) || (x <= -100 && u[0] == 'o'))) {
        x = (x + (x < 0 ? -5 : 5)) / 10;
        dec = 0;
    }
    ru_num(val, x, dec, plus);
    *unit = u;
}
static __attribute__((noinline)) void fmt_real(const param_desc_t *d, int32_t v, char *val, const char **unit)
{
    int32_t a;
    uint32_t u, hz;
    v = v < d->min ? d->min : v > d->max ? d->max : v;
    u = (uint32_t)(v < 0 ? 0 : v);
    switch (d->fmt) {
    case F_OFFTIME:
        if (!v)
            ru_word(val, "OFF");
        else
            ru_time(val, unit, TIME_MS_X10[u & 127u]);
        break;
    case F_FADE: {
        uint32_t st = (uint32_t)ENV_LIN[u & 127u] >> 9, n;
        if (!v) {
            ru_word(val, "OFF");
            break;
        }
        n = (32767u + (st ? st : 1u) - 1u) / (st ? st : 1u);
        ru_time(val, unit, (n * (CTL * 10000u / 100u) + FS / 200u) / (FS / 100u));
        break;
    }
    case F_GLTIME:
        if (!v)
            ru_word(val, "OFF");
        else
            ru_time(val, unit, ((1u + u * u / 8u) * (CTL * 10000u / 100u) + FS / 200u) / (FS / 100u));
        break;
    case F_GLRATE: {
        uint32_t ms10, k = (uint32_t)ENV_LIN[u & 127u];
        if (!v) {
            ru_word(val, "OFF");
            break;
        }
        if (k > 192u << 14)
            k = 192u << 14;
        ms10 = (uint32_t)((uint64_t)(192u << 14) * (CTL * 10000u) / ((uint64_t)k * FS));
        ru_time(val, unit, ms10);
        *unit = (*unit)[0] == 'm' ? "ms/oct" : "s/oct";
        str_cpy(val + str_len(val), "\n", 2);
        break;
    }
    case F_DLYFB: ru_pct(val, unit, u * 230u, 32768u); break;
    case F_PHFB: ru_pct(val, unit, u * 180u, 32768u); break;
    case F_FLFB: ru_pct(val, unit, u * 219u, 32768u); break;
    case F_CHFB: ru_pct(val, unit, u * 103u, 32768u); break;
    case F_CHANCE: ru_pct(val, unit, u + 1u, 128u); break;
    case F_SATDB: ru_unit(val, unit, ru_db10(4096u + 2u * u * u, 4096u), 1, 0, "dB"); break;
    case F_DRVDB: ru_unit(val, unit, ru_db10(4096u + 3u * u * u, 4096u), 1, 0, "dB"); break;
    case F_TSATDB: ru_unit(val, unit, ru_db10(4096u + u * u, 4096u), 1, 0, "dB"); break;
    case F_ADRVDB: ru_unit(val, unit, ru_db10(32768u + u * 512u, 32768u), 1, 0, "dB"); break;
    case F_WDRVDB: ru_unit(val, unit, v ? ru_db10(256u + u * 6u, 256u) : 0, 1, 0, "dB"); break;
    case F_TWDRVDB:
        if (!v)
            ru_word(val, "OFF");
        else
            ru_unit(val, unit, ru_db10(4096u + 2u * u * u, 4096u), 1, 0, "dB");
        break;
    case F_WSYNC: ru_unit(val, unit, (v * 360 + 63) / 127, 1, 0, "st"); break;
    case F_SYNCST: ru_unit(val, unit, (v * 30 + 8) / 16, 1, 0, "st"); break;
    case F_PW: ru_unit(val, unit, 500 + (v * 1000 + (v < 0 ? -128 : 128)) / 256, 1, 0, "%"); break;
    case F_LPW:
        ru_unit(val, unit, 125 * (1 + (int32_t)(u / 32u)), 1, 0, "%");
        break;
    case F_LPWS: {
        static const uint16_t W[4] = {125, 250, 500, 750};
        ru_unit(val, unit, W[(u / 32u) & 3u], 1, 0, "%");
        break;
    }
    case F_CRHZ:
    case F_CRHZ2:
        ru_hz(val, unit, FS / (1u + u / 8u + (d->fmt == F_CRHZ2)));
        break;
    case F_NDENS: {
        uint32_t e = u * 22u, r = 1u << (e >> 8), x;
        if (!v) {
            ru_word(val, "OFF");
            break;
        }
        r += (r * (e & 255u)) >> 8;
        x = (((r * 97391u) >> 16) * (FS * 10u)) >> 16;
        ru_unit(val, unit, (int32_t)(x < 100u ? x : (x + 5u) / 10u), x < 100u, 0, "/s");
        break;
    }
    case F_DCYMS: {
        uint32_t b = (u >> 2) & 31u;
        if (!b) {
            ru_word(val, "CONST");
            break;
        }
        ru_time(val, unit, b <= 16u ? (b * 15u * 10000u + 120u) / 240u : ((b - 15u) * 16u * 10000u + 120u) / 240u);
        if (b > 16u) {
            char t[12];
            str_cpy(t, val, sizeof t);
            str_cpy(val, "LOOP\n", PV_LEN);
            str_cpy(val + 5, t, 12);
        }
        break;
    }
    case F_SWEEP:
        if (!(u / 8u))
            ru_word(val, "OFF");
        else {
            ru_unit(val, unit, (int32_t)((u / 8u * (FS / 16u) + CTL / 2u) / CTL), 0, 0, "st/s");
            if (str_len(val) > 3u)
                str_cpy(val + str_len(val), "\n", 2);
        }
        break;
    case F_VIBCT:
        a = (int32_t)(((127u * u) >> 4) >> 4);
        ru_unit(val, unit, (int32_t)((((int64_t)(ru_log2(4096u + (uint32_t)a) - (12u << 16))) * 12000 + 32768) >> 16), 1, 0, "ct");
        break;
    case F_TONEHZ:
        hz = ru_pole_hz(32768 - (3000 + (v << 8) > 32767 ? 32767 : 3000 + (v << 8)), FS);
        if (!hz || 3000 + (v << 8) >= 32767)
            ru_word(val, "OPEN");
        else
            ru_hz(val, unit, hz);
        break;
    case F_DAMP_ROOM:
    case F_DAMP_SPR:
    case F_DAMP_HALL:
    case F_DAMP_PLATE:
        a = d->fmt == F_DAMP_ROOM ? v * 200 : d->fmt == F_DAMP_SPR ? 32768 - (26000 - v * 160) : d->fmt == F_DAMP_HALL ? v * 180 :
            32768 - (v <= 60 ? 32767 - v * 6099 / 60 : 26668 - (v - 60) * 16838 / 67);
        hz = ru_pole_hz(a, d->fmt == F_DAMP_HALL || d->fmt == F_DAMP_PLATE ? FS / 2u : FS);
        if (!hz)
            ru_word(val, "OPEN");
        else
            ru_hz(val, unit, hz);
        break;
    case F_COLOR:
        hz = ru_pole_hz(32768 - (2000 + v * 240), FS);
        if (!hz)
            ru_word(val, "OPEN");
        else
            ru_hz(val, unit, hz);
        break;
    case F_RS_ROOM:
    case F_RS_SPR:
    case F_RS_HALL:
    case F_RS_PLATE: {
        const uint16_t *m = RS_MS10[d->fmt - F_RS_ROOM];
        uint32_t i = u >> 3, f = u & 7u;
        uint32_t x = m[i] * 100u;
        if (f)
            x += (uint32_t)((int32_t)(m[i + 1u] - m[i]) * (int32_t)(f * 100u / (i == 15u ? 7u : 8u)));
        ru_time(val, unit, x);
        break;
    }
    case F_SHIMCT: {
        uint32_t dev = (32767u * u * 19u) >> 16;
        ru_unit(val, unit, (int32_t)((((int64_t)(ru_log2(65536u + dev) - (16u << 16))) * 12000 + 32768) >> 16), 1, 0, "ct");
        break;
    }
    case F_CHOBUS: ru_unit(val, unit, (int32_t)((u * 60095u + 5000u) / 10000u), 2, 0, "ms"); break;
    case F_CHOINS: ru_unit(val, unit, (int32_t)((u * 35429u + 5000u) / 10000u), 2, 0, "ms"); break;
    case F_FLSW: ru_unit(val, unit, (int32_t)((u * 37305u + 5000u) / 10000u), 2, 0, "ms"); break;
    case F_DMDEP: ru_unit(val, unit, v * 2, 1, 0, "ms"); break;
    case F_WOW: ru_unit(val, unit, (int32_t)((u * 11606u + 5000u) / 10000u), 2, 0, "ms"); break;
    case F_WARP: ru_unit(val, unit, (int32_t)((u * 12498u + 5000u) / 10000u), 2, 0, "ms"); break;
    case F_PHSW: ru_unit(val, unit, (v * 50 + 63) / 127, 1, 0, "oct"); break;
    case F_DUST: {
        uint32_t x;
        if (!v) {
            ru_word(val, "OFF");
            break;
        }
        x = (((16u + (u & 15u)) << (u >> 4)) * 10u) / 16u;
        ru_unit(val, unit, (int32_t)(x < 100u ? x : (x + 5u) / 10u), x < 100u, 0, "/s");
        break;
    }
    case F_DKTHR:
        if (!v)
            ru_word(val, "ANY");
        else
            ru_unit(val, unit, ru_db10(u * 163u, 16384u), 1, 0, "dB");
        break;
    case F_DKDEP:
        if (v >= 100)
            ru_word(val, "SILENT");
        else
            ru_unit(val, unit, ru_db10(100u - u, 100u), 1, 0, "dB");
        break;
    case F_ENVPIT: ru_unit(val, unit, (DEP_AMT(v) * 30 + (v < 0 ? -8 : 8)) / 16, 1, 1, "st"); break;
    case F_ENVCUT:
    case F_MXE2:
        a = DEP_AMT(v) * (d->fmt == F_MXE2 ? 2 : 1);
        ru_unit(val, unit, (a * 11034 + (a < 0 ? -5000 : 5000)) / 10000, 1, 1, "oct");
        break;
    case F_COMBST:
        a = (DEP_AMT(v) * 13235 + (v < 0 ? -500 : 500)) / 1000;
        ru_unit(val, unit, a > 480 ? 480 : a < -480 ? -480 : a, 1, 1, "st");
        break;
    case F_AMPDB:
        if (v >= 127)
            ru_word(val, "SILENT");
        else
            ru_unit(val, unit, ru_db10(32768u - u * 258u, 32768u), 1, 0, "dB");
        break;
    case F_MXAMP:
        a = DEP_AMT(v);
        a = a < 0 ? -a : a;
        if (a >= 64) {
            ru_word(val, v < 0 ? "INVERT\nSILENT" : "SILENT");
        } else {
            ru_unit(val, unit, ru_db10(64u - (uint32_t)a, 64u), 1, 0, "dB");
            if (v < 0) {
                char t[8];
                str_cpy(t, val, sizeof t);
                str_cpy(val, "INVERT\n", PV_LEN);
                str_cpy(val + 7, t, 8);
            }
        }
        break;
    case F_MXLVL:
        a = DEP_AMT(v);
        ru_unit(val, unit, (a * 635 + (a < 0 ? -32 : 32)) / 64, 1, 1, "dB");
        break;
    case F_PHASE: ru_pct(val, unit, u, 128u); break;
    case F_FM6ML: ru_unit(val, unit, (v * 5644 + (v < 0 ? -500 : 500)) / 1000, 1, 1, "dB"); break;
    case F_FM6DT: ru_unit(val, unit, (v * 120 + 63) / 127, 1, 0, "ct"); break;
    case F_PDROP: ru_unit(val, unit, (v * 120 + 63) / 127, 1, 0, "st"); break;
    case F_NDRFT: ru_unit(val, unit, (int32_t)(((256u * u * u) >> 14) * 10u / 16u), 1, 0, "st"); break;
    case F_SUBDB: {
        uint32_t x = u + (u >> 6), i = x >> 3, y = SUB_CURVE[i] + (((uint32_t)(SUB_CURVE[i + 1] - SUB_CURVE[i]) * (x & 7u)) >> 3);
        if (!v || !y)
            ru_word(val, "OFF");
        else
            ru_unit(val, unit, ru_db10(y, 32768u), 1, 0, "dB");
        break;
    }
    case F_UDET: {
        uint32_t f = 7u * u * 56u / 889u;
        ru_unit(val, unit, (int32_t)((((int64_t)(ru_log2(4096u + f) - (12u << 16))) * 12000 + 32768) >> 16), 1, 0, "ct");
        break;
    }
    default:
        fmt_int(val, v);
        break;
    }
}

static const char *val_shown(const param_desc_t *d, const char *n);
static void param_format(const param_desc_t *d, int32_t v, char *val, const char **unit)
{
    *unit = "";
    fmt_named = d->fmt == F_ENUM;
    if (d == &GP[G_BPM] && clock_src()) {
        str_cpy(val, "EXT", 6);
        fmt_named = 1;
        return;
    }
    if (d->fmt > F_PAN) {
        fmt_real(d, v, val, unit);
        return;
    }
    switch (d->fmt) {
    case F_PCT:
        fmt_int(val, d->max == 100 || d->max == 200 || d->max == 75 ? v : (v * 100 + 63) / 127);
        *unit = "%";
        break;
    case F_N99:
        fmt_int(val, (v * 99 + 63) / 127);
        break;
    case F_BIPCT:
        fmt_int(val, v * 100 / (v > 0 ? 63 : 64));
        if (v > 0) {
            char t[8];
            fmt_int(t, v * 100 / 63);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "%";
        break;
    case F_PAN:
        if (!v) {
            str_cpy(val, "CENTER", 7);
        } else {
            val[0] = v < 0 ? 'L' : 'R';
            val[1] = ' ';
            fmt_int(val + 2, v < 0 ? -v * 100 / 64 : v * 100 / 63);
        }
        fmt_named = 1;
        break;
    case F_TIME: {
        uint32_t ms10 = TIME_MS_X10[v & 127];
        if (ms10 < 100u) {
            fmt_fix(val, (int32_t)ms10, 1);
            *unit = "ms";
        } else if (ms10 < 10000u) {
            fmt_int(val, (int32_t)((ms10 + 5u) / 10u));
            *unit = "ms";
        } else {
            fmt_fix(val, (int32_t)(ms10 / 100u), 2);
            if (ms10 >= 100000u)
                fmt_fix(val, (int32_t)(ms10 / 1000u), 1);
            *unit = "s";
        }
        break;
    }
    case F_LFOHZ: {
        uint32_t h = LFO_HZ_X100[v & 127];
        if (h < 1000u)
            fmt_fix(val, (int32_t)h, 2);
        else
            fmt_fix(val, (int32_t)(h / 10u), 1);
        *unit = "Hz";
        break;
    }
    case F_CUTOFF: {
        uint32_t h = CUTOFF_HZ[v & 127];
        if (h < 1000u) {
            fmt_int(val, (int32_t)h);
            *unit = "Hz";
        } else {
            fmt_fix(val, (int32_t)(h / 100u), 1);
            *unit = "kHz";
        }
        break;
    }
    case F_DB:
        if (v <= 0) {
            str_cpy(val, "OFF", 6);
        } else {
            fmt_fix(val, LEVEL_DB_X10[v], 1);
            if (val[0] == '.' || (val[0] == '-' && val[1] == '.')) {
                char *d = val + (val[0] == '-');
                d[3] = 0;
                d[2] = d[1];
                d[1] = '.';
                d[0] = '0';
            }
            *unit = "dB";
        }
        break;
    case F_SEMI:
        fmt_int(val, v);
        if (v > 0) {
            char t[8];
            fmt_int(t, v);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "st";
        break;
    case F_ENUM:
        str_cpy(val, val_shown(d, d->names[v < d->min ? d->min : v > d->max ? d->max : v]), PV_LEN);
        if (d->unit)
            *unit = d->unit;
        break;
    case F_BPM:
        fmt_int(val, v);
        *unit = "BPM";
        break;
    case F_NOTE:
        str_cpy(val, N_NOTE[v % 12], 6);
        break;
    case F_ONOFF:
        str_cpy(val, N_ONOFF[v ? 1 : 0], 6);
        break;
    case F_STEPS:
        fmt_int(val, v);
        *unit = "STEP";
        break;
    case F_EQDB:
        fmt_int(val, v);
        if (v > 0) {
            char t[8];
            fmt_int(t, v);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "dB";
        break;
    case F_EQLO:
    case F_EQMID:
    case F_EQHI: {
        uint32_t h = (eq_hz_q8(d->fmt == F_EQLO ? 0u : d->fmt == F_EQMID ? 1u : 2u, v) + 128u) >> 8;
        if (h < 1000u) {
            fmt_int(val, (int32_t)h);
            *unit = "Hz";
        } else {
            fmt_fix(val, (int32_t)((h + 50u) / 100u), 1);
            *unit = "kHz";
        }
        break;
    }
    case F_FILT:
        v = 40 + 396 * clamp(v, 0, UF_STEPS);
        v = CUTOFF_HZ[v >> 8] + (v < (127 << 8) ? ((CUTOFF_HZ[(v >> 8) + 1] - CUTOFF_HZ[v >> 8]) * (v & 255)) >> 8 : 0);
        if (v < 1000) {
            fmt_int(val, v);
            *unit = "Hz";
        } else {
            fmt_fix(val, v / 100, 1);
            *unit = "kHz";
        }
        break;
    case F_DSEMI:
        v = v < -TW_OFF_MAX ? -TW_OFF_MAX : v > TW_OFF_MAX ? TW_OFF_MAX : v;
        fmt_int(val, v);
        if (v > 0) {
            char t[8];
            fmt_int(t, v);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "st";
        break;
    case F_KTRK:
        fmt_int(val, (v * 100 + (v > 0 ? 31 : v < 0 ? -31 : 0)) / 63);
        if (v > 0) {
            char t[8];
            fmt_int(t, (v * 100 + 31) / 63);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "%";
        break;
    case F_FMODE:
        str_cpy(val, v <= 0 ? "LP" : v < 64 ? "LP>BP" : v == 64 ? "BP" : v < UF_HP ? "BP>HP" : "HP", 6);
        break;
    case F_LOCUT:
        if (v <= 0) {
            str_cpy(val, "OFF", 6);
        } else {
            if (LOCUT_HZ[v & 127] < 1000u) {
                fmt_int(val, LOCUT_HZ[v & 127]);
                *unit = "Hz";
            } else {
                fmt_fix(val, (int32_t)((LOCUT_HZ[v & 127] + 50u) / 100u), 1);
                *unit = "kHz";
            }
        }
        break;
    case F_TUNEHZ:
        fmt_fix(val, v >= TUNE_MIN && v <= TUNE_MAX ? v : TUNE_DEF, 1);
        *unit = "Hz";
        break;
    case F_CTHR:
        fmt_int(val, clamp(v, 0, (int32_t)CMP_THR_N - 1) - 40);
        *unit = "dB";
        break;
    case F_CRAT:
        str_cpy(val, N_CRAT[clamp(v, 0, 8)], 6);
        break;
    case F_CATK:
        cmp_fmt_time(val, CMP_ATK_US((uint32_t)clamp(v, 0, (int32_t)CMP_ATK_N - 1)));
        *unit = "ms";
        break;
    case F_CREL: {
        uint32_t ms = CMP_REL_MS((uint32_t)clamp(v, 0, (int32_t)CMP_REL_N - 1));
        if (ms < 1000u) {
            fmt_int(val, (int32_t)ms);
            *unit = "ms";
        } else {
            cmp_fmt_time(val, ms);
            *unit = "s";
        }
        break;
    }
    case F_BMONO:
        if (v <= 0 || v > (int32_t)BM_N) {
            str_cpy(val, "OFF", 6);
        } else {
            fmt_int(val, BM_HZ[v - 1]);
            *unit = "Hz";
        }
        break;
    case F_DKNOTE:
        if (v <= 0)
            str_cpy(val, "ANY", 6);
        else {
            char t[8];
            fmt_int(val, v / 12 - 1);
            str_cpy(t, val, 6);
            str_cpy(val, N_NOTE[v % 12], 6);
            str_cpy(val + str_len(val), t, 6);
        }
        break;
    case F_DKHLD:
        fmt_int(val, v * 5);
        *unit = "ms";
        break;
    case F_DKRLS: {
        uint32_t ms = duck_rls_ms(v);
        if (ms < 1000u) {
            fmt_int(val, (int32_t)ms);
            *unit = "ms";
        } else {
            fmt_fix(val, (int32_t)(ms / 10u), 2);
            *unit = "s";
        }
        break;
    }
    case F_EQQ: {
        static const uint8_t Q6[6] = {100, 112, 126, 141, 159, 178};
        int32_t a = v >= 0 ? v / 6 : -((5 - v) / 6), j = v - a * 6;
        fmt_fix(val, a >= 0 ? (int32_t)Q6[j] << a : (int32_t)Q6[j] >> -a, 2);
        break;
    }
    default:
        if (d->names) {
            uint32_t k = 0;
            while (d->names[k])
                k++;
            str_cpy(val, val_shown(d, d->names[(uint32_t)(clamp(v, d->min, d->max) - d->min) * k / (uint32_t)(d->max - d->min + 1)]), PV_LEN);
        } else {
            fmt_int(val, v);
        }
        if (d->unit)
            *unit = d->unit;
        break;
    }
}

enum { FAM_HOME, FAM_ENV, FAM_LFO, FAM_FX, FAM_SCL, FAM_EDIT, FAM_GLO, FAM_SAVE, FAM_ARP, FAM_SEQ, FAM_TRK,
       FAM_COUNT };
#if BOARD_SMK37
#define FAM_SAVEPG FAM_TRK
#define PG_SAVE(pg) ((pg)->graph == GR_BROWSE || (pg)->graph == GR_PATS || (pg)->graph == GR_SLOTS || (pg)->graph == GR_TOOLS)
#else
#define FAM_SAVEPG FAM_SAVE
#define PG_SAVE(pg) ((pg)->fam == FAM_SAVE)
#endif
enum { SC_TRACK, SC_GLOBAL, SC_ENGINE, SC_STEP, SC_TRK,
       SC_MORPH,
       SC_MODE,
       SC_TEST,
       SC_SCALE,
       SC_MIDI,
       SC_PERF,
       SC_MODS,
       SC_FXSUM,
       SC_GMIX,
       SC_MACRO };        
enum { GR_NONE, GR_ADSR, GR_LFO, GR_STEPS, GR_ARP, GR_SCALE, GR_FX, GR_ROLL, GR_BROWSE, GR_SLOTS, GR_USER  , GR_TRK,
       GR_SLCR  , GR_MOD, GR_PATS, GR_TOOLS, GR_CHORD, GR_SLICES  , GR_EVENTS,
       GR_FMOP, GR_FMOP2, GR_FMENV, GR_INS,
       GR_ENGINE,         
       GR_MORPH, GR_MORPHSET,
       GR_MODE,
       GR_GLO, GR_MIDI, GR_MLEARN,
       GR_SCHAIN,
       GR_TEST,
       GR_TEMPO,
       GR_PERF,
       GR_MODS,
       GR_MSTG,
       GR_FXSUM,
       GR_EQ,
       GR_COMP,
       GR_FILT,
       GR_SUB,
       GR_CYCLE,
       GR_SEQHELP,
       GR_MAC1, GR_MAC2,
       GR_OSC,
       GR_NOISE };            

typedef struct {
    const char *title;
    uint8_t fam, scope, graph;
    uint8_t id[4];
#if SMK_SCREEN
    uint8_t g8;
    uint8_t id2[4];
#endif
} page_t;
#if SMK_SCREEN
#define SMK_G8 1u
#define SMK_G8_HALF 2u
#define SG_VOL 0xF0u
#define SG_CLICK 0xF1u
#define SG_CIN 0xF2u
#define SG_CLVL 0xF3u
#define SG_NONE 0xFEu
#define SG_SPECIAL(id) ((id) >= SG_VOL && (id) <= SG_NONE)
#define DUCK_LINK_SLOT 3u
#else
#define DUCK_LINK_SLOT 3u
#endif

#define TEMPO_TAP_SLOT 2u

#define MASTER_PAGE_TITLE "STEREO MASTER"
static const page_t PAGES[] = {
    {"AMP ENV", FAM_ENV, SC_TRACK, GR_ADSR, {P_ATK, P_DEC, P_SUS, P_REL}},
    {"AMP DEST", FAM_ENV, SC_TRACK, GR_ADSR, {P_ED_PIT, P_ED_SHP, XW_BASE + X_ESAT, P_ESYNC}},
    {"ENV 2", FAM_ENV, SC_TRACK, GR_ADSR, {P_E2ATK, P_E2DEC, P_E2SUS, P_E2REL}},
    {"ENV 2 DEST", FAM_ENV, SC_TRACK, GR_ADSR, {P_E2FLT, XW_BASE + X_E2BLD, XW_BASE + X_E2DRV, XW_BASE + X_E2RES}},
    {"LFO 1", FAM_LFO, SC_TRACK, GR_LFO, {P_LWAVE, P_LRATE, P_LSYNC, P_LFADE}},
    {"LFO 1 TRIG", FAM_LFO, SC_TRACK, GR_LFO, {P_LTRIG, P_LPHASE, P_LPOL, XW_BASE + X_LFO1LVL}},
    {"LFO 1 DEST", FAM_LFO, SC_TRACK, GR_LFO, {P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LD_AMP}},
    {"LFO 2", FAM_LFO, SC_TRACK, GR_LFO, {P_L2WAVE, P_L2RATE, P_L2SYNC, P_L2FADE}},
    {"LFO 2 TRIG", FAM_LFO, SC_TRACK, GR_LFO, {P_L2TRIG, P_L2PHASE, P_L2POL, XW_BASE + X_LFO2LVL}},
    {"LFO 2 DEST", FAM_LFO, SC_TRACK, GR_LFO, {XW_BASE + X_LFO2, XW_BASE + X_L2RES2, XW_BASE + X_L2FMODE, XW_BASE + X_L2BLD}},
    {"MATRIX 1-4", FAM_LFO, SC_TRACK, GR_MOD, {0xFF, P_M1SRC, P_M1DST, P_M1AMT}},
    {"MATRIX 5-8", FAM_LFO, SC_TRACK, GR_MOD, {0xFF, P_M5SRC, P_M5DST, P_M5AMT}},
    {"MATRIX 9-12", FAM_LFO, SC_TRACK, GR_MOD, {0xFF, XW_BASE + X_M9SRC, XW_BASE + X_M9DST, XW_BASE + X_M9AMT}},
#if SMK_SCREEN
    {"FX", FAM_FX, SC_TRACK, GR_NONE, {P_DIST, P_CHOR, P_DLY, P_REV}},
    {"INSERT 1/2", FAM_FX, SC_TRACK, GR_INS, {P_ITYPE, P_IA, P_IB, P_IC}},
    {"INSERT 2/2", FAM_FX, SC_TRACK, GR_INS, {P_IMIX, 0xFF, 0xFF, 0xFF}},
    {"EQ 1/2", FAM_FX, SC_TRACK, GR_EQ, {P_EQLF, P_EQLG, P_EQMF, P_EQMG}},
    {"EQ 2/2", FAM_FX, SC_TRACK, GR_EQ, {P_EQMQ, P_EQHF, P_EQHG, 0xFF}},
    {"DUCK 1/2", FAM_FX, SC_TRACK, GR_NONE, {P_DKSRC, P_DKRATE, P_DKDEP, 0xFF}},
    {"DUCK 2/2", FAM_FX, SC_TRACK, GR_NONE, {P_DKCRV, P_DKATK, P_DKRLS, 0xFF}},
    {"CHORUS", FAM_FX, SC_GLOBAL, GR_NONE, {G_CRATE, G_CDEPTH, G_CHS, 0xFF}, SMK_G8, {SG_NONE, SG_NONE, SG_NONE, SG_NONE}},
    {"DELAY", FAM_FX, SC_GLOBAL, GR_NONE, {G_DMODE, G_DTIME, G_DFDBK, G_DCOLOR}, SMK_G8, {G_PINGSPREAD, G_DMRATE, G_DMDEP, G_DMIX}},
    {"REVERB", FAM_FX, SC_GLOBAL, GR_NONE, {G_RTYPE, G_RSIZE, G_RDAMP, G_RLOCUT}, SMK_G8, {G_SHPITCH, G_SHMOD, SG_NONE, SG_NONE}},
#else
    {"FX", FAM_FX, SC_TRACK, GR_FX, {P_DIST, P_CHOR, P_DLY, P_REV}},
    {"INSERT 1/2", FAM_FX, SC_TRACK, GR_INS, {P_ITYPE, P_IA, P_IB, P_IC}},
    {"INSERT 2/2", FAM_FX, SC_TRACK, GR_INS, {P_IMIX, 0xFF, 0xFF, 0xFF}},
    {"EQ 1/2", FAM_FX, SC_TRACK, GR_EQ, {P_EQLF, P_EQLG, P_EQMF, P_EQMG}},
    {"EQ 2/2", FAM_FX, SC_TRACK, GR_EQ, {P_EQMQ, P_EQHF, P_EQHG, 0xFF}},
    {"DUCK 1/2", FAM_FX, SC_TRACK, GR_NONE, {P_DKSRC, P_DKRATE, P_DKDEP, 0xFF}},
    {"DUCK 2/2", FAM_FX, SC_TRACK, GR_NONE, {P_DKCRV, P_DKATK, P_DKRLS, 0xFF}},
#endif
    {"SCALE", FAM_SCL, SC_SCALE, GR_SCALE, {0xFF, 0xFF, 0xFF, 0xFF}},
#if !SMK_SCREEN
    {"CHORD", FAM_SCL, SC_TRACK, GR_CHORD, {P_CHRD, P_VOIC, XW_BASE + X_STRUM, 0xFF}},
#endif
    {"ENGINE", FAM_EDIT, SC_ENGINE, GR_ENGINE, {0xFF, P_E0, P_E1, P_E2}},
    {"EDIT 1", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E3, P_E4, P_E5, P_E6}},
    {"EDIT 2", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E7, 0xFF, 0xFF, 0xFF}},
    {"OSC TUNE", FAM_EDIT, SC_TRACK, GR_OSC, {XW_BASE + X_OSYNC, P_E1, P_E2, P_E3}},
    {"OSC SHAPE", FAM_EDIT, SC_TRACK, GR_OSC, {P_E7, P_E5, 0xFF, 0xFF}},
    {"OSC LEVEL", FAM_EDIT, SC_TRACK, GR_OSC, {P_E0, P_E4, P_E6, XW_BASE + X_ODRV}},
    {"OP MODE", FAM_EDIT, SC_TRACK, GR_FMOP2, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"OP TUNE", FAM_EDIT, SC_TRACK, GR_FMOP, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"OP ENV", FAM_EDIT, SC_TRACK, GR_FMENV, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"SUB OSC", FAM_EDIT, SC_TRACK, GR_SUB, {XW_BASE + X_SUBWAVE, XW_BASE + X_SUBOCT, XW_BASE + X_SUBLVL, XW_BASE + X_SUBCLEAN}},
    {"NOISE", FAM_EDIT, SC_TRACK, GR_NOISE, {XW_BASE + X_NCOL, XW_BASE + X_NLVL, 0xFF, 0xFF}},
    {"MULTI FILTER 1/2", FAM_EDIT, SC_TRACK, GR_FILT, {P_FREEA, P_FREEB, P_FREEC, P_FREED}},
#if SMK_SCREEN
    {"MULTI FILTER 2/2", FAM_EDIT, SC_TRACK, GR_FILT, {P_KTRK, P_E2FLT, P_LD_FLT, P_BLEND}},
#else
    {"MULTI FILTER 2/2", FAM_EDIT, SC_TRACK, GR_FILT, {P_KTRK, P_E2FLT, P_LD_FLT, 0xFF}},
#endif    
    {"TWIN FILTER", FAM_EDIT, SC_TRACK, GR_FILT, {P_TWTYPE, XW_BASE + X_LINK, P_CUT2, P_RES2}},
    {"TWIN MOD", FAM_EDIT, SC_TRACK, GR_FILT, {XW_BASE + X_KTRK2, XW_BASE + X_ENV2, XW_BASE + X_LFO1, XW_BASE + X_LFO2}},
#if SMK_SCREEN
    {"TWIN CHAIN", FAM_EDIT, SC_TRACK, GR_FILT, {XW_BASE + X_ROUTE, P_DRV2, XW_BASE + X_BGUARD, 0xFF}},
#else
    {"TWIN CHAIN", FAM_EDIT, SC_TRACK, GR_FILT, {XW_BASE + X_ROUTE, P_DRV2, P_BLEND, XW_BASE + X_BGUARD}},
#endif
    {"VOICE 1/3", FAM_EDIT, SC_TRACK, GR_NONE, {P_VOICE, XW_BASE + X_UNI, P_DETUNE, P_PRIO}},
    {"VOICE 2/3", FAM_EDIT, SC_TRACK, GR_NONE, {P_GLMODE, P_GLIDE, P_SPRD, P_TRIM}},
    {"VOICE 3/3", FAM_EDIT, SC_TRACK, GR_NONE, {XW_BASE + X_DRIFT, P_TRANS, 0xFF, 0xFF}},
#if SMK_SCREEN
    {"MIXER", FAM_GLO, SC_TRACK, GR_NONE, {P_LEVEL, P_PAN, 0xFF, 0xFF}},
    {"MASTER", FAM_GLO, SC_GLOBAL, GR_NONE, {G_WD, G_BM, G_AW, G_CR}, SMK_G8, {G_CT, G_CA, G_CL, SG_VOL}},
    {"TEMPO", FAM_GLO, SC_GLOBAL, GR_TEMPO, {G_CLOCK, G_BPM, 0xFF, G_SWING}, SMK_G8, {SG_CLICK, SG_CIN, SG_CLVL, SG_NONE}},
#else
    {"MIXER", FAM_GLO, SC_GMIX, GR_GLO, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"TEMPO", FAM_GLO, SC_GLOBAL, GR_TEMPO, {G_CLOCK, G_BPM, 0xFF, G_SWING}},
    {"CHORUS", FAM_GLO, SC_GLOBAL, GR_NONE, {G_CRATE, G_CDEPTH, G_CHS, 0xFF}},
    {"DELAY 1/2", FAM_GLO, SC_GLOBAL, GR_NONE, {G_DMODE, G_DTIME, G_DFDBK, G_DCOLOR}},
    {"DELAY 2/2", FAM_GLO, SC_GLOBAL, GR_NONE, {G_PINGSPREAD, G_DMRATE, G_DMDEP, G_DMIX}},
    {"REVERB", FAM_GLO, SC_GLOBAL, GR_NONE, {G_RTYPE, G_RSIZE, G_RDAMP, G_RLOCUT}},
    {"SHIMMER", FAM_GLO, SC_GLOBAL, GR_NONE, {G_SHPITCH, G_SHMOD, 0xFF, 0xFF}},
    {MASTER_PAGE_TITLE, FAM_GLO, SC_GLOBAL, GR_MSTG, {G_BM, G_WD, G_AW, 0xFF}},    
    {"COMPRESSOR", FAM_GLO, SC_GLOBAL, GR_COMP, {G_CR, G_CT, G_CA, G_CL}},
#endif
    {"PATCHES", FAM_SAVEPG, SC_GLOBAL, GR_BROWSE, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"PATTERNS", FAM_SAVEPG, SC_GLOBAL, GR_PATS, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MULTIS", FAM_SAVEPG, SC_GLOBAL, GR_SLOTS, {G_SLOT, G_LOAD, G_SAVE, 0xFF}},
    {"TOOLS", FAM_SAVEPG, SC_GLOBAL, GR_TOOLS, {G_CLRSEQ, G_INITSND, 0xFF, 0xFF}},
    {"ARP 1/3", FAM_ARP, SC_TRACK, GR_ARP, {P_AMODE, P_AHOLD, P_AORDER, P_AOCT}},
    {"ARP 2/3", FAM_ARP, SC_TRACK, GR_ARP, {P_ARATE, P_AGATE, P_ASWING, P_APROB}},    
#if SMK_SCREEN
    {"ARP 3/3|CHORD", FAM_ARP, SC_TRACK, GR_CHORD, {P_ATGT, P_CHRD, P_VOIC, XW_BASE + X_STRUM}},
#else
    {"ARP 3/3", FAM_ARP, SC_TRACK, GR_NONE, {P_ATGT, 0xFF, 0xFF, 0xFF}},
#endif
    {"STEP", FAM_SEQ, SC_STEP, GR_ROLL, {0, 1, 2, 3}},
    {"SEQUENCER HELP", FAM_SEQ, SC_TRACK, GR_SEQHELP, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"PARAMETER LOCKS", FAM_SEQ, SC_TRACK, GR_EVENTS, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MORPH", FAM_TRK, SC_MORPH, GR_MORPH, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MACROS 1/2", FAM_TRK, SC_MACRO, GR_MAC1, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MACROS 2/2", FAM_TRK, SC_MACRO, GR_MAC2, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"CYCLE ENV 1/2", FAM_ENV, SC_TRACK, GR_CYCLE, {XW_BASE + X_CYMODE, XW_BASE + X_CYSYNC, XW_BASE + X_CYRISE, XW_BASE + X_CYFALL}},
    {"CYCLE ENV 2/2", FAM_ENV, SC_TRACK, GR_CYCLE, {XW_BASE + X_CYCURVE, XW_BASE + X_CYCUT2, XW_BASE + X_CYPAN, XW_BASE + X_CYPIT}},
    {"MATRIX 1-4", FAM_ENV, SC_TRACK, GR_MOD, {0xFF, P_M1SRC, P_M1DST, P_M1AMT}},
    {"MATRIX 5-8", FAM_ENV, SC_TRACK, GR_MOD, {0xFF, P_M5SRC, P_M5DST, P_M5AMT}},
    {"MATRIX 9-12", FAM_ENV, SC_TRACK, GR_MOD, {0xFF, XW_BASE + X_M9SRC, XW_BASE + X_M9DST, XW_BASE + X_M9AMT}},
};
#define NPAGES (sizeof(PAGES) / sizeof(PAGES[0]))
#if DUELL_TEST_MODE
static const page_t TEST_PAGE = {"TEST", FAM_GLO, SC_TEST, GR_TEST, {0xFF, 0xFF, 0xFF, 0xFF}};
#endif
static const page_t MLEARN_PAGE = {"MIDI LEARN", FAM_GLO, SC_MIDI, GR_MLEARN, {0xFF, 0xFF, 0xFF, 0xFF}};
static const page_t PERF_PAGE = {"PERFORM", FAM_FX, SC_PERF, GR_PERF, {0xFF, 0xFF, 0xFF, 0xFF}};
static int page_global(const page_t *pg)
{
#if SMK_SCREEN
    if (pg->g8)
        return 1;
    if (pg->fam == FAM_GLO && pg->scope == SC_TRACK)
        return 0;
#endif
    return pg->scope == SC_SCALE || (pg->fam == FAM_GLO && pg->scope != SC_TEST);
}
static uint8_t mod_ui_slot;
static uint32_t mod_page_base(const page_t *pg) { return pg->id[1] == XW_BASE + X_M9SRC ? 8u : (uint32_t)(pg->id[1] - P_M1SRC) / 3u; }

static const uint8_t FXSUM_ID[3] = {P_CHOR, P_DLY, P_REV};
static const uint8_t FXSUM_TO[3] = {G_CRATE, G_DMODE, G_RTYPE};
static const param_desc_t SC_NOTE_D = PD("NOTE", F_DKNOTE, 0, 127, SC_NOTE_DEF);

static uint32_t duck_midi_page(const page_t *pg)
{
    return pg->scope == SC_TRACK && pg->fam == FAM_FX && pg->id[0] == P_DKSRC && TSEL->p[P_DKSRC] == 2;
}
static uint32_t duck_ctx_id(const track_t *t)
{
    return t->p[P_DKSRC] == 0 ? P_DKRATE : t->p[P_DKSRC] == 1 ? P_DKTHR : 0xFFu;
}
static int duck_off(const track_t *t) { return t->p[P_DKSRC] == 3; }
static void duck_set_part(uint32_t p)
{
    if (p < 2u && trk[p].p[P_DKSRC] == 1)
        trk[p ^ 1u].p[P_DKSRC] = 3;
}
static void duck_src_norm(void)
{
    if (trk[0].p[P_DKSRC] == 1)
        trk[1].p[P_DKSRC] = 3;
    else if (trk[1].p[P_DKSRC] == 1)
        trk[0].p[P_DKSRC] = 3;
}
static int duck_forced(const track_t *t)
{
    uint32_t p = TRK_IX(t);
    return p < 2u && trk[p ^ 1u].p[P_DKSRC] == 1 && (t->p[P_DKSRC] != 1 || p > 0u);
}

static uint32_t pg_id_of(const page_t *pg, uint32_t slot, const track_t *t)
{
    uint32_t id = pg->id[slot & 3u];
    if (pg->graph == GR_ENGINE && id != 0xFFu && ENGINES[t->eng_req % NENGINES] == &ENG_ANALOG)
        return XW_BASE + X_OW1 + id - P_E0;
    if (pg->scope == SC_ENGINE && id >= P_E0 && id < P_E0 + 8u) {
        const uint8_t *o = ENGINES[t->eng_req % NENGINES]->uiord;
        if (o)
            return P_E0 + o[id - P_E0];
    }
    return id;
}
static uint32_t pg_id(const page_t *pg, uint32_t slot) { return pg_id_of(pg, slot, TSEL); }
static const param_desc_t DST_TCUT = {"TCUT", F_BIPCT, -64, 63, 0, 0, 0};
static const param_desc_t KT_FLT[3] = {{"ENV 2", F_ENVCUT, -64, 63, 0, 0, 0}, {"LFO 1", F_ENVCUT, -64, 63, 0, 0, 0}, {"LFO 2", F_ENVCUT, -64, 63, 0, 0, 0}};
static const param_desc_t *page_desc(const page_t *pg, uint32_t slot, int16_t **valp)
{
    uint32_t id = pg_id(pg, slot);
    if (id == 0xFFu) {
        *valp = 0;
        return 0;
    }
    if (pg->scope == SC_STEP || pg->scope == SC_TRK || pg->scope == SC_MORPH || pg->scope == SC_MODE || pg->scope == SC_TEST ||
        pg->scope == SC_SCALE || pg->scope == SC_PERF || pg->scope == SC_MODS || pg->scope == SC_FXSUM) {
        *valp = 0;
        return 0;
    }
    if (pg->scope == SC_GLOBAL) {
#if SMK_SCREEN
        if (SG_SPECIAL(id)) {
            *valp = 0;
            return 0;
        }
#endif
        *valp = id == G_CHS ? &song.chs : id == G_AW ? &song.ms[1] : id == G_BM ? &song.bm : id >= G_WD ? &song.ms[0] : id > G_BM ? &song.cp[(id - G_CT) & 3u] : &song.g[id];
        return glob_desc(id);
    }
    if (id == P_DKRATE) {
        id = duck_ctx_id(TSEL);
        if (id == 0xFFu) {
            *valp = 0;
            return 0;
        }
    }
    if (pg->graph == GR_MOD)
        id += 3u * mod_ui_slot;
    *valp = &TSEL->p[id];
    if (pg->scope == SC_TRACK && pg->id[0] == P_KTRK && (id == P_E2FLT || id == P_LD_FLT || id == P_L2FLT))
        return &KT_FLT[id == P_L2FLT ? 2u : id == P_LD_FLT ? 1u : 0u];
    if (id == XW_BASE + X_LFO2 && pg->id[0] == XW_BASE + X_LFO2)
        return &DST_TCUT;
    return track_desc(TSEL, id);
}

static const char *const LBL_SHOWN[][2] = {
    {"ATK", "ATTACK"}, {"DEC", "DECAY"}, {"SUS", "SUSTAIN"}, {"REL", "RELEASE"},
    {"ATK2", "ATTACK"}, {"DEC2", "DECAY"}, {"SUS2", "SUSTAIN"}, {"REL2", "RELEASE"},
    {"PIT", "PITCH"}, {"FLT", "MULTI\nCUTOFF"}, {"SHP", "TIMBRE"}, {"ESYNC", "SYNC"},
    {"SATN", "SATURATION"}, {"FBLND", "FILTER\nBLEND"}, {"FDRV", "FILTER\nDRIVE"}, {"MRES", "MULTI\nRES"}, {"TCUT", "TWIN\nCUTOFF"}, {"TRES", "TWIN\nRES"}, {"MMODE", "MULTI\nMODE"},
    {"PHS", "PHASE"}, {"PHS2", "PHASE"}, {"RATE2", "RATE"}, {"WAVE2", "WAVE"}, {"FADE2", "FADE"}, {"SYNC2", "SYNC"},
    {"TRIG", "TRIGGER"}, {"TRIG2", "TRIGGER"}, {"POL", "POLARITY"}, {"POL2", "POLARITY"},
    {"SAT", "SATURATION"}, {"CHO", "CHORUS"}, {"DLY", "DELAY"}, {"REV", "REVERB"},
    {"INSRT", "TYPE"}, {"LPF", "LOW-PASS"},
    {"SRC", "SOURCE"}, {"THR", "THRESHOLD"}, {"THRESH", "THRESHOLD"}, {"RLS", "RELEASE"},
    {"VOIC", "VOICING"}, {"TRN", "TRANSPOSE"}, {"TRANSP", "TRANSPOSE"}, {"TRGT", "TARGET"}, {"ORD", "ORDER"}, {"DIR", "ORDER"},
    {"KTRK", "KEY TRACK"}, {"KTR", "KEY TRACK"}, {"TRK", "KEY TRACK"},
    {"KTRK2", "KEY TRACK"}, {"ENV2", "ENV\nDEPTH"}, {"LFO1", "LFO 1\nDEPTH"}, {"LFO2", "LFO 2\nDEPTH"},
    {"CUT", "CUTOFF"}, {"VCE", "MODE"}, {"PRIO", "PRIORITY"}, {"GLMOD", "GLIDE MODE"}, {"GLD", "GLIDE"}, {"SPRD", "SPREAD"},
    {"DTUNE", "DETUNE"}, {"DTN", "DETUNE"}, {"DTUN", "DETUNE"},
    {"SWG", "SWING"}, {"CLK", "CLOCK"}, {"COLR", "COLOR"}, {"CRT", "RATE"}, {"CDP", "DEPTH"},
    {"MRATE", "MOD RATE"}, {"MDEPTH", "MOD DEPTH"}, {"LOCUT", "LOW CUT"}, {"CLRSQ", "CLEAR"},
    {"LVL", "LEVEL"}, {"SCL", "SCALE"}, {"LEN", "LENGTH"}, {"DIV", "DIVISION"},
    {"NOIS", "NOISE"}, {"DRV", "DRIVE"}, {"LINE", "MODE"},
    {"DCW", "WAVE\nSHAPING"}, {"ENV", "SHAPING\nENV"},
    {"CRSH", "CRUSH"}, {"SWP", "SWEEP"}, {"VIB", "VIBRATO"}, {"DCY", "DECAY"},
    {"VOWL 1", "VOWEL 1"}, {"VOWL 2", "VOWEL 2"}, {"BRTH", "BREATH"}, {"RAND", "RANDOM\nVOWEL"},
    {"ROTR", "ROTARY\nSPEAKER"}, {"INT2", "OSC 2\nINTERVAL"}, {"INT3", "OSC 3\nINTERVAL"},
    {"WAV1", "OSC 1\nWAVE"}, {"WAV2", "OSC 2\nWAVE"}, {"WAV3", "OSC 3\nWAVE"}, {"LVL1", "OSC 1\nLEVEL"}, {"LVL2", "OSC 2\nLEVEL"}, {"LVL3", "OSC 3\nLEVEL"}, {"SYNC/RING", "SYNC / RING"},
    {"REG", "BARS"},
    {"STRC", "TEXTURE"}, {"BRIT", "BRIGHT"}, {"ACC", "ACCENT"}, {"EXC", "EXCITER\nMIX"}, {"CHRD", "CHORD"},
    {"DENS", "DENSITY"}, {"DRFT", "DRIFT"},
    {"ALG", "ALGO"}, {"FB", "FEEDBACK"}, {"MLVL", "MOD LEVEL"}, {"MRAT", "MOD RATIO"}, {"MEG", "MOD ENV"}, {"VMOD", "VELOCITY MOD"},
    {"QNTZ", "QUANTIZE"}, {"ARP", "ARPEGGIO"}, {"PW", "PULSE WIDTH"}, {"POS", "POSITION"}, {"PERC", "PERCUSSION"}, {"CLICK", "KEY\nCLICK"}, {"TALK", "TALK\nTIME"}, {"SHIFT", "FORMANT\nSHIFT"}, {"Q", "RESONANCE"},     {"DAMP", "DAMPING"}, {"HARM", "HARMONIC"},
    {"SYMP", "STRINGS"}, {"INS A", "INSERT A"}, {"INS B", "INSERT B"}, {"INS C", "INSERT C"}, {"ROUT", "ROUTING"},
    {"CRS", "COARSE"}, {"STG", "STAGE"},
};
static const char *const VAL_SHOWN[][3] = {
    {"POL", "BI", "BIPOLAR"}, {"POL", "UNI", "UNIPOLAR"}, {"POL2", "BI", "BIPOLAR"}, {"POL2", "UNI", "UNIPOLAR"},
    {"VCE", "LEG", "LEGATO"},
    {"TRIG", "NOTE", "FIRST\nNOTE"}, {"TRIG2", "NOTE", "FIRST\nNOTE"},
    {"MODE", "DN", "DOWN"}, {"MODE", "UPDN", "UP AND DOWN"}, {"MODE", "RND", "RANDOM"}, {"MODE", "DNUP", "DOWN AND UP"}, {"MODE", "CONV", "CONVERGE"},
    {"DIR", "FWD", "FORWARD"}, {"DIR", "REV", "REVERSE"}, {"DIR", "PING", "PING-PONG"}, {"DIR", "RND", "RANDOM"},
    {"MODE", "DIVG", "DIVERGE"}, {"MODE", "SEQ", "SEQUENCE"},
    {"MODE", "DIGI", "DIGITAL"}, {"MODE", "PING", "PING-PONG"}, {"MODE", "RAND", "RANDOM"}, {"MODE", "OCT+", "OCTAVE UP"},
    {"MODE", "NOT", "NOTCH"},
    {"ROUTE", "PARAL", "PARALLEL"},
    {"CURVE", "LIN", "LINEAR"}, {"CURVE", "EXP", "EXPONENTIAL"},
    {"CLK", "INT", "INTERNAL"}, {"ROUT", "OWN CH", "PART CHANNEL"}, {"ROUT", "SELECTED", "ANY CHANNEL"},
    {"TYPE", "SHIM", "SHIMMER"}, {"TYPE", "RESO", "RESONATOR"},
    {"VOIC", "INV1", "INVERSION 1"}, {"VOIC", "INV2", "INVERSION 2"},
    {"ARP", "MAJ", "MAJOR"}, {"ARP", "MIN", "MINOR"},
    {"ENG", "PHYS", "PHYSICAL"},
    {"MODEL", "MODAL", "BELL"}, {"MODEL", "MEMB", "DRUM"}, {"MODEL", "SYMP", "SITAR"},
    {"REG", "CLARI", "CLARINET"}, {"REG", "CHAPL", "CHAPEL"}, {"REG", "BRITE", "BRIGHT"},
    {"PERC", "2ND", "SECOND"}, {"PERC", "3RD", "THIRD"}, {"PERC", "2SOFT", "SECOND\nSOFT"}, {"PERC", "3SOFT", "THIRD\nSOFT"},
    {"PERC", "2SLOW", "SECOND\nSLOW"}, {"PERC", "3SLOW", "THIRD\nSLOW"},
    {"TABLE", "SAWSQ", "SQUARE\nSAW"}, {"TABLE", "HARM", "HARMONICS"}, {"TABLE", "ODD", "SQR\nSWEEP"}, {"TABLE", "RESO", "FILTER\nSWEEP"}, {"TABLE", "DIGI", "FM"},
    {"TABLE", "HOOVR", "HOOVER"}, {"TABLE", "WOBBL", "WOBBLE"}, {"TABLE", "USR1", "USER 1"}, {"TABLE", "USR2", "USER 2"}, {"TABLE", "USR3", "USER 3"},
    {"SCALE", "CHR", "CHROMATIC"}, {"SCALE", "MAJ", "MAJOR"}, {"SCALE", "MIN", "MINOR"}, {"SCALE", "DOR", "DORIAN"}, {"SCALE", "MIX", "MIXOLYDIAN"},
    {"SCALE", "PEN", "MAJOR\nPENTATONIC"}, {"SCALE", "MPEN", "MINOR\nPENTATONIC"}, {"SCALE", "HARM", "HARMONIC\nMINOR"}, {"SCALE", "PHRY", "PHRYGIAN"},
    {"SCALE", "LYD", "LYDIAN"}, {"SCALE", "LOC", "LOCRIAN"}, {"SCALE", "MEL", "MELODIC\nMINOR"}, {"SCALE", "WHOLE", "WHOLE\nTONE"},
    {"SCALE", "DIMHW", "DIMINISHED\nHALF-WHOLE"}, {"SCALE", "DIMWH", "DIMINISHED\nWHOLE-HALF"},
    {"CHRD", "DIA3", "DIATONIC\n3"}, {"CHRD", "DIA7", "DIATONIC\n7TH"}, {"CHRD", "MAJ", "MAJOR"}, {"CHRD", "MIN", "MINOR"}, {"CHRD", "DOM7", "DOMINANT\n7TH"},
    {"CHRD", "MAJ7", "MAJOR\n7TH"}, {"CHRD", "MIN7", "MINOR\n7TH"}, {"CHRD", "SUS4", "SUSPENDED\n4TH"}, {"CHRD", "POW", "POWER\nCHORD"}, {"VOIC", "+OCT", "BASS\nNOTE"},
    {"BITS", "4BIT", "4 BIT"}, {"BITS", "4B/2", "4 BIT\nHALF RATE"}, {"BITS", "8BIT", "8 BIT"}, {"BITS", "1BIT", "1 BIT"}, {"BITS", "STEP", "CHIP"},
    {"MODE", "UP+8", "UP AND\nOCTAVE"}, {"MODE", "ORD", "AS\nPLAYED"}, {"HOLD", "ARP", "ARP\nONLY"}, {"CLK", "TRS", "TRS MIDI"},
    {"SRC", "PUMP", "TEMPO\nPUMP"}, {"SRC", "PART", "OTHER\nPART"}, {"SRC", "MIDI", "MIDI\nNOTE"},
    {"TRIG", "FREE", "FREE\nRUNNING"}, {"TRIG2", "FREE", "FREE\nRUNNING"}, {"TRIG", "EACH", "EACH\nNOTE"}, {"TRIG2", "EACH", "EACH\nNOTE"},
    {"TRGT", "OP1", "OPERATOR 1"}, {"TRGT", "OP2", "OPERATOR 2"}, {"TRGT", "OP3", "OPERATOR 3"}, {"TRGT", "OP4", "OPERATOR 4"}, {"TRGT", "OP5", "OPERATOR 5"},
    {"TRGT", "OP6", "OPERATOR 6"}, {"TRGT", "OSC1", "OSC 1"}, {"TRGT", "OSC2", "OSC 2"}, {"TRGT", "OSC3", "OSC 3"}, {"TRGT", "1+2", "OSC 1\nAND 2"}, {"TRGT", "2+3", "OSC 2\nAND 3"}, {"TRGT", "1+3", "OSC 1\nAND 3"},
};
static const char *val_shown(const param_desc_t *d, const char *n)
{
    uint32_t i;
    if (!d || !d->label || !n)
        return n;
    if (d->names == N_PHYS_CHORD) {
        static const char *const PC[][2] = {{"OCT", "OCTAVES"}, {"5TH", "FIFTH"}, {"4TH", "FOURTH"}, {"MAJ", "MAJOR"}, {"MIN", "MINOR"}, {"SUS", "SUSPENDED"}, {"7TH", "SEVENTH"}, {"ROOT", "SCALE\nROOT"}};
        for (i = 0; i < NELEM(PC); i++)
            if (str_eq(n, PC[i][0]))
                return PC[i][1];
        return n;
    }
    if (d->names == N_RWAVE || d->names == N_ANALOG_WAVE) {
        static const char *const WV[][2] = {{"PLS", "PULSE"}, {"TRI", "TRIANGLE"}, {"SIN", "SINE"}, {"SQR", "SQUARE"}};
        for (i = 0; i < NELEM(WV); i++)
            if (str_eq(n, WV[i][0]))
                return WV[i][1];
        return n;
    }
    for (i = 0; i < NELEM(VAL_SHOWN); i++)
        if (str_eq(d->label, VAL_SHOWN[i][0]) && str_eq(n, VAL_SHOWN[i][1]))
            return VAL_SHOWN[i][2];
    return n;
}
static const char *label_shown(const char *l)
{
    uint32_t i;
    if (!l)
        return l;
    for (i = 0; i < NELEM(LBL_SHOWN); i++)
        if (str_eq(l, LBL_SHOWN[i][0]))
            return LBL_SHOWN[i][1];
    return l;
}
static const char *desc_shown(const param_desc_t *d)
{
    static const struct { uint8_t id; const char *name; } TS[] = {
        {P_TRIM, "PATCH\nLEVEL"}, {P_APROB, "CHANCE"}, {P_EQLF, "LOW\nFREQUENCY"}, {P_EQLG, "LOW\nGAIN"}, {P_EQMF, "MID\nFREQUENCY"}, {P_EQMG, "MID\nGAIN"},
        {P_EQMQ, "MID Q"}, {P_EQHF, "HIGH\nFREQUENCY"}, {P_EQHG, "HIGH\nGAIN"}, {P_CHRD, "TYPE"}, {P_DETUNE, "UNISON\nDETUNE"},
    };
    uint32_t i;
    for (i = 0; i < NELEM(TS); i++)
        if (d == &TP[TS[i].id])
            return TS[i].name;
    if (d == &PHYS_D_BEND)
        return "PITCH\nDROP";
    if (d == &ENG_WAVE.edit[2])
        return "PHASE\nBEND";
    if (d == &ENG_WAVE.edit[3])
        return "HARD\nSYNC";
    if (d == &GP[G_SHMOD])
        return "DRIFT";
    if (d == &GP[G_BM])
        return "BASS\nMONO";
    if (d == &KT_FLT[0])
        return "ENV\nDEPTH";
    if (d == &KT_FLT[1])
        return "LFO 1\nDEPTH";
    if (d == &KT_FLT[2])
        return "LFO 2\nDEPTH";
    if (d->names == N_FM6_PATCH)
        return "SOURCE";
    return label_shown(d->label);
}
static void desc_said(const param_desc_t *d, char *b, uint32_t n)
{
    uint32_t i;
    str_cpy(b, d && d->label ? desc_shown(d) : "", n);
    for (i = 0; b[i]; i++)
        if (b[i] == '\n')
            b[i] = ' ';
}
static const char *eng_shown(const char *name)
{
    return name && str_eq(name, "PHYS") ? "PHYSICAL" : name;
}
static const char *title_shown(const char *t)
{
    static const char *const TT[][2] = {
        {"STEP", "SEQUENCER"}, {"ENV 2", "FILTER ENV"}, {"ENV 2 DEST", "FILTER ENV DEST"}, {"AMP DEST", "AMP ENV DEST"}, {"TWIN MOD", "TWIN CUTOFF MOD"}, {"FX", "SEND FX"}, {"INSERT 1/2", "INSERT FX 1/2"}, {"INSERT 2/2", "INSERT FX 2/2"}, {"INSERT", "INSERT FX"},    
        {"FLT", "FILTER"}, {"OP TUNE", "OPERATOR TUNE"}, {"OP ENV", "OPERATOR ENV"}, {"OP MODE", "OPERATOR MODE"},
        {"PHS", "OSC"}, {"MOTN", "MOTION"}, {"VOWL", "SPEECH"}, {"BARS", "DRAWBARS"}, {"EXCT", "EXCITER"}, {"SRC", "SOURCE"}, {"MOVE", "MOTION"},
    };
    uint32_t i;
    for (i = 0; i < NELEM(TT); i++)
        if (str_eq(t, TT[i][0]))
            return TT[i][1];
    return t;
}
