// SPDX-License-Identifier: GPL-3.0-only
import { CMD, parseUpGet, upPutArgs } from "./proto.js";
import { L, ID, X, xDefaults, xdescOf } from "./layout.js";
import { currentSound } from "./engconv.js";
import { bkU32, bkR32, bkPack, bkUnpack, bkCrc } from "../fm1backup.js";
import { itemFromRecord, itemApprox, buildFile, stringifyFile } from "./patchfile.js";
import { UnitError, UP_SLOTS } from "./unit.js";
import { CATEGORIES, parseRecord, buildRecord, isOldRecord, engineNow } from "./patchrecord.js";
import { engineShown } from "./labels.js";

export const PIECE = 112;
const RC = { 1: "The unit refused the request (a bad slot, or a record it cannot read).", 2: "The unit found the record incomplete or damaged (checksum).",
  3: "The unit is playing and could not stop. Stop playback on the unit and try again.", 4: "The unit could not write its flash memory. The slot is as it was.",
  5: "The transfer on the unit expired. Try again." };
const rcError = (rc, what = "") => new UnitError(`${what}${RC[rc] || `The unit answered error ${rc}.`}`, rc);

export const hasRaw = (u) => !!u.info?.patchRaw;

export async function rawInfo(u, slot) {
  const a = await u.req(CMD.PATCH_RAW, [0, slot], 3000);
  if (a[2]) throw rcError(a[2]);
  return { saved: !!a[3], len: a[4] | a[5] << 7, crc: bkR32(a, 6) };
}
export async function rawRead(u, slot) {
  const info = await rawInfo(u, slot);
  if (!info.saved) return null;
  const out = new Uint8Array(info.len);
  for (let off = 0; off < info.len; off += PIECE) {
    const n = Math.min(PIECE, info.len - off), a = await u.req(CMD.PATCH_RAW, [1, slot, off & 127, off >> 7, n], 3000);
    if (a[2]) throw rcError(a[2]);
    if (a[1] !== slot || (a[3] | a[4] << 7) !== off || a[5] !== n) throw new UnitError("The unit answered out of order.");
    out.set(bkUnpack(a.slice(6), n), off);
  }
  if (bkCrc(out) !== info.crc) throw new UnitError("The unit changed the slot while it was read. Try again.");
  return out;
}
export async function rawWrite(u, slot, bytes, onProgress = () => {}) {
  u.guard();
  const put = async (args, t = 3000) => { const a = await u.req(CMD.PATCH_RAW, args, t); if (a[2]) throw rcError(a[2]); };
  await put([2, slot, bytes.length & 127, bytes.length >> 7, ...bkU32(bkCrc(bytes))], 6000);
  try {
    for (let off = 0; off < bytes.length; off += PIECE) {
      await put([3, slot, off & 127, off >> 7, ...bkPack(bytes.subarray(off, off + PIECE))]);
      onProgress(Math.min(bytes.length, off + PIECE), bytes.length);
    }
    await put([4, slot], 8000);
  } catch (e) { await u.req(CMD.PATCH_RAW, [5, slot]).catch(() => {}); throw e; }
}

export async function upGet(u, slot) { return parseUpGet(await u.req(CMD.UP_GET, [slot], 3000), L.P_COUNT); }
export async function readItem(u, slot) {
  const number = slot + 1;
  if (hasRaw(u)) {
    const rec = await rawRead(u, slot);
    if (rec) return itemFromRecord(rec, { number });
  }
  const g = await upGet(u, slot);
  return itemApprox({ number, name: g.name, engine: g.eng, cat: g.cat, values: g.values, xv: g.xv });
}
export async function readItems(u, slots, onProgress = () => {}) {
  if (!u.slots) await u.listSlots();
  const out = [];
  for (const [i, s] of slots.entries()) { out.push(await readItem(u, s)); onProgress(i + 1, slots.length); }
  return out;
}
export const savedSlots = (u) => (u.slots || []).filter((s) => s.saved).map((s) => s.slot);
export function fileText(u, items, source) { return stringifyFile(buildFile(items, { firmware: u.info?.version ?? "", source })); }

