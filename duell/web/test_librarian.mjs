// SPDX-License-Identifier: GPL-3.0-only
// The patch librarian (editor/patchrecord.js, patchfile.js, librarian.js, dx7import.js, the wavetable file) against the simulated unit (editor/mockunit.js):
// the stored record built / parsed, PATCH_RAW with the unit's rules, the "duell-patches" file round trips, export / import plans with a safety copy and a verify,
// copy / swap / move, and synthetic DX7 banks (web/test_dx7_synth.mjs, generated in the test) converted to FM6 patches. With DX7_FIXTURE=file it also writes the fixture the firmware
// test tests/dx7_import_test.c reads (host_tests.sh dx7import).
//   node web/test_librarian.mjs      (use the emsdk node: the Homebrew one is broken here)
import { readFileSync, readdirSync, writeFileSync } from "node:fs";
import { synthBank, synthSingle, synthVoice } from "./test_dx7_synth.mjs";
import { L, ID, P_E0 } from "./editor/layout.js";
import { MockUnit, MockLink, defaultPart } from "./editor/mockunit.js";
import { Unit } from "./editor/unit.js";
import { CMD } from "./editor/proto.js";
import { buildRecord, buildEndB, endBSize, parseRecord, describeRecord, packPatch, unpackPatch, storeDefaults, engineIndex, rangeOf, PTF, recordProblem, XB_DEFS, NX, WORST } from "./editor/patchrecord.js";
import { itemFromRecord, itemApprox, buildFile, stringifyFile, parseFile, sniff, toBase64, fromBase64 } from "./editor/patchfile.js";
import * as LIB from "./editor/librarian.js";
import { FM6 } from "./editor/fm6voice.js";
import { parseDx7File, voiceToPatch, cleanVoiceName, guessCategory, neutralValues, SOURCE_LABEL } from "./editor/dx7import.js";
import { WT, ampToByte, tableToFile, parseTableFile, TABLE_FORMAT } from "./editor/wavetable.js";
import { bkCrc } from "./fm1backup.js";

let fails = 0;
const ok = (c, what) => { console.log(`${what.padEnd(118)} ${c ? "ok" : "FAIL"}`); if (!c) fails++; };
const rejects = async (f, re) => { try { await f(); return false; } catch (e) { return re ? re.test(e.message) : true; } };
const FM6E = engineIndex("FM6");
async function connect(opt = {}) { const m = new MockUnit(opt), u = new Unit(new MockLink(m)); await u.connect(); await u.listSlots(); return { m, u }; }
const same = (a, b) => a.length === b.length && a.every((x, i) => x === b[i]);

