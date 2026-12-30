// SPDX-License-Identifier: GPL-3.0-only
import { h, clear, ask } from "./ui_util.js";
import { Cell } from "./controls.js";
import { xdescOf, X, XW_BASE, partVal, twinWhy, twinX, twinComb, twinTypeOffered, twinFlow } from "./layout.js";
import { L, ID, P_E0, valueText, PART_TABS, GLOBAL_TABS, partTabs, SEQ_PARAMS, descOf, gdescOf, ginert, dmdAfterMode, inertReason, dstWhy, dstOffered, dlyMode, pageByTitle, pageVisible, pageControls, matrixSlots, engineLabel, pickable, unusedLabel } from "./layout.js";
import { Unit } from "./unit.js";
import { Link } from "./link.js";
import { themeVars, look11Vars, isDark, paletteName } from "./theme.js";
import { CMD, parseMenu } from "./proto.js";
import { buildPatches, buildMultis, buildPatterns, buildSettings, buildMidiMap, buildWavetables } from "./panels.js";
import { handleFile } from "./patches_ui.js";
import { dropZone, guardPage, hasFiles, hasSlot, slotOf, filesOf } from "./dropzone.js";
import { PatternStore } from "./roll.js";
import { createRollView } from "./rollview.js";
import { createLocksView } from "./lockview.js";
import { sysexGranted, watchUnit, HINT } from "./autoconnect.js";
import { longDesc, tipOf, whyText, TAB, ENGINE_TITLES, ENGINE_CARD, CATEGORY_NAMES, MATRIX_GROUPS, GROUP_WORD, VALUE_NAMES, INSERT_LONG } from "./labels.js";
import { voiceWhy, modulesWhy, strumWhy, unisonWhy, unisonOf, UNI } from "./layout.js";
import { UndoStack } from "./undo.js";
import { MODULES, GLOBALS, PART_EFFECT_BITS, GLOBAL_ALL, MASK_PART, MASK_GLOBAL, hasBit, flip } from "./modbypass.js";
import { createFm6Editor } from "./fm6edit.js";
import * as WTM from "./wavetable.js";
import { seedDemo, enableDemoSources } from "./demo11.js";

const params = new URLSearchParams(location.search);
const DEMO = params.get("demo") != null ? params.get("demo") !== "0" : !!window.__DUELL_DEMO_FILE && !/nodemo/.test(location.hash);
const MOCK = params.get("mock") ?? (DEMO ? "1" : null);
if (DEMO) enableDemoSources();
const $ = (id) => document.getElementById(id);
const app = { unit: null, tabs: ["engine", "engine"], gtab: "global", view: "parts", cells: [], sig: [], cols: [], mock: null, midi: null, refreshers: new Set(), target: 0, pal: null, stores: [], rollViews: [], overlay: null,
  undo: new UndoStack(), fm6: [null, null], opsOpen: [false, false] };
window.__app = app;

let msgTimer;
export function say(text, kind = "") {
  const e = $("msg"); e.textContent = text; e.className = "msg " + kind; clearTimeout(msgTimer);
  if (kind === "good") msgTimer = setTimeout(() => { if (e.textContent === text) e.textContent = ""; }, 6000);
}
app.say = say;
app.soundName = (p) => soundName(p);
app.fail = (e) => say(e.message || String(e), "warn");
app.run = async (label, fn) => { try { say(label + " ..."); const r = await fn(); say(label + ": done.", "good"); return r; } catch (e) { app.fail(e); return undefined; } };

let building = "head";
function reg(cell) { app.cells.push(cell); return cell; }
const keyOf = (p, id) => (id >= P_E0 ? `e:${engineLabel(app.unit.parts[p].eng)}` : id);
function partCell(p, id, opt = {}) {
  const u = () => app.unit;
  return reg(new Cell({
    desc: () => longDesc(descOf(u().parts[p], id), keyOf(p, id), opt.label),
    value: () => u().parts[p].p[id],
    set: (v) => edit(p, id, v),
    inert: () => inertReason(u().parts[p], id) ?? voiceWhy(u().parts[p], id) ?? modulesWhy(u().menu, id, u().parts[p]),
    tip: (d) => tipOf(keyOf(p, id), d), whyText,
    ...(id === P_E0 ? waveTableOpts(p) : {}),
    ...(opt.src || {}),
  }, opt));
}
function xCell(p, k, opt = {}) {
  const u = () => app.unit, key = `x${k}`;
  return reg(new Cell({
    desc: () => longDesc(xdescOf(u().parts[p], k), key, opt.label),
    value: () => (k === X.X_UNI ? unisonOf(u().parts[p]) : u().parts[p].x?.[k] ?? L.XTP[k].def),
    set: (v) => editX(p, k, v),
    inert: () => (!u().hasX ? "NOT IN THIS FIRMWARE" : opt.twin ? twinWhy(u().parts[p], twinX(k)) : opt.why ? opt.why(u().parts[p]) : null),
    tip: (d) => tipOf(key, d), whyText,
  }, opt));
}
function editX(p, k, v) {
  const u = app.unit; if (!u) return;
  const was = u.parts[p].x?.[k];
  guardWrite(() => u.writeX(p, k, v));
  app.undo.record(p, `x${k}`, was, u.parts[p].x?.[k]);
}
function waveTableOpts(p) {
  const isWave = () => engineLabel(app.unit.parts[p].eng) === "WAVE", user = (v) => { const d = descOf(app.unit.parts[p], P_E0); return v - (d.max - 2); };
  return {
    optLabel: (v) => { const d = longDesc(descOf(app.unit.parts[p], P_E0), keyOf(p, P_E0)), n = d.names?.[v - d.min] ?? String(v); if (!isWave()) return n; const k = user(v), t = app.unit.wt?.[k]; return k >= 0 && t && !t.used ? `${n} (EMPTY)` : n; },
    optDisabled: (v) => isWave() && user(v) >= 0 && app.unit.wt?.[user(v)]?.used === false,
  };
}
let dmdAuto = false;
function writeGlobalMode(id, v) {
  const u = app.unit, was = u.g[ID.G_DMODE];
  const done = u.writeGlobal(id, v);
  if (id === ID.G_DMDEP) dmdAuto = false;
  if (id !== ID.G_DMODE) return done;
  const r = dmdAfterMode(u.g, was, u.g[ID.G_DMODE], dmdAuto);
  dmdAuto = r.auto;
  if (r.depth != null) u.writeGlobal(ID.G_DMDEP, r.depth);
  return done;
}
function globalCell(id) {
  return reg(new Cell({ desc: () => longDesc(gdescOf(app.unit.g, id), `g${id}`), value: () => app.unit.g[id], set: (v) => { app.undo.record("g", id, app.unit.g[id], v); guardWrite(() => writeGlobalMode(id, v)); },
    inert: () => ginert(app.unit.g, id) ?? modulesWhy(app.unit.menu, id), tip: (d) => tipOf(`g${id}`, d), whyText }));
}
function menuCell(id, d, key, opt = {}) {
  const item = () => app.unit?.menu?.find((m) => m.id === id), to = opt.toShown || ((v) => v), from = opt.toStored || ((v) => v);
  return reg(new Cell({ desc: () => longDesc(d, key, opt.label), value: () => to(item()?.value ?? opt.def ?? d.def),
    set: (v) => guardWrite(() => {
      const it = item(), was = it?.value, nv = from(v);
      if (it) it.value = nv;
      app.undo.record("m", id, was, nv);
      app.unit.queueWrite(`m:${id}`, nv, async (val) => { await app.unit.setMenu(id, val); app.refresh(); });
      app.refresh();
      return app.unit.idle();
    }),
    inert: () => (!item() ? "NOT IN THIS FIRMWARE" : opt.inert ? opt.inert() : null), tip: (dd) => tipOf(key, dd), whyText }, opt.cell || {}));
}
function guardWrite(fn) { try { return fn(); } catch (e) { app.fail(e); } }
function edit(p, id, v) {
  const u = app.unit; if (!u) return;
  const was = u.parts[p].p[id];
  guardWrite(() => u.writeParam(p, id, v));
  app.undo.record(p, id, was, u.parts[p].p[id]);
}
async function undoWrite(where, id, v) {
  const u = app.unit; if (!u) return;
  if ((where === 0 || where === 1) && id === "eng") { await u.setEngine(where, v); return; }
  if ((where === 0 || where === 1) && typeof id === "string") u.writeX(where, +id.slice(1), v);
  else if (where === 0 || where === 1) u.writeParam(where, id, v);
  else if (where === "g") u.writeGlobal(id, v);
  else if (where === "m") await u.setMenu(id, v);
  else if (where === "f0" || where === "f1") app.fm6[+where[1]]?.setByte(id, v);
}
async function doUndo(where = null) {
  try {
    const e = await app.undo.undo(undoWrite, where);
    say(e ? `Undone: ${e.label ?? describeUndo(e.items[0])}.` : "Nothing to undo.", e ? "good" : "warn"); app.refresh();
  } catch (err) { app.fail(err); }
}
function describeUndo(x) {
  if ((x.where === 0 || x.where === 1) && typeof x.id === "string") return `PART ${x.where + 1} ${longDesc(xdescOf(app.unit.parts[x.where], +x.id.slice(1)), x.id)?.label ?? x.id}`;
  if (x.where === 0 || x.where === 1) return `PART ${x.where + 1} ${longDesc(descOf(app.unit.parts[x.where], x.id), keyOf(x.where, x.id))?.label ?? x.id}`;
  if (x.where === "g") return longDesc(gdescOf(app.unit.g, x.id), `g${x.id}`)?.label ?? `global ${x.id}`;
  if (x.where === "m") return app.unit.menu?.find((m) => m.id === x.id)?.name ?? "a setting";
  return `PART ${+String(x.where).slice(1) + 1} FM6 voice`;
}
app.doUndo = doUndo;
document.addEventListener("keydown", (ev) => {
  if (!(ev.ctrlKey || ev.metaKey) || ev.altKey || ev.shiftKey || ev.key.toLowerCase() !== "z" || ev.defaultPrevented) return;
  if (ev.target.closest?.(".roll") || /^(INPUT|TEXTAREA)$/.test(ev.target.tagName) && !/^(range|checkbox|radio|button)$/.test(ev.target.type)) return;
  if (!app.unit || app.overlay) return;
  ev.preventDefault(); doUndo();
});
function card(title, cells, opt = {}) {
  const tools = h("span", { class: "cardtools" });
  const bbtn = opt.bypass ? bypassButton(opt.bypass) : null;
  if (bbtn) tools.append(bbtn);
  if (opt.reset !== false && cells.length) tools.append(h("button", { type: "button", class: "ghost small rst", text: "↺", "aria-label": `${title}: defaults`, title: `Defaults: every control of ${title} back to its default value (UNDO brings them back)`, onclick: () => resetCells(title, cells) }));
  const ttl = h("span", { class: "ttl", text: title });
  const grids = opt.rows ? opt.rows.map((r) => h("div", { class: "grid k4" }, r.map((c) => c.el))) : null;
  const grid = grids ? grids[0] : h("div", { class: "grid" }, cells.map((c) => c.el));
  const el = h("section", { class: "card" + (opt.cls ? " " + opt.cls : "") + (grids ? " rows" : "") }, h("h3", {}, ttl, tools), ...(grids ?? [grid]));
  if (grids) { const rg = () => grids.forEach((g, i) => { g.hidden = opt.rows[i].every((c) => c.disabled); }); rg.col = building; app.refreshers.add(rg); }
  const tip = () => {
    const gone = cells.filter((c) => c.disabled && c.why).map((c) => `${c.desc?.label}: ${c.why}`);
    const t = [opt.tip, gone.length ? `Not shown now: ${gone.join("; ")}.` : ""].filter(Boolean).join("\n");
    if (ttl.title !== t) ttl.title = t;
  };
  tip.col = building; app.refreshers.add(tip);
  if (opt.hideEmpty && cells.length) {
    const gone = () => { el.hidden = cells.every((c) => c.disabled); };
    gone.col = building; app.refreshers.add(gone);
  }
  el.grid = grid;
  if (bbtn) bbtn.attachTo?.(el);
  return el;
}
function bypassSpec(key) {
  if (key === "dry") return { dry: true, label: "every effect" };
  const [a, b] = key.split(":");
  if (a === "p0" || a === "p1") return MODULES[b] ? { part: +a[1], spec: MODULES[b] } : null;
  return GLOBALS[b] ? { glob: true, spec: GLOBALS[b] } : null;
}
const bypassWhat = (spec) => (spec.what === "pass" ? "the sound passes it unchanged" : spec.what === "send" ? "it sends nothing" : "it is skipped");
function bypassButton(key) {
  const sp = bypassSpec(key); if (!sp) return h("span");
  const b = h("button", { type: "button", class: "ghost small byp modbyp", "aria-pressed": "false", text: sp.dry ? "DRY" : "BYPASS" });
  let box = null;
  const state = () => {
    const u = app.unit; if (!u) return false;
    if (sp.dry) return [0, 1].every((p) => (u.bypassMask(p) & PART_EFFECT_BITS) === PART_EFFECT_BITS) && (u.bypG & GLOBAL_ALL) === GLOBAL_ALL;
    return hasBit(sp.glob ? u.bypG : u.bypassMask(sp.part), sp.spec);
  };
  b.addEventListener("click", async () => {
    const u = app.unit; if (!u) return;
    const was = state();
    try {
      if (sp.dry) { for (const p of [0, 1]) await u.writeBypass(p, was ? u.bypassMask(p) & ~PART_EFFECT_BITS : u.bypassMask(p) | PART_EFFECT_BITS); await u.writeBypassGlobal(was ? u.bypG & ~GLOBAL_ALL : u.bypG | GLOBAL_ALL); }
      else if (sp.glob) await u.writeBypassGlobal(flip(u.bypG, sp.spec, MASK_GLOBAL));
      else await u.writeBypass(sp.part, flip(u.bypassMask(sp.part), sp.spec, MASK_PART));
      say(was ? `${sp.spec?.label ?? "DRY"}: back in the sound.` : `${sp.spec?.label ?? "DRY"}: bypassed for now (not saved with the patch).`, "good");
    } catch (e) { app.fail(e); }
    app.refresh();
  });
  const upd = () => {
    const u = app.unit, on = state(), has = !!u?.hasBypass, name = sp.spec?.label ?? "every effect of both parts and the shared stages";
    b.hidden = !has; b.setAttribute("aria-pressed", String(on)); b.classList.toggle("on", on);
    box?.classList.toggle("bypassed", on && has && !sp.dry);
    b.title = (on ? `${name}: bypassed. ` : `Takes ${name} out of the sound for now (${sp.dry ? "every effect is skipped" : bypassWhat(sp.spec)}). `) + "Only for trying a sound: nothing saved changes, it is not saved with the patch and it ends when a sound loads or the unit is switched off." + (on ? " Press to bring it back." : "");
  };
  upd.col = sp.dry ? "head" : sp.glob ? 2 : sp.part; app.refreshers.add(upd); upd();
  b.attachTo = (el) => { box = el; upd(); };
  return b;
}
async function resetCells(title, cells) {
  const todo = cells.filter((c) => !c.disabled && c.desc && c.src.value() !== c.src.desc().def);
  if (!todo.length) { say(`${title}: everything is at its default already.`); return; }
  const top = app.undo.list.length;
  app.undo.noMerge = true;
  try { for (const c of todo) await c.src.set(c.src.desc().def); } finally { app.undo.noMerge = false; }
  app.undo.group(`${title} back to defaults`, app.undo.list.splice(top).flatMap((e) => e.items));
  say(`${title}: back to the default values (UNDO brings them back).`, "good"); app.refresh();
}
const cellsOf = (p, ids, labels = {}, knobs = {}) => ids.filter((i) => i >= 0).map((id) => partCell(p, id, { ...(labels[id] ? { label: labels[id] } : {}), ...(knobs[id] ? { knob: knobs[id] } : {}) }));
function knobsFor(titles) {
  const m = {};
  for (const t of titles) { const pg = pageByTitle(t); if (pg) pg.ids.forEach((id, i) => { if (id >= 0 && m[id] == null) m[id] = i + 1; }); }
  return m;
}

