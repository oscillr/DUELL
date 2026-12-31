// SPDX-License-Identifier: GPL-3.0-only
import LAYOUT from "./layout.json" with { type: "json" };
import { engineShown } from "./labels.js";

export const L = LAYOUT;
for (const d of [L.TP[48]]) if (d?.names && d.min > 0 && d.names[0] === "-" && d.names.length === d.max - d.min + 1) d.names = d.names.slice(1).concat(d.names.length === 2 && d.names[1] === "12dB" ? ["24dB"] : []);
export const ID = L.ID;
export const P_E0 = L.P_E0;
export const NPART = 2;

export const NX = L.NX ?? 0;
export const XW_BASE = L.XW_BASE ?? 128;
export const X = { ...(L.XID ?? {}), X_AMPSAT: 15, X_E2BLND: 16, X_E2DRV: 17, X_E2RES: 18, X_CYTW: 19, X_CYPAN: 20, X_CYPIT: 21, X_L2TWR: 22, X_L2MOD: 23, X_L2BLND: 24, X_L1LVL: 25, X_L2LVL: 26, X_STRUM: 27, X_SUBCLEAN: 28, X_BGUARD: 29, X_UNI: 30 };
export const NMSLOT = 12;
export const mxRef = (k) => (k < 8 ? ID.P_M1SRC + 3 * k : XW_BASE + X.X_M9SRC + 3 * (k - 8));
export const partVal = (part, w) => (w >= XW_BASE ? part.x?.[w - XW_BASE] ?? 0 : part.p[w]);
export function velRow(p, x = null) {
  const s = L.TP[ID.P_M1SRC].names.indexOf("VEL"), d = L.TP[ID.P_M1SRC + 1].names.indexOf("E2FLT"), part = { p, x }, at = Array.from({ length: NMSLOT }, (_, k) => mxRef(k));
  const free = at.slice(0, 8).find((b) => p[b + 2] === 0);
  if (s < 0 || d < 0 || free === undefined || at.some((b) => partVal(part, b) === s && partVal(part, b + 1) === d)) return p;
  const q = Array.from(p); q[free] = s; q[free + 1] = d; q[free + 2] = 13;
  return q;
}
export const xDefaults = () => (L.XTP ?? []).map((d) => d.def);
const STK_NOT = ["PHYS", "FM6", "WHEEL"], UNI_ALL = L.XTP[30], UNI_3 = UNI_ALL && { ...UNI_ALL, max: 2, names: UNI_ALL.names.slice(0, 3), order: [0, 1, 2] }, UNI_M = UNI_ALL && { ...UNI_ALL, order: [0, 4, 3] },
  UNI_P = UNI_ALL && { ...UNI_ALL, names: ["OFF", "OFF", "OFF", "3x", "3x"], order: [0, 3] };