// ---- the stored record: built, parsed, the same form the unit writes
{
  const v = storeDefaults(0); v[ID.P_TRIM] = 99; v[45] = 60; v[46] = 20;
  const rec = buildRecord({ engine: 0, name: "TEST ONE", cat: 3, values: v });
  const r = parseRecord(rec);
  ok(r.ok && r.name === "TEST ONE" && r.engine === 0 && r.cat === 3 && r.slot === 0 && r.rev === 0 && same(r.values, v) && (rec[4] & PTF.CB), "record: built and parsed back (name, engine, category, every value; slot and revision 0)");
  ok(rec[0] === rec.length && rec.length === 20 + 20 + 3 && rec[19] === 3, "record: sparse, a 20 byte bitmap and three values of 7 bits (21 bits, 3 bytes), the length field is the length");
  ok(same(rec, expectRecord(0, "TEST ONE", 3, [[45, 60], [46, 20], [ID.P_TRIM, 99]])), "record: the bytes are the ones written out here from the format: bitmap by wide id, each value minus its minimum in the bits of its range");
  const many = storeDefaults(0).map((d, i) => (i % 3 === 0 && i > 0 && i < 100 && d + 1 <= rangeOf(0, i).max ? d + 1 : d));
  const rb = buildRecord({ engine: 0, name: "BITMAP", values: many }), pb = parseRecord(rb);
  ok(pb.ok && same(pb.values, many) && rb.length <= WORST, "record: many values off the default come back the same");
  const fm = Array.from({ length: 128 }, (_, i) => (i * 7 + 3) % 128), vv = storeDefaults(FM6E); vv[P_E0 + 7] = 8;
  const rf = buildRecord({ engine: FM6E, name: "FM ONE", values: vv, patch128: fm }), pf = parseRecord(rf);
  ok(pf.ok && (rf[4] & PTF.FM6) && same([...pf.fm6], fm) && pf.values[P_E0 + 7] === 8, "record: an FM6 sound carries its 128 byte patch (packed 8 to 7) and SLOT OWN");
  ok(same([...unpackPatch(packPatch(Uint8Array.from(fm)))], fm) && packPatch(Uint8Array.from(fm)).length === 112, "record: the patch packing (upf_pk_put / upf_pk_get) round trips, 112 bytes");
  const bad = [(b) => b.slice(0, 10), (b) => { const c = b.slice(); c[4] &= ~PTF.CB; return c; }, (b) => { const c = b.slice(); c[5] = 99; return c; }, (b) => { const c = b.slice(); c[7] = 0; return c; },
    (b) => { const c = b.slice(); c[0] = 3; return c; }, (b) => { const c = b.slice(); c[21] = 250; return c; }];
  ok(bad.every((f) => !parseRecord(f(rec)).ok), "record: a short, old-form, unknown-engine, nameless, wrong-length or out-of-range (0.2.19: all 8 flag bits are used) record is refused");
  ok(storeDefault0(), "record: CUT, SLOPE and the two TRIGs and the DUCK CURVE have the store default 0 (upreset.c up_def), the others the editor's");
  ok((rec[4] & PTF.TR) && !parseRecord(rec).pairs.has(0), "record: a record built now has PTF_TR (the loudness is the TRIM) and never stores the mixer level (id 0)");
  { // a record of 0.2.14 .. 0.2.18 (no PTF_TR): its LEVEL (id 0) is read as the trim
    const old = new Uint8Array(41); old[0] = 41; old[4] = PTF.CB; old[5] = 0; old[7] = 79; old[19] = 1; old[20] = 1; old[40] = 99;   // name "O", one value: wide id 0 (the LEVEL of the old form) = 99
    const po = parseRecord(old);
    ok(po.ok && po.values[ID.P_TRIM] === 99 && po.values[ID.P_LEVEL] === 104, "record: a record before PTF_TR reads its LEVEL as the trim (up_rec)");
  }
  const d = describeRecord(r);
  ok(d.engine === "ANALOG" && d.category === "PAD" && Object.keys(d.params).length >= 3 && Object.values(d.params).some((x) => /kHz|Hz/.test(x)), "record: the readable dump names what differs and formats it as the unit does");
}
// ---- the values, the extension slots, End B and the arp block (firmware/src/upreset.c PT_VER 4): the bytes are written out here from the format, not by the code under test
function bitsOf(r) { const n = r.max - r.min + 1; let b = 0; while ((1 << b) < n) b++; return b; }
function expectValues(eng, entries) {                    // entries [[wide id, value]] ascending -> 20 byte bitmap + the values at the bits of their ranges (LSB first), padded to the byte
  const bm = new Uint8Array(20), bits = [];
  for (const [w, v] of entries) { bm[w >> 3] |= 1 << (w & 7); const r = rangeOf(eng, w); for (let i = 0; i < bitsOf(r); i++) bits.push((v - r.min) >> i & 1); }
  const by = new Uint8Array(bits.length + 7 >> 3); bits.forEach((x, i) => { by[i >> 3] |= x << (i & 7); });
  return [...bm, ...by];
}
function expectRecord(eng, name, cat, entries, after = [], flags = PTF.CB | PTF.TR | PTF.DR) {
  const body = [...expectValues(eng, entries), ...after], len = 20 + body.length;
  return Uint8Array.from([len & 255, len >> 8, 0, 0, flags, eng, cat, ...[...name].map((c) => c.charCodeAt(0)), ...Array(12 - name.length).fill(0), entries.length, ...body]);
}
{
  const v = storeDefaults(0); v[ID.P_TRIM] = 99;
  const X0 = XB_DEFS.map((d) => d - 64), base = expectRecord(0, "XB BASE", 2, [[ID.P_TRIM, 99]]);
  ok(XB_DEFS.length === NX && WORST === 577 && !("XB" in PTF) && !("BM" in PTF) && PTF.ALL === 191 && PTF.DR === 16 && PTF.MB === 8 && XB_DEFS[1] === 65 && XB_DEFS[7] === 65 && XB_DEFS[11] === 74 && XB_DEFS[12] === 134 && XB_DEFS.filter((d) => d === 64).length === 12,
     "values: the extension flag (16, ANALOG DRIFT's mark DR since 1.4) and the bitmap flag (64) are gone, 28 slots, TWIN LINK and SUB OCTAVE default to stored 65, CYCLE RISE and FALL to 74 and 134, WORST is the unit's 577");
  ok(same(buildRecord({ engine: 0, name: "XB BASE", cat: 2, values: v }), base) && same(buildRecord({ engine: 0, name: "XB BASE", cat: 2, values: v, ext: X0 }), base), "values: every slot at its default writes no slot: the same record as without ext");
  const pr = parseRecord(base);
  ok(pr.ok && same(pr.xv, X0) && pr.mb === null && pr.values[ID.P_TRIM] === 99, "values: a record without a slot reads the 28 default slots and no End B");
  const e1 = X0.slice(); e1[6] = 10;                      // SUB LEVEL (X6, wide id 134) = 10
  const r1 = buildRecord({ engine: 0, name: "XB BASE", cat: 2, values: v, ext: e1 }), p1 = parseRecord(r1);
  ok(same(r1, expectRecord(0, "XB BASE", 2, [[ID.P_TRIM, 99], [134, 10]])) && p1.ok && p1.xv[6] === 10 && p1.xv.filter((x, k) => x !== X0[k]).length === 1, "values: one slot off its default is one more value (wide id 134, 7 bits) after the parameters, and reads back");
  const e1b = X0.slice(); e1b[1] = 0;                     // TWIN LINK OFF (its default is ON): a 1 bit value
  ok(same(buildRecord({ engine: 0, name: "XB BASE", cat: 2, values: v, ext: e1b }), expectRecord(0, "XB BASE", 2, [[ID.P_TRIM, 99], [129, 0]])) && parseRecord(buildRecord({ engine: 0, name: "XB BASE", values: v, ext: e1b })).xv[1] === 0,
     "values: TWIN LINK OFF (default ON) is wide id 129 in one bit");
  ok(same(buildRecord({ engine: 0, name: "XB BASE", cat: 2, values: v.map((x, i) => (i === 0 ? 30 : x)) }), base), "values: the mixer level (id 0) is never written");
  // End B as values (morph.c MBV): [flags][AMOUNT + 1][20 byte differs-bitmap][values at range bits][20 marks][57 FM6 bytes]
  const eb = buildEndB({ engine: 0, amount: 40, values: { 9: 5, 45: 70 }, marks: [9] }), ev = expectValues(0, [[9, 5], [45, 70]]);
  ok(same(eb, [1, 41, ...ev.slice(0, 20), ...ev.slice(20), ...expectValues(0, [[9, 0]]).slice(0, 20)]) && endBSize(eb, 0, eb.length, 0) === eb.length && eb.length === 22 + 2 + 20, "End B: the block is flags, AMOUNT + 1, the differs-bitmap, the values at their range bits, then the marks of the values set by hand");
  const rb2 = buildRecord({ engine: 0, name: "XB BASE", cat: 2, values: v, mb: eb }), pb2 = parseRecord(rb2);
  ok(same(rb2, expectRecord(0, "XB BASE", 2, [[ID.P_TRIM, 99]], eb, PTF.CB | PTF.TR | PTF.DR | PTF.MB)) && pb2.ok && same(pb2.mb, eb) && recordProblem(rb2) === null, "End B: the record carries the block right after its values (flag MB), parseRecord hands it back, recordProblem takes it");
  const never = [0, 5, 29, 94, 149, 155, 127, 156].map((w) => { const c = eb.slice(); c[2 + (w >> 3)] |= 1 << (w & 7); return c; });
  ok(never.every((c) => endBSize(c, 0, c.length, 0) === 0) && await rejects(async () => buildEndB({ engine: 0, values: { 29: 1 } }), /never differs/) && await rejects(async () => buildEndB({ engine: 0, values: { 127: 1 } }), /never differs/), "End B: a bit on a value that never differs (LEVEL, MUTE, LEN, QUANTIZE, CYCLE to PITCH, STRUM, wide id 127 and 156) is no block");
  ok(endBSize(eb, 0, eb.length - 1, 0) === 0 && endBSize(eb.slice(0, 21), 0, 21, 0) === 0 && endBSize(Uint8Array.from([4, 0, ...Array(20).fill(0)]), 0, 22, 0) === 0 && endBSize(Uint8Array.from([0, 102, ...Array(20).fill(0)]), 0, 22, 0) === 0 && endBSize(Uint8Array.from([2, 0, ...Array(20).fill(0), ...Array(57).fill(0)]), 0, 79, 0) === 0,
     "End B: a block cut short, with an unknown flag, with AMOUNT over 100 or with FM6 bytes on another engine is no block");
  const fb = buildEndB({ engine: FM6E, amount: null, values: {}, fm6: Array.from({ length: 65 }, (_, i) => i + 30) });
  ok(fb.length === 79 && fb[0] === 2 && fb[1] === 0 && fb[22] === 30 + ((31 & 1) << 7) && endBSize(fb, 0, 79, FM6E) === 79 && await rejects(async () => buildEndB({ engine: FM6E, fm6: Array(65).fill(100) }), /0 to 99/), "End B: FM6 End B is 65 bytes of 7 bits (57 bytes), each at most 99");
  const rbad = rb2.slice(); rbad[4] &= ~PTF.MB;
  ok(!parseRecord(rbad).ok && !parseRecord(rb2.slice(0, rb2.length - 3)).ok && !parseRecord(Uint8Array.from([...rb2.slice(0, 19), 4, ...rb2.slice(20)])).ok, "End B: the flag cleared (the block is left over), a record cut inside the block and a wrong value count are refused");
  ok(!parseRecord(Object.assign(rb2.slice(), { 4: rb2[4] | 64 })).ok, "values: PT_VER 3's bitmap flag (64) is refused (its 16 is DR since 1.4)");
  { // 1.4: a record without DR (1.3 or older) held SUB HARMONICS in slot X9: read as 0; with DR it is ANALOG DRIFT
    const xr = buildRecord({ engine: 0, name: "DRIFT", cat: 0, values: storeDefaults(0), ext: XB_DEFS.map((d, k) => k === 9 ? 80 : d - 64) });
    const nodr = xr.slice(); nodr[4] &= ~PTF.DR;
    ok((xr[4] & PTF.DR) && parseRecord(xr).xv[9] === 80 && parseRecord(nodr).ok && parseRecord(nodr).xv[9] === 0, "values: slot X9 is ANALOG DRIFT in a record with DR (1.4); a record without it reads X9 as 0");
  }
  { const c = rb2.slice(); c[20 + 15] |= 128;
    ok(!parseRecord(c).ok, "values: wide id 127 in the bitmap is refused"); }
  // the arp / keys / sequencer block: g, u16 bitmap by ordinal, the values at range bits (padded), with SEQ a u16 step map and 7 bytes a step
  const akA = [3, 0, 3, 0, 0], akB = [4, 0, 3, 1, 0, 5], akC = [19, 0, 7, 0, 0, 5, 0, ...Array(14).fill(9)], akD = [3, 0, 3, 0, 1];
  const rA = buildRecord({ engine: 0, name: "ARP", values: v, ak: akA }), pA = parseRecord(rA);
  ok(rA[4] & PTF.AK && same(rA.slice(-5), akA) && pA.ok && pA.ak.groups === 3 && pA.ak.values.size === 10 && pA.ak.values.get(17) === rangeOf(0, 17).def, "arp block: groups arp and keys with no value off its default: every value of the groups is the engine's default");
  const vB = v.slice(); vB[17] = 5;
  const rB = buildRecord({ engine: 0, name: "ARP", values: vB, ak: akB }), pB = parseRecord(rB);
  ok(pB.ok && pB.ak.values.get(17) === 5 && pB.values[17] === 5 && (rB[20 + 2] >> 1 & 1) === 0 && rB[19] === 1, "arp block: a value off its default is at its range bits (ordinal 0, 4 bits), and the ids of a group the block carries are not in the values");
  const pC = parseRecord(buildRecord({ engine: 0, name: "ARP", values: v, ak: akC }));
  ok(pC.ok && pC.ak.groups === 7 && pC.ak.steps === 2 && !parseRecord(buildRecord({ engine: 0, name: "ARP", values: v, ak: [17, 0, ...akC.slice(2, 19)] })).ak, "arp block: the SEQ group has a step map and 7 bytes a step; a step missing makes the block no block (the arp is off)");
  ok(parseRecord(buildRecord({ engine: 0, name: "ARP", values: v, ak: akD })).ak === null, "arp block: the retired SCALE ordinal (8) in the bitmap makes the block no block");
  ok(await rejects(async () => buildRecord({ engine: 0, name: "X", values: storeDefaults(0), ext: [0] }), /28/) && await rejects(async () => buildRecord({ engine: 0, name: "X", values: storeDefaults(0), mb: [1, 2, 3] }), /End B/), "build: a short slot list and bytes that are no End B block are refused");
  const rc = parseRecord(buildRecord({ engine: 0, name: "CLAMP", values: storeDefaults(0), ext: X0.map((d, k) => (k === 6 ? 500 : d)) }));
  ok(rc.ok && rc.xv[6] === 127, "build: slot values are held to -64 .. +127");
  const d2 = describeRecord(p1);
  ok(Object.keys(d2.ext).length === 1 && d2.ext["X6 SUB LEVEL"] === "10" && Object.keys(describeRecord(pr).ext).length === 0 && describeRecord(pb2).carries.includes("End B"), "values: describeRecord lists the slots off their default by name and says End B is carried");
}
function storeDefault0() { const d = storeDefaults(0); return d[45] === 0 && d[48] === 0 && d[84] === 0 && d[92] === 0 && d[105] === 0 && d[ID.P_LEVEL] === 104 && d[ID.P_TRIM] === L.TP[ID.P_TRIM].def; }

