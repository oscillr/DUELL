// SPDX-License-Identifier: GPL-3.0-only
import { L, P_E0, P_AORDER, descOf, valueText } from "./layout.js";

export const PTF = { PAT: 1, TR: 2, FM6: 4, MB: 8, DR: 16, AK: 32, RC: 64, CB: 128, ALL: 255 };
export const FIX = 20, WORST = 593, WORST_OLD = 580, NEW = 0x80;
export const NX = 51, NX_OLD = 31, XW_BASE = 128, X_DRIFT = 9, X_UNI = 30, X_NONE = 31, X_OW1 = 32, X_ODRV = 36;
export const XB_DEFS = [64, 65, 64, 64, 64, 64, 64, 65, 64, 64, 64, 74, 134, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 191, 191, 64, 64, 64, 64, ...Array(NX - 31).fill(64)];
export const XB_NAMES = ["TWIN ROUTE", "TWIN LINK", "TWIN KEY TRACK", "TWIN ENV DEPTH", "TWIN LFO 1 DEPTH", "TWIN LFO 2 DEPTH", "SUB LEVEL", "SUB OCTAVE", "SUB WAVE", "ANALOG DRIFT",
  "CYCLE MODE", "CYCLE RISE", "CYCLE FALL", "CYCLE CURVE", "CYCLE SYNC",
  "AMP ENV SATURATION", "FILTER ENV FILTER BLEND", "FILTER ENV FILTER DRIVE", "FILTER ENV MULTI RES", "CYCLE TWIN CUTOFF", "CYCLE PAN", "CYCLE PITCH", "LFO 2 TWIN RES", "LFO 2 MULTI MODE", "LFO 2 FILTER BLEND", "LFO 1 LEVEL", "LFO 2 LEVEL", "STRUM", "SUB CLEAN", "BASS GUARD", "UNISON", "-", "OSC 1 WAVE", "OSC 2 WAVE", "OSC 3 WAVE", "SYNC / RING", "DRIVE", "NOISE COLOR", "NOISE LEVEL",
  ...[9, 10, 11, 12].flatMap((n) => [`MATRIX ${n} SOURCE`, `MATRIX ${n} DESTINATION`, `MATRIX ${n} AMOUNT`])];
export const CATEGORIES = ["-", "BASS", "LEAD", "PAD", "PLUCK", "KEYS", "DRUM", "FX", "OTHER"];
const STORE_ZERO = new Set([27, 45, 48, 84, 92, 105, 111]);
const AK_IDS = [17, 18, 19, 20, 21, 22, 23, 24, 127, 81, 82, 29, 30, 31, 32, 94];
const AK_STEPORD = 8, ORD_STORED = { min: 0, max: 1, def: 0 };
const AK_GROUP = (o) => (o < 8 ? 1 : o < 11 ? 2 : 4);
const P_SLEN = 29;