const uniStk = (name) => (name === "PHYS" ? UNI_P : UNI_M);
const MODE_OLD = { ...L.TP[37], max: 3, names: [...L.TP[37].names, "UNI"], order: [0, 1, 2, 3] };
export const UNI = { OFF: 0, X2: 1, X3: 2, X5: 3, X4: 4 };
export function unisonOf(part) {
  const vm = part.p[ID.P_VOICE] | 0;
  if (part.modeUni) return vm === 3 ? UNI.X5 : UNI.OFF;
  const s = part.x?.[X.X_UNI] | 0, u = s >= UNI.X5 && !vm ? UNI.X3 : s;
  return u >= UNI.X5 || !STK_NOT.includes(L.ENG[part.eng]?.name) ? u : UNI.OFF;
}
export const unisonWhy = (part) => (part.modeUni ? "NOT IN THIS FIRMWARE" : !(part.p[ID.P_VOICE] | 0) && STK_NOT.includes(L.ENG[part.eng]?.name) ? "UNISON ONE NOTE" : null);
export function xdescOf(part, k) {
  if (part && k === X.X_UNI) return !(part.p[ID.P_VOICE] | 0) ? UNI_3 : STK_NOT.includes(L.ENG[part.eng]?.name) ? uniStk(L.ENG[part.eng].name) : UNI_ALL;
  if (part && L.MXD && k >= X.X_M9SRC && k < X.X_M9SRC + 12 && (k - X.X_M9SRC) % 3 === 2) return mxDesc(part, 8 + (k - X.X_M9SRC) / 3 | 0);
  if (part?.x?.[X.X_CYSYNC] && (k === X.X_CYRISE || k === X.X_CYFALL)) return L.XSYNC[k - X.X_CYRISE];
  if (part && L.XCOMB && twinComb(part)) {
    const i = [X.X_ENV2, X.X_LFO1, X.X_LFO2, X.X_CYTW].indexOf(k);
    if (i >= 0) return L.XCOMB[i];
  }
  return L.XTP[k];
}
function mxDesc(part, k) {
  const M = L.MXD, at = mxRef(k), src = partVal(part, at), dst = partVal(part, at + 1);
  const u = dst === M.PITCH ? 0 : dst === M.CUT ? 1 : dst === L.MD.CUT2 ? (twinComb(part) ? 2 : 1) : dst === M.AMP ? 3 : dst === M.LEVEL ? 4 : dst === M.E2FLT && src !== M.S_VEL ? 5 : -1;
  return u < 0 ? (at >= XW_BASE ? L.XTP[at + 2 - XW_BASE] : L.TP[at + 2]) : M.units[u][k & 7];
}
export const twinComb = (part) => part.p[ID.P_TWTYPE] === L.TW?.COMB;
export const twinLinked = (part) => (part.x?.[X.X_LINK] ?? L.XTP?.[X.X_LINK]?.def ?? 1) !== 0;
export function twDesc(part, id) {
  const T = L.TW, comb = twinComb(part);
  if (!T) return L.TP[id];
  if (id === ID.P_CUT2) return comb ? T.TUNE : twinLinked(part) ? T.OFFSET : T.CUTOFF;
  return comb ? T.FDBK : T.RES;
}

const dynFor = (eng, e0, e1, k) => {
  let hit = null;
  for (const [a, b, kk, d] of L.ENG[eng].dyn) if (kk === k && a === e0 && (b === -1 || b === e1)) hit = d;
  return hit;
};
export const P_AORDER = 24, AM_SEQ = 15;
const ORD_NOTE = [0, 1, 2, 3].map((dir) => ({ ...L.TP[P_AORDER], order: [dir * 2, dir * 2 + 1], def: dir * 2 }));
const ORD_STEP = [0, 1].map((ord) => ({ ...L.TP[P_AORDER], label: "DIR", names: ["FWD", "FWD", "REV", "REV", "PING", "PING", "RND", "RND"], order: [0, 2, 4, 6].map((d) => d + ord), def: ord }));
export function descOf(part, id) {
  const p = part.p;
  if (id === ID.P_VOICE && part.modeUni) return MODE_OLD;
  if (id === P_AORDER) return p[ID.P_AMODE] === AM_SEQ ? ORD_STEP[p[id] & 1] : ORD_NOTE[p[id] >> 1 & 3];
  if ((id === ID.P_CUT2 || id === ID.P_RES2) && L.TW) return twDesc(part, id);
  if (L.MXD && id >= ID.P_M1SRC && id < ID.P_M1SRC + 24 && (id - ID.P_M1SRC) % 3 === 2) return mxDesc(part, (id - ID.P_M1SRC) / 3 | 0);
  if (L.GLTIME && id === ID.P_GLIDE && p[ID.P_GLMODE]) return L.GLTIME;
  if (id >= P_E0) {
    const k = id - P_E0, e = L.ENG[part.eng] || L.ENG[0];
    return dynFor(part.eng, p[P_E0], p[P_E0 + 1], k) || e.edit[k];
  }
  if (id === ID.P_ATGT) return L.ATG[L.ENG[part.eng]?.atgt || 0];
  if (id >= ID.P_IA && id <= ID.P_ILAST) return L.INS[Math.min(Math.max(p[ID.P_ITYPE] | 0, 0), L.INS.length - 1)][id - ID.P_IA];
  if (L.FM6ENV && id >= ID.P_ATK && id <= ID.P_REL && L.ENG[part.eng]?.name === "FM6") return L.FM6ENV[id - ID.P_ATK];
  if (p[ID.P_ESYNC]) {
    if (id === ID.P_ATK) return L.ESYNC[0];
    if (id === ID.P_DEC) return L.ESYNC[1];
    if (id === ID.P_REL) return L.ESYNC[2];
    if (id === ID.P_E2ATK) return L.ESYNC[3];
    if (id === ID.P_E2DEC) return L.ESYNC[4];
    if (id === ID.P_E2REL) return L.ESYNC[5];
  }
  return L.TP[id];
}
export const gdesc = (id) => L.GP[id];
export const dlyMode = (g) => { const m = g?.[ID.G_DMODE] | 0; return m >= 0 && m < L.DMD.why.length ? m : 0; };
const isEv = (m) => m === 2 || m === 3;
let modeDesc = null;
export const gdescOf = (g, id) => {
  if (id === ID.G_DMDEP && isEv(dlyMode(g))) return L.DMD.chance;
  if (id === ID.G_DMODE) return (modeDesc ??= { ...L.GP[id], names: L.DMD.full });
  if (L.RSIZE && (id === ID.G_RSIZE || id === ID.G_RDAMP)) return (id === ID.G_RSIZE ? L.RSIZE : L.RDAMP)[g?.[ID.G_RTYPE] | 0] ?? L.GP[id];
  return L.GP[id];
};
export function dmdAfterMode(g, was, v, auto) {
  const ev = isEv, dep = g[ID.G_DMDEP];
  if (ev(v) && !ev(was) && dep === 0) return { depth: L.DMD.chanceDef, auto: true };
  if (!ev(v) && ev(was) && auto && dep === L.DMD.chanceDef) return { depth: 0, auto: false };
  return { depth: null, auto: ev(v) ? auto : false };
}
export const shimShown = (g) => g?.[ID.G_RTYPE] === 3;
export function ginert(g, id) {
  if ((id === ID.G_SHPITCH || id === ID.G_SHMOD) && !shimShown(g)) return L.GP[ID.G_RTYPE].names[g?.[ID.G_RTYPE] | 0] ?? "TYPE";
  const m = dlyMode(g);
  if (id === ID.G_DMRATE && isEv(m)) return L.DMD.why[m];
  return id === ID.G_PINGSPREAD && m === 0 ? L.DMD.why[0] : null;
}