export async function writeItem(u, slot, item, onProgress) {
  u.guard();
  if (item.error) throw new UnitError(item.error);
  if (item.kind === "record") {
    if (!hasRaw(u)) throw new UnitError("This unit's firmware cannot take a patch whole (it needs DUELL 0.2.19). Update it with the installer.");
    await rawWrite(u, slot, item.record, onProgress);
  } else if (item.xv && hasRaw(u)) await rawWrite(u, slot, copyRecord(item), onProgress);
  else {
    const a = await u.req(CMD.UP_PUT, upPutArgs(slot, item.engine, item.name, item.values, item.cat), 8000);
    if (a[1] === 1) throw new UnitError("The unit refused the values or the name.", 1);
    if (a[1]) throw rcError(a[1]);
  }
}
const copyRecord = (item) => buildRecord({ engine: item.engine, name: item.name, cat: item.cat, values: item.values, ext: item.xv });
export async function verifyItem(u, slot, item) {
  if (item.kind === "record" && isOldRecord(item.record)) {
    const w = parseRecord(item.record), r = parseRecord(await rawRead(u, slot));
    return r.ok && !r.old && r.name === w.name && r.engine === engineNow(w.engine);
  }
  if (item.kind === "record" || (item.xv && hasRaw(u))) { const b = item.record ?? copyRecord(item), i = await rawInfo(u, slot); return i.saved && i.len === b.length && i.crc === (item.record ? item.crc : bkCrc(b)); }
  const g = await upGet(u, slot);
  return g.saved && g.name === item.name && g.eng === item.engine && g.values.every((v, i) => v === item.values[i]);
}

export function describeSlot(u, slot) {
  const s = u.slots?.[slot];
  return { slot, label: `#${slot + 1}`, name: s?.name ?? "", saved: !!s?.saved, engine: s ? engineShown(L.ENG[s.eng]?.name ?? "") : "", category: CATEGORIES[s?.cat] || "" };
}
export function chooseTargets(u, items, { mode = "from", start = 0, skipSaved = false, picks = [] } = {}) {
  const t = [];
  if (mode === "same") for (const it of items) t.push(it.number != null ? it.number - 1 : null);
  else if (mode === "pick") for (let i = 0; i < items.length; i++) t.push(picks[i] ?? null);
  else {
    let s = start;
    for (let i = 0; i < items.length; i++) {
      while (s < UP_SLOTS && skipSaved && u.slots?.[s]?.saved) s++;
      t.push(s < UP_SLOTS ? s : null); s++;
    }
  }
  return t;
}
export function makePlan(u, items, targets) {
  const writes = [], problems = [], seen = new Map();
  items.forEach((item, i) => {
    const slot = targets[i];
    if (slot == null) { problems.push(`${item.name}: no slot`); return; }
    if (slot < 0 || slot >= UP_SLOTS) { problems.push(`${item.name}: slot ${slot + 1} does not exist`); return; }
    if (seen.has(slot)) { problems.push(`${item.name} and ${seen.get(slot)} both go to #${slot + 1}`); return; }
    seen.set(slot, item.name);
    if (item.kind === "record" && !hasRaw(u)) { problems.push(`${item.name}: this unit's firmware cannot take a patch whole`); return; }
    writes.push({ slot, item, replaces: describeSlot(u, slot) });
  });
  return { writes, problems, savedLost: writes.filter((w) => w.replaces.saved).length };
}
export const confirmLines = (plan, max = 12) => {
  const lines = plan.writes.slice(0, max).map((w) => `${w.replaces.label} ${w.replaces.saved ? `"${w.replaces.name}" (saved)` : `"${w.replaces.name}" (default sound)`} becomes "${w.item.name}"`);
  if (plan.writes.length > max) lines.push(`... and ${plan.writes.length - max} more slots.`);
  return lines;
};