function pageCard(p, title) {
  const part = app.unit.parts[p], pg = pageByTitle(title);
  if (!pg || !pageVisible(pg, part.eng)) return null;
  return { pg, ids: pageControls(pg, part).filter((c) => c.scope !== 2).map((c) => c.id) };
}
function pageIds(p, titles, seen) {
  const ids = [];
  for (const t of titles) { const c = pageCard(p, t); if (c) for (const id of c.ids) if (!seen.has(id)) { seen.add(id); ids.push(id); } }
  return ids;
}
function pagesCard(p, name, titles, seen, opt = {}) {
  const ids = pageIds(p, titles, seen);
  return ids.length ? card(name, cellsOf(p, ids, opt.labels, knobsFor(titles)), opt) : null;
}
const addRef = (col, f) => { f.col = col; app.refreshers.add(f); return f; };
function eqCard(p, seen) {
  const c = pagesCard(p, "EQUALIZER", ["EQ 1/2", "EQ 2/2"], seen, { bypass: `p${p}:eq`, tip: "Three bands: LOW and HIGH shelves, a MID bell." });
  if (!c) return null;
  return c;
}
const OWN_FILTERS = [];
export const CYCLE_TAB = "envelope";
app.cycleTab = CYCLE_TAB;
const kp = (p, id, knob, label) => partCell(p, id, { knob, ...(label ? { label } : {}) });
const kx = (p, key, knob, label, opt = {}) => (X[key] == null ? null : xCell(p, X[key], { knob, ...(label ? { label } : {}), ...opt }));
function ampEnvCard(p) {
  return boxCard("AMP ENV", [
    [kp(p, ID.P_ATK, 1), kp(p, ID.P_DEC, 2), kp(p, ID.P_SUS, 3), kp(p, ID.P_REL, 4)],
    [kp(p, 6, 1, "PITCH"), kp(p, ID.P_ED_SHP, 2, "TIMBRE"), kx(p, "X_AMPSAT", 3, "SATURATION"), kp(p, ID.P_ESYNC, 4, "ENV SYNC")]],
  { tip: "The volume over a note and the amounts it sends: PITCH, TIMBRE, SATURATION. ENV SYNC makes the times of both ENVs note values of the tempo." });
}
function filterEnvCard(p) {
  return boxCard("FILTER ENV", [
    [kp(p, ID.P_E2ATK, 1), kp(p, ID.P_E2DEC, 2), kp(p, ID.P_E2SUS, 3), kp(p, ID.P_E2REL, 4)],
    [kp(p, ID.P_E2FLT, 1, "MULTI CUTOFF"), kx(p, "X_E2BLND", 2, "FILTER BLEND", { twin: true }), kx(p, "X_E2DRV", 3, "FILTER DRIVE", { twin: true }), kx(p, "X_E2RES", 4, "MULTI RES")]],
  { bypass: `p${p}:fenv`, tip: "The second envelope and the amounts it sends. MULTI CUTOFF is the same value as ENV DEPTH on the MULTI FILTER box (FILTER tab)." });
}
function cycleCard(p) {
  return boxCard("CYCLE ENV", [
    [kx(p, "X_CYMODE", 1), kx(p, "X_CYSYNC", 2), kx(p, "X_CYRISE", 3), kx(p, "X_CYFALL", 4)],
    [kx(p, "X_CYCURVE", 1), kx(p, "X_CYTW", 2, "TWIN CUTOFF", { twin: true }), kx(p, "X_CYPAN", 3, "PAN"), kx(p, "X_CYPIT", 4, "PITCH")]],
  { hideEmpty: true, bypass: `p${p}:cycle`, tip: "A rise and fall that can repeat while the key is held (a source in the MATRIX tab: CYCLE). With SYNC on, RISE and FALL are note values of the tempo." });
}
function lfoCard(p, n) {
  const a = n === 1;
  const row1 = a ? [kp(p, 10, 1), kp(p, ID.P_LRATE, 2), kp(p, ID.P_LSYNC, 3), kp(p, 12, 4)] : [kp(p, 78, 1), kp(p, ID.P_L2RATE, 2), kp(p, ID.P_L2SYNC, 3), kp(p, 80, 4)];
  const row2 = a ? [kp(p, 92, 1), kp(p, 11, 2), kp(p, 93, 3), kx(p, "X_L1LVL", 4, "LEVEL")] : [kp(p, 84, 1), kp(p, 79, 2), kp(p, 85, 3), kx(p, "X_L2LVL", 4, "LEVEL")];
  const row3 = a ? [kp(p, 13, 1, "PITCH"), kp(p, ID.P_LD_FLT, 2, "MULTI CUTOFF"), kp(p, ID.P_LD_SHP, 3, "TIMBRE"), kp(p, 16, 4, "AMP")]
    : [kx(p, "X_LFO2", 1, "TWIN CUTOFF", { twin: true }), kx(p, "X_L2TWR", 2, "TWIN RES", { twin: true }), kx(p, "X_L2MOD", 3, "MULTI MODE"), kx(p, "X_L2BLND", 4, "FILTER BLEND", { twin: true })];
  return boxCard(`LFO ${n}`, [row1, row2, row3], { bypass: `p${p}:lfo${n}`, tip: `LFO ${n} and the amounts it sends. LEVEL is its master depth: it scales every amount.` });
}
function boxCard(title, rows, opt = {}) {
  rows = rows.map((r) => r.filter(Boolean)).filter((r) => r.length);
  return card(title, rows.flat(), { ...opt, rows });
}
function analogCard(p) {
  const e = (k, knob) => kp(p, P_E0 + k, knob);
  return boxCard(ENGINE_CARD.ANALOG, [
    [kx(p, "X_OW1", 2), kx(p, "X_OW2", 3), kx(p, "X_OW3", 4), e(7, 1), e(5, 2)],
    [e(3, 4), e(1, 2), e(2, 3), kx(p, "X_OSYNC", 1), kx(p, "X_ODRV", 4)],
    [e(0, 1), e(4, 2), e(6, 3)]],
  { cls: "osc3", tip: "Three OSCs, each with its own wave, pitch and level. TIMBRE moves the width of a pulse, the fold of WAVEFOLD and, with SYNC, the pitch of OSC 2." });
}
function twinCards(p) {
  const part = () => app.unit.parts[p];
  const type = partCell(p, ID.P_TWTYPE, { knob: 1, src: { optHidden: (v) => !twinTypeOffered(part(), v) } });
  const filter = boxCard("TWIN FILTER", [
    [type, kx(p, "X_LINK", 2, null, { twin: true }), partCell(p, ID.P_CUT2, { knob: 3 }), partCell(p, ID.P_RES2, { knob: 4 })],
    [kx(p, "X_KTRK2", 1, "KEY TRACK", { twin: true }), kx(p, "X_ENV2", 2, "ENV DEPTH", { twin: true }), kx(p, "X_LFO1", 3, "LFO 1 DEPTH", { twin: true }), kx(p, "X_LFO2", 4, "LFO 2 DEPTH", { twin: true })]],
    { bypass: `p${p}:tfilter`, tip: "The second filter, after MULTI FILTER. TYPE OFF leaves it out. LINK ON: its cutoff follows MULTI FILTER's and OFFSET is the distance between them. COMB is a row of peaks tuned to the note." });
  const chain = card("TWIN CHAIN", [kx(p, "X_ROUTE", 1, null, { twin: true }), partCell(p, ID.P_DRV2, { knob: 2 }), partCell(p, ID.P_BLEND, { knob: 3 }), kx(p, "X_BGUARD", 4, null, { twin: true })],
    { hideEmpty: true, tip: "How the two filters are connected. DRIVE overloads the sound softly (OFF is not run). BLEND mixes the two filters: the centre is both." });
  const flow = h("div", { class: "flow", "aria-label": "Signal flow" });
  chain.append(flow);
  addRef(p, () => { flow.textContent = twinFlow(part()); });
  return [filter, chain];
}
function multiFilterCard(p) {
  const e = L.ENG[app.unit.parts[p].eng], own2 = e?.ufilt === 2;
  return boxCard("MULTI FILTER", [
    [kp(p, ID.P_FREEA, 1), kp(p, 46, 2), kp(p, ID.P_FREEC, 3), kp(p, 48, 4)],
    [own2 ? null : kp(p, ID.P_KTRK, 1), kp(p, ID.P_E2FLT, 2, "ENV DEPTH"), kp(p, ID.P_LD_FLT, 3, "LFO 1 DEPTH")]],
    { bypass: `p${p}:mfilter`, tip: own2 ? `The multimode filter, in series after ${e.name}'s own filter.` : "The part's filter and how far the FILTER ENV, the played key and the LFOs move its cutoff (the same values as on the FILTER ENV and LFO boxes)." });
}
function buildPartTab(p, tab) {
  const u = app.unit, part = u.parts[p], e = L.ENG[part.eng], out = h("div", { class: "tabbody" + (tab === "matrix" ? " matrix" : tab === "engine" ? " engine" : "") });
  const add = (el) => el && out.append(el), seen = new Set();
  const own2 = e?.ufilt === 2;
  if (tab === "engine") {
    out.append(app.cols[p].engLine);
    if (e?.name === "ANALOG") { add(analogCard(p)); for (let k = 0; k < 8; k++) seen.add(P_E0 + k); }
    else if (e && e.name !== "-") {
      const ids = [0, 1, 2, 3, 4, 5, 6, 7].map((j) => P_E0 + (e.uiord ? e.uiord[j] : j));
      if (e.name === "WAVE") { const st = ids.indexOf(P_E0 + 6); ids.splice(st, 1); ids.splice(ids.indexOf(P_E0 + 1) + 1, 0, P_E0 + 6); }
      ids.forEach((id) => seen.add(id));
      const own = OWN_FILTERS.find((t) => pageCard(p, t));
      if (own) ids.push(...pageIds(p, [own], seen));
      const t = e.titles[0];
      const kn = {}; ids.forEach((id, j) => { if (j < 8) kn[id] = j < 3 ? j + 2 : j < 7 ? j - 2 : 1; });
      add(card(ENGINE_CARD[e.name] ?? ENGINE_TITLES[t] ?? t ?? "ENGINE", cellsOf(p, ids, {}, kn)));
    }
    if (e?.name === "WAVE") readTables();
    seen.add(ID.P_TRIM);
    const sub = card("SUB OSC", [X.X_SUBWAVE, X.X_SUBOCT, X.X_SUBLVL, X.X_SUBCLEAN].map((k, i) => xCell(p, k, { knob: i + 1 })), { hideEmpty: true, tip: "A wave one or two octaves below the played note, added to the engine's sound. LEVEL 0 switches it off. CLEAN sends it around both filters." });
    const noise = card("NOISE", [kx(p, "X_NCOL", 1), kx(p, "X_NLVL", 2)], { hideEmpty: true, tip: "Noise added to the engine's sound, before the filters. LEVEL OFF does not run it." });
    add(sub);
    {
      pageIds(p, ["VOICE 3/3"], seen);
      const ids = pageIds(p, ["VOICE 1/3", "VOICE 2/3"], seen).filter((id) => id < 128), gi = ids.indexOf(ID.P_GLIDE), ti = ids.indexOf(ID.P_GLMODE);
      if (gi > ti && ti >= 0) { ids.splice(gi, 1); ids.splice(ti, 0, ID.P_GLIDE); }
      const cells = cellsOf(p, ids, {}, knobsFor(["VOICE 1/3", "VOICE 2/3"]));
      if (ids.length) cells.splice(ids.indexOf(ID.P_VOICE) + 1, 0, xCell(p, X.X_UNI, { knob: 2, why: unisonWhy }));
      cells.push(partCell(p, 28, { knob: 2 }));
      if (ids.length) add(card("VOICE", [...cells, ...(X.X_DRIFT !== undefined ? [xCell(p, X.X_DRIFT, { knob: 1 })] : [])], { tip: "How the part plays its notes. ANALOG DRIFT: each voice slightly out of tune, its own filter and envelope, wandering like an old polysynth." }));
    }
    const chord = card("CHORD", [...cellsOf(p, pageIds(p, ["CHORD"], seen), {}, knobsFor(["CHORD"])),
      xCell(p, X.X_STRUM, { knob: 3, why: (part) => strumWhy(part, app.unit.menu) })],
      { tip: "One key plays a chord. TYPE and VOICING belong to the part; STRUM is saved with the patch." });
    out.append(h("div", { class: "twocards" }, noise, chord));
    if (e?.name === "FM6") {
      const open = !!app.opsOpen[p];
      out.append(h("div", { class: "opsbar" }, h("button", { type: "button", class: "ghost small opsbtn" + (open ? " on" : ""), text: "OPERATORS", "aria-expanded": String(open),
        onclick: () => { app.opsOpen[p] = !open; fill(p); refreshAll(); } })));
      if (open) {
        out.classList.add("opsopen");
        const ed = app.fm6[p] = createFm6Editor(app, p, { say, onEdit: (i, was, v) => app.undo.record(`f${p}`, i, was, v) });
        addRef(p, ed.refresh); add(ed.el);
      }
    }
  } else if (tab === "filter") {
    add(multiFilterCard(p));
    twinCards(p).forEach(add);
  } else if (tab === "envelope") {
    add(ampEnvCard(p)); add(filterEnvCard(p)); add(cycleCard(p));
  } else if (tab === "lfo") {
    add(lfoCard(p, 1)); add(lfoCard(p, 2));
  } else if (tab === "matrix") {
    add(matrixList(p));
  } else if (tab === "fx") {
    const fxSat = pageCard(p, "FX");
    if (fxSat) {
      seen.add(fxSat.ids[0]);
      add(card("SATURATOR", cellsOf(p, [fxSat.ids[0]], {}, knobsFor(["FX"])), { bypass: `p${p}:sat`, tip: "Warm distortion of this part, before its effects." }));
    }
    add(pagesCard(p, "SENDS", ["FX"], seen, { bypass: `p${p}:sends`, tip: "How much of this part goes to the shared CHORUS, DELAY and REVERB (GLOBAL tab)." }));
    add(pagesCard(p, "INSERT", ["INSERT 1/2", "INSERT 2/2"], seen, { bypass: `p${p}:insert`, tip: "This part's own effect." }));
    add(eqCard(p, seen));
    add(pagesCard(p, "DUCKING", ["DUCK 1/2", "DUCK 2/2"], seen, { bypass: `p${p}:duck`, tip: "Turns this part down on a beat, with the other part, or with a MIDI note." }));
  } else if (tab === "arpseq") {
    add(pagesCard(p, "ARPEGGIATOR", ["ARP 1/3", "ARP 2/3", "ARP 3/3"], seen));
  } else if (tab === "roll") {
    out.classList.add("rolltab");
    add(card("PATTERN", cellsOf(p, [ID.P_SQNT]), { tip: "Which pattern this part plays. Its LENGTH, DIVISION, SWING and GATE are on the piano roll below." }));
    out.append(buildRollTab(p));
  } else if (tab === "locks") {
    out.classList.add("lockstab");
    const v = createLocksView(app, p, { say });
    v.refresh.col = building; app.refreshers.add(v.refresh);
    out.append(v.el);
  }
  return out;
}
async function readTables(force = false) {
  const u = app.unit; if (!u || (!force && u.wt && Date.now() - (u.wtAt ?? 0) < 10000) || u.wtReading || !((u.info.caps ?? 0) & WTM.WT.CAPS_BIT)) return;
  u.wtReading = true;
  try { const l = await WTM.listTables((r, o) => u.link.request(r, o)); u.wt = l.tables.map((t) => ({ used: t.used, name: t.name })); u.wtAt = Date.now(); app.refresh(); } catch {   }
  finally { u.wtReading = false; }
}
app.readTables = readTables;

