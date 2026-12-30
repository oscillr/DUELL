// SPDX-License-Identifier: GPL-3.0-only
import { CMD, v14, rv14, cstr, parseInfo, parseTrackQuery, parseTrackDump, parseDump, parseNames, parseUpList, parseMenu, parseLearn, parseStep, stepBytes, xReadArgs, xWriteArgs, parseXReply, parseMotion, motionSetArgs, motionDeleteArgs, MOTION_ERR } from "./proto.js";
import { lo7, hi7, join7 } from "./modbypass.js";
import { L, ID, P_E0, NX, X, descOf, xdescOf, xDefaults, clampTo } from "./layout.js";
import { BACKUP_CMD, bkU32, bkR32, bkPack, bkUnpack, bkCrc } from "../fm1backup.js";

export const UP_SLOTS = 128;
export class UnitError extends Error { constructor(msg, rc) { super(msg); this.rc = rc; } }
const slewOf = (d) => (d && !d.names && (d.fmt === 23 || d.fmt === 5) ? Math.max(2, Math.round((d.max - d.min) / 24)) : 0);

export class Unit {
  static POLL_REST = 4;
  static POLL_G = 4;
  static MIN_GAP = 20;
  constructor(link) {
    this.link = link; this.info = null; this.compat = null; this.parts = []; this.g = []; this.selected = 0; this.ntrk = 2;
    this.listeners = new Map(); this.sending = new Map(); this.latest = new Map(); this.menu = null; this.slots = null; this.names = new Map();
    link.onpush = (cmd, a) => this.push(cmd, a);
  }
  on(type, fn) { (this.listeners.get(type) || this.listeners.set(type, []).get(type)).push(fn); return this; }
  off(type, fn) { const l = this.listeners.get(type); if (l) { const i = l.indexOf(fn); if (i >= 0) l.splice(i, 1); } return this; }
  emit(type, d) { for (const fn of this.listeners.get(type) || []) fn(d); }
  req(cmd, args = [], timeout) { return this.link.request([cmd, args], { timeout }); }
  get writable() { return !!this.info && this.compat === null; }

