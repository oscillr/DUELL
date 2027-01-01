// SPDX-License-Identifier: GPL-3.0-only
import { parseInfo, readArchive, captureBackup, listUnit, planRestore, runRestore, verifyRestore, isPatchKey } from "./duellbackup.js";
import { isOldRecord } from "./patchrecord.js";
import { detectUnit } from "../installer_state.js";

export const BANK_GROUPS = ["patches", "multis", "patterns"];
// DUELL's own sounds need no file: an emptied slot holds the patch, multi or pattern that DUELL brings.
export const OWN = { name: "DUELL", text: "128 patches, 16 multis and 32 patterns to start from.", own: true };
const MULTI_IDS = [13, 14, 15, 16, 17, 18, 19, 20], PATTERN_IDS = [21, 22, 23];
const ownSounds = () => ({ own: true, hasPatches: true, objects: new Map([...MULTI_IDS, ...PATTERN_IDS].map((id) => [id, { id, size: 0, crc: 0, bytes: new Uint8Array(0) }])) });
export function readBankList(list) {
  if (!Array.isArray(list)) return [];
  return list.filter((b) => b && typeof b.name === "string" && /^[ -~]{1,32}$/.test(b.name) && typeof b.file === "string" && /^[A-Za-z0-9][\w.-]*\.json$/.test(b.file))
    .map((b) => ({ name: b.name, file: b.file, text: typeof b.text === "string" ? b.text : "", color: /^#[0-9a-f]{6}$/i.test(b.color) ? b.color : "" }));
}
export async function bankList(base) {
  try { const r = await fetch(base + "banks.json", { cache: "no-store" }); return r.ok ? readBankList(await r.json()) : []; } catch { return []; }
}
export async function fetchBank(base, bank) {
  if (bank.own) return ownSounds();
  const r = await fetch(base + bank.file, { cache: "no-store" });
  if (!r.ok) throw new Error(`The ${bank.name} file could not be read.`);
  return readArchive(await r.text());
}
// One choice: a radio button with its name and one line. c: { value, name, text, color }
export function pick(group, c, checked = false) {
  const l = document.createElement("label"), i = document.createElement("input"), s = document.createElement("span"), b = document.createElement("b"), t = document.createElement("span");
  l.className = "pick"; if (c.color) l.style.setProperty("--c", c.color);
  i.type = "radio"; i.name = group; i.value = c.value; i.checked = checked;
  b.textContent = c.name; t.className = "say"; t.textContent = c.text;
  s.append(b, t); l.append(i, s);
  return l;
}
// page.html#duellganger opens the page with that library picked
export const askedFor = (list) => list.find((b) => b.name.toLowerCase() === location.hash.slice(1).toLowerCase()) || null;
export function paintButton(button, color) { button.style.background = color || ""; button.style.color = color ? "#120b26" : ""; }
const NEW_FORM = [1, 7];
export function tooOld(archive, version) {
  const u = detectUnit(version); if (u.kind !== "duell") return false;
  const [a, b] = u.version.split(".").map((x) => parseInt(x, 10));
  if (a > NEW_FORM[0] || (a === NEW_FORM[0] && b >= NEW_FORM[1])) return false;
  return [...archive.objects].some(([id, o]) => isPatchKey(id) && o.size && !isOldRecord(o.bytes));
}
export async function loadBank(request, archive, name, { safety = true, onStatus = () => {}, onProgress = () => {} } = {}) {
  let before = null;
  try {
    const info = parseInfo(await request([1, []], { timeout: 2000 }));
    if (tooOld(archive, info.version)) return { ok: false, safety: null, text: `${name} needs DUELL ${NEW_FORM.join(".")} or newer. Update DUELL with the installer first. Nothing was changed on the unit.` };
    const plan = planRestore(archive, await listUnit(request, info.caps), info.caps, new Set(BANK_GROUPS));
    if (plan.excluded.length) return { ok: false, safety: null, text: `${name} was not loaded: ${plan.excluded[0].reason}.` };
    if (safety) { onStatus("Saving a safety backup of the unit first .."); before = await captureBackup(request, info); }
    onStatus(`Loading ${name} ..`);
    const r = await runRestore(request, plan, onProgress);
    if (r.failed) return { ok: false, safety: before, text: `${name} is only partly on the unit (${r.failed.message}). Load it again.` };
    onStatus("Checking what was written ..");
    const v = await verifyRestore(request, plan), differ = v.differ.filter((id) => !(archive.own && PATTERN_IDS.includes(id)));   // emptied pattern slots list DUELL's own patterns
    return differ.length ? { ok: false, safety: before, text: `${name} was written, but the check found a difference. Load it again.` }
                           : { ok: true, safety: before, text: `${name} is on the unit.` };
  } catch (e) { return { ok: false, safety: before, text: `${name} was not loaded (${e.message}).` }; }
}