function getStore(p) {
  if (!app.stores[p] || app.stores[p].unit !== app.unit) app.stores[p] = new PatternStore(app.unit, p);
  return app.stores[p];
}
const rollCell = (p) => (id, inertFn) => new Cell({
  desc: () => longDesc(descOf(app.unit.parts[p], id), id), value: () => app.unit.parts[p].p[id], set: (v) => edit(p, id, v),
  inert: () => (inertFn ? inertFn() : inertReason(app.unit.parts[p], id)), tip: (d) => tipOf(id, d), whyText,
});
function rollView(p, extra) {
  return createRollView(app, p, { store: getStore(p), cell: rollCell(p), say, ...extra });
}
function buildRollTab(p) {
  app.rollViews[p]?.destroy(); if (app.rollViews[p]) app.refreshers.delete(app.rollViews[p].refresh);
  const v = rollView(p, { onExpand: openOverlay });
  app.rollViews[p] = v; app.refreshers.add(v.refresh = v.refresh.bind(v));
  return v.el;
}
function dropRollViews() {
  app.rollViews.forEach((v) => { if (v) { v.destroy(); app.refreshers.delete(v.refresh); } });
  app.rollViews = [];
}
const KNOWN = ["--bg", "--fg", "--dim", "--line", "--panel", "--acc", "--accfg", "--page", "--warn", "--ok"];
function themeInto(el, p) { const src = app.cols[p]?.col.style; if (src) for (const k of KNOWN) { const v = src.getPropertyValue(k); if (v) el.style.setProperty(k, v); } }
function placeOverlay() {
  const ov = app.overlay; if (!ov) return;
  const r = $("main").getBoundingClientRect();
  Object.assign(ov.el.style, { left: r.left + "px", top: r.top + "px", width: r.width + "px", height: r.height + "px" });
}
function openOverlay(p = 0, mode) {
  if (!app.unit) return;
  closeOverlay(true);
  const views = [], el = h("div", { class: "rolloverlay", role: "region", "aria-label": "Piano roll, full width" });
  const ov = app.overlay = { el, views, mode: mode ?? String(p) };
  const body = h("div", { class: "ovbody" }), modeBtns = {};
  const build = (m) => {
    ov.mode = m;
    views.splice(0).forEach((v) => { v.destroy(); app.refreshers.delete(v.refresh); });
    clear(body);
    const parts = m === "both" ? [0, 1] : [+m];
    body.dataset.both = String(parts.length > 1);
    for (const q of parts) {
      const v = rollView(q, { wide: true, compact: parts.length > 1, onClose: () => closeOverlay() });
      app.refreshers.add(v.refresh = v.refresh.bind(v)); views.push(v);
      const pane = h("section", { class: "ovpane", "aria-label": `Part ${q + 1}` }, h("div", { class: "ovtitle" }, h("b", { text: `PART ${q + 1}` }), h("span", { class: "small", text: `${engineLabel(app.unit.parts[q].eng)}  ${patchLabel(q)}` })), v.el);
      themeInto(pane, q); body.append(pane);
    }
    views.forEach((v) => v.attach());
    for (const [k, b] of Object.entries(modeBtns)) b.setAttribute("aria-pressed", String(k === m));
    views[0]?.focus();
  };
  for (const [k, t] of [["0", "PART 1"], ["1", "PART 2"], ["both", "BOTH"]]) modeBtns[k] = h("button", { type: "button", class: "ghost small", text: t, onclick: () => build(k) });
  el.append(h("div", { class: "ovhead" }, h("b", { text: "SEQ" }), h("span", { class: "tg", role: "group", "aria-label": "Part" }, Object.values(modeBtns))), body);
  document.body.append(el); placeOverlay(); $("main").inert = true;
  build(ov.mode);
  refreshAll();
}
function closeOverlay(quiet) {
  const ov = app.overlay; if (!ov) return;
  ov.views.forEach((v) => { v.destroy(); app.refreshers.delete(v.refresh); });
  ov.el.remove(); app.overlay = null; $("main").inert = false;
  if (!quiet) {
    refreshAll();
    app.cols.slice(0, 2).forEach((c) => c?.col.querySelector(".roll .rgrid")?.focus());
  }
}
app.edit = edit; app.openOverlay = openOverlay; app.closeOverlay = closeOverlay;
document.addEventListener("keydown", (ev) => { if (app.overlay && ev.key === "Escape" && !ev.defaultPrevented) { ev.preventDefault(); closeOverlay(); } });
window.addEventListener("resize", placeOverlay);
function matrixDstName(part, v) {
  const short = L.TP[ID.P_M1SRC + 1].names[v] ?? String(v), M = L.MD;
  if (v >= M.E1 && v < M.E1 + 8) { const d = descOf(part, P_E0 + v - M.E1); return unusedLabel(d) ? "-" : longDesc(d, `e:${engineLabel(part.eng)}`).label; }
  if (v >= M.INSA && v < M.INSA + 3) { const d = descOf(part, ID.P_IA + v - M.INSA); return part.p[ID.P_ITYPE] ? `INSERT ${INSERT_LONG[d.label] ?? d.label}` : VALUE_NAMES.dst[short]; }
  if (v === M.BUS + 3 && [2, 3].includes(dlyMode(app.unit?.g))) return "DELAY CHANCE";
  if (M.CUT2 != null && twinComb(part) && v === M.CUT2) return "TWIN TUNE";
  if (M.CUT2 != null && twinComb(part) && v === M.RES2) return "TWIN FEEDBACK";
  return VALUE_NAMES.dst[short] ?? short;
}
app.matrixDstName = matrixDstName;
function matrixList(p) {
  const u = app.unit, part = () => u.parts[p];
  const rows = [];
  const wDesc = (w) => (w >= XW_BASE ? xdescOf(part(), w - XW_BASE) : descOf(part(), w)), wKey = (w) => (w >= XW_BASE ? `x${w - XW_BASE}` : w);
  const wEdit = (w, v) => (w >= XW_BASE ? editX(p, w - XW_BASE, v) : edit(p, w, v)), val = (w) => partVal(part(), w);
  for (const title of ["MATRIX 1-4", "MATRIX 5-8", "MATRIX 9-12"]) for (const s of matrixSlots(pageByTitle(title, "LFO"))) {
    const cs = reg(new Cell({
      desc: () => longDesc(wDesc(s.src), wKey(s.src)), value: () => val(s.src), set: (v) => wEdit(s.src, v), inert: () => null,
      tip: (d) => tipOf(wKey(s.src), d), groups: MATRIX_GROUPS.src,
    }, { bare: true }));
    const cd = reg(new Cell({
      desc: () => longDesc(wDesc(s.dst), wKey(s.dst)), value: () => val(s.dst), set: (v) => wEdit(s.dst, v),
      inert: () => dstWhy(part(), val(s.dst), u.g), whyText, optLabel: (v) => { const n = matrixDstName(part(), v), w = GROUP_WORD[v]; return w && n.startsWith(w) ? n.slice(w.length) : n; }, optHidden: (v) => !dstOffered(part(), v, u.g), groups: MATRIX_GROUPS.dst,
      tip: (d) => tipOf(wKey(s.dst), d),
    }, { soft: true, bare: true }));
    const ca = s.amt >= XW_BASE ? xCell(p, s.amt - XW_BASE, { bare: true }) : partCell(p, s.amt, { bare: true });
    const catOf = (groups, v) => groups.find(([hd, vs]) => hd && vs.includes(v))?.[0] ?? "";
    const scat = h("span", { class: "mcat" }), dcat = h("span", { class: "mcat" });
    addRef(p, () => { scat.textContent = catOf(MATRIX_GROUPS.src, val(s.src)); dcat.textContent = catOf(MATRIX_GROUPS.dst, val(s.dst)); });
    rows.push(h("div", { class: "mrow", dataset: { slot: s.n } }, h("span", { class: "mn", text: String(s.n) }), h("div", { class: "mcol" }, scat, cs.el), h("div", { class: "mcol" }, dcat, cd.el), ca.el));
  }
  const km = (n) => h("span", { class: "km", text: String(n) });
  return h("section", { class: "card matrix", "aria-label": `Part ${p + 1} MOD matrix` },
    h("div", { class: "mrow mhead", "aria-hidden": "true" }, h("span", { class: "mn" }, km(1), "SLOT"), h("span", {}, km(2), "SOURCE"), h("span", {}, km(3), "DESTINATION"), h("span", {}, km(4), "AMOUNT")), rows);
}