export const widOk = (w, old = false) => (w >= 0 && w < 127) || (w >= XW_BASE && w < XW_BASE + (old ? NX_OLD : NX) && w !== XW_BASE + X_NONE);
const OLD_ENG = {
  0: { name: "ANALOG", labels: ["WAVE", "DETUNE", "MIX", "NOISE", "PULSE WIDTH", "FOLD", "DRIVE", "-"], e: [[0, 3, 0], [0, 7, 10], [0, 7, 64], [0, 7, 0], [-64, 7, 0], [0, 7, 64], [0, 7, 0], [0, 0, 0]] },
  6: { name: "TRIO", labels: ["WAVE", "OSC 2 INTERVAL", "OSC 3 INTERVAL", "DETUNE", "-", "-", "-", "PULSE WIDTH"], e: [[0, 4, 0], [-36, 7, 0], [-36, 7, -12], [0, 6, 6], [0, 0, 0], [0, 0, 0], [0, 0, 0], [0, 7, 64]] },
};
const oldPlace = (eng, w) => (OLD_ENG[eng] && w >= P_E0 && w < 127 ? OLD_ENG[eng].e[w - P_E0] : null);
const WV_LTE = 159, P_LTRIG = 92, P_L2TRIG = 84, TRIG_EACH = 2, BIT1 = { min: 0, max: 1, def: 0 }, BIT2 = { min: 0, max: 3, def: 0 };
const W_UNI = XW_BASE + X_UNI, UNI_4X = 4;
const isTrig = (w) => w === P_LTRIG || w === P_L2TRIG;
const lteOf = (t1, t2) => (t1 === TRIG_EACH ? 1 : 0) | (t2 === TRIG_EACH ? 2 : 0);
const lteTo = (c, t1, t2) => [c & 1 ? TRIG_EACH : t1 === TRIG_EACH ? 0 : t1, c & 2 ? TRIG_EACH : t2 === TRIG_EACH ? 0 : t2];
const RETIRED_DEPTHS = new Set([5, 115, 116, 117, 118]);
const LISTS = new Map();
export function listOf(eng, l, old = false) {
  const key = `${old ? "old" : eng === 0 ? "analog" : "other"} ${l}`; let r = LISTS.get(key);
  if (!r) {
    const ids = Array.from({ length: old ? 160 : XW_BASE + NX }, (_, w) => w);
    const has = (w) => (w === WV_LTE ? l !== "pins" : widOk(w, old) && (old ? l !== "endb" || !NEVER.has(w) : !(w >= XW_BASE + X_OW1 && w <= XW_BASE + X_ODRV && eng !== 0) && (l === "patch" ? w !== 0 && !RETIRED_DEPTHS.has(w) : !NEVER.has(w))));
    r = old ? ids.map((w) => (has(w) ? w : null)) : ids.filter(has);
    LISTS.set(key, r);
  }
  return r;
}
export const listBytes = (ids) => ids.length + 7 >> 3;
function listRead(b, o, avail, eng, l, old) {
  const ids = listOf(eng, l, old), nb = listBytes(ids), wids = []; let bits = 0;
  if (nb > avail) return null;
  for (let k = 0; k < nb * 8; k++) if (b[o + (k >> 3)] >> (k & 7) & 1) { const w = ids[k]; if (w === null || w === undefined) return null; wids.push(w); if (l !== "pins") bits += widBits(eng, w, old); }
  const len = nb + (bits + 7 >> 3);
  return len > avail ? null : { wids, len, at: (o + nb) * 8 };
}
function listWrite(eng, l, codes) {
  const ids = listOf(eng, l), nb = listBytes(ids), at = { n: nb * 8 };
  const out = new Uint8Array(nb + (l === "pins" ? 0 : ids.reduce((n, w) => n + (codes.has(w) ? widBits(eng, w) : 0), 0) + 7 >> 3));
  ids.forEach((w, k) => { if (codes.has(w)) { out[k >> 3] |= 1 << (k & 7); if (l !== "pins") bsPut(out, at, codes.get(w), widBits(eng, w)); } });
  return out;
}
export function rangeOf(eng, w, old = false) {
  const q = old ? oldPlace(eng, w) : null;
  if (q) return { min: q[0], max: q[0] + (1 << q[1]) - 1, def: q[2] };
  if (isTrig(w)) return BIT1;
  if (w === WV_LTE) return BIT2;
  if (w === 127) return { min: 0, max: 0, def: 0 };
  if (w === P_AORDER) return ORD_STORED;
  if (w >= XW_BASE) return L.XTP[w - XW_BASE];
  return w >= P_E0 ? L.ENG[eng].edit[w - P_E0] : L.TP[w];
}
export function widBits(eng, w, old = false) {
  if (w === W_UNI) return 2;
  const r = rangeOf(eng, w, old), s = r.max - r.min + 1; let b = 0;
  while (b < 16 && (1 << b) < s) b++;
  return b;
}
const P_VOICE = 37, UNI_OLD = 3;
const P_RES2 = 25, P_TWTYPE = 43, P_FREEB = 46, P_FREED = 48;
const widCode = (eng, w, v) => { if (w === W_UNI) return v === UNI_4X ? 0 : Math.max(0, Math.min(3, v)); if (w === P_AORDER || isTrig(w)) return v & 1; if (w === P_VOICE && v === UNI_OLD) return v; const r = rangeOf(eng, w); return Math.max(r.min, Math.min(r.max, v)) - r.min; };
const widVal = (eng, w, c, old = false) => { if (w === W_UNI) return c || UNI_4X; if (w === P_VOICE && c === UNI_OLD) return c; const r = rangeOf(eng, w, old); return Math.min(r.min + c, r.max); };
function bsPut(b, at, v, n) { for (let i = 0; i < n; i++, at.n++) if (v >> i & 1) b[at.n >> 3] |= 1 << (at.n & 7); }
function bsGet(b, at, n) { let v = 0; for (let i = 0; i < n; i++, at.n++) v |= (b[at.n >> 3] >> (at.n & 7) & 1) << i; return v; }
const NEVER = new Set([0, 5, 21, 22, 23, 24, 29, 30, 31, 32, 40, 81, 82, 86, 94, 105, 111, 112, 115, 116, 117, 118, 149, 153, 154, 155, 157, 158]);