export function valueText(d, v) {
  if (d.zeroText != null && v === 0) return { val: d.zeroText, unit: "" };
  if (d.blend) {
    if (v <= d.min) return { val: "MULTI", unit: "" };
    if (v >= d.max) return { val: "TWIN", unit: "" };
    return v === 0 ? { val: "BOTH", unit: "" } : { val: `${v < 0 ? "MULTI" : "TWIN"} ${Math.trunc(Math.abs(v) * 100 / (v < 0 ? 64 : 63))}%`, unit: "" };
  }
  if (d.texts) return { val: d.texts[v - d.min] ?? String(v), unit: "" };
  if (d.names) return { val: d.names[v - d.min] ?? String(v), unit: "" };
  if (d.fk >= 0) { const t = L.FMTS[d.fk][v - d.min]; if (t) return { val: String(t[0]).replace(/\n/g, " ").trim(), unit: t[1] }; }
  return { val: String(v), unit: d.unit || "" };
}
export const isEnum = (d) => !!d.names;
export const clampTo = (d, v) => Math.min(d.max, Math.max(d.min, v));
export const enumOrder = (d) => d.order || Array.from({ length: d.max - d.min + 1 }, (_, i) => d.min + i);
export const AN = { PULSE: 4, FOLD: 5, PULSE_SAW: 7, NOISE: 8, SYNC: 1, RING: 2 };
const AN_LEVELS = [0, 4, 6];
export const anPlays = (part, wave) => AN_LEVELS.some((e, i) => part.x?.[X.X_OW1 + i] === wave && part.p[P_E0 + e]);
export const anPulse = (part) => anPlays(part, AN.PULSE) || anPlays(part, AN.PULSE_SAW);
const anMode = (part) => part.x?.[X.X_OSYNC] | 0;
function analogInert(part, dst) {
  const p = part.p, on2 = p[P_E0 + 4], on3 = p[P_E0 + 6], ring = anMode(part) & AN.RING, k = dst - L.MD.E1;
  if (dst === L.MD.SHP || dst === L.MD.E2SHP) return !anPulse(part) && !anPlays(part, AN.FOLD) && !((anMode(part) & AN.SYNC) && on2 && part.x?.[X.X_OW2] !== AN.NOISE);
  return k === 1 ? !on2 : k === 2 ? !on3 && !ring : k === 3 ? !on2 && !on3 && !ring : k === 5 ? !anPlays(part, AN.FOLD) : k === 7 ? !anPulse(part) : false;
}
export const unusedLabel = (d) => !d.label || d.label[0] === "-";