function sidechainCard() {
  if (!app.unit.menu && app.unit.info.menuCount != null) app.unit.readMenu().then(() => app.refresh()).catch(() => {});
  const cells = [38, 39, 40, 41].map((id, k) => menuCell(id, L.SIDECH[k & 1], `m:${(k & 1) ? "NOTE" : "CH"}`, { label: (k & 1) ? "NOTE" : "CHANNEL" }));
  const c = card("SIDECHAIN", [], { reset: false, tip: "The unit's own MIDI setup of the ducking (not in patches or multis): the channel and the note that start a part's ducking when its DUCK SOURCE is MIDI NOTE." });
  c.grid.replaceWith(h("div", { class: "scgrid" }, h("b", { text: "PART 1" }), cells[0].el, cells[1].el, h("b", { text: "PART 2" }), cells[2].el, cells[3].el));
  return c;
}
const DUEL_TIP = "Not used when the unit's MODE is DUEL (each part on its own output): the editor cannot read the MODE, check it on the unit. A setting of the unit, in no patch or multi.";
function buildGlobalTab(wrap) {
  const gcard = (title, ids, opt) => card(title, ids.filter((i) => i >= 0).map((id) => globalCell(id)), opt);
  const tab = app.gtab;
  if (tab === "global") {
    const pgs = (t) => pageByTitle(t).ids;
    if (!app.unit.menu && app.unit.info.menuCount != null) app.unit.readMenu().then(() => app.refresh()).catch(() => {});
    const item = (id) => app.unit?.menu?.find((m) => m.id === id);
    const ratioOff = () => (!item(35)?.value ? "RATIO OFF" : null);
    const stereo = card("STEREO MASTER", [menuCell(33, L.MASTER, "m:BMONO"), menuCell(42, L.MSTG[0], "m:WIDTH"), ...(L.AW ? [menuCell(65, L.AW, "m:WARMTH")] : [])], { bypass: "m:stereo", tip: "Below BASS MONO the low end in mono, above it the stereo picture as wide as WIDTH. ANALOG WARMTH: the warmth of an analog desk on the whole mix, before the compressor; in DUEL on each part by itself. BASS MONO and WIDTH: " + DUEL_TIP });
    const comp = card("COMPRESSOR", [
      menuCell(35, L.COMP[1], "m:RATIO"),
      menuCell(34, L.COMP[0], "m:THRESH", { toShown: (v) => v + 40, toStored: (v) => v - 40, def: L.COMP[0].def - 40, inert: ratioOff }),
      menuCell(36, L.COMP[2], "m:ATTACK", { inert: ratioOff }), menuCell(37, L.COMP[3], "m:RELEASE", { inert: ratioOff })], { bypass: "m:comp", tip: "Evens out the level of the whole mix (the makeup is automatic). " + DUEL_TIP });
    wrap.append(h("div", { class: "tabbody" },
      gcard("CLOCK", [2, 0, 1], { tip: "Where the tempo comes from, the tempo and the swing of the whole instrument." }),
      card("CHORUS", [...pgs("CHORUS").filter((i) => i >= 0 && i < L.G_COUNT).map((id) => globalCell(id)), ...(L.CHS ? [menuCell(64, L.CHS, "m:HISS")] : [])],
        { bypass: "bus:chorus", tip: "Shared by both parts: each part's SENDS feed it." }),
      gcard("DELAY", [...pgs("DELAY 1/2"), ...pgs("DELAY 2/2")], { bypass: "bus:delay", tip: "Shared by both parts. In RANDOM and OCTAVE UP the MOD depth is the CHANCE of an event and MOD RATE is not used." }),
      gcard("REVERB", [...pgs("REVERB"), ...pgs("SHIMMER")], { bypass: "bus:reverb", tip: "Shared by both parts. PITCH and DRIFT belong to TYPE SHIMMER." }),
      stereo, comp));
  } else if (tab === "midimap") buildMidiMap(app, wrap, card);
  else if (tab === "patches") buildPatches(app, wrap);
  else if (tab === "multis") buildMultis(app, wrap);
  else if (tab === "patterns") buildPatterns(app, wrap);
  else if (tab === "tables") buildWavetables(app, wrap);
  else if (tab === "settings") buildSettings(app, wrap, sidechainCard());
}