// ---- PATCH_RAW against the simulated unit: the unit's rules
{
  const { m, u } = await connect();
  ok(u.info.patchRaw === true && LIB.hasRaw(u), "PATCH_RAW: the unit says so in INFO (tag 5A 01)");
  ok((await LIB.rawRead(u, 7)) === null, "PATCH_RAW: a slot that holds its default sound has no record");
  const rec0 = await LIB.rawRead(u, 0);
  ok(rec0 && parseRecord(rec0).ok && parseRecord(rec0).name === "WARM PAD" && rec0[2] === 0 && rec0[3] === 0, "PATCH_RAW: a saved slot reads whole (name, slot and revision bytes zero)");
  await LIB.rawWrite(u, 30, rec0);
  const back = await LIB.rawRead(u, 30);
  ok(same(back, rec0) && m.patches.get(30).name === "WARM PAD", "PATCH_RAW: written into another slot, read back the same bytes");
  await u.listSlots();
  ok(u.slots[30].saved && u.slots[30].name === "WARM PAD" && u.slots[30].eng === 0, "PATCH_RAW: UP_LIST shows the new slot saved with the record's name and engine");
  const bytes = rec0.slice(); bytes.fill(0, 7, 19); bytes.set(Buffer.from("RENAMED"), 7);
  await LIB.rawWrite(u, 30, bytes); ok(parseRecord(await LIB.rawRead(u, 30)).name === "RENAMED", "PATCH_RAW: a rename through the bytes");
  m.playing = true;
  ok(await rejects(() => LIB.rawWrite(u, 31, rec0), /playing/), "PATCH_RAW: refused while the unit plays (rc 3)");
  ok(!m.patches.has(31) && (await LIB.rawRead(u, 0)) !== null, "PATCH_RAW: ..nothing was written, reading still works while it plays");
  m.playing = false;
  ok(await rejects(() => LIB.rawWrite(u, 128 - 1, new Uint8Array(30)), /refused/), "PATCH_RAW: a record the store would not read is refused at the commit (rc 1)");
  ok(!m.patches.has(127) && m.log.filter((x) => x.startsWith("raw write")).length === 2, "PATCH_RAW: ..and nothing was written");
  // transfer rules: a wrong CRC, out of order, no begin, abort
  const raw = (a) => u.req(CMD.PATCH_RAW, a);
  const begin = (slot, len, c) => raw([2, slot, len & 127, len >> 7, ...c]);
  const b5 = (n) => Array.from({ length: 5 }, (_, i) => (n >>> (7 * i)) & (i === 4 ? 15 : 127));
  ok((await begin(5, rec0.length, b5(bkCrc(rec0))))[2] === 0 && (await raw([4, 5]))[2] === 2, "PATCH_RAW: a commit before all bytes arrived: rc 2");
  ok((await raw([3, 5, 0, 0, 0]))[2] === 5, "PATCH_RAW: a piece after a failed commit is stale (rc 5)");
  ok((await begin(5, 100, b5(1)))[2] === 0 && (await raw([3, 5, 1, 0, 0, 0]))[2] === 1 && (await raw([5, 5]))[2] === 0 && (await raw([3, 5, 0, 0, 0]))[2] === 5, "PATCH_RAW: out of order is rc 1, abort ends the transfer");
  ok((await begin(128, 100, b5(0)))[2] === 1 && (await begin(0, 19, b5(0)))[2] === 1 && (await begin(0, 578, b5(0)))[2] === 1 && (await begin(0, 577, b5(0)))[2] === 0 && (await raw([5, 0]))[2] === 0 && (await raw([9, 0]))[2] === 1, "PATCH_RAW: slot 128, a length under 20 or over the biggest record (PT_WORST 577; 577 itself is accepted), an unknown op: rc 1");
}