export function inertReason(part, id) {
  const e = L.ENG[part.eng], p = part.p;
  if (!e) return "NO ENGINE";
  if (id === ID.P_CUT2 || id === ID.P_RES2 || id === ID.P_DRV2 || id === ID.P_BLEND) return twinWhy(part, id);
  if (e.name === "LOFI" && id === P_E0 + 2 && p[P_E0 + 1] !== 0) return "WAVE NOT PULSE";
  if (e.name === "ANALOG" && ((id === P_E0 + 7 && !anPulse(part)) || (id === P_E0 + 5 && !anPlays(part, AN.FOLD)))) return "WAVE";
  if (id >= P_E0) return unusedLabel(descOf(part, id)) ? "UNUSED" : null;
  if (id >= ID.P_IA && id <= ID.P_IMIX && id !== ID.P_ITYPE && !p[ID.P_ITYPE]) return "INSERT OFF";
  if (id === ID.P_LRATE && p[ID.P_LSYNC]) return "SYNC ON";
  if (id === ID.P_L2RATE && p[ID.P_L2SYNC]) return "SYNC ON";
  if ((id === ID.P_ED_SHP || id === ID.P_LD_SHP || id === ID.P_E2SHP || id === ID.P_L2SHP) && shapeInert(part)) return "WAVE";
  if (p[ID.P_DKSRC] === 3 && (id === ID.P_DKRATE || id === ID.P_DKTHR || id === ID.P_DKDEP || id === ID.P_DKATK || id === ID.P_DKRLS || id === ID.P_DKCRV)) return "DUCK OFF";
  return null;
}
export const V = { POLY: 0, MONO: 1, LEGATO: 2 };
export function voiceWhy(part, id) {
  const p = part.p, vm = p[ID.P_VOICE] | 0;
  if (id === 42 && vm === V.POLY) return "VOICE POLY";
  if (id === 44 && !unisonOf(part)) return "UNISON OFF";
  if (id === ID.P_GLMODE && !(p[ID.P_GLIDE] > 0)) return "GLIDE 0";
  if (id === 95 && vm !== V.POLY && unisonOf(part) < UNI.X5) return "VOICE ONE VOICE";
  return null;
}
export const twinX = (k) => `x${k}`;
export function twinWhy(part, ref) {
  if (ref === ID.P_TWTYPE) return null;
  if (!part.p[ID.P_TWTYPE]) return "TWIN OFF";
  if (ref === twinX(X.X_BGUARD)) return part.p[ID.P_TWTYPE] === L.TW?.LADDER || twinComb(part) ? null : "TWIN TYPE";
  return twinComb(part) && (ref === twinX(X.X_LINK) || ref === twinX(X.X_KTRK2)) ? "TWIN COMB" : null;
}
export const twinTypeOffered = (part, v) => !(v === L.TW?.COMB && ["WAVE", "PHYS"].includes(L.ENG[part.eng]?.name));
export function twinFlow(part) {
  const par = !!part.x?.[X.X_ROUTE];
  return par ? "ENGINE > DRIVE > MULTI + TWIN > AMP" : "ENGINE > MULTI > DRIVE > TWIN > AMP";
}