function btnCell(...kids) { return h("div", { class: "cell btncell" }, h("div", { class: "top" }, h("span", { class: "lab", text: " " })), h("div", { class: "prow" }, kids)); }
function muteCell(p) {
  const b = h("button", { type: "button", class: "mute", "aria-pressed": "false", text: "MUTE", onclick: () => edit(p, ID.P_MUTE, app.unit.parts[p].p[ID.P_MUTE] ? 0 : 1) });
  const upd = () => {
    const m = !!app.unit?.parts[p]?.p[ID.P_MUTE];
    b.classList.toggle("on", m); b.setAttribute("aria-pressed", String(m));
    b.title = m ? `PART ${p + 1} is muted. Press MUTE again and it sounds.` : `Press MUTE: PART ${p + 1} is silent until you press it again. Not part of the patch.`;
  };
  upd.col = "head"; app.refreshers.add(upd); upd();
  return b;
}
let soloMemo = null;
const isSolo = (q, p) => !q[p].p[ID.P_MUTE] && !!q[1 - p].p[ID.P_MUTE];
function soloCell(p) {
  const b = h("button", { type: "button", class: "mute solo", "aria-pressed": "false", text: "SOLO", onclick: () => {
    const u = app.unit; if (!u) return;
    const q = u.parts, top = app.undo.list.length, was = soloMemo && isSolo(q, soloMemo.p) ? soloMemo : null;
    app.undo.noMerge = true;
    try {
      if (was && was.p === p) { for (const k of [0, 1]) edit(k, ID.P_MUTE, was.mute[k]); soloMemo = null; }
      else { soloMemo = { p, mute: was ? was.mute : [q[0].p[ID.P_MUTE] ? 1 : 0, q[1].p[ID.P_MUTE] ? 1 : 0] }; edit(p, ID.P_MUTE, 0); edit(1 - p, ID.P_MUTE, 1); }
    } finally { app.undo.noMerge = false; }
    app.undo.group(`SOLO PART ${p + 1}`, app.undo.list.splice(top).flatMap((e) => e.items));
    app.refresh();
  } });
  const upd = () => {
    const q = app.unit?.parts; if (!q?.[1]) return;
    const on = soloMemo?.p === p && isSolo(q, p);
    b.classList.toggle("on", on); b.setAttribute("aria-pressed", String(on));
    b.title = `SOLO: PART ${p + 1} sounds and PART ${2 - p} is muted (one click; the MUTE buttons show it).`;
  };
  upd.col = "head"; app.refreshers.add(upd); upd();
  return b;
}
function morphCell(p) {
  const u = () => app.unit, go = (f) => guardWrite(() => u().writeMorph(p, f));
  const endA = h("button", { type: "button", class: "mend", text: "A", title: "End A: the fader to 0. End A is the patch as saved; edits change it.", onclick: () => go(0) });
  const endB = h("button", { type: "button", class: "mend", text: "B", title: "End B: the fader to 127. Edits at the B end are set in B by hand and kept there.", onclick: () => go(127) });
  const fill = h("div", { class: "fill" });
  const input = h("input", { type: "range", min: 0, max: 127, step: 1, "aria-label": `Part ${p + 1} MORPH`, oninput: (e) => go(+e.target.value) });
  const val = h("span", { class: "val" }), where = h("em");
  const act = (op) => guardWrite(async () => { try { const done = await u().morphRoll(p, op); app.say(op < 2 ? `ROLLED ${op & 1 ? "B" : "A"}` : done ? `UNDO ${op & 1 ? "B" : "A"}` : `NO UNDO ${op & 1 ? "B" : "A"}`); app.refresh(); } catch (e) { app.fail(e); } });
  const rb = (op, text, title) => h("button", { type: "button", class: "ghost small mroll", text, title, onclick: () => act(op) });
  const rolls = h("span", { class: "mrolls" },
    rb(0, "ROLL A", "ROLL A: a new random End A from the patch (the unit's MORPH page, KNOB 2 turned left)"),
    rb(1, "ROLL B", "ROLL B: a new random End B (the unit's MORPH page, KNOB 2 turned right)"),
    rb(2, "UNDO A", "UNDO A: End A back to before the last roll (the unit's MORPH page, KNOB 3 turned left)"),
    rb(3, "UNDO B", "UNDO B: End B back to before the last roll (the unit's MORPH page, KNOB 3 turned right)"));
  const el = h("div", { class: "cell morphcell", title: "MORPH: the unit's fader from End A (the patch) to End B. Below the B end you hear the blend and your edits change A; at the B end they are set in B." },
    h("span", { class: "lab", text: "MORPH", ondblclick: () => go(0) }), endA, h("div", { class: "slider" }, h("div", { class: "track" }, fill), input), endB,
    h("span", { class: "right" }, val), h("span", { class: "where" }, "edits: ", where), rolls);
  const upd = () => {
    const f = u()?.faders?.[p];
    el.hidden = f == null;
    if (f == null) return;
    const b = f >= 127;
    if (document.activeElement !== input || !pointerHeld) input.value = f;
    fill.style.left = "0"; fill.style.width = `${(f / 127) * 100}%`;
    val.textContent = String(f); where.textContent = b ? "B" : "A";
    endA.classList.toggle("on", !b); endB.classList.toggle("on", b);
    input.disabled = endA.disabled = endB.disabled = !u().writable;
    rolls.hidden = !u().hasRoll;
    for (const b of rolls.children) b.disabled = !u().writable;
  };
  upd.col = "head"; app.refreshers.add(upd); upd();
  return el;
}
function buildColumn(p) {
  const u = app.unit, part = u.parts[p], col = h("section", { class: "col part", "aria-label": `Part ${p + 1}`, dataset: { part: p } });
  const engSel = h("select", { "aria-label": `Part ${p + 1} engine`, onchange: (ev) => changeEngine(p, +ev.target.value, ev.target) },
    pickable(part.eng).map((e) => h("option", { value: e, text: engineLabel(e) === "-" ? "(retired engine)" : engineLabel(e) })));
  engSel.value = part.eng;
  const engLine = h("div", { class: "engline" }, h("label", { class: "lab" }, h("span", { class: "km", text: "1", title: "Knob 1 of the unit's ENGINE page" }), "ENGINE"), engSel);
  const sel = h("span", { class: "seldot", title: "This is the part the unit has selected (ALGORITHM)" });
  const snd = h("span", { class: "pname" }), cat = h("span", { class: "pcat" });
  const num = h("button", { type: "button", class: "pnum", title: "Patch number: click, type 1 to 128, press Enter", onclick: () => typePatch(p) });
  const stepB = (d) => h("button", { type: "button", class: "step " + (d < 0 ? "prev" : "next"), "aria-label": d < 0 ? "Previous patch" : "Next patch", title: d < 0 ? "Previous patch (the slot before)" : "Next patch (the slot after)", onclick: () => stepPatch(p, d) });
  const curPatch = h("div", { class: "curpatch", "aria-label": `PART ${p + 1} current patch` }, stepB(-1), num, snd, stepB(1));
  const undoBtn = h("button", { class: "ghost small", text: "Undo", title: `Undo the last edit of PART ${p + 1} (Ctrl+Z or Cmd+Z: the last edit of any part)`, onclick: () => doUndo(p) });
  const prev = building; building = "head";
  const mixer = h("section", { class: "block mixblock", "aria-label": `Part ${p + 1} mixer` }, h("h3", {}, h("span", { class: "ttl", text: "MIXER", title: "The player's level, pan and mute: not part of the patch (a multi stores them)." })),
    h("div", { class: "hgrid" }, partCell(p, ID.P_LEVEL).el, partCell(p, ID.P_PAN).el, btnCell(muteCell(p), soloCell(p))));
  const patch = h("section", { class: "block patchblock", "aria-label": `Part ${p + 1} patch` }, h("h3", {}, h("span", { class: "ttl", text: "PATCH" }), h("span", { class: "grow" }), cat),
    h("div", { class: "hgrid pgrid2" }, curPatch,
      btnCell(
        h("button", { class: "ghost small", text: "Browse...", title: "Browse the unit's 128 patch slots and recall one into this part (the PATCHES tab of the GLOBAL column)", onclick: () => { app.target = p; setGlobalTab("patches", true); } }),
        h("button", { class: "ghost small", text: "Init...", title: "Init patch: the engine's basic sound, every common setting at its default (on the unit: SAVE > TOOLS > INIT SOUND)", onclick: () => initPatch(p) })),
      partCell(p, ID.P_TRIM).el, morphCell(p)));
  building = prev;
  const head = h("div", { class: "colhead" }, h("div", { class: "rowhead" }, h("b", { text: `PART ${p + 1}` }), sel, mixer, h("span", { class: "grow-u" }), undoBtn), patch);
  const updUndo = () => { undoBtn.disabled = !app.undo.canUndo(p); }; updUndo.col = "head"; app.refreshers.add(updUndo);
  const strip = h("nav", { class: "tabs", role: "tablist", "aria-label": `Part ${p + 1} tabs` });
  const body = h("div", { class: "colbody" });
  col.append(head, strip, body);
  app.cols[p] = { col, body, strip, engSel, engLine, sel, snd, cat, num };
  col.addEventListener("pointerdown", () => setActive(p), true);
  dropZone(col, { accept: (e) => hasFiles(e) || hasSlot(e), onDrop: async (e) => {
    if (hasFiles(e)) { for (const f of filesOf(e)) await handleFile(app, f, { part: p }); return; }
    const slot = slotOf(e); if (slot == null) return;
    try { app.say(`Loading slot #${slot + 1} into PART ${p + 1} ...`); await u.loadSlot(p, slot); u.parts[p].name = u.slots?.[slot]?.name ?? null; app.refresh(); app.say(`#${slot + 1} ${u.slots?.[slot]?.name ?? ""} is loaded in PART ${p + 1} (not saved).`, "good"); } catch (err) { app.fail(err); }
  } });
  return col;
}
function buildGlobalColumn() {
  const col = h("section", { class: "col glob", "aria-label": "Global" });
  const prev = building; building = "head";
  const dry = bypassButton("dry", "DRY");
  building = prev;
  const strip = h("nav", { class: "tabs", role: "tablist", "aria-label": "Global tabs" });
  const body = h("div", { class: "colbody" });
  col.append(strip, body);
  app.cols[2] = { col, body, strip, dry };
  dropZone(col, { accept: hasFiles, onDrop: async (e) => { for (const f of filesOf(e)) await handleFile(app, f, { start: app.patchStart ?? 0 }); } });
  return col;
}
async function initPatch(p) {
  const u = app.unit; if (!u) return;
  if (!(await ask(`Init patch: PART ${p + 1}`, [`PART ${p + 1} gets ${engineLabel(u.parts[p].eng)}'s basic sound: every sound setting at its default. The mixer, the arpeggiator and the pattern stay. Nothing is saved; this is not undoable.`], "Init patch"))) return;
  await app.run(`Init PART ${p + 1}`, async () => { await u.initSound(p); app.undo.forget(p); });
  app.refresh();
}
async function loadPatchSlot(p, slot) {
  const u = app.unit; if (!u) return;
  await app.run(`Loading #${slot + 1} into PART ${p + 1}`, async () => {
    if (!u.slots) await u.listSlots();
    await u.loadSlot(p, slot); u.parts[p].name = u.slots?.[slot]?.name ?? null;
  });
  app.refresh();
}
function stepPatch(p, d) {
  const u = app.unit; if (!u) return;
  const n = u.slots?.length ?? 128, k = u.parts[p].slot;
  return loadPatchSlot(p, ((k == null ? (d > 0 ? 0 : n - 1) : k + d) % n + n) % n);
}
function typePatch(p) {
  const c = app.cols[p], u = app.unit; if (!c || !u || c.numEditing) return;
  const inp = h("input", { type: "text", class: "valin pnin", inputmode: "numeric", "aria-label": "Patch number 1 to 128", value: String((u.parts[p].slot ?? 0) + 1) });
  c.numEditing = true; c.num.replaceChildren(inp); inp.focus(); inp.select();
  let done = false;
  const end = (commit) => {
    if (done) return; done = true; c.numEditing = false;
    const n = parseInt(inp.value, 10), max = u.slots?.length ?? 128;
    inp.remove(); app.refresh();
    if (commit && n >= 1 && n <= max && n - 1 !== u.parts[p].slot) loadPatchSlot(p, n - 1);
  };
  inp.addEventListener("keydown", (e) => { if (e.key === "Enter") { e.preventDefault(); end(true); } else if (e.key === "Escape") { e.preventDefault(); end(false); } e.stopPropagation(); });
  inp.addEventListener("blur", () => end(true));
}
function patchLabel(p) {
  const part = app.unit.parts[p], k = part.slot;
  if (k != null) return `#${k + 1} ${soundName(p)}`;
  return part.fromUnit && !part.name ? "#--  ON THE UNIT" : soundName(p);
}
function soundName(p) {
  const part = app.unit.parts[p];
  if (part.name) return part.name;
  if (part.fromUnit) return "ON THE UNIT";
  const s = L.ENG[part.eng]?.sounds[part.preset];
  return s ? s[0] : (L.ENG[part.eng]?.name === "-" ? "" : "INIT");
}
async function changeEngine(p, eng, selectEl) {
  const u = app.unit, was = u.parts[p].eng;
  if (eng === was) return;
  const nm = soundName(p), slot = u.parts[p].slot;
  try {
    await u.setEngine(p, eng);
    if (!u.parts[p].name) u.parts[p].name = nm;
    if (u.parts[p].slot == null) u.parts[p].slot = slot;
    app.undo.group(`PART ${p + 1} engine ${engineLabel(was)} -> ${engineLabel(eng)}`, [{ where: p, id: "eng", oldV: was, newV: eng }]);
    app.refresh();
  } catch (e) { app.fail(e); selectEl.value = u.parts[p].eng; }
}