export const engineIndex = (name) => L.ENG.findIndex((e) => e.name === name);
const P_TRIM = L.ID?.P_TRIM ?? 109, P_LEVEL_STORE_DEF = 104;
export function storeDefault(eng, id, old = false) {
  const q = old ? oldPlace(eng, id) : null;
  if (q) return q[2];
  if (id === 0) return P_LEVEL_STORE_DEF;
  if (STORE_ZERO.has(id)) return 0;
  return id >= P_E0 ? (L.ENG[eng]?.edit[id - P_E0]?.def ?? 0) : L.TP[id].def;
}
const RES_T = [0, 15, 43, 80, 125, 176, 234, 297, 366, 439, 517, 599, 685, 776, 870, 968, 1071, 1176, 1285, 1397, 1513, 1632, 1754, 1879, 2007, 2138, 2272, 2409, 2549, 2691, 2836, 2984, 3135];
function resK(r, s24) {
  const d = Math.max(0, Math.min(32512, 32512 - r)), q = d * 258 >> 10, i = q >> 8;
  const k = s24 ? RES_T[i] + ((RES_T[i + 1] - RES_T[i]) * (q & 255) >> 8) : (d * d >> 14) * 8322 >> 16;
  return d < 975 ? k - ((975 - d) * 42 >> 10) : k;
}
export function resNew(v, law) {
  if (v <= 0 || law === 3) return v;
  const k = law === 1 ? 3135 - (v * 2731 >> 7) : law ? 8192 - Math.trunc(v * 7168 / 127) : 8192 - Math.trunc(v * 7600 / 127);
  let b = 0, bd = Infinity;
  for (let i = 0; i < 128; i++) { const d = Math.abs(resK(i * 256, law === 1) - k); if (d < bd) { bd = d; b = i; } }
  return b;
}
export const storeDefaults = (eng, old = false) => Array.from({ length: L.P_COUNT }, (_, i) => storeDefault(eng, i, old));

const FM6_LEN = 107, FM6_LEN_OLD = 112;
const patchBits = (i) => { if (i < 102) { i %= 17; return i === 11 ? 4 : i === 13 ? 5 : i === 15 ? 6 : 7; } return i === 110 ? 5 : i === 111 ? 4 : i === 117 ? 6 : 7; };
export function packPatch(p128) { const out = new Uint8Array(FM6_LEN), at = { n: 0 }; for (let i = 0; i < 128; i++) bsPut(out, at, p128[i] & 127, patchBits(i)); return out; }
export function unpackPatch(p107) { const out = new Uint8Array(128), at = { n: 0 }; for (let i = 0; i < 128; i++) out[i] = bsGet(p107, at, patchBits(i)); return out; }
export function packPatchOld(p128) {
  const out = new Uint8Array(112); let acc = 0, n = 0, o = 0;
  for (let i = 0; i < 128; i++) { acc |= (p128[i] & 127) << n; n += 7; while (n >= 8) { out[o++] = acc & 255; acc >>>= 8; n -= 8; } }
  return out;
}
export function unpackPatchOld(p112) {
  const out = new Uint8Array(128); let acc = 0, n = 0, o = 0;
  for (let i = 0; i < 128; i++) { while (n < 7) { acc |= p112[o++] << n; n += 8; } out[i] = acc & 127; acc >>>= 7; n -= 7; }
  return out;
}