  async connect() {
    this.info = parseInfo(await this.req(CMD.INFO, [], 2500));
    const i = this.info;
    if (i.pcount !== L.P_COUNT || i.gcount !== L.G_COUNT || i.pe0 !== L.P_E0 || i.nEng !== L.NENGINES) {
      this.compat = `This unit reports ${i.pcount} parameters (engine parameters from ${i.pe0}); this editor knows ${L.P_COUNT} (from ${L.P_E0}). Nothing is written.`;
    } else if (i.engines.some((n, k) => n !== L.ENG[k].name)) {
      this.compat = i.engines.includes("TRIO") ? "This unit has an older DUELL (ANALOG and TRIO are two engines there): update it to use this editor. Nothing is written."
        : "This unit's engine list differs from the one this editor was built for. Nothing is written.";
    } else this.compat = null;
    this.ntrk = Math.min(i.ntrk || 2, 4);
    await this.req(CMD.WATCH, [7]);
    this.link.keepAlive?.(1000);
    await this.readAll();
    this.startPoll();
    this.emit("connected", this);
  }
  async readAll() {
    const t = parseTrackQuery(await this.req(CMD.TRACK), this.ntrk);
    this.selected = Math.min(t.selected, 1);
    this.parts = [];
    for (let k = 0; k < 2; k++) {
      const d = parseTrackDump(await this.req(CMD.TRACK_DUMP, [k]), L.P_COUNT);
      this.parts.push({ eng: d.eng, preset: d.preset, p: d.p, x: await this.readX(k), modeUni: this.modeUni, name: null });
    }
    this.g = parseDump(await this.req(CMD.DUMP), L.P_COUNT, L.G_COUNT).g;
    await this.readBypass(); await this.readMorph();
    this.emit("reload", { part: -1 });
  }
  async readPart(k) {
    const d = parseTrackDump(await this.req(CMD.TRACK_DUMP, [k]), L.P_COUNT);
    this.parts[k] = { eng: d.eng, preset: d.preset, p: d.p, x: await this.readX(k), modeUni: this.modeUni, name: this.parts[k]?.name ?? null, slot: this.parts[k]?.slot ?? null };
    await this.readBypass();
    this.emit("reload", { part: k });
  }
  async readX(part) {
    const x = xDefaults();
    if (this.info?.nx == null) return x;
    for (let k = 0; k < Math.min(NX, this.info.nx); k++) x[k] = parseXReply(await this.req(CMD.TRACK_PARAM, xReadArgs(part, k))).v;
    return x;
  }
  get hasX() { return this.info?.nx != null; }
  get modeUni() { return !(this.info?.nx > X.X_UNI); }
  async readStored(part) { return parseTrackDump(await this.req(CMD.TRACK_DUMP, [part, 1]), L.P_COUNT).p; }
  async writeStored(part, id, v) { this.guard(); await this.req(CMD.TRACK_PARAM, [part, id, ...v14(v), 4]); }
  get hasBypass() { return !!this.info?.bypass; }
  async readBypass() {
    if (!this.hasBypass) { this.byp = [0, 0]; this.bypG = 0; return; }
    const a = await this.req(CMD.BYPASS, [0]);
    this.byp = [join7(a[1], a[2]), join7(a[3], a[4])]; this.bypG = a[5] & 127;
  }
  async writeBypass(part, mask) {
    this.guard();
    if (!this.hasBypass) throw new UnitError("This unit's firmware has no bypass yet.");
    const a = await this.req(CMD.BYPASS, [1, part, lo7(mask), hi7(mask)]);
    (this.byp ||= [0, 0])[part] = join7(a[2], a[3]);
    this.emit("bypass", { part });
  }
  async writeBypassGlobal(mask) {
    this.guard();
    if (!this.hasBypass) throw new UnitError("This unit's firmware has no bypass yet.");
    const a = await this.req(CMD.BYPASS, [2, mask & 127]);
    this.bypG = a[1] & 127;
    this.emit("bypass", { part: -1 });
  }
  bypassMask(part) { return this.byp?.[part] ?? 0; }
  async readGlobals() { this.g = parseDump(await this.req(CMD.DUMP), L.P_COUNT, L.G_COUNT).g; this.emit("globals", {}); }
  disconnect() { clearInterval(this.pollTimer); this.link.close(); }