const LOCKS_TAB = { key: "locks", label: "P-LOCKS", pages: [] };
const tabsOf = (i) => (i === 2 ? GLOBAL_TABS : app.unit?.hasLocks ? [...partTabs(app.unit?.parts[i]?.eng), LOCKS_TAB] : partTabs(app.unit?.parts[i]?.eng));
const tabKey = (i) => (i === 2 ? app.gtab : app.tabs[i]);
function renderStrip(i) {
  const c = app.cols[i]; if (!c) return;
  c.stripSig = i < 2 ? tabsOf(i).map((t) => t.key).join() : "";
  clear(c.strip).append(...tabsOf(i).map((t) => h("button", { role: "tab", class: "tab", "aria-selected": String(t.key === tabKey(i)), tabindex: t.key === tabKey(i) ? 0 : -1, dataset: { key: t.key }, text: TAB[t.key] ?? t.label,
    title: t.key === "roll" && i < 2 ? rollTabTip(i) : "", onclick: () => (i === 2 ? setGlobalTab(t.key) : setPartTab(i, t.key)) })));
  if (i === 2) c.strip.append(h("span", { class: "grow" }), c.dry);
}
function rollTabTip(p) {
  const u = app.unit, q = u?.parts[p]?.p; if (!q) return "";
  const off = (mid) => { const m = u.menu?.find((x) => x.id === mid); return !!m && m.names?.[m.value - m.min] === "OFF"; };
  const t = [];
  if (off(29)) t.push("SEQ is OFF in SETTINGS > MODULES: the unit plays none of these steps (editing still works).");
  if (q[ID.P_AMODE] === 15) t.push(off(28) ? "ARP MODE is SEQ but ARP is OFF in SETTINGS > MODULES: the pattern plays nothing now." : "ARP MODE is SEQ: the steps are offsets for the keys you hold (C4 = no offset), timed by the arp's RATE and GATE.");
  return t.join("\n");
}
document.addEventListener("keydown", (ev) => {
  const strip = ev.target.closest?.(".tabs"); if (!strip) return;
  const tabs = [...strip.querySelectorAll("[role=tab]")], i = tabs.indexOf(document.activeElement);
  if (i < 0) return;
  const j = ev.key === "ArrowRight" ? (i + 1) % tabs.length : ev.key === "ArrowLeft" ? (i + tabs.length - 1) % tabs.length : ev.key === "Home" ? 0 : ev.key === "End" ? tabs.length - 1 : -1;
  if (j >= 0) { ev.preventDefault(); tabs[j].click(); strip.querySelectorAll("[role=tab]")[j].focus(); }
});
export function setPartTab(p, key) {
  if (!app.cols[p]) return;
  app.tabs[p] = key; app.target = p; renderStrip(p); fill(p);
  refreshAll();
}
export function setGlobalTab(key, showView = false) {
  app.gtab = key; renderStrip(2); fill(2);
  if (showView) setView("global");
  refreshAll();
}
app.setPartTab = setPartTab; app.setGlobalTab = setGlobalTab;

