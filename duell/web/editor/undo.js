// SPDX-License-Identifier: GPL-3.0-only
export const MERGE_MS = 700, MAX = 100;

export class UndoStack {
  constructor() { this.list = []; this.subs = new Set(); }
  sub(f) { this.subs.add(f); return () => this.subs.delete(f); }
  emit() { for (const f of this.subs) f(this); }
  record(where, id, oldV, newV, now = Date.now()) {
    if (oldV === newV || oldV == null) return;
    const top = this.list.at(-1);
    if (!this.noMerge && top && top.items.length === 1 && top.items[0].where === where && top.items[0].id === id && now - top.t < MERGE_MS && !top.group) {
      top.items[0].newV = newV; top.t = now;
      if (top.items[0].newV === top.items[0].oldV) this.list.pop();
    } else this.push({ items: [{ where, id, oldV, newV }], t: now, label: null });
    this.emit();
  }
  group(label, items, now = Date.now()) {
    const it = items.filter((x) => x.oldV !== x.newV && x.oldV != null);
    if (!it.length) return;
    this.push({ items: it, t: now, label, group: true }); this.emit();
  }
  push(e) { this.list.push(e); if (this.list.length > MAX) this.list.shift(); }
  last(where = null) { for (let i = this.list.length - 1; i >= 0; i--) if (where == null || this.list[i].items.some((x) => x.where === where)) return i; return -1; }
  canUndo(where = null) { return this.last(where) >= 0; }
  async undo(write, where = null) {
    const i = this.last(where); if (i < 0) return null;
    const [e] = this.list.splice(i, 1);
    for (const x of [...e.items].reverse()) await write(x.where, x.id, x.oldV);
    this.emit();
    return e;
  }
  clear() { this.list = []; this.emit(); }
  forget(where = null) { this.list = this.list.filter((e) => where != null && !e.items.some((x) => x.where === where)); this.emit(); }
}