  get hasMorph() { return !!this.info?.morphFader; }
  async readMorph() {
    if (!this.hasMorph) { this.faders = null; return; }
    const f = [0, 0];
    for (let k = 0; k < 2; k++) f[k] = (await this.req(CMD.MORPH, [k]))[1] ?? 0;
    this.faders = f; this.emit("morph", {});
  }
  async writeMorph(part, f) {
    this.guard();
    if (!this.hasMorph) throw new UnitError("This unit's firmware cannot move the MORPH fader from the editor yet.");
    this.faders ??= [0, 0]; this.faderWant ??= [null, null]; this.faderBusy ??= [null, null];
    this.faders[part] = this.faderWant[part] = Math.max(0, Math.min(127, Math.round(f))); this.emit("morph", {});
    if (this.faderBusy[part]) return this.faderBusy[part];
    this.faderBusy[part] = (async () => {
      try { let sent; do { sent = this.faderWant[part]; const a = await this.req(CMD.MORPH, [part, sent]); if (this.faderWant[part] === sent) this.faders[part] = a[1]; } while (this.faderWant[part] !== sent); }
      finally { this.faderBusy[part] = null; this.emit("morph", {}); }
    })();
    return this.faderBusy[part];
  }
  get hasRoll() { return !!this.info?.morphRoll; }
  async morphRoll(part, op) {
    this.guard();
    if (!this.hasRoll) throw new UnitError("This unit's firmware cannot ROLL from the editor yet.");
    const a = await this.req(CMD.MORPH_ROLL, [part, op]);
    await this.readBoth(true);
    return !!a[2];
  }
  push(cmd, a) {
    if (cmd === CMD.CHANGED) {
      const v = rv14(a, 2);
      if (a[0] === 1) { this.g[a[1]] = v; this.emit("global", { id: a[1], v }); }
      else if (a[0] === 2) { if (this.parts[this.selected]) this.setX(this.selected, a[1], v, false); }
      else if (this.parts[this.selected]) this.set(this.selected, a[1], v, false);
    } else if (cmd === CMD.TRACK_CHANGED) {
      if (a[0] < 2) { if (a[4] === 2) this.setX(a[0], a[1], rv14(a, 2), false); else this.set(a[0], a[1], rv14(a, 2), false); }
    } else if (cmd === CMD.MORPH_CHANGED) {
      if (this.faders && a[0] < 2 && !this.faderBusy?.[a[0]]) { this.faders[a[0]] = a[1]; this.emit("morph", {}); }
    } else if (cmd === CMD.STEP_CHANGED) {
      this.emit("step", { index: a[0], part: a[1] ?? this.selected });
    } else if (cmd === CMD.RELOAD) {
      const t = a[2] ?? this.selected;
      if (t < 2) { const was = this.selected; this.selected = t; this.emit("selected", { part: t, was }); this.readBoth(true).catch((e) => this.emit("error", e)); }
    }
  }
  async readBoth(byUnit = false) {
    if (this.reading) { this.readAgain = true; return this.reading; }
    this.reading = (async () => {
      do {
        this.readAgain = false;
        for (let k = 0; k < 2; k++) {
          const before = this.parts[k];
          const d = parseTrackDump(await this.req(CMD.TRACK_DUMP, [k]), L.P_COUNT);
          const x = await this.readX(k);
          const changed = !before || before.eng !== d.eng || before.preset !== d.preset || d.p.some((v, i) => i !== ID.P_LEVEL && i !== ID.P_PAN && i !== ID.P_MUTE && v !== before.p[i]) || x.some((v, i) => v !== before.x?.[i]);
          const reloaded = byUnit && changed && before && (before.eng !== d.eng || before.preset !== d.preset || d.p.filter((v, i) => v !== before.p[i]).length + x.filter((v, i) => v !== before.x?.[i]).length > 6);
          this.parts[k] = { eng: d.eng, preset: d.preset, p: d.p, x, name: reloaded ? null : before?.name ?? null, slot: reloaded ? null : before?.slot ?? null, fromUnit: reloaded || (!changed && !!before?.fromUnit) };
          if (changed) this.emit("reload", { part: k });
        }
        this.g = parseDump(await this.req(CMD.DUMP), L.P_COUNT, L.G_COUNT).g; this.emit("globals", {});
        await this.readBypass(); this.emit("bypass", { part: -1 }); await this.readMorph();
      } while (this.readAgain);
    })();
    try { await this.reading; } finally { this.reading = null; }
  }
  startPoll(ms = 2500) {
    clearInterval(this.pollTimer);
    this.pollTimer = setInterval(async () => {
      if (this.polling || this.reading || [...this.sending.values()].some(Boolean) || (typeof document !== "undefined" && document.hidden)) return;
      this.polling = true;
      try {
        const t = parseTrackQuery(await this.req(CMD.TRACK, [], 1500), this.ntrk);
        const sel = Math.min(t.selected, 1), diff = sel !== this.selected || [0, 1].some((k) => t.tracks[k] && this.parts[k] && (t.tracks[k].eng !== this.parts[k].eng || t.tracks[k].preset !== this.parts[k].preset));
        if (diff) { const was = this.selected; this.selected = sel; this.emit("selected", { part: sel, was }); await this.readBoth(true); }
        if (this.menu) await this.pollSettings();
      } catch {   } finally { this.polling = false; }
    }, ms);
    this.pollTimer.unref?.();
  }
  async pollSettings() {
    if (this.isBusy?.()) return;
    const mine = (key) => this.sending.get(key) || this.latest.has(key);
    const hot = this.menu.filter((m) => m.id >= 28 && m.id <= 42), rest = this.menu.filter((m) => !(m.id >= 28 && m.id <= 42));
    const n = Math.min(Unit.POLL_REST, rest.length), turn = [];
    for (let i = 0; i < n; i++) turn.push(rest[((this.pollRest ?? 0) + i) % rest.length]);
    this.pollRest = rest.length ? ((this.pollRest ?? 0) + n) % rest.length : 0;
    let ch = false;
    for (const m of [...hot, ...turn]) {
      if (mine(`m:${m.id}`)) continue;
      const f = parseMenu(await this.req(CMD.MENU_DESC, [m.index], 1500));
      if (f && f.value !== m.value && !mine(`m:${m.id}`) && !this.isBusy?.()) { m.value = f.value; ch = true; }
    }
    if (ch) this.emit("menu", this.menu);
    if (((this.pollG = (this.pollG ?? 0) + 1) % Unit.POLL_G) === 0) {
      const g = parseDump(await this.req(CMD.DUMP, [], 2500), L.P_COUNT, L.G_COUNT).g;
      for (let id = 0; id < g.length; id++) {
        if (g[id] === this.g[id] || mine(`g:${id}`) || this.isBusy?.()) continue;
        this.g[id] = g[id]; this.emit("global", { id, v: g[id], byUs: false });
      }
    }
  }
  set(part, id, v, byUs) {
    const p = this.parts[part]; if (!p) return;
    p.p[id] = v; this.emit("param", { part, id, v, byUs });
  }
  setX(part, k, v, byUs) {
    const p = this.parts[part]; if (!p) return;
    (p.x ||= xDefaults())[k] = v; this.emit("param", { part, id: k, scope: 2, v, byUs });
  }