function signature(p) { const q = app.unit.parts[p]; if (app.tabs[p] === "roll") return "roll"; return `${q.eng}|${app.tabs[p] === "fx" ? Math.min(q.p[ID.P_DKSRC], 3) : ""}`; }
function fill(i) {
  const c = app.cols[i]; if (!c) return;
  if (i < 2 && !tabsOf(i).some((t) => t.key === app.tabs[i])) { app.tabs[i] = "engine"; renderStrip(i); }
  app.cells = app.cells.filter((x) => x.partBody !== i);
  for (const f of [...app.refreshers]) if (f.col === i) app.refreshers.delete(f);
  if (i < 2 && app.fm6[i]) { app.fm6[i].destroy(); app.fm6[i] = null; }
  const before = app.cells.length, prev = building;
  building = i;
  if (i === 2) { const wrap = h("div", { class: "gbody" }); buildGlobalTab(wrap); c.body.replaceChildren(wrap); }
  else {
    if (app.tabs[i] !== "roll" && app.rollViews[i]) { app.rollViews[i].destroy(); app.refreshers.delete(app.rollViews[i].refresh); app.rollViews[i] = null; }
    c.body.replaceChildren(buildPartTab(i, app.tabs[i])); app.sig[i] = signature(i);
    if (app.tabs[i] === "roll") app.rollViews[i]?.attach();
  }
  building = prev;
  app.cells.slice(before).forEach((x) => { x.partBody = i; });
  c.body.scrollTop = 0;
  c.body.dataset.tab = tabKey(i);
  const t = tabsOf(i).find((x) => x.key === tabKey(i)); document.title = `DUELL editor: ${i === 2 ? "GLOBAL " : "PART " + (i + 1) + " "}${TAB[t?.key] ?? t?.label ?? ""}`;
}

function renderMain() {
  closeOverlay(true); dropRollViews(); app.stores = [];
  const main = clear($("main"));
  app.cells = []; app.cols = []; app.refreshers.clear(); app.sig = [];
  main.classList.toggle("empty", !app.unit);
  if (!app.unit) { applyTheme(null); return; }
  const c0 = buildColumn(0), c1 = buildColumn(1), cg = buildGlobalColumn();
  main.dataset.view = app.view;
  main.append(c0, c1, cg);
  for (let i = 0; i < 3; i++) { renderStrip(i); fill(i); }
  applyTheme(app.pal);
  refreshAll();
}
function setView(v) { app.view = v; $("main").dataset.view = v; $("vparts").setAttribute("aria-pressed", v === "parts"); $("vglobal").setAttribute("aria-pressed", v === "global"); fitSoon(); }
app.setView = setView;
function refreshAll() {
  const u = app.unit; if (!u) return;
  for (let p = 0; p < 2 && app.cols[p]; p++) {
    const c = app.cols[p];
    if (c.stripSig !== tabsOf(p).map((t) => t.key).join()) renderStrip(p);
    if (app.sig[p] !== signature(p)) fill(p);
    c.engSel.value = u.parts[p].eng;
    if (![...c.engSel.options].some((o) => +o.value === u.parts[p].eng)) { c.engSel.append(h("option", { value: u.parts[p].eng, text: "(retired engine)" })); c.engSel.value = u.parts[p].eng; }
    c.engSel.title = L.ENG[u.parts[p].eng]?.name === "-" ? "This part plays a retired engine: it is silent and keeps its values. Pick an engine." : "";
    c.sel.classList.toggle("on", u.selected === p);
    { const k = u.parts[p].slot; if (!c.numEditing) c.num.textContent = k != null ? `#${k + 1}` : "#--"; c.snd.textContent = soundName(p); c.num.classList.toggle("none", k == null); }
    c.snd.title = u.parts[p].fromUnit && u.parts[p].slot == null ? "Recalled on the unit: the unit does not tell the editor which slot it plays." : "";
    {
      const k = u.parts[p].slot, s = k != null ? u.slots?.[k] : null;
      c.cat.textContent = s && s.cat != null ? `CATEGORY ${CATEGORY_NAMES[s.cat] ?? "-"}` : "";
      c.cat.title = s ? `The category of slot #${k + 1} (set when saving, on the PATCHES tab).` : "";
    }
    const rt = c.strip.querySelector('[data-key="roll"]'); if (rt) rt.title = rollTabTip(p);
  }
  if (activePart() !== app._act) { app._act = activePart(); applyTheme(app.pal); }
  for (const c of app.cells) c.refresh();
  for (const f of app.refreshers) f();
  const w = u.writable;
  $("main").classList.toggle("readonly", !w);
  if (!w) say(u.compat, "warn");
  fitSoon();
}
let raf = 0;
app.refresh = () => { if (!raf) raf = requestAnimationFrame(() => { raf = 0; refreshAll(); }); };

const MIN_W = 1260, MIN_H = 600;
function fitPage() {
  const W = document.documentElement.clientWidth || innerWidth, H = innerHeight, z = Math.min(1, W / MIN_W, H / MIN_H), b = document.body.style;
  if (z < 1) { b.zoom = String(z); b.width = `${W / z}px`; b.height = `${H / z}px`; } else { b.zoom = ""; b.width = ""; b.height = ""; }
  app.zoom = z;
  const logo = Math.max(56, Math.min(84, 84 * H / 940));
  document.documentElement.style.setProperty("--logo", `${logo / z}px`);
  app.logoPx = logo;
}
function fitColumns() {
  const off = document.documentElement.classList.contains("nofit");
  for (const c of app.cols) {
    const t = c?.body.firstElementChild; if (!t || !t.classList.contains("tabbody") || t.classList.contains("rolltab")) continue;
    t.style.zoom = ""; t.classList.remove("snug");
    if (off) continue;
    const pad = 2 * parseFloat(getComputedStyle(c.body).paddingTop || 0), room = c.body.clientHeight - 2; let need = t.scrollHeight + pad;
    if (room > 0 && need * 0.85 > room) { t.classList.add("snug"); need = t.scrollHeight + pad; }
    if (need > room + 1 && room > 0) t.style.zoom = String(Math.max(0.85, room / need));
  }
}
let fitRaf = 0;
app.fitNow = () => { fitColumns(); };
function fitSoon() { if (!fitRaf) fitRaf = requestAnimationFrame(() => { fitRaf = 0; fitColumns(); }); }
addEventListener("resize", () => { fitPage(); fitSoon(); });
fitPage();

const activePart = () => app.active ?? app.unit?.selected ?? 0;
function setActive(p) { if (app.active === p) return; app.active = p; applyTheme(app.pal); app.refresh(); }
app.setActive = setActive;
const VOICES_LEFT = [8, 6];
const voiceCell = (p) => ["", "M", "L", "M"][(app.unit?.parts[p]?.p[ID.P_VOICE] | 0) & 3] || String(VOICES_LEFT[p]);
function renderMarkers() {
  const m = $("markers"), b = $("batt"), u = app.unit; if (!m) return;
  if (!u) { m.replaceChildren(); b.hidden = true; $("octbtn").hidden = true; return; }
  const act = activePart();
  m.replaceChildren(...[0, 1].map((p) => h("button", { type: "button", class: "pm" + (p === act ? " act" : ""), dataset: { part: p }, title: `PART ${p + 1}: ${p === act ? "the active part" : "click to make it the active part"}${DEMO ? ". The dim cell: the voices still free in POLY (a demo value), M in MONO, L in LEGATO." : ""}`,
    "aria-pressed": String(p === act), onclick: () => setActive(p) }, h("b", { class: "pn", text: String(p + 1) }), h("i", { class: "pv", text: DEMO ? voiceCell(p) : "" }))));
  b.hidden = !DEMO; $("octbtn").hidden = !DEMO;
}
function setOctave(v) { app.octave = Math.max(-4, Math.min(4, v)); drawOctave(); }
function drawOctave() {
  const o = app.octave ?? 0, t = o > 0 ? `+${o}` : String(o);
  $("octval").textContent = t;
  const v = $("octview"); if (!v) return;
  v.querySelector(".octnum").textContent = t;
  v.querySelectorAll(".octdots i").forEach((d, k) => d.classList.toggle("on", k - 4 === o));
}
function toggleOctave(on) {
  let v = $("octview");
  if (on === false || (on == null && v)) { v?.remove(); $("octbtn").classList.remove("on"); return; }
  if (v) return;
  v = h("div", { id: "octview", class: "octview", role: "dialog", "aria-label": "OCTAVE" },
    h("div", { class: "octtitle", text: "OCTAVE" }),
    h("div", { class: "octmid" }, h("button", { type: "button", class: "octstep", text: "OCT -", onclick: () => setOctave((app.octave ?? 0) - 1), title: "Octave down (OCT -)" }), h("div", { class: "octnum" }),
      h("button", { type: "button", class: "octstep", text: "OCT +", onclick: () => setOctave((app.octave ?? 0) + 1), title: "Octave up (OCT +)" })),
    h("div", { class: "octdots" }, ...[0, 1, 2, 3, 4, 5, 6, 7, 8].map(() => h("i"))),
    h("button", { type: "button", class: "ghost small octclose", text: "Close", onclick: () => toggleOctave(false) }));
  $("main").append(v); $("octbtn").classList.add("on"); drawOctave();
}
app.toggleOctave = toggleOctave; app.setOctave = setOctave;
function leaveDemo() {
  const u = new URL(location.href);
  if (DEMO) { u.searchParams.delete("demo"); u.searchParams.delete("mock"); u.hash = window.__DUELL_DEMO_FILE ? "#nodemo" : ""; }
  else { u.searchParams.set("demo", "1"); u.hash = ""; }
  const same = u.pathname === location.pathname && u.search === location.search;
  location.href = u.toString(); if (same) location.reload();
}