// ---- the file: round trips
{
  const { u } = await connect();
  const items = await LIB.readItems(u, [0, 1, 5, 7]);
  ok(items[0].kind === "record" && items[1].kind === "record" && items[3].kind === "approx" && items[0].number === 1 && items[0].name === "WARM PAD", "export: a saved slot is its record (lossless), a default slot an approximate copy of its values");
  const text = stringifyFile(buildFile(items, { firmware: u.info.version, source: "unit" }));
  const f = JSON.parse(text);
  ok(f.format === "duell-patches" && f.version === 1 && f.patches.length === 4 && f.patches[0].record && f.patches[0].crc32 && f.patches[0].params && f.patches[3].approximate === true && f.patches[3].values.length === L.P_COUNT && !f.patches[3].record, "file: format, version, firmware, per patch name / engine / category / base64 record / CRC-32 / readable params; a default slot has its values");
  ok(f.patches[0].engine === "ANALOG" && f.patches[0].category === "PAD" && f.patches[0].number === 1 && f.firmware === u.info.version, "file: engine and category are names, the number is the #NN of the slot");
  const r = parseFile(text);
  ok(r.ok && r.items.length === 4 && r.problems.length === 0 && same(r.items[0].record, items[0].record) && r.items[3].kind === "approx" && same(r.items[3].values, items[3].values), "file: read back, every record the same bytes, the values of the copy the same");
  const t2 = JSON.parse(text); t2.patches[0].record = t2.patches[0].record.replace(/^./, (c) => (c === "A" ? "B" : "A"));
  const r2 = parseFile(JSON.stringify(t2));
  ok(r2.ok && r2.items.length === 3 && /checksum/.test(r2.problems[0]), "file: a record that fails its CRC-32 is left out with the reason");
  const t3 = JSON.parse(text); t3.patches[1].engine = "WAVE";
  ok(/engine/.test(parseFile(JSON.stringify(t3)).problems[0]), "file: a record whose engine is not the one named is left out");
  ok(!parseFile("{").ok && !parseFile('{"format":"x"}').ok && /wavetable/.test(parseFile('{"format":"duell-wavetable"}').error) && /version 9/.test(parseFile('{"format":"duell-patches","version":9,"patches":[]}').error), "file: not JSON, another format, a wavetable file, a newer version: refused with a reason");
  ok(sniff(new TextEncoder().encode(text)) === "patches" && sniff(Uint8Array.from([0xf0, 0x43, 0, 9, 0x20, 0, 1])) === "dx7" && sniff(new TextEncoder().encode('{"format":"duell-wavetable"}')) === "wavetable" && sniff(Uint8Array.from([0x52, 0x49, 0x46, 0x46, 0])) === "wav", "file: a dropped file is told by its bytes (patches, DX7 sysex, wavetable, WAV)");
  ok(same(fromBase64(toBase64(Uint8Array.from([0, 255, 128, 7]))), [0, 255, 128, 7]), "file: base64 round trip");
}