  writeParam(part, id, v) {
    this.guard();
    const d = descOf(this.parts[part], id); v = clampTo(d, Math.round(v));
    const old = this.parts[part].p[id];
    this.set(part, id, v, true);
    if (!this.sending.get(`p${part}:${id}`)) (this.sentVal ||= new Map()).set(`p${part}:${id}`, old);
    this.queueWrite(`p${part}:${id}`, v, async (val) => {
      const a = await this.req(CMD.TRACK_PARAM, [part, id, ...v14(val)]);
      const got = rv14(a, 2); if (got !== val && !this.latest.has(`p${part}:${id}`)) this.set(part, id, got, true);
      if (id === ID.P_TWTYPE && !this.latest.has(`p${part}:${id}`)) await this.readTwin(part);
    }, { slew: slewOf(d) });
  }
  writeX(part, k, v) {
    this.guard();
    if (!this.hasX) throw new UnitError("This unit's firmware has no extension values (INFO tag 59 is missing).");
    const d = k === X.X_UNI ? L.XTP[k] : xdescOf(this.parts[part], k); v = clampTo(d, Math.round(v));
    this.setX(part, k, v, true);
    this.queueWrite(`x${part}:${k}`, v, async (val) => {
      const r = parseXReply(await this.req(CMD.TRACK_PARAM, xWriteArgs(part, k, val)));
      if (r.v !== val && !this.latest.has(`x${part}:${k}`)) this.setX(part, k, r.v, true);
      if (k === X.X_LINK && !this.latest.has(`x${part}:${k}`)) await this.readTwin(part);
    });
  }
  async readTwin(part) {
    for (const id of [ID.P_CUT2, ID.P_RES2]) { const a = await this.req(CMD.TRACK_PARAM, [part, id]); this.set(part, id, rv14(a, 2), true); }
  }
  writeGlobal(id, v) {
    this.guard();
    v = clampTo(L.GP[id], Math.round(v)); this.g[id] = v; this.emit("global", { id, v, byUs: true });
    this.queueWrite(`g:${id}`, v, async (val) => {
      const a = await this.req(CMD.SET, [1, id, ...v14(val)]);
      const got = rv14(a, 2); if (got !== val) { this.g[id] = got; this.emit("global", { id, v: got, byUs: true }); }
    });
  }
  queueWrite(key, v, send, opt = {}) {
    this.latest.set(key, v);
    if (opt.slew) (this.slew ||= new Map()).set(key, opt.slew);
    if (this.sending.get(key)) return;
    this.sending.set(key, true);
    const sent = (this.sentAt ||= new Map()), last = (this.sentVal ||= new Map());
    (async () => {
      try {
        while (this.latest.has(key)) {
          const gap = Unit.MIN_GAP - (Date.now() - (sent.get(key) ?? 0));
          if (gap > 0) await new Promise((r) => setTimeout(r, gap));
          let val = this.latest.get(key);
          const st = this.slew?.get(key), prev = last.get(key);
          if (st && prev != null && Math.abs(val - prev) > st) val = prev + Math.sign(val - prev) * st;
          else this.latest.delete(key);
          sent.set(key, Date.now()); last.set(key, val);
          await send(val);
        }
      } catch (e) { this.latest.delete(key); this.emit("error", e); }
      finally { this.sending.set(key, false); }
    })();
  }
  async idle() { while ([...this.sending.values()].some(Boolean)) await new Promise((r) => setTimeout(r, 5)); }
  guard() { if (!this.writable) throw new UnitError(this.compat || "Not connected"); }

