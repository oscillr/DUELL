// SPDX-License-Identifier: GPL-3.0-only
export const CMD = {
  INFO: 1, GET: 2, SET: 3, DUMP: 4, DESC: 5, STEP_GET: 6, STEP_SET: 7, PRESET: 8, PROJECT: 9, NAMES: 10,
  UP_LIST: 16, UP_GET: 17, UP_PUT: 18, UP_STORE: 19, UP_LOAD: 20, UP_ERASE: 21, WATCH: 22, CHANGED: 23, RELOAD: 24, PING: 25, STEP_CHANGED: 26,
  FM6_GET: 68, FM6_PUT: 69, PATCH_RAW: 84, BYPASS: 89, MORPH: 90, MORPH_CHANGED: 91, MORPH_ROLL: 92, MOTION: 64,
  TRACK: 27, TRACK_MIX: 28, TRACK_DUMP: 29, TRACK_STEP: 30, TRACK_PARAM: 31, TRACK_CHANGED: 32, MENU_DESC: 72, MENU_SET: 73, LEARN_GET: 78, LEARN_SET: 79,
};
export const v14 = (v) => { const x = v + 8192; return [x & 127, x >> 7 & 127]; };
export const rv14 = (a, o = 0) => ((a[o] | a[o + 1] << 7) - 8192);
export const asc = (s) => [...s].map((c) => c.charCodeAt(0) & 127);
export const cstr = (s) => [...asc(s), 0];
export function rstr(a, pos) { let s = ""; while (pos < a.length && a[pos]) s += String.fromCharCode(a[pos++]); return [s, pos + 1]; }

const TAG_LEN = { 0x55: 3, 0x4d: 4, 0x42: 3, 0x46: 4, 0x53: 3, 0x50: 3, 0x4e: 3, 0x52: 3, 0x4c: 3, 0x41: 4, 0x54: 3, 0x56: 3, 0x43: 3, 0x57: 3, 0x58: 4, 0x59: 3, 0x5a: 3, 0x5b: 3, 0x4b: 3, 0x4f: 3, 0x5c: 3 };
export function parseInfo(a) {
  let [version, pos] = rstr(a, 0);
  if (pos < 1 || pos > a.length) throw new Error("The unit sent an unreadable INFO");
  const nEng = a[pos], pcount = a[pos + 1], gcount = a[pos + 2], nstep = a[pos + 3], pe0 = a[pos + 4]; pos += 5;
  const engines = [];
  for (let i = 0; i < nEng; i++) { const [s, n] = rstr(a, pos); engines.push(s); pos = n; }
  const ntrk = a[pos]; pos += 2;
  const tags = {};
  while (pos < a.length && TAG_LEN[a[pos]]) { tags[a[pos]] = a.slice(pos + 2, pos + TAG_LEN[a[pos]]); pos += TAG_LEN[a[pos]]; }
  return { version, nEng, pcount, gcount, nstep, pe0, engines, ntrk, tags, caps: tags[0x42]?.[0] ?? null, menuCount: tags[0x4e]?.[0] ?? null, learn: !!tags[0x43],
           patchCap: tags[0x58] ? tags[0x58][0] | tags[0x58][1] << 7 : null,
           patchRaw: !!((tags[0x5a]?.[0] ?? 0) & 1),
           nx: tags[0x59] ? tags[0x59][0] : null,
           bypass: !!((tags[0x5b]?.[0] ?? 0) & 1),
           morphView: !!((tags[0x4f]?.[0] ?? 0) & 1),
           morphFader: !!((tags[0x5c]?.[0] ?? 0) & 1),
           morphRoll: !!((tags[0x5c]?.[0] ?? 0) & 2),
           locks: tags[0x4c] ? tags[0x4c][0] & 127 : null, lockWide: !!((tags[0x4c]?.[0] ?? 0) & 2), motionMax: tags[0x41] ? tags[0x41][0] | tags[0x41][1] << 7 : 64 };
}