export async function runPlan(u, plan, { safety = null, safetyAt = 4, onProgress = () => {}, verify = true } = {}) {
  u.guard();
  const lost = plan.writes.filter((w) => w.replaces.saved);
  if (safety && plan.writes.length >= safetyAt && lost.length) {
    const items = await readItems(u, lost.map((w) => w.slot));
    await safety(fileText(u, items, "safety copy before an import"), items);
  }
  const res = { done: [], failed: null, mismatched: [] };
  for (const [i, w] of plan.writes.entries()) {
    onProgress({ index: i, total: plan.writes.length, slot: w.slot, name: w.item.name, phase: "write" });
    try {
      await writeItem(u, w.slot, w.item);
      if (verify && !(await verifyItem(u, w.slot, w.item))) res.mismatched.push(w.slot);
      res.done.push(w.slot);
    } catch (e) { res.failed = { slot: w.slot, error: e }; break; }
  }
  await u.listSlots();
  onProgress({ index: plan.writes.length, total: plan.writes.length, phase: "done" });
  return res;
}

export async function setCategory(u, slot, cat) {
  if (!hasRaw(u)) throw new UnitError("Changing a category needs firmware 0.2.19 or newer.");
  if (!(cat >= 1 && cat < CATEGORIES.length)) throw new UnitError("Pick a category.");
  const rec = await rawRead(u, slot);
  if (!rec) throw new UnitError("This slot holds a default sound: its category is fixed. Store a sound in it first.");
  if (rec[6] === cat) return;
  const b = rec.slice(); b[6] = cat;
  await rawWrite(u, slot, b);
  await u.listSlots();
}
export async function saveAs(u, src, dst, { name, cat = null } = {}) {
  const nm = String(name ?? "").replace(/[^ -~]/g, "").trim().slice(0, 12);
  if (!nm) throw new UnitError("Give the patch a name (1 to 12 characters).");
  const it = await readItem(u, src);
  if (it.error) throw new UnitError(it.error);
  let item;
  if (it.kind === "record") {
    const b = it.record.slice(); b.fill(0, 7, 19); [...nm].forEach((c, i) => { b[7 + i] = c.charCodeAt(0); });
    if (cat != null && cat >= 0 && cat < CATEGORIES.length) b[6] = cat;
    item = itemFromRecord(b, { number: dst + 1 });
    if (item.error) throw new UnitError(item.error);
  } else item = { ...it, name: nm, cat: cat != null && cat >= 0 && cat < CATEGORIES.length ? cat : it.cat, number: dst + 1 };
  const plan = makePlan(u, [item], [dst]);
  if (plan.problems.length) throw new UnitError(plan.problems[0]);
  const r = await runPlan(u, plan, {});
  if (r.failed) throw r.failed.error;
  if (r.mismatched?.length) throw new UnitError("The unit did not read the patch back the same. Try again.");
  await u.listSlots();
  return item;
}
export async function planCopy(u, a, b) { const it = await readItem(u, a); return makePlan(u, [it], [b]); }
export async function swapSlots(u, a, b) {
  u.guard();
  if (!u.slots) await u.listSlots();
  const sa = u.slots[a].saved, sb = u.slots[b].saved;
  if (!sa && !sb) return { moved: false };
  const ia = sa ? await readItem(u, a) : null, ib = sb ? await readItem(u, b) : null;
  if (ia) await writeItem(u, b, ia);
  if (ib) await writeItem(u, a, ib); else await restoreQuiet(u, a);
  if (!ia && ib) await restoreQuiet(u, b);
  if (ia && !(await verifyItem(u, b, ia))) throw new UnitError(`The patch in #${b + 1} did not read back the same.`);
  if (ib && !(await verifyItem(u, a, ib))) throw new UnitError(`The patch in #${a + 1} did not read back the same.`);
  await u.listSlots();
  return { moved: true, both: sa && sb };
}
export async function moveSlot(u, a, b) {
  u.guard();
  const it = await readItem(u, a);
  if (!u.slots[a].saved) throw new UnitError(`#${a + 1} holds a default sound; there is nothing to move.`);
  await writeItem(u, b, it);
  if (!(await verifyItem(u, b, it))) throw new UnitError(`The patch in #${b + 1} did not read back the same; #${a + 1} was left as it is.`);
  await restoreQuiet(u, a);
  await u.listSlots();
}
async function restoreQuiet(u, slot) {
  const a = await u.req(CMD.UP_ERASE, [slot], 6000);
  if (a[1]) throw rcError(a[1]);
}
export function swapLines(u, a, b) {
  const x = describeSlot(u, a), y = describeSlot(u, b);
  if (x.saved && y.saved) return [`${x.label} "${x.name}" and ${y.label} "${y.name}" change places.`];
  const [from, to] = x.saved ? [x, y] : [y, x];
  return [`${from.label} "${from.name}" moves to ${to.label}, replacing "${to.name}" (a default sound).`, `${from.label} shows its own default sound again ("${from.name}" is no longer there). Restore brings back a default sound.`];
}