export function strumWhy(part, menu) {
  const p = part.p;
  if (!p[ID.P_CHRD ?? 81]) return "CHORD OFF";
  if ((p[ID.P_VOICE] | 0) !== V.POLY) return "VOICE ONE NOTE";
  const am = p[ID.P_AMODE] | 0, arpOff = !am || modOff(menu, 28) || (am === 15 && modOff(menu, 29));
  return arpOff ? null : "ARP ON";
}
const MOD_IDS = { 28: [17, 18, 19, 20, 21, 22, 23, 24, 86], 29: [30, 31], 30: [34, 35, 36], 31: [33, 96, 97, 98, 99, 100, 87, 8, 89, 90, 88, 104, 103, 111, 112, 113, 107, 108, 110, 105] };
const MOD_GLOBAL_SENDS = [10, 11, 4, 5, 6, 7, 25, 12, 13, 15, 24, 8, 9, 21, 26, 17];
const modOff = (menu, mid) => { const m = menu?.find((x) => x.id === mid); return !!m && m.names?.[m.value - m.min] === "OFF"; };
export function modulesWhy(menu, id, part = null) {
  if (!menu) return null;
  if (part == null) return MOD_GLOBAL_SENDS.includes(id) && modOff(menu, 30) ? "MODULES SENDS" : null;
  if (MOD_IDS[28].includes(id)) {
    if (id === 23 && part.p[23] !== 1) return null;
    if (modOff(menu, 28)) return "MODULES ARP";
    if (id === P_AORDER && part.p[ID.P_AMODE] === AM_SEQ && !menu.some((m) => m.id === 72)) return "NOT IN THIS FIRMWARE";
    return modOff(menu, 29) && part.p[ID.P_AMODE] === 15 ? "MODULES SEQ" : null;
  }
  for (const mid of [29, 30, 31]) if (MOD_IDS[mid].includes(id) && modOff(menu, mid)) return mid === 29 ? "MODULES SEQ" : mid === 30 ? "MODULES SENDS" : "MODULES PART FX";
  return null;
}
export const matrixSecondShown = (part) => (part.p[ID.P_M4SRC] | 0) !== 0;
export const isBipolar = (d) => !d.names && d.min < 0 && d.max > 0;
export const bipolarZero = (d) => 0;
const mxhOf = (eng) => L.MXH?.eng?.find((x) => x[0] === eng);
export function dstWaveInert(part, dst) {
  if (L.ENG[part.eng]?.name === "ANALOG") return analogInert(part, dst);
  const x = mxhOf(part.eng);
  if (!x || x[2] < 0) return false;
  const r = x[3].find((y) => y[0] === (part.p[P_E0 + x[2]] | 0));
  return !!r && r[1].includes(dst);
}
export const shapeInert = (part) => dstWaveInert(part, L.MD.SHP);
export function dstWhy(part, dst, g = null) {
  const e = L.ENG[part.eng], M = L.MD;
  if (!e) return "NO ENGINE";
  if (dst >= M.E1 && dst < M.E1 + 8) {
    const k = dst - M.E1;
    return unusedLabel(e.edit[k]) ? "UNUSED" : e.why[k] ?? (dstWaveInert(part, dst) ? "WAVE" : null);
  }
  if ((dst === M.SHP || dst === M.E2SHP) && dstWaveInert(part, dst)) return "WAVE";
  if (dst >= M.INSA && dst <= M.IMIX && !part.p[ID.P_ITYPE]) return "INS OFF";
  if (M.CUT2 != null && dst >= M.CUT2 && dst <= M.BLEND && !part.p[ID.P_TWTYPE]) return "TWIN OFF";
  if ((dst === M.OSCMIX || dst === M.ODRIVE) && e.name !== "ANALOG") return "ANALOG";
  if (dst === M.RES && !e.ufilt) return "ENGINE";
  if (dst === M.BUS + 4 && g && isEv(dlyMode(g))) return L.DMD.why[dlyMode(g)];
  if (M.AATK != null && dst >= M.AATK && dst < M.AATK + 4 && e.ownenv) return "OWN ENV";
  return null;
}
const LOCK_VIRTUAL = (dst) => dst === 1 || dst === L.MD.SHP || dst === 4 || (dst >= L.MD.BUS && dst < L.MD.BUS + 7) || dst === 56 || dst === L.MD.OSCMIX;
export const LOCK_SLOT = { [L.MD.SUBLVL]: 6, [L.MD.DRIFT]: 9, [L.MD.ODRIVE]: X.X_ODRV, [L.MD.NLEVEL]: X.X_NLVL, [L.MD.NCOLOR]: X.X_NCOL };
export const lockKind = (dst) => (dst <= 0 ? null : LOCK_VIRTUAL(dst) ? "virtual" : LOCK_SLOT[dst] != null ? "extension" : "parameter");
export const lockTarget = (dst) => (LOCK_VIRTUAL(dst) ? 192 + dst : LOCK_SLOT[dst] != null ? 128 + LOCK_SLOT[dst] : 0);
export function dstOffered(part, dst, g = null) {
  if (dst <= 0) return true;
  if (L.MXH?.rm?.includes(dst) || mxhOf(part.eng)?.[1].includes(dst)) return false;
  return !dstWhy(part, dst, g);
}
export function dstName(part, dst) {
  const M = L.MD, names = L.TP[ID.P_M1SRC + 1].names;
  if (dst >= M.E1 && dst < M.E1 + 8) { const d = descOf(part, P_E0 + dst - M.E1); return unusedLabel(d) ? "-" : d.label; }
  if (dst >= M.INSA && dst < M.INSA + 3) return descOf(part, ID.P_IA + dst - M.INSA).label;
  return names[dst];
}