function applyTheme(i) {
  const root = document.documentElement.style;
  const known = ["--bg", "--fg", "--dim", "--line", "--panel", "--acc", "--accfg", "--page", "--warn", "--ok"];
  const set = (el, vars) => { for (const k of known) el.setProperty(k, vars[k]); };
  const act = activePart(), cols = DEMO ? ["#de38ff", "#ff1c8b"] : null, tv = (part) => look11Vars(i, part, act, cols);
  const unset = (el) => { for (const k of known) el.removeProperty(k); };
  if (i == null) { unset(root); root.removeProperty("color-scheme"); document.documentElement.dataset.scheme = matchMedia("(prefers-color-scheme: dark)").matches ? "dark" : "light"; $("unit").title = ""; return; }
  set(root, tv(2)); root.setProperty("color-scheme", isDark(i) ? "dark" : "light"); document.documentElement.dataset.scheme = isDark(i) ? "dark" : "light";
  for (let k = 0; k < 3; k++) if (app.cols[k]) set(app.cols[k].col.style, tv(k));
  const pc = cols ?? [L.PALETTES.LIST[i]?.r?.[0], L.PALETTES.LIST[i]?.r?.[2]];
  root.setProperty("--p1", pc[0] ?? "#de38ff"); root.setProperty("--p2", pc[1] ?? "#ff1c8b");
  renderMarkers();
  $("unit").title = `The unit's colour: ${paletteName(i)}`;
}
function setPalette(i) {
  if (!Number.isInteger(i) || i === app.pal) return;
  app.pal = i; applyTheme(i);
}
let themeTimer = 0;
let pointerHeld = false;
document.addEventListener("pointerdown", () => { pointerHeld = true; }, true);
for (const ev of ["pointerup", "pointercancel", "blur"]) addEventListener(ev, () => { pointerHeld = false; }, true);
async function pollTheme() {
  const u = app.unit; if (!u || u.info.menuCount == null || document.hidden) return;
  try { const m = parseMenu(await u.req(CMD.MENU_DESC, [0], 1500)); if (m && m.id === 0) setPalette(m.value); } catch {   }
}
function startTheme(u) {
  stopTheme(); app.pal = null;
  if (u.info.menuCount == null) { setPalette(L.PALETTES.DEFAULT); return; }
  pollTheme().then(() => { if (app.pal == null) setPalette(L.PALETTES.DEFAULT); });
  themeTimer = setInterval(pollTheme, 2000);
}
function stopTheme() { clearInterval(themeTimer); themeTimer = 0; app.pal = null; }
matchMedia("(prefers-color-scheme: dark)").addEventListener?.("change", () => { if (app.pal == null) applyTheme(null); });

function wire(u) {
  u.isBusy = () => pointerHeld;
  u.on("menu", (items) => { const c = items?.find((m) => m.id === 0); if (c) setPalette(c.value); app.refresh(); })
    .on("bypass", () => app.refresh()).on("morph", () => app.refresh()).on("param", () => app.refresh()).on("global", () => app.refresh()).on("reload", () => { app.refresh(); }).on("selected", () => app.refresh())
    .on("error", (e) => app.fail(e)).on("patches", () => { app.refresh(); app.patchesChanged?.(); }).on("step", (d) => { app.stores[d.part]?.external(d.index); app.stepChanged?.(d); });
  u.on("reload", (d) => { for (const st of app.stores) if (st && (d.part < 0 || d.part === st.part)) st.invalidate(); });
}

async function unitModel(input, output) {
  try {
    const { Updater } = await import("../fm1ota.js");
    const one = { inputs: new Map([[input.id, input]]), outputs: new Map([[output.id, output]]) };
    const dev = await new Updater(one).find((id) => !/^ota-/i.test(id.model));
    if (!dev) return null;
    dev.link.close();
    return dev.id.model;
  } catch { return null; }
}
function setCheat(model) {
  const smk = /^(SMK-37|MKE-P37)/.test(model || "");
  $("cheatlink").href = smk ? "../cheatsheet/smk37/" : "../cheatsheet/";
  $("cheatlink").textContent = smk ? "SMK-37 Cheat Sheet" : "FM-1 Cheat Sheet";
}
function setStatus(text, cls = "") { const e = $("unit"); e.textContent = text; e.className = "unit " + cls; }
let connecting = false, auto = false;
async function connect() {
  if (connecting || app.unit) return;
  connecting = true; auto = true;
  $("connect").disabled = true; setStatus("Looking for the unit ..");
  try {
    let link;
    if (MOCK) {
      const { MockUnit, MockLink } = await import("./mockunit.js");
      app.mock = new MockUnit({ pat32: MOCK === "pat32", caps: MOCK === "old" ? 3 : 31, playing: MOCK === "playing", patchRaw: MOCK !== "old", version: MOCK === "old" ? "FELUCCA DUELL 0.2.13 bet" : `FELUCCA ${L.version}` });
      link = new MockLink(app.mock, 2);
      if (DEMO) seedDemo(app.mock);
    } else {
      let midi;
      try { midi = await navigator.requestMIDIAccess({ sysex: true }); } catch { setStatus("MIDI access with SysEx was refused. Allow it and press Connect again.", "warn"); return; }
      const named = (p) => /felucca|duell|lrry/i.test(p.name || "") && p.state !== "disconnected";
      const input = [...midi.inputs.values()].find(named), output = [...midi.outputs.values()].find(named);
      if (app.midi !== midi) {
        app.midi = midi;
        midi.onstatechange = (e) => { if (e.port.state === "disconnected" && app.ports?.includes(e.port) && app.unit) lost("The unit was disconnected."); };
        watchUnit(midi, { wanted: () => auto && !app.unit && !connecting, go: connect });
      }
      if (!input || !output) { setStatus("No FM-1 or SMK-37 found. Connect it by USB, close other programs that use it (the installer, another editor) and press Connect again.", "warn"); return; }
      setCheat(await unitModel(input, output));
      link = new Link(input, output);
      app.ports = [input, output];
    }
    const u = new Unit(link); wire(u);
    await u.connect();
    if (DEMO) {
      await u.listSlots();
      for (const [p, slot] of [[0, 4], [1, 62]]) { await u.loadSlot(p, slot); u.parts[p].name = u.slots?.[slot]?.name ?? null; }
      seedDemo(app.mock); app.mock.selected = 0;
      await u.readPart(0); await u.readPart(1); await u.select(0);
      app.octave = 0; app.active = 0;
    }
    app.unit = u;
    setStatus(DEMO ? "DEMO: a simulated DUELL, no unit connected" : `Connected: ${u.info.version.replace(/^FELUCCA /, "")}${MOCK ? " (simulated)" : ""}`, "good");
    $("connect").hidden = true; $("disconnect").hidden = DEMO;
    startTheme(u);
    renderMain();
    if (u.info.menuCount != null && !u.menu) u.readMenu().then(() => app.refresh()).catch(() => {});
    if (u.compat) say(u.compat, "warn");
    else say("");
  } catch (e) {
    setStatus(`The unit did not answer (${e.message}). Check the USB cable and that no other page uses the unit.`, "warn");
    app.unit?.disconnect?.(); app.unit = null; $("connect").hidden = false; $("disconnect").hidden = true;
  } finally { connecting = false; $("connect").disabled = false; }
}
function lost(why) {
  stopTheme(); app.unit?.disconnect?.(); app.unit = null; setStatus(why, "warn"); $("connect").hidden = false; $("disconnect").hidden = true; renderMain();
}
guardPage(say);
$("connect").addEventListener("click", connect);
$("disconnect").addEventListener("click", () => { auto = false; lost("Disconnected."); });
$("demosw").setAttribute("aria-pressed", String(DEMO)); $("demosw").addEventListener("click", leaveDemo);
$("demoleave").addEventListener("click", leaveDemo); $("demobar").hidden = !DEMO; document.body.classList.toggle("demo", DEMO);
$("octbtn").addEventListener("click", () => toggleOctave());
document.addEventListener("keydown", (ev) => { if (ev.key === "Escape" && $("octview")) toggleOctave(false); });
$("vparts").addEventListener("click", () => setView("parts")); $("vglobal").addEventListener("click", () => setView("global"));
if (MOCK) {
  $("mockbar").hidden = false;
  $("mockturn").addEventListener("click", () => {
    const m = app.mock; if (!m) return;
    const part = m.selected, id = 45 + 0, d = L.TP[id], v = Math.max(d.min, Math.min(d.max, m.parts[part].p[id] > 40 ? 20 : 70));
    m.deviceTurn(part, id, v);
    say(`Simulated knob turn on the unit: PART ${part + 1} CUT = ${v}.`);
  });
  $("mockselect").addEventListener("click", () => { const m = app.mock; if (m) m.deviceSelect(1 - m.selected); });
  $("mockcolor").addEventListener("click", () => { const m = app.mock; if (!m) return; const n = L.PALETTES.LIST.length, i = ((app.pal ?? 0) + 1) % n; m.devicePalette(i); say(`Simulated SETTINGS > SYSTEM > COLOR on the unit: ${paletteName(i)} (the page follows within 2 s).`); });
} else if (!navigator.requestMIDIAccess) { setStatus("This browser cannot talk to the unit. Open this page in Chrome or Edge on a computer.", "warn"); $("connect").disabled = true; }
if (!MOCK && navigator.requestMIDIAccess) sysexGranted().then((ok) => { if (ok) connect(); else setStatus(HINT); });
if ($("backuplink")) $("backuplink").href = "./backup.html" + location.search;
setView("parts"); renderMain();
if (MOCK) connect();
export { app, edit };