const KEPT = (i) => i === ID.P_LEVEL || i === ID.P_PAN || i === ID.P_MUTE || (i >= 17 && i <= 32 && i !== ID.P_TRANS) || i === 81 || i === 82 || i === 94;
const ARPKEY = (i) => (i >= 17 && i <= 24) || i === 81 || i === 82;
export async function loadItemIntoPart(u, part, item) {
  u.guard();
  let values, eng, xv = null, patch128 = null, ak = null; const notes = [];
  if (item.kind === "record") {
    const r = parseRecord(item.record); if (!r.ok) throw new UnitError(r.error);
    ({ values, engine: eng, xv } = currentSound(r)); patch128 = r.fm6; ak = r.ak;
    if (r.mb) notes.push("its End B"); if (r.pat || ak?.steps) notes.push("its pattern");
  } else { values = item.values; eng = item.engine; xv = item.xv; }
  await u.select(part); await u.idle();
  if (u.parts[part].eng !== eng) await u.setEngine(part, eng); else await u.readPart(part);
  if (patch128) {
    const a = await u.req(CMD.FM6_PUT, [0, part, ...patch128], 6000);
    if (a[2]) throw new UnitError("The unit did not take the FM6 patch.", a[2]);
  }
  const want = (i) => !KEPT(i) || ARPKEY(i) || ak?.values.has(i);
  if (xv && u.hasX) {
    for (let k = 0; k < Math.min(xv.length, u.info.nx); k++) { const d = k === X.X_UNI ? L.XTP[k] : xdescOf(u.parts[part], k); if (d.max > d.min && u.parts[part].x[k] !== xv[k]) u.writeX(part, k, xv[k]); }
    await u.idle();
  }
  const stored = !!u.info?.morphView;
  for (let pass = 0; pass < 2; pass++) {
    await u.readPart(part);
    const p = stored ? await u.readStored(part) : u.parts[part].p, diff = [];
    for (let i = 0; i < L.P_COUNT; i++) if (want(i) && p[i] !== values[i]) diff.push(i);
    if (!diff.length) break;
    for (const i of diff) if (stored) await u.writeStored(part, i, values[i]); else u.writeParam(part, i, values[i]);
    await u.idle();
  }
  await u.readPart(part);
  const now = stored ? await u.readStored(part) : u.parts[part].p;
  u.parts[part].name = item.name;
  u.parts[part].slot = null;
  const left = [...Array(L.P_COUNT).keys()].filter((i) => want(i) && now[i] !== values[i]).length;
  if (left) notes.push(`${left} value${left > 1 ? "s" : ""} the part would not take`);
  return { notes };
}