const rd16 = (b, o) => b[o] | b[o + 1] << 8;
const NFM = 65, MBV_HDR = 2, MBV_FMN = 57, FM6_ENGINE = () => engineIndex("FM6");
export function endBSize(b, at, avail, eng, old = false) {
  if (avail < MBV_HDR || eng >= L.NENGINES || (b[at] & ~3) || b[at + 1] > 101 || ((b[at] & 2) && eng !== FM6_ENGINE())) return 0;
  const v = listRead(b, at + MBV_HDR, avail - MBV_HDR, eng, "endb", old);
  if (!v) return 0;
  let len = MBV_HDR + v.len;
  if (b[at] & 1) {
    const m = listRead(b, at + len, avail - len, eng, "pins", old);
    if (!m) return 0;
    len += m.len;
  }
  if (b[at] & 2) {
    if (len + MBV_FMN > avail) return 0;
    const p = { n: (at + len) * 8 };
    for (let i = 0; i < NFM; i++) if (bsGet(b, p, 7) > 99) return 0;
    len += MBV_FMN;
  }
  return len;
}
export function buildEndB({ engine, amount = null, values = {}, marks = null, fm6 = null, base = null }) {
  const hdr = new Uint8Array(MBV_HDR), codes = new Map(), can = listOf(engine, "endb"), mark = listOf(engine, "pins");
  if (amount !== null && !(Number.isInteger(amount) && amount >= 0 && amount <= 100)) throw new Error("The AMOUNT of End B is 0 to 100.");
  hdr[1] = amount === null ? 0 : amount + 1;
  for (const w of Object.keys(values).map(Number)) {
    if (w === WV_LTE || !can.includes(w)) throw new Error(`Parameter ${w} never differs between the ends.`);
    codes.set(w, widCode(engine, w, values[w]));
  }
  if (base) {
    const c = lteOf(values[P_LTRIG] ?? base[P_LTRIG], values[P_L2TRIG] ?? base[P_L2TRIG]);
    if (c !== lteOf(base[P_LTRIG], base[P_L2TRIG])) codes.set(WV_LTE, c);
  }
  const parts = [hdr, listWrite(engine, "endb", codes)];
  if (marks) { for (const w of marks) if (!mark.includes(w)) throw new Error(`Parameter ${w} cannot be marked.`); hdr[0] |= 1; parts.push(listWrite(engine, "pins", new Map([...marks].map((w) => [w, 1])))); }
  if (fm6) {
    if (engine !== FM6_ENGINE() || fm6.length !== NFM || fm6.some((x) => !(x >= 0 && x <= 99))) throw new Error("End B of an FM6 sound holds 65 bytes, 0 to 99.");
    const f = new Uint8Array(MBV_FMN), q = { n: 0 }; fm6.forEach((x) => bsPut(f, q, x, 7)); hdr[0] |= 2; parts.push(f);
  }
  const out = new Uint8Array(parts.reduce((n, p) => n + p.length, 0)); let o = 0;
  for (const p of parts) { out.set(p, o); o += p.length; }
  return out;
}
export const isOldRecord = (b) => !(b[5] & NEW);
export const engineOf = (b) => b[5] & 127;
export const engineNow = (e) => (e === 6 ? 0 : e);
function layout(b) {
  const f = b[4], rl = rd16(b, 0), old = isOldRecord(b), eng = engineOf(b), at = {}, bad = (o) => ({ at, total: o + 65536 }); let o = FIX;
  at.pr = o; at.mb = at.pat = at.fm = at.ak = o;
  if (eng >= L.NENGINES) return bad(o);
  const v = listRead(b, o, rl - o, eng, "patch", old);
  if (!v) return bad(o);
  o += v.len;
  at.mb = o; if (f & PTF.MB) { const n = o < rl ? endBSize(b, o, rl - o, eng, old) : 0; if (!n) return bad(o); o += n; }
  at.pat = o; if (f & PTF.PAT) o += 32;
  at.fm = o; if (f & PTF.FM6) o += old ? FM6_LEN_OLD : FM6_LEN;
  at.ak = o;
  if (f & PTF.AK) { if (o + 2 > rl) return bad(o); o += 2 + rd16(b, o); }
  return { at, total: o, v };
}
const nameOf = (b, o) => { let s = ""; for (let i = 0; i < 12 && b[o + i]; i++) s += String.fromCharCode(b[o + i]); return s; };