  async select(part) {
    this.guard();
    if (this.selected === part) return;
    await this.idle();
    const a = await this.req(CMD.TRACK, [part]); this.selected = Math.min(parseTrackQuery(a, this.ntrk).selected, 1);
    this.emit("selected", { part: this.selected });
  }
  async setEngine(part, eng) {
    await this.select(part); await this.idle();
    await this.req(CMD.SET, [1, ID.G_ENGSEL, ...v14(eng)]);
    await this.readPart(part);
  }

  async initSound(part) {
    this.guard(); await this.select(part); await this.idle();
    const eng = L.ENG[this.parts[part].eng]?.name === "-" ? 0 : this.parts[part].eng;
    await this.req(CMD.PRESET, [eng, 0]);
    await this.req(CMD.TRACK_PARAM, [part, ID.P_KTRK, ...v14(L.TP[ID.P_KTRK].def)]);
    await this.req(CMD.TRACK_PARAM, [part, ID.P_E2FLT, ...v14(40)]);
    if (this.hasX && X.X_BGUARD !== undefined) await this.req(CMD.TRACK_PARAM, xWriteArgs(part, X.X_BGUARD, 1));
    await this.readPart(part);
    this.parts[part].name = null;
    this.parts[part].slot = null;
  }
  async readFm6(part) {
    const a = await this.req(CMD.FM6_GET, [0, part], 2000);
    if (a[2]) throw new UnitError("The unit did not give the FM6 voice of this part.", a[2]);
    return a.slice(3, 3 + 128);
  }
  writeFm6(part, packed) {
    this.guard();
    this.queueWrite(`fm6:${part}`, Array.from(packed), async (val) => {
      const a = await this.req(CMD.FM6_PUT, [0, part, ...val.map((x) => x & 127)], 2000);
      if (a[2]) throw new UnitError("The unit refused the FM6 voice.", a[2]);
      const s = await this.req(CMD.TRACK_PARAM, [part, P_E0 + 7]);
      this.set(part, P_E0 + 7, rv14(s, 2), false);
    });
  }

  async defaultNames(eng) {
    if (this.names.has(eng)) return this.names.get(eng);
    const n = parseNames(await this.req(CMD.NAMES, [eng])).names; this.names.set(eng, n); return n;
  }
  async loadDefault(part, eng, idx) {
    await this.select(part); await this.idle();
    await this.req(CMD.PRESET, [eng, idx]);
    await this.readPart(part);
  }
  async listSlots(onProgress) {
    const all = [];
    for (let s = 0; s < UP_SLOTS; s += 16) {
      const r = parseUpList(await this.req(CMD.UP_LIST, [s, 16]));
      all.push(...r.slots); onProgress?.(s + 16, UP_SLOTS);
    }
    this.slots = all.slice(0, UP_SLOTS); this.emit("patches", this.slots); return this.slots;
  }
  async loadSlot(part, slot) {
    await this.select(part); await this.idle();
    const a = await this.req(CMD.UP_LOAD, [slot]);
    if (a[1] !== 0) throw new UnitError("That slot is not valid.", a[1]);
    await this.readPart(part);
    this.parts[part].slot = slot;
  }
  async saveSlot(part, slot, name) {
    await this.select(part); await this.idle();
    const a = await this.req(CMD.UP_STORE, [slot, ...cstr(name)], 6000);
    if (a[1] === 1) throw new UnitError("The unit refused the name or the slot.", 1);
    if (a[1] === 2) throw new UnitError("The unit could not write: it could not stop playback in time, or the flash failed. Stop playback on the unit and try again.", 2);
    if (a[1] !== 0) throw new UnitError(`The unit answered error ${a[1]}.`, a[1]);
    if (this.parts[part]) this.parts[part].slot = slot;
    await this.listSlots();
  }
  async restoreSlot(slot) {
    this.guard();
    const a = await this.req(CMD.UP_ERASE, [slot], 6000);
    if (a[1] !== 0) throw new UnitError("The unit could not restore the slot (playback could not be stopped, or a flash error).", a[1]);
    await this.listSlots();
  }
  async restoreAll(onProgress) {
    this.guard();
    const todo = (this.slots || await this.listSlots()).filter((s) => s.saved).map((s) => s.slot);
    for (const [i, s] of todo.entries()) {
      const a = await this.req(CMD.UP_ERASE, [s], 6000);
      if (a[1] !== 0) { await this.listSlots(); throw new UnitError(`The unit could not restore slot ${s + 1} (playback could not be stopped, or a flash error). The slots before it are restored; run it again.`, a[1]); }
      onProgress?.(i + 1, todo.length);
    }
    await this.listSlots();
    return todo.length;
  }