export const partTabs = (eng) => PART_TABS.filter((t) => !t.only || L.ENG[eng]?.name === t.only);
export const pageByTitle = (title, fam) => L.PAGES.find((pg) => pg.title === title && (!fam || pg.fam === fam));
export const pageVisible = (pg, eng) => pg.engines.includes(eng);

export const PART_TABS = [
  { key: "engine", label: "ENGINE", pages: ["ENGINE", "EDIT 1", "EDIT 2", "OSC TUNE", "OSC SHAPE", "OSC LEVEL", "NOISE", "VOICE 1/3", "VOICE 2/3", "VOICE 3/3", "CHORD"] },
  { key: "filter", label: "FILTER", pages: ["MULTI FILTER 1/2", "MULTI FILTER 2/2"] },
  { key: "envelope", label: "ENV", pages: ["AMP ENV", "AMP DEST", "ENV 2", "ENV 2 DEST"] },
  { key: "lfo", label: "LFO", pages: ["LFO 1", "LFO 1 TRIG", "LFO 1 DEST", "LFO 2", "LFO 2 TRIG", "LFO 2 DEST"] },
  { key: "matrix", label: "MATRIX", pages: ["MATRIX 1-4", "MATRIX 5-8", "MATRIX 9-12"] },
  { key: "fx", label: "FX", pages: ["FX", "INSERT 1/2", "INSERT 2/2", "EQ 1/2", "EQ 2/2", "DUCK 1/2", "DUCK 2/2"] },
  { key: "arpseq", label: "ARP", pages: ["ARP 1/3", "ARP 2/3", "ARP 3/3", "STEP"] },
  { key: "roll", label: "SEQ", pages: [] },
];
export const MASTER_TITLE = "STEREO MASTER";
export const GLOBAL_TABS = [
  { key: "global", label: "GLOBAL", pages: ["TEMPO", "CHORUS", "DELAY 1/2", "DELAY 2/2", "REVERB", "SHIMMER", MASTER_TITLE, "COMPRESSOR"] },
  { key: "patches", label: "PATCHES", pages: ["PATCHES"] },
  { key: "multis", label: "MULTIS", pages: ["MULTIS"] },
  { key: "patterns", label: "PATTERNS", pages: ["PATTERNS"] },
  { key: "midimap", label: "MIDI MAP", pages: [] },
  { key: "tables", label: "WAVETABLES", pages: [] },
  { key: "settings", label: "SETTINGS", pages: [] },
];
export const DUPLICATE = {
  "TWIN FILTER": "the FILTER tab's TWIN FILTER card (TYPE, LINK, OFFSET / CUTOFF / TUNE, RESONANCE / FEEDBACK)",
  "TWIN MOD": "the FILTER tab's TWIN CUTOFF MOD card",
  "TWIN CHAIN": "the FILTER tab's TWIN CHAIN card",
  "SUB OSC": "the ENGINE tab's SUB OSC card beside the engine's card",
  "OP TUNE": "the ENGINE tab's OPERATORS editor (FM6): OPERATOR 1 to 6",
  "OP ENV": "the ENGINE tab's OPERATORS editor (FM6): OPERATOR 1 to 6",
  "OP MODE": "the ENGINE tab's OPERATORS editor (FM6): OPERATOR 1 to 6",
  "CYCLE ENV 1/2": "the ENV tab's CYCLE ENV card (MODE, SYNC, RISE, FALL, CURVE)",
  "CYCLE ENV 2/2": "the ENV tab's CYCLE ENV card",
  MIXER: "the unit's GLO > MIXER page (0.2.25 layout round: GLO's first page; item 117 order: K1 LEVEL 1, K2 LEVEL 2, K3 PAN 1, K4 PAN 2, the MUTE cells): each part column's MIXER block (LEVEL, PAN, MUTE)",
};
export const NOT_EDITABLE = [
  ["SCALE", "SCALE, ROOT and OFF-SCALE are the instrument's, not parameters: the editor protocol has no command for them"],
  ["TOOLS", "CLEAR SEQ is the SEQ tab's Clear; INITIALIZE SOUND is the Init patch... button of each part; RESTORE ALL is on the PATCHES tab"],
  ["SEQUENCER HELP", "the legend of the STEP page's symbols on the unit (page 2 of the STEP family, item 118): no controls, nothing to edit"],
  ["PARAMETER LOCKS", "recorded motion and locks: not in this version (the protocol has MOTION; 1.1.0-test2: a lock can name every matrix destination, see lockTarget)"],
  ["MACROS 1/2", "the eight macros are live controls (the knobs, MIDI CC 56 to 62): nothing is stored, so there is nothing to edit; which macro each PERFORM and QUICK MACRO knob is: the SETTINGS tab, PERFORM"],
  ["MACROS 2/2", "the same as MACROS 1/2"],
  ["MORPH", "the MORPH fader, ROLL and UNDO have no protocol command; a saved patch or multi keeps End B as exact values, and PATCH_RAW and the backup carry it (see below)"],
];
export function uncoveredPages() {
  const used = new Set([...PART_TABS, ...GLOBAL_TABS].flatMap((t) => t.pages));
  const dup = new Set(Object.keys(DUPLICATE).map((k) => k.split("#")[0]));
  const no = new Set(NOT_EDITABLE.map((x) => x[0]));
  return L.PAGES.filter((pg) => !used.has(pg.title) && !dup.has(pg.title) && !no.has(pg.title)).map((pg) => pg.title);
}