export function parseRecord(bytes) {
  const b = bytes instanceof Uint8Array ? bytes : Uint8Array.from(bytes), bad = (error) => ({ ok: false, error });
  if (b.length < FIX + 1 || b.length > (isOldRecord(b) ? WORST_OLD : WORST)) return bad("The record has the wrong size.");
  if (rd16(b, 0) !== b.length) return bad("The record's length field does not match its size.");
  if (b[4] & ~PTF.ALL) return bad("The record has flags this editor does not know.");
  if (!(b[4] & PTF.CB)) return bad("The record is in the form of a firmware before 0.2.14, which no longer loads.");
  const old = isOldRecord(b), eng = engineOf(b);
  if (eng >= L.NENGINES || (!old && eng === 6)) return bad("The record names an engine that does not exist.");
  if (!b[7]) return bad("The record has no name.");
  const { at, total, v: named } = layout(b);
  if (total !== b.length) return bad("The record's parts do not add up to its length.");
  const values = storeDefaults(eng, old), pairs = new Map(), flags = b[4], xv = XB_DEFS.map((d) => d - 64);
  const p = { n: named.at }; let n = 0;
  for (const w of named.wids) {
    const v = widVal(eng, w, bsGet(b, p, widBits(eng, w, old)), old); n++;
    if (w === WV_LTE) { const t = [P_LTRIG, P_L2TRIG]; lteTo(v, values[P_LTRIG], values[P_L2TRIG]).forEach((x, i) => { if (x !== values[t[i]]) { values[t[i]] = x; pairs.set(t[i], x); } }); continue; }
    if (w < L.P_COUNT) { values[w] = v; pairs.set(w, v); } else xv[w - XW_BASE] = v;
  }
  if (n !== b[19]) return bad("The record's value count does not match its bitmap.");
  if (values[P_VOICE] === UNI_OLD) { values[P_VOICE] = 1; pairs.set(P_VOICE, 1); if (!named.wids.includes(W_UNI)) xv[X_UNI] = 3; }
  if (!(flags & PTF.DR)) xv[X_DRIFT] = 0;
  if (!(flags & PTF.TR)) { values[P_TRIM] = values[0]; pairs.set(P_TRIM, values[0]); values[0] = P_LEVEL_STORE_DEF; pairs.delete(0); }
  let mb = flags & PTF.MB ? b.slice(at.mb, at.pat) : null;
  if (!(flags & PTF.RC)) {
    const law = [(x) => (x === 2 ? 1 : 0), (x) => (x >= 5 ? 3 : 2)], ids = [P_FREEB, P_RES2], sw = [P_FREED, P_TWTYPE], end = new Map();
    if (mb) { const m = listRead(mb, MBV_HDR, mb.length - MBV_HDR, eng, "endb", old), q = { n: m.at }; for (const w of m.wids) { const o = q.n; end.set(w, [widVal(eng, w, bsGet(mb, q, widBits(eng, w, old)), old), o]); } }
    ids.forEach((id, i) => {
      const e = end.get(id), swB = end.has(sw[i]) ? end.get(sw[i])[0] : values[sw[i]], v = resNew(values[id], law[i](values[sw[i]]));
      if (v !== values[id]) { values[id] = v; pairs.set(id, v); }
      if (e) { const n = widBits(eng, id), c = widCode(eng, id, resNew(e[0], law[i](swB))); for (let j = 0; j < n; j++) { const x = e[1] + j; mb[x >> 3] = mb[x >> 3] & ~(1 << (x & 7)) | (c >> j & 1) << (x & 7); } }
    });
  }
  const out = { ok: true, old, len: b.length, slot: b[2], rev: b[3], flags, engine: eng, cat: b[6], name: nameOf(b, 7), values, pairs, xv,
    mb,
    pat: flags & PTF.PAT ? { note: b.slice(at.pat, at.pat + 16), flags: b.slice(at.pat + 16, at.pat + 32) } : null,
    fm6: flags & PTF.FM6 && eng === engineIndex("FM6") ? (old ? unpackPatchOld(b.subarray(at.fm, at.fm + FM6_LEN_OLD)) : unpackPatch(b.subarray(at.fm, at.fm + FM6_LEN))) : null, ak: null };
  if (flags & PTF.AK) {
    const c = b.subarray(at.ak + 2, at.ak + 2 + rd16(b, at.ak)), g = c[0] & 7, vals = new Map(); let ok = c.length >= 3 && !(c[0] & ~7) && g, nst = 0;
    if (ok) {
      const bm = c[1] | c[2] << 8; let nb = 0;
      for (let o = 0; o < 16; o++) if (AK_GROUP(o) & g && o !== 8) vals.set(AK_IDS[o], rangeOf(eng, AK_IDS[o]).def);
      for (let o = 0; o < 16 && ok; o++) if (bm >> o & 1) { if (!(AK_GROUP(o) & g)) ok = false; else nb += o === AK_STEPORD ? 2 : widBits(eng, AK_IDS[o]); }
      if (ok && 3 + (nb + 7 >> 3) > c.length) ok = false;
      if (ok) {
        const q = { n: 24 };
        for (let o = 0; o < 16; o++) if (bm >> o & 1) { if (o === AK_STEPORD) { const so = bsGet(c, q, 2); if (vals.has(P_AORDER)) vals.set(P_AORDER, vals.get(P_AORDER) | so << 1); } else vals.set(AK_IDS[o], widVal(eng, AK_IDS[o], bsGet(c, q, widBits(eng, AK_IDS[o])))); }
        let pos = 3 + (nb + 7 >> 3);
        if (g & 4) {
          if (pos + 2 > c.length) ok = false;
          else { const map = c[pos] | c[pos + 1] << 8; pos += 2; for (let i = 0; i < 16; i++) if (map >> i & 1) { if (pos + 7 > c.length) ok = false; nst++; pos += 7; }
            if (vals.get(P_SLEN) > 16) vals.set(P_SLEN, 16); }
        }
        ok = ok && pos === c.length;
      }
    }
    if (ok) { out.ak = { groups: g, values: vals, steps: nst }; for (const [id, v] of vals) out.values[id] = v; }
  }
  return out;
}