  async multiUsed() {
    const used = [];
    for (let s = 0; s < 16; s++) { const a = await this.req(CMD.PROJECT, [2, s]); used.push(!!a[2]); }
    this.multis = used; this.emit("multis", used); return used;
  }
  async loadMulti(slot) {
    this.guard(); await this.idle();
    await this.req(CMD.PROJECT, [0, slot], 4000);
    await this.readAll();
  }
  async saveMulti(slot) {
    this.guard(); await this.idle();
    let a;
    try { a = await this.req(CMD.PROJECT, [1, slot], 8000); }
    catch { throw new UnitError("The unit did not confirm the save. It refuses to save while playing; stop playback on the unit and check the multi there."); }
    if (!a[2]) throw new UnitError("The unit did not store the multi.");
    await this.multiUsed();
  }
  async readMultiObjects() {
    const l = await this.req(BACKUP_CMD.LIST, [], 4000);
    if (l[0] !== 1 || l[1] !== 0) throw new UnitError(l[1] === 3 ? "The unit is playing. Stop playback on the unit first." : `The unit refused the list (error ${l[1]}).`, l[1]);
    const n = l[2], sizes = new Map();
    for (let i = 0; i < n; i++) sizes.set(l[3 + i * 11], bkR32(l, 3 + i * 11 + 1));
    const objs = [];
    for (let o = 0; o < 8; o++) {
      const size = sizes.get(13 + o) ?? 0, b = new Uint8Array(size);
      for (let off = 0; off < size; off += 256) {
        const c = Math.min(256, size - off), a = await this.req(BACKUP_CMD.GET, [13 + o, ...bkU32(off), c & 127, c >> 7], 2500);
        if (a[1]) throw new UnitError(`The unit refused to read the multis (error ${a[1]}).`, a[1]);
        b.set(bkUnpack(a.slice(9), c), off);
      }
      objs.push(b);
    }
    this.multiObjs = objs;
    const names = Array(16).fill(null);
    objs.forEach((b, o) => { if (b.length >= 8) for (let h = 0, at = 8; h < 2; at += b[4 + 2 * h] | b[5 + 2 * h] << 8, h++) { const len = b[4 + 2 * h] | b[5 + 2 * h] << 8; if (len) names[2 * o + h] = text(b, at + 8, 12); } });
    this.multiNames = names; this.emit("multinames", names); return names;
  }
  async renameMulti(slot, name) {
    this.guard(); await this.idle();
    if (!/^[ -~]{1,12}$/.test(name)) throw new UnitError("A name is 1 to 12 plain characters.");
    await this.readMultiObjects();
    const o = slot >> 1, b = this.multiObjs[o].slice(), h = slot & 1;
    const len = [b[4] | b[5] << 8, b[6] | b[7] << 8];
    if (b.length < 8 || !len[h]) throw new UnitError("This multi is not stored on the unit (a default or empty slot): save it first, then rename it.");
    const at = 8 + (h ? len[0] : 0) + 8;
    for (let i = 0; i < 12; i++) b[at + i] = i < name.length ? name.charCodeAt(i) : 0;
    const put = async (args) => { const a = await this.req(BACKUP_CMD.PUT, args, 8000); if (a[2]) throw new UnitError(`The unit refused the write (error ${a[2]}).`, a[2]); };
    const id = 13 + o;
    await put([0, id, ...bkU32(b.length), ...bkU32(bkCrc(b))]);
    try {
      for (let off = 0; off < b.length; off += 256) await put([1, id, ...bkU32(off), ...bkPack(b.subarray(off, off + 256))]);
      await put([2, id]);
    } catch (e) { await this.req(BACKUP_CMD.PUT, [3, id]).catch(() => {}); throw e; }
    await this.readMultiObjects();
  }