export function parseTrackQuery(a, ntrk = 4) {
  const out = { selected: a[0], tracks: [] };
  for (let t = 0; t < Math.min(a[1], ntrk); t++) { const o = 2 + t * 6; out.tracks.push({ eng: a[o], preset: a[o + 1], level: rv14(a, o + 2), mute: a[o + 4], armed: a[o + 5] }); }
  return out;
}
export function parseTrackDump(a, pcount) {
  const p = []; for (let i = 0; i < pcount; i++) p.push(rv14(a, 3 + 2 * i));
  return { track: a[0], eng: a[1], preset: a[2], p };
}
export function parseDump(a, pcount, gcount) {
  const p = [], g = [];
  for (let i = 0; i < pcount; i++) p.push(rv14(a, 2 + 2 * i));
  for (let i = 0; i < gcount; i++) g.push(rv14(a, 2 + 2 * pcount + 2 * i));
  return { eng: a[0], preset: a[1], p, g };
}
export function parseNames(a) {
  const names = []; let pos = 2;
  for (let i = 0; i < a[1]; i++) { const [s, n] = rstr(a, pos); names.push(s); pos = n; }
  return { eng: a[0], names };
}
export function parseUpList(a) {
  const start = a[0], count = a[1], total = a[2], slots = []; let pos = 3;
  for (let i = 0; i < count; i++) { const used = a[pos], eng = a[pos + 1]; const [name, n] = rstr(a, pos + 2); pos = n; slots.push({ slot: start + i, used: !!used, eng, name }); }
  slots.forEach((s, i) => { s.cat = a[pos + i] ?? 0; });
  const hasSaved = a.length >= pos + 2 * count;
  slots.forEach((s, i) => { s.saved = hasSaved ? !!a[pos + count + i] : s.used; });
  return { start, count, total, slots };
}
export function parseUpGet(a, pcount) {
  const [name, p0] = rstr(a, 3); let pos = p0;
  const values = []; for (let i = 0; i < pcount; i++, pos += 2) values.push(rv14(a, pos));
  const notes = []; for (let i = 0; i < 16; i++, pos += 2) notes.push([a[pos], a[pos + 1]]);
  pos++;
  return { slot: a[0], used: !!a[1], eng: a[2], name, values, notes, cat: a[pos] ?? 0, saved: a[pos + 1] == null ? !!a[1] : !!a[pos + 1],
    xv: a[pos + 2] ? Array.from({ length: a[pos + 2] }, (_, k) => rv14(a, pos + 3 + 2 * k)) : null };
}
export const upPutArgs = (slot, eng, name, values, cat = 0, notes = null) =>
  [slot, eng, ...cstr(name), ...values.flatMap(v14), ...Array.from({ length: 16 }, (_, i) => notes?.[i] ?? [0, 0]).flat(), 0, ...new Array(16).fill(0), cat];
export function parseMenu(a) {
  if (a[1] === 127) return null;
  const o = { index: a[0], id: a[1], kind: a[2], value: rv14(a, 3), min: rv14(a, 5), max: rv14(a, 7) };
  let pos = 9; [o.name, pos] = rstr(a, pos);
  if (o.kind === 0) { o.names = []; for (let i = 0; i <= o.max - o.min; i++) { const [s, n] = rstr(a, pos); o.names.push(s); pos = n; } }
  else if (o.kind === 1 || o.kind === 2) { [o.unit, pos] = rstr(a, pos); }
  if (pos < a.length) { o.tab = a[pos]; [o.tabName] = rstr(a, pos + 1); } else { o.tab = 0; o.tabName = ""; }
  return o;
}
export function parseLearn(a) {
  const o = a.length > 65 ? 1 : 0, n = a[o], out = [];
  for (let i = 0; i < n; i++) { const q = o + 1 + 4 * i; if (a[q]) out.push({ cc: a[q + 1], track: a[q + 2], id: a[q + 3] }); }
  return out;
}
export function parseStep(a, o = 0) {
  return { index: a[o], n: a[o + 1], notes: a.slice(o + 2, o + 6), time: a[o + 6], flags: a[o + 7], vel: a[o + 8], hits: a.slice(o + 9, o + 12), chance: a[o + 12] ?? 100, ratchet: a[o + 13] ?? 1, nudge: a[o + 14] ?? 8 };
}
export const stepBytes = (s) => [s.n, ...s.notes, s.time, s.flags, s.vel, ...s.hits, s.chance, s.ratchet, s.nudge];

export const NOTE_NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
export const noteName = (n) => `${NOTE_NAMES[n % 12]}${Math.floor(n / 12) - 1}`;

export const RC_TEXT = {
  UP: { 1: "The unit refused the request (bad slot or bad name).", 2: "The unit could not write: it could not stop playback in time, or the flash failed. Stop the playback on the unit and try again." },
};
export const XSCOPE = 2;
export const xReadArgs = (part, k) => [part, k, XSCOPE];
export const xWriteArgs = (part, k, v) => [part, k, ...v14(v), XSCOPE];
export const parseXReply = (a) => ({ part: a[0], k: a[1], v: rv14(a, 2), scope: a[4] });

export const MOTION_ERR = { 1: "The unit refused this lock (a step or a value outside its range).", 2: "PARAMETER LOCKS FULL", 3: "STOP TO EDIT: a song is playing." };
export const motionSetArgs = (track, step, tid, v, lock) => (tid >= 128 ? [track, lock ? 11 : 9, step, tid & 127, 1, ...v14(v)] : [track, lock ? 5 : 3, step, tid, ...v14(v)]);
export const motionDeleteArgs = (track, step, tid) => (tid >= 128 ? [track, 10, step, tid & 127, 1] : [track, 4, step, tid]);
export function parseMotion(a, op8 = true, wide = true) {
  const count = op8 ? a[3] | a[4] << 7 : a[3], max = op8 ? a[5] | a[6] << 7 : a[4];
  let o = op8 ? 7 : 5; const rows = [];
  for (let i = 0; i < count; i++) rows.push({ step: a[o + 4 * i], tid: a[o + 4 * i + 1], v: rv14(a, o + 4 * i + 2), lock: false });
  o += 4 * count;
  if (a.length >= o + count) rows.forEach((r, i) => { r.lock = a[o + i] === 1; });
  o += count;
  if (wide && a.length >= o + count) rows.forEach((r, i) => { if (a[o + i] === 1) r.tid += 128; });
  return { track: a[0], rc: a[1], on: a[2], count, max, rows };
}