export function recordProblem(bytes) {
  const b = bytes instanceof Uint8Array ? bytes : Uint8Array.from(bytes), r = parseRecord(b);
  if (!r.ok) return r.error.replace(/\.$/, "");
  let i = 0;
  while (i < 12 && b[7 + i]) { if (b[7 + i] < 32 || b[7 + i] > 126) return "the name has a character that is not printable"; i++; }
  for (; i < 12; i++) if (b[7 + i]) return "the name is not padded with 0";
  return null;
}

export function buildRecord({ engine, name, cat = 0, values, mb = null, pat = null, patch128 = null, ak = null, ext = null }) {
  const nm = [...String(name)].map((c) => c.charCodeAt(0)).filter((c) => c >= 32 && c <= 126).slice(0, 12);
  if (!nm.length) throw new Error("A patch needs a name (1 to 12 plain characters).");
  if (ext && ext.length < NX) throw new Error(`The extension values are ${NX} numbers.`);
  if (ak && (ak.length < 5 || rd16(ak, 0) !== ak.length - 2)) throw new Error("The arp block's length does not match its bytes.");
  const hasAk = !!ak && (ak[2] & 7) !== 0, gm = hasAk ? ak[2] & 7 : 0;
  const mbb = mb && mb.length ? Uint8Array.from(mb) : null;
  if (mbb && endBSize(mbb, 0, mbb.length, engine) !== mbb.length) throw new Error("End B is not a block the unit takes.");
  const codes = new Map();
  for (const w of listOf(engine, "patch")) {
    const ao = AK_IDS.indexOf(w);
    if (w === WV_LTE || (ao >= 0 && (AK_GROUP(ao) & gm))) continue;
    let v, d;
    if (w < L.P_COUNT) {
      v = values[w]; d = storeDefault(engine, w);
      if (!Number.isInteger(v) || v < -64 || v > 127) throw new Error(`Parameter ${w} has a value the store cannot hold (${v}).`);
    } else {
      const k = w - XW_BASE; d = XB_DEFS[k] - 64; v = ext ? ext[k] : d;
      if (!Number.isFinite(v)) throw new Error("An extension value is not a number.");
      v = Math.max(-64, Math.min(127, Math.round(v)));
    }
    if (widCode(engine, w, v) !== widCode(engine, w, d) || (w === W_UNI && v === UNI_4X)) codes.set(w, widCode(engine, w, v));
  }
  const lte = lteOf(values[P_LTRIG], values[P_L2TRIG]);
  if (lte) codes.set(WV_LTE, lte);
  const f = (engine === engineIndex("FM6") && patch128 ? PTF.FM6 : 0) | PTF.TR | PTF.DR | PTF.RC | PTF.CB | (mbb ? PTF.MB : 0) | (pat && !(gm & 4) ? PTF.PAT : 0) | (hasAk ? PTF.AK : 0);
  const head = new Uint8Array(FIX);
  head[4] = f; head[5] = engine | NEW; head[6] = cat; nm.forEach((c, i) => { head[7 + i] = c; }); head[19] = codes.size;
  const parts = [head, listWrite(engine, "patch", codes)];
  if (mbb) parts.push(mbb);
  if (f & PTF.PAT) parts.push(Uint8Array.from([...pat.note, ...pat.flags]));
  if (f & PTF.FM6) parts.push(packPatch(patch128));
  if (hasAk) parts.push(Uint8Array.from(ak));
  const len = parts.reduce((s, p) => s + p.length, 0), out = new Uint8Array(len); let o = 0;
  if (len > WORST) throw new Error(`The record is ${len} bytes; the unit stores at most ${WORST}.`);
  for (const p of parts) { out.set(p, o); o += p.length; }
  out[0] = len & 255; out[1] = len >> 8;
  return out;
}