  async readMenu() {
    const items = [];
    for (let i = 0; i < (this.info.menuCount ?? 0); i++) { const m = parseMenu(await this.req(CMD.MENU_DESC, [i])); if (m) items.push(m); }
    this.menu = items; this.emit("menu", items); return items;
  }
  async setMenu(id, v) {
    this.guard();
    const a = await this.req(CMD.MENU_SET, [id, ...v14(v)], 3000);
    if (a[0] === 1) throw new UnitError("The unit does not know that setting.", 1);
    const m = this.menu?.find((x) => x.id === id); if (m) m.value = rv14(a, 2);
    if (id === 0 && this.menu) this.emit("menu", this.menu);
    return rv14(a, 2);
  }
  async readLearn() { this.learn = this.info.learn ? parseLearn(await this.req(CMD.LEARN_GET)) : null; this.emit("learn", this.learn); return this.learn; }
  async learnClear(cc) {
    this.guard(); const a = await this.req(CMD.LEARN_SET, cc == null ? [2] : [1, cc], 4000);
    if (a[0] !== 0 && a[0] !== 3 && a[0] !== 4) throw new UnitError(`The unit refused (error ${a[0]}).`, a[0]);
    this.learn = parseLearn(a); this.emit("learn", this.learn);
  }
  async learnSet(cc, track, id) {
    this.guard(); const a = await this.req(CMD.LEARN_SET, [0, cc, track, id], 4000);
    if (a[0] === 5) throw new UnitError("The learn map is full (16 entries): clear one first.", 5);
    if (a[0] === 1) throw new UnitError("The unit does not accept that CC (some are never learned: bank select, mod wheel, expression, pedal ...).", 1);
    this.learn = parseLearn(a); this.emit("learn", this.learn);
  }

  async readSteps(part, n) {
    const out = [];
    for (let i = 0; i < n; i++) out.push(parseStep(await this.req(CMD.TRACK_STEP, [part, i]), 1));
    return out;
  }
  async readStep(part, index) { return parseStep(await this.req(CMD.TRACK_STEP, [part, index]), 1); }
  get hasLocks() { return !!this.info && this.info.locks != null; }
  async readLocks(part) {
    const op8 = this.info.motionMax > 64, r = parseMotion(await this.req(CMD.MOTION, [part, op8 ? 8 : 7]), op8, this.info.lockWide);
    return { rows: r.rows, max: r.max, on: r.on };
  }
  async putLock(part, step, tid, v, lock) {
    this.guard();
    if (tid >= 128 && !this.info.lockWide) throw new UnitError("This unit's firmware cannot lock that destination yet.");
    const a = await this.req(CMD.MOTION, motionSetArgs(part, step, tid, v, lock));
    if (a[1]) throw new UnitError(MOTION_ERR[a[1]] ?? "The unit refused this lock.", a[1]);
  }
  async deleteLock(part, step, tid) {
    this.guard();
    const a = await this.req(CMD.MOTION, motionDeleteArgs(part, step, tid));
    if (a[1]) throw new UnitError(MOTION_ERR[a[1]] ?? "The unit refused this lock.", a[1]);
  }
  async writeStep(part, index, s) {
    this.guard();
    const a = await this.req(CMD.TRACK_STEP, [part, index, ...stepBytes(s)]);
    return parseStep(a, 1);
  }
}
const text = (b, from, n) => { let s = ""; for (let i = 0; i < n && b[from + i]; i++) s += String.fromCharCode(b[from + i]); return s; };