export const SEQ_PARAMS = [ID.P_SLEN, ID.P_SDIV, ID.P_SSWING, ID.P_SGATE, ID.P_SQNT];
export const HEAD_PARAMS = [ID.P_LEVEL, ID.P_PAN, ID.P_MUTE];

export function pageControls(pg, part) {
  const out = [];
  for (const id of pg.ids) {
    if (id < 0) continue;
    let rid = id;
    if (id === ID.P_DKRATE) {
      if (part.p[ID.P_DKSRC] >= 2) continue;
      rid = part.p[ID.P_DKSRC] === 1 ? ID.P_DKTHR : ID.P_DKRATE;
    }
    out.push(rid >= XW_BASE ? { id: rid - XW_BASE, scope: 2 } : { id: rid, scope: pg.scope === "GLOBAL" ? 1 : 0 });
  }
  return out;
}
export function matrixSlots(pg) { const base = pg.ids[1], first = base >= XW_BASE ? 8 : (base - ID.P_M1SRC) / 3; return [0, 1, 2, 3].map((k) => ({ src: base + 3 * k, dst: base + 3 * k + 1, amt: base + 3 * k + 2, n: first + k + 1 })); }

export const engineLabel = (e) => engineShown(L.ENG[e]?.name ?? "?");
export const pickable = (cur) => (L.ORDER.includes(cur) ? L.ORDER : [...L.ORDER, cur]);
export const CATEGORIES = ["-", "BASS", "LEAD", "PAD", "PLUCK", "KEYS", "DRUM", "FX", "OTHER"];