let NAMES = null;
function paramNames() {
  if (NAMES) return NAMES;
  const where = new Map();
  for (const pg of L.PAGES) if (pg.scope === "TRACK") pg.ids.forEach((id) => { if (id >= 0 && !where.has(id)) where.set(id, pg.title); });
  const seen = new Set(); NAMES = [];
  for (let id = 0; id < L.P_COUNT; id++) {
    let n = id >= P_E0 ? "ENGINE" : `${where.get(id) ?? "PART"} ${L.TP[id]?.label ?? id}`;
    if (id >= P_E0) n = `ENGINE E${id - P_E0 + 1}`;
    if (seen.has(n)) n += ` #${id}`;
    seen.add(n); NAMES.push(n);
  }
  const nm = { P_FREEA: "MULTI CUTOFF", P_FREEB: "MULTI RES", P_FREEC: "MULTI MODE", P_FREED: "MULTI SLOPE", P_KTRK: "KEY TRACK", P_E2FLT: "ENV DEPTH",
    P_LD_FLT: "LFO 1 DEPTH", P_L2FLT: "LFO 2 DEPTH", P_CUT2: "TWIN CUTOFF", P_RES2: "TWIN RES" };
  const fix = { P_FREEA: 45, P_FREEB: 46, P_FREEC: 47, P_FREED: 48 };
  for (const [k, v] of Object.entries(nm)) { const i = L.ID[k] ?? fix[k]; if (i != null && i < L.P_COUNT) NAMES[i] = v; }
  return NAMES;
}
export function describeRecord(r) {
  const names = paramNames(), eng = L.ENG[r.engine], part = { eng: r.engine, p: r.values }, params = {}, defs = storeDefaults(r.engine, r.old), was = r.old ? OLD_ENG[r.engine] : null;
  for (let id = 0; id < L.P_COUNT; id++) {
    if (r.values[id] === defs[id] && !(r.ak && r.ak.values.has(id))) continue;
    if (was && id >= P_E0) { params[`${was.name} ${was.labels[id - P_E0]}`] = String(r.values[id]); continue; }
    const own = id === L.ID.P_GLIDE || (id >= L.ID.P_M1SRC && id < L.ID.P_M1SRC + 24 && (id - L.ID.P_M1SRC) % 3 === 2);
    const d = id >= P_E0 ? (eng?.edit[id - P_E0] ? descOf(part, id) : null) : own ? descOf(part, id) : L.TP[id];
    let key = names[id];
    if (id >= P_E0 && d?.label) key = `${eng.name} ${d.label}`;
    const t = d ? valueText(d, r.values[id]) : { val: String(r.values[id]), unit: "" };
    params[key] = `${r.values[id]}${t.val !== String(r.values[id]) || t.unit ? ` (${t.val}${t.unit ? " " + t.unit : ""})` : ""}`;
  }
  const flags = ["PAT", "FM6", "MB", "AK"].filter((n) => r.flags & PTF[n]).map((n) => ({ PAT: "pattern", FM6: "FM6 patch", MB: "End B", AK: "arp/keys/sequencer" }[n]));
  const ext = {};
  r.xv?.forEach((v, k) => { if (v + 64 !== XB_DEFS[k]) ext[`X${k} ${XB_NAMES[k]}`] = String(v); });
  return { name: r.name, engine: was?.name ?? eng?.name ?? "?", category: CATEGORIES[r.cat] || "-", carries: flags, params, ext };
}