// ---- import: targets, plan, safety copy, verify, progress, failure
{
  const { m, u } = await connect();
  const src = await LIB.readItems(u, [0, 1, 5, 64]);
  ok(same(LIB.chooseTargets(u, src, { mode: "same" }), [0, 1, 5, 64]), "targets: the same slot numbers as the file");
  ok(same(LIB.chooseTargets(u, src, { mode: "from", start: 10 }), [10, 11, 12, 13]), "targets: consecutive from the slot the user picked");
  ok(same(LIB.chooseTargets(u, src, { mode: "from", start: 0, skipSaved: true }), [2, 3, 4, 6]), "targets: consecutive, skipping the slots that hold a saved patch");
  ok(same(LIB.chooseTargets(u, src, { mode: "from", start: 126 }), [126, 127, null, null]), "targets: running past slot 128 leaves the rest without a place");
  let plan = LIB.makePlan(u, src, [0, 1, 1, null]);
  ok(plan.problems.length === 2 && /both go to #2/.test(plan.problems[0]) && /no slot/.test(plan.problems[1]), "plan: two patches to one slot and a patch without a place are reported");
  plan = LIB.makePlan(u, src, [20, 21, 22, 23]);
  ok(plan.problems.length === 0 && plan.writes.length === 4 && plan.savedLost === 0 && plan.writes[0].replaces.label === "#21" && !plan.writes[0].replaces.saved, "plan: four writes onto default slots lose nothing saved");
  const plan2 = LIB.makePlan(u, src, [0, 1, 5, 64]);
  ok(plan2.savedLost === 4 && LIB.confirmLines(plan2).length === 4 && /#1 "WARM PAD" \(saved\) becomes "WARM PAD"/.test(LIB.confirmLines(plan2)[0]), "plan: overwriting saved slots is listed one by one (slot, what it holds, what it becomes)");
  // run: safety copy first (4 slots replaced), progress, verify
  let safe = null; const prog = [];
  const res = await LIB.runPlan(u, plan2, { safety: async (text, items) => { safe = { text, items }; }, onProgress: (p) => prog.push(p) });
  ok(res.done.length === 4 && !res.failed && res.mismatched.length === 0, "run: four writes done and verified");
  ok(safe && safe.items.length === 4 && parseFile(safe.text).items.length === 4 && /safety/.test(JSON.parse(safe.text).source), "run: a safety copy of the four saved patches it replaces was handed over before the first write");
  ok(prog.filter((p) => p.phase === "write").length === 4 && prog.at(-1).phase === "done" && prog[0].total === 4, "run: progress is reported per slot and at the end");
  // a mismatch is noticed: the unit keeps something else than was sent
  const mine = await LIB.readItem(u, 0); const alt = { ...mine, crc: mine.crc ^ 1 };
  ok(!(await LIB.verifyItem(u, 0, alt)) && (await LIB.verifyItem(u, 0, mine)), "verify: a record the unit holds differently is noticed (CRC)");
  // no safety copy for fewer than four slots; one for four or more only when something saved is lost
  let called = 0;
  await LIB.runPlan(u, LIB.makePlan(u, src.slice(0, 2), [0, 1]), { safety: async () => { called++; } });
  await LIB.runPlan(u, LIB.makePlan(u, src, [40, 41, 42, 43]), { safety: async () => { called++; } });
  ok(called === 0, "run: no safety copy for fewer than four slots, none when nothing saved is replaced");
  // a failure stops the run; what was written stays
  m.fail = { cmd: 84, op: 4, rc: 4 };
  const res2 = await LIB.runPlan(u, LIB.makePlan(u, src, [50, 51, 52, 53]), {});
  ok(res2.failed?.slot === 50 && res2.done.length === 0 && /flash/.test(res2.failed.error.message), "run: a flash failure at the first slot stops the run with the unit's reason (the slot is as it was)");
  m.fail = null;
  m.playing = true;
  const res3 = await LIB.runPlan(u, LIB.makePlan(u, src, [60, 61, 62, 63]), {});
  ok(res3.failed && /playing/.test(res3.failed.error.message) && !m.patches.has(60), "run: refused while the unit plays; nothing written");
  m.playing = false;
  // an approximate copy (a default sound) goes through UP_PUT
  const fac = (await LIB.readItems(u, [100]))[0];
  const r4 = await LIB.runPlan(u, LIB.makePlan(u, [fac], [101]), {});
  ok(r4.done.length === 1 && u.slots[101].saved && u.slots[101].name === fac.name && u.slots[101].eng === fac.engine && m.log.includes("put 101"), "copy of a default sound: written with UP_PUT (an approximate copy), verified by its values");
  // an older unit without PATCH_RAW: records cannot be taken whole
  const old = await connect({ patchRaw: false });
  ok(!LIB.hasRaw(old.u) && LIB.makePlan(old.u, src, [1, 2, 3, 4]).problems.length === 4 && /whole/.test(LIB.makePlan(old.u, src, [1, 2, 3, 4]).problems[0]), "an older firmware: a patch file cannot be imported whole (reported per patch), the editor still works");
  const oi = (await LIB.readItems(old.u, [0, 5]));
  ok(oi.every((x) => x.kind === "approx") && oi[0].name === "WARM PAD", "an older firmware: export gives approximate copies (UP_GET values)");
}

// ---- copy, move, swap
{
  const { m, u } = await connect();
  const A = await LIB.rawRead(u, 0), B = await LIB.rawRead(u, 1);
  ok((await LIB.swapSlots(u, 0, 1)).both && same(await LIB.rawRead(u, 0), B) && same(await LIB.rawRead(u, 1), A), "swap: two saved patches change places, bit for bit");
  await LIB.swapSlots(u, 1, 0);
  const r = await LIB.swapSlots(u, 0, 9);
  ok(r.moved && !r.both && (await LIB.rawRead(u, 0)) === null && same(await LIB.rawRead(u, 9), A) && !u.slots[0].saved && u.slots[9].saved, "swap with a default slot: the patch moves, its old place shows its own default sound again");
  const r2 = await LIB.swapSlots(u, 4, 9);
  ok(r2.moved && same(await LIB.rawRead(u, 4), A) && (await LIB.rawRead(u, 9)) === null && u.slots[4].saved && !u.slots[9].saved, "swap: a default slot first and the saved patch second: the patch moves the other way");
  ok(!(await LIB.swapSlots(u, 30, 31)).moved, "swap: two default slots: nothing to do");
  ok(LIB.swapLines(u, 4, 0).length === 2 && /moves to/.test(LIB.swapLines(u, 4, 0)[0]) && /change places/.test(LIB.swapLines(u, 1, 4)[0]), "swap: the confirm text says what happens in both cases");
  const copyPlan = await LIB.planCopy(u, 4, 20);
  await LIB.runPlan(u, copyPlan, {});
  ok(same(await LIB.rawRead(u, 20), await LIB.rawRead(u, 4)) && u.slots[4].saved, "copy: the source stays, the target holds the same record");
  void m;
}

// ---- DX7: two synthetic banks (A: 32 clean voices, B: voice 31 damaged) and a single voice; DX7_BANKS=dir also runs every .syx bank found there (optional, real banks stay local)
{
  const banksDir = process.env.DX7_BANKS, extra = banksDir ? readdirSync(banksDir).filter((f) => /\.syx$/i.test(f)).sort() : [];
  const files = ["TEST BANK A.syx", "TEST BANK B.syx", ...extra];
  const bytesOf = (f) => (f === files[0] ? synthBank(0).bytes : f === files[1] ? synthBank(1, [30]).bytes : new Uint8Array(readFileSync(`${banksDir}/${f}`)));
  let voices = 0, damaged = 0, converted = 0, names = 0, structure = 0, patches = 0, noDx = 0, cats = {}; const fixture = [];
  for (const f of files) {
    const p = parseDx7File(bytesOf(f));
    ok(p.kind === "bank" && p.voices.length === 32, `dx7: ${f}: a bank of 32 voice places`);
    if (f === files[1]) ok(p.voices[30].damaged && p.voices.filter((x) => x.damaged).length === 1 && p.voices[31].name === FM6.name(synthVoice(63)) && p.voices[30].voice === null, "dx7: bank B: voice 31 has bytes >= 128: only that voice is damaged, the voice after it is kept");
    for (const v of p.voices) {
      if (v.damaged) { damaged++; continue; }
      voices++;
      const c = voiceToPatch(v.voice, v.index), r = parseRecord(c.record);
      converted += r.ok ? 1 : 0;
      names += /^[ -~]{1,12}$/.test(c.name) && c.name === c.name.trim() ? 1 : 0;
      noDx += /DX\s*7/i.test(c.name) ? 0 : 1;
      structure += r.ok && r.engine === FM6E && same([...r.fm6], [...FM6.pack(FM6.sanitize(v.voice))]) && r.values[P_E0 + 7] === 8 ? 1 : 0;
      patches += r.ok && r.values[45] === 71 && r.values[36] > 0 && L.FMTS[L.TP[36].fk][r.values[36]][0] === "7" && r.values[33] === 0 && r.values[34] === 0 && r.values[35] === 0 && r.values[88] === 0 && r.values[8] === 0 && r.values[103] === 0 ? 1 : 0;
      cats[c.cat] = (cats[c.cat] || 0) + 1;
      fixture.push([f.replace(/\.syx$/, ""), v.index, c.name, Buffer.from(c.patch128).toString("hex"), Buffer.from(c.record).toString("hex"), c.values.join(",")].join("\t"));
    }
  }
  const synthOnly = !extra.length;
  ok(synthOnly ? voices === 63 && damaged === 1 : voices >= 63 && damaged >= 1, `dx7: ${voices} voices parse (synthetic banks: 32 + 31), ${damaged} damaged (bank B voice 31, the corrupt voice the importer leaves out)`);
  ok(converted === voices && names === voices && noDx === voices, "dx7: every voice becomes a well-formed record with a clean name (1..12 plain characters), none called DX7");
  ok(structure === voices, "dx7: each record is an FM6 patch carrying exactly the voice (the packed patch, SLOT OWN)");
  ok(patches === voices, "dx7: the owner's neutral defaults: MULTI FILTER 6.8 kHz, REV 7 %, SAT / CHO / DLY 0, EQ flat");
  ok(Object.keys(cats).length >= 5, `dx7: the name-based category guess spreads over ${Object.keys(cats).length} categories (guessed, the page says so)`);
  ok(cleanVoiceName("  DX7  Piano 1 ") === "PIANO 1" && cleanVoiceName("") === "FM VOICE 01" && cleanVoiceName("E.Piano\u00e9\u0001") === "E.PIANO" && cleanVoiceName("ABCDEFGHIJKLMNOP").length === 12 && SOURCE_LABEL === "DX7 sysex import", "dx7: names are cleaned (printable, upper case, DX7 word dropped, at most 12), the source label is only a label");
  ok(guessCategory("Sub Bass 2") === 1 && guessCategory("Warm Pad") === 3 && guessCategory("E.Piano 1") === 5 && guessCategory("Tubular Bells") === 4 && guessCategory("Zzzz") === 8, "dx7: category guesses (BASS, PAD, KEYS, PLUCK, OTHER)");
  // a single voice (the 163 byte sysex) and the raw 155 bytes
  const bank = parseDx7File(bytesOf(files[0])), sg = synthSingle(4);
  const one = FM6.singleSysex(bank.voices[4].voice), p1 = parseDx7File(one), p2 = parseDx7File(sg.raw155);
  ok(same([...sg.bytes.subarray(0, 6)], [0xF0, 0x43, 0, 0, 1, 0x1B]) && same([...sg.bytes.subarray(6, 161)], [...sg.raw155]) && sg.bytes.length === 163 && sg.bytes[162] === 0xF7 && one.length === 163 && sg.raw155.length === 155, "dx7: the single voice message is F0 43 00 00 01 1B + 155 bytes + checksum + F7 (163)");
  ok(p1.kind === "single" && p1.voices.length === 1 && p1.voices[0].name === bank.voices[4].name && p2.kind === "single", "dx7: a single voice (163 byte sysex or the raw 155 bytes) is one voice");
  ok(parseDx7File(Uint8Array.from([1, 2, 3])).kind === "none", "dx7: a file with no voice is none");
  // the whole path: bank -> file -> import into the mock -> the unit holds FM6 patches that load as the voice
  const { m, u } = await connect();
  const items = bank.voices.map((v) => itemFromRecord(voiceToPatch(v.voice, v.index).record, { number: null, source: SOURCE_LABEL }));
  const plan = LIB.makePlan(u, items, LIB.chooseTargets(u, items, { mode: "from", start: 32 }));
  const res = await LIB.runPlan(u, plan, { verify: true });
  ok(res.done.length === 32 && !res.failed && !res.mismatched.length, "dx7: 32 voices written to slots 33..64 through PATCH_RAW, each verified");
  await u.loadSlot(0, 40);
  ok(u.parts[0].eng === FM6E && same([...m.parts[0].fm6], [...FM6.pack(FM6.sanitize(bank.voices[8].voice))]) && u.parts[0].p[P_E0 + 7] === 8 && u.parts[0].p[45] === 71, "dx7: a slot loaded into a part is an FM6 sound with the voice as its own patch (SLOT OWN) and the neutral filter");
  if (process.env.DX7_FIXTURE) { writeFileSync(process.env.DX7_FIXTURE, fixture.join("\n") + "\n"); console.log(`(fixture: ${fixture.length} voices -> ${process.env.DX7_FIXTURE})`); }
}

// ---- wavetable files
{
  const data = Uint8Array.from({ length: WT.BYTES }, (_, i) => ampToByte(1 / (1 + (i % 64))));
  const text = tableToFile("MYTABLE", data, { firmware: "FELUCCA DUELL 0.2.22 beta", source: "test" });
  const j = JSON.parse(text);
  ok(j.format === TABLE_FORMAT && TABLE_FORMAT === "duell-wavetable" && j.version === 1 && j.frames === 19 && j.harmonics === 64 && j.name === "MYTABLE" && typeof j.data === "string" && /^[0-9a-f]{8}$/.test(j.crc32), "wavetable file: format, version, 19 x 64, name, base64 data, CRC-32");
  const r = parseTableFile(text);
  ok(r.ok && r.name === "MYTABLE" && same(r.data, data), "wavetable file: read back, the 1216 bytes the same");
  j.data = j.data.replace(/^./, (c) => (c === "A" ? "B" : "A"));
  ok(!parseTableFile(JSON.stringify(j)).ok && /checksum/.test(parseTableFile(JSON.stringify(j)).error), "wavetable file: damaged data fails its CRC-32");
  ok(!parseTableFile("{").ok && /patch/.test(parseTableFile('{"format":"duell-patches"}').error) && !parseTableFile(JSON.stringify({ ...JSON.parse(text), frames: 20 })).ok, "wavetable file: not JSON, a patch file, another size: refused");
  const z = tableToFile("ZERO", new Uint8Array(WT.BYTES));
  ok(!parseTableFile(z).ok, "wavetable file: an all-zero table is refused (the unit would)");
}

console.log(fails ? `\nLIBRARIAN TESTS FAILED (${fails})` : "\nlibrarian tests passed");
process.exit(fails ? 1 : 0);
