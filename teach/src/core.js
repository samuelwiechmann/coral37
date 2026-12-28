/* Coral37 teaching page: music and message logic. No browser functions here, so the tests can run it alone. */
"use strict";
const mod12 = n => ((n % 12) + 12) % 12;
const FLAT = "\u266d", SHARP = "\u266f";
const LETTERS = ["C", "D", "E", "F", "G", "A", "B"], LETTER_PC = [0, 2, 4, 5, 7, 9, 11];
const SHARP_NAMES = ["C", "C\u266f", "D", "D\u266f", "E", "F", "F\u266f", "G", "G\u266f", "A", "A\u266f", "B"];
const FLAT_NAMES = ["C", "D\u266d", "D", "E\u266d", "E", "F", "G\u266d", "G", "A\u266d", "A", "B\u266d", "B"];
/* How many letters above the root an interval is written. A sixth above C is an A, a flat third is an E flat. */
const STEP = { 0: 0, 1: 1, 2: 1, 3: 2, 4: 2, 5: 3, 6: 4, 7: 4, 8: 5, 9: 5, 10: 6, 11: 6 };

/* name: what follows the root. iv: half steps above the root. cost: which name wins when two are possible. */
const QUALITIES = [
  { id: "maj", name: "", iv: [0, 4, 7], cost: 0, field: "maj", full: "major", words: "Bright and settled. It can rest here." },
  { id: "min", name: "m", iv: [0, 3, 7], cost: 0, field: "min", full: "minor", words: "Darker and more inward. It can rest too." },
  { id: "dim", name: "dim", iv: [0, 3, 6], cost: .5, field: "dim", full: "diminished", words: "Tight and uneasy. It wants to move on." },
  { id: "aug", name: "aug", iv: [0, 4, 8], cost: 1, field: "dim", full: "augmented", words: "Floating and strange, with no clear way home.", step: { 8: 4 } },
  { id: "sus4", name: "sus4", iv: [0, 5, 7], cost: 1, field: "sus", full: "suspended", words: "Open, like a question. One note waits to fall." },
  { id: "sus2", name: "sus2", iv: [0, 2, 7], cost: 1.2, field: "sus", full: "suspended, with a second", words: "Wide and clear. Neither bright nor dark." },
  { id: "6", name: "6", iv: [0, 4, 7, 9], cost: 1.5, field: "six", full: "major with a sixth", words: "Friendly and at ease, a little like old films." },
  { id: "m6", name: "m6", iv: [0, 3, 7, 9], cost: 1.5, field: "deep", full: "minor with a sixth", words: "Dark, with a mysterious edge." },
  { id: "7", name: "7", iv: [0, 4, 7, 10], cost: 1, field: "dom", full: "seventh", words: "Restless. It pulls to another chord." },
  { id: "maj7", name: "maj7", iv: [0, 4, 7, 11], cost: 1, field: "soft", full: "major seventh", words: "Soft and dreamy. Bright, but not simple." },
  { id: "m7", name: "m7", iv: [0, 3, 7, 10], cost: 1, field: "min7", full: "minor seventh", words: "Dark, but relaxed and warm." },
  { id: "mmaj7", name: "m(maj7)", iv: [0, 3, 7, 11], cost: 1.4, field: "deep", full: "minor with a major seventh", words: "Dark and sharp, like a detective story." },
  { id: "m7b5", name: "m7\u266d5", iv: [0, 3, 6, 10], cost: 1.2, field: "dim", full: "half diminished", words: "Uneasy, but softer. It leans forward." },
  { id: "dim7", name: "dim7", iv: [0, 3, 6, 9], cost: 1, field: "dim", full: "diminished seventh", words: "Very tense, like the moment before something happens.", step: { 9: 6 } },
  { id: "dimmaj7", name: "dim(maj7)", iv: [0, 3, 6, 11], cost: 3, field: "dim", full: "diminished with a major seventh", words: "Sharp and unsettled. Use it like a spice." },
  { id: "7sus4", name: "7sus4", iv: [0, 5, 7, 10], cost: 1.5, field: "sus", full: "suspended seventh", words: "Wide and waiting. It is in no hurry." },
  { id: "add9", name: "add9", iv: [0, 2, 4, 7], cost: 1, field: "nine", full: "major with a ninth", words: "Bright, with more air around it." },
  { id: "madd9", name: "madd9", iv: [0, 2, 3, 7], cost: 1.2, field: "min7", full: "minor with a ninth", words: "Dark and tender, with a small ache." },
  { id: "dimadd9", name: "dim(add9)", iv: [0, 2, 3, 6], cost: 3, field: "dim", full: "diminished with a ninth", words: "Tense and crowded. It wants to move on." },
  { id: "sus4add9", name: "sus4(add9)", iv: [0, 2, 5, 7], cost: 3.2, field: "sus", full: "suspended with a ninth", words: "Open and wide. It waits." },
  { id: "6sus4", name: "6sus4", iv: [0, 5, 7, 9], cost: 4.5, field: "sus", full: "suspended with a sixth", words: "Open and gentle. It waits." },
  { id: "69", name: "6/9", iv: [0, 2, 4, 7, 9], cost: 2, field: "six", full: "major with a sixth and a ninth", words: "Rich and content. A good last chord." },
  { id: "9", name: "9", iv: [0, 2, 4, 7, 10], cost: 1, field: "dom", full: "ninth", words: "Warm and restless. It still pulls." },
  { id: "maj9", name: "maj9", iv: [0, 2, 4, 7, 11], cost: 1, field: "soft", full: "major ninth", words: "Soft, wide and calm." },
  { id: "m9", name: "m9", iv: [0, 2, 3, 7, 10], cost: 1, field: "min7", full: "minor ninth", words: "Dark, wide and smooth." },
  { id: "7b9", name: "7\u266d9", iv: [0, 1, 4, 7, 10], cost: 2, field: "dom", full: "seventh with a flat ninth", words: "Very restless. It pulls hard." },
  { id: "aug7", name: "7\u266f5", iv: [0, 4, 8, 10], cost: 2, field: "dom", full: "seventh with a raised fifth", words: "Restless and strange. It pulls hard.", step: { 8: 4 } },
  { id: "9sus4", name: "9sus4", iv: [0, 2, 5, 7, 10], cost: 2.2, field: "sus", full: "suspended ninth", words: "Wide and floating. It is in no hurry." },
];
const Q = Object.fromEntries(QUALITIES.map(q => [q.id, q]));
/* Without the fifth these chords keep their name. */
const NO_FIFTH = ["7", "maj7", "m7", "9", "maj9", "m9"];
const INTERVAL_WORDS = ["", "a half step", "a whole step", "a small third", "a large third", "a fourth", "half an octave", "a fifth",
  "a small sixth", "a large sixth", "a small seventh", "a large seventh"];

/* ---- how notes are written ---- */
function spell(rootName, iv, q) {
  const letter = LETTERS.indexOf(rootName[0]);
  const acc = rootName.length > 1 ? (rootName[1] === SHARP ? 1 : -1) : 0;
  const rootPc = LETTER_PC[letter] + acc;
  const step = q && q.step && iv in q.step ? q.step[iv] : STEP[iv];
  const l = (letter + step) % 7;
  let d = mod12(rootPc + iv) - LETTER_PC[l];
  if (d > 6) d -= 12; if (d < -6) d += 12;
  return { letter: LETTERS[l], d };
}
function spellCost(rootName, q) {
  let c = 0;
  for (const iv of q.iv) {
    const s = spell(rootName, iv, q), n = s.letter + s.d;
    if (Math.abs(s.d) > 1) c += 4;
    else if (["E1", "B1", "C-1", "F-1"].includes(n)) c += 3;
    else if (s.d) c += 1;
  }
  return c;
}
function rootName(pc, q) {
  const s = SHARP_NAMES[pc], f = FLAT_NAMES[pc];
  if (s === f || !q) return s;
  const cs = spellCost(s, q), cf = spellCost(f, q);
  if (cs !== cf) return cs < cf ? s : f;
  return pc === 6 || pc === 1 ? s : f;
}
/* Double signs, E sharp and similar names are correct on paper but hard to read. The plain name of the key is used for them. */
function noteInChord(pc, root, q) {
  const name = rootName(root, q), s = spell(name, mod12(pc - root), q);
  if (Math.abs(s.d) > 1 || ["E1", "B1", "C-1", "F-1"].includes(s.letter + s.d)) return SHARP_NAMES[pc];
  return s.letter + (s.d > 0 ? SHARP : s.d < 0 ? FLAT : "");
}
const plainNote = pc => SHARP_NAMES[mod12(pc)];

/* ---- which chord is it ---- */
function identify(pcs, bassPc, rootHint) {
  const set = new Set([...pcs].map(mod12));
  if (set.size < 3) return null;
  let best = null;
  const same = (iv, root) => iv.length === set.size && iv.every(i => set.has(mod12(root + i)));
  for (const root of set) for (const q of QUALITIES) {
    let cost = null, open = false;
    if (same(q.iv, root)) cost = q.cost;
    else if (NO_FIFTH.includes(q.id) && same(q.iv.filter(i => i !== 7), root) && (!q.id.includes("9") || root === (rootHint ?? bassPc))) { cost = q.cost + 2; open = true; }
    if (cost === null) continue;
    if (rootHint != null) { if (root !== rootHint) cost += 20; } else if (bassPc != null && root !== bassPc) cost += 3;
    if (!best || cost < best.cost) best = { root, q, cost, open };
  }
  if (!best || (rootHint != null && best.root !== rootHint)) return null;
  const c = makeChord(best.root, best.q.id, rootHint != null ? null : bassPc);
  if (best.open) { c.pcs = c.pcs.filter(p => set.has(p)); c.noteNames = c.pcs.map(p => noteInChord(p, c.root, Q[c.q])); }
  return c;
}
function makeChord(root, id, bassPc) {
  const q = Q[id], c = { kind: "chord", root, q: id, over: null };
  c.rootName = rootName(root, q);
  if (bassPc != null && bassPc !== root) c.over = q.iv.includes(mod12(bassPc - root)) ? noteInChord(bassPc, root, q) : plainNote(bassPc);
  c.pcs = q.iv.map(i => mod12(root + i));
  c.noteNames = c.pcs.map(p => noteInChord(p, root, q));
  c.name = c.rootName + q.name + (c.over ? (id === "69" ? " over " : "/") + c.over : "");
  return c;
}
const sameChord = (a, b) => !!a && !!b && a.kind === b.kind && a.name === b.name;

/* ---- the chord pads of Coral37 ---- */
const PAD = { DIM: 44, MIN: 45, MAJ: 46, SUS: 47, P6: 36, m7: 37, M7: 38, P9: 39 };
const TOP_PADS = [44, 45, 46, 47], LOW_PADS = [36, 37, 38, 39], CHORD_PADS = [...TOP_PADS, ...LOW_PADS];
/* pads: in the order they were pressed. The last pad of the top row counts. */
function qualityFromPads(pads) {
  const p = [...pads].filter(n => CHORD_PADS.includes(n));
  if (!p.length) return null;
  const top = p.filter(n => TOP_PADS.includes(n)).pop() || PAD.MAJ;
  const low = p.filter(n => LOW_PADS.includes(n) && n !== PAD.P9).pop(), nine = p.includes(PAD.P9);
  const base = { 44: "dim", 45: "min", 46: "maj", 47: "sus4" }[top];
  const add = low === PAD.P6 ? "6" : low === PAD.m7 ? "7" : low === PAD.M7 ? "M" : "";
  const T = {
    maj: { "": "maj", 6: "6", 7: "7", M: "maj7" }, min: { "": "min", 6: "m6", 7: "m7", M: "mmaj7" },
    dim: { "": "dim", 6: "dim7", 7: "m7b5", M: "dimmaj7" }, sus4: { "": "sus4", 6: "6sus4", 7: "7sus4", M: "sus4" },
  };
  const N = {
    maj: { "": "add9", 6: "69", 7: "9", M: "maj9" }, min: { "": "madd9", 7: "m9" },
    dim: { "": "dimadd9" }, sus4: { "": "sus4add9", 7: "9sus4" },
  };
  return nine && N[base][add] ? N[base][add] : T[base][add];
}

/* ---- which notes stayed, which moved ---- */
function voiceMoves(from, to) {
  const a = [...from].sort((x, y) => x - y), b = [...to].sort((x, y) => x - y);
  const stay = a.filter(n => b.includes(n)), x = a.filter(n => !b.includes(n)), y = b.filter(n => !a.includes(n));
  let best = null;
  const walk = (i, used, pairs, cost) => {
    if (best && cost >= best.cost) return;
    if (i === x.length) { best = { cost: cost, pairs: pairs.slice() }; return; }
    if (x.length - i > y.length - used.size) walk(i + 1, used, pairs, cost);      /* this one ends */
    for (let j = 0; j < y.length; j++) if (!used.has(j)) {
      used.add(j); pairs.push([x[i], y[j]]);
      walk(i + 1, used, pairs, cost + Math.abs(x[i] - y[j]));
      pairs.pop(); used.delete(j);
    }
  };
  if (x.length <= 6 && y.length <= 6) walk(0, new Set(), [], 0);
  const pairs = best ? best.pairs.filter(p => Math.abs(p[0] - p[1]) <= 4) : [];     /* a long jump is not a movement of one voice */
  return { stay, moves: pairs, gone: x.filter(n => !pairs.some(p => p[0] === n)), fresh: y.filter(n => !pairs.some(p => p[1] === n)) };
}

/* ---- reads the messages of MIDI.md and says what is played ---- */
class Reader {
  constructor(clock) { this.clock = clock || (() => Date.now()); this.mode = 0; this.onControl = null; this.reset(); this.shown = null; this.history = []; this.quiet = false; }
  reset() {
    this.notes = new Map(); this.bass = new Map(); this.keys = new Map(); this.pads = new Map();
    this.doubt = new Set(); this.pedal = false; this.lastQ = null; this.seen = new Map(); this.strikes = 0;
    this.epStart = 0; this.rootSeen = null; this.live = false; this.loose = new Map(); this.orphans = new Map(); this.lastMsg = 0; this.lastSound = 0;
  }
  setMode(m) { if (m !== this.mode) { this.reset(); this.shown = null; } this.mode = m; }
  newEpisode(t) { this.epStart = t; this.seen = new Map(); this.strikes = 0; }

  feed(data, local) {
    const t = this.clock(), st = data[0] & 0xf0, ch = (data[0] & 15) + 1, d1 = data[1], d2 = data[2] | 0;
    if (data[0] >= 0xf0) return;
    this.lastMsg = t;
    const on = st === 0x90 && d2 > 0, off = st === 0x80 || (st === 0x90 && !d2);
    if (ch === 14 && st === 0xb0 && d1 === 3 && d2 < 127) { this.setMode(d2 ? 1 : 0); return; }
    if (this.mode === 1 && !local) return;                        /* the page plays the chords itself then, see Player */
    if (ch === 14) {
      if (on) { this.keys.delete(d1); this.keys.set(d1, { v: d2, t }); this.newEpisode(t); }
      else if (off) { if (this.keys.delete(d1)) for (const [n, x] of this.notes) if (mod12(n) === mod12(d1)) this.loose.set(n, t); }
      else if (st === 0xb0 && d1 === 64) this.pedal = d2 >= 64;
    } else if (ch === 13) {
      if (on) { this.pads.delete(d1); this.pads.set(d1, { v: d2, t }); this.doubt.delete(d1); if (CHORD_PADS.includes(d1)) { this.lastQ = qualityFromPads(this.held()); this.newEpisode(t); } }
      else if (off) { this.pads.delete(d1); this.doubt.delete(d1); }
      else if (st === 0xa0 && this.pads.has(d1)) this.pads.get(d1).p = d2;
    } else if (ch === 1) {
      if (on) {
        this.notes.delete(d1); this.notes.set(d1, { v: d2, t }); this.loose.delete(d1); this.orphans.delete(d1); this.lastSound = t;
        const pc = mod12(d1); this.strikes = this.seen.has(pc) ? this.strikes + 1 : 0; this.seen.set(pc, d1);
      } else if (off) { this.notes.delete(d1); this.loose.delete(d1); this.orphans.delete(d1); this.lastSound = t; }
    } else if (ch === 2) {
      if (on) {
        const pc = mod12(d1), last = [...this.keys.values()].pop();
        if (this.rootSeen !== pc && !(last && t - last.t < 40)) { /* a chord of the recorder: no key began it */
          const fresh = [...this.notes].filter(([, x]) => t - x.t < 40);
          this.newEpisode(t); for (const [n] of fresh) this.seen.set(mod12(n), n);
        }
        this.bass.clear(); this.bass.set(d1, { v: d2, t }); this.rootSeen = pc; this.lastSound = t;    /* one bass note at a time */
      } else if (off && this.bass.delete(d1) && !this.pedal) for (const n of this.notes.keys()) this.orphans.set(n, t);
    }
  }
  held() { return [...this.pads.keys()].filter(p => CHORD_PADS.includes(p) && !this.doubt.has(p)); }

  /* Notes whose note off was lost must not stay on the page. */
  clean(t) {
    const hands = this.keys.size > 0;
    if (this.bass.size || this.pedal) this.orphans.clear();     /* what still sounds after its bass ended lost its note off */
    for (const [n, o] of this.orphans) if (t - o > 80) { this.notes.delete(n); this.orphans.delete(n); }
    for (const [n, x] of this.notes) {
      const l = this.loose.get(n);
      if (l !== undefined && !this.pedal && !this.bass.size && !hands && t - l > 700) { this.notes.delete(n); this.loose.delete(n); }
    }
    if (!hands && !this.pedal && t - this.lastMsg > 10000) { this.notes.clear(); this.bass.clear(); }
    if (hands && !this.notes.size && t - this.lastSound > 2500) for (const [n, x] of this.keys) if (t - x.t > 2500) this.keys.delete(n);
    if (t - this.lastMsg > 60000) { this.notes.clear(); this.bass.clear(); this.keys.clear(); this.pads.clear(); }
  }

  read() {
    const t = this.clock();
    this.clean(t);
    const sounding = [...this.notes.keys()].filter(n => !this.orphans.has(n)).sort((a, b) => a - b), bass = [...this.bass.keys()][0];
    const keyList = [...this.keys.keys()], pads = this.held(), padQ = qualityFromPads(pads);
    let root = null, got = null, notes = sounding, hand = false;
    if (bass !== undefined) root = mod12(bass);
    else if (padQ && keyList.length && this.notes.size) root = mod12(keyList[keyList.length - 1]);
    if (root !== null) {
      const bt = bass !== undefined ? this.bass.get(bass).t : 0;
      /* a melody over a recorded chord: these keys were played after the bass and are not part of it */
      let list = sounding;
      if (!pads.length && bass !== undefined) {
        const mel = new Set([...this.keys].filter(([, k]) => k.t > bt + 40).map(([n]) => mod12(n)));
        if (mel.size) list = list.filter(n => !(mel.has(mod12(n)) && this.notes.get(n).t > bt + 40));
      }
      const cand = padQ || this.lastQ, allowed = cand && new Set(Q[cand].iv.map(i => mod12(root + i)));
      /* Notes that this chord brought, and notes from before it. The common notes of two chords are not sent again. */
      const isNew = n => this.notes.get(n).t >= this.epStart - 60, set = l => new Set(l.map(mod12));
      const fresh = list.filter(isNew), old = list.filter(n => !isNew(n)), fp = set(fresh);
      const exact = fp.size >= 3 ? identify(fp, root, root) : null;
      const fits = (l, pcs) => l.every(n => pcs.has(mod12(n)));
      let real = null;
      if (padQ && set(list).size === allowed.size && fits(list, allowed)) real = padQ;
      else if (exact && fits(old, new Set(exact.pcs))) real = exact.q;
      else if (padQ && fp.size && fits(fresh, allowed)) real = padQ;
      else if (exact) real = exact.q;
      if (real && !this.pedal) {                         /* an old note that does not belong here lost its note off */
        const pcs = new Set(Q[real].iv.map(i => mod12(root + i)));
        for (const n of old) if (!pcs.has(mod12(n))) { list = list.filter(m => m !== n); if (t - this.epStart > 400) this.notes.delete(n); }
      }
      if (exact && padQ && real !== padQ) for (const p of pads) if (this.pads.get(p).t < this.epStart) this.doubt.add(p);   /* so did this pad */
      const now = new Set(list.map(mod12)), heard = new Set([...this.seen.keys(), ...now]);
      const mel2 = list.length < sounding.length;
      if (real && (now.size >= 3 || padQ)) got = makeChord(root, real);
      else if (now.size >= 3) {
        got = identify(now, root, root);
        if (!got && cand && [...now].every(p => allowed.has(p))) got = makeChord(root, cand);
      } else if (heard.size) {
        const use = mel2 ? now : heard;
        if (allowed && [...use].every(p => allowed.has(p)) && (padQ || this.strikes < 9 || use.size < 3)) got = makeChord(root, cand);
        else {
          got = identify(use, root, root);
          if (!got) { /* part of a chord: the simplest one that contains these notes */
            const q = QUALITIES.filter(x => [...use].every(p => x.iv.includes(mod12(p - root)))).sort((a, b) => a.iv.length - b.iv.length || a.cost - b.cost)[0];
            if (q && use.size > 1) got = makeChord(root, q.id);
          }
        }
      }
      if (got) this.lastQ = padQ || got.q;
      notes = now.size >= 3 || !got ? list : [...new Set([...this.seen.values(), ...list])].filter(n => got.pcs.includes(mod12(n))).sort((a, b) => a - b);
      if (!got && sounding.length && this.shown && t - this.epStart < 400) return this.out(this.shown, notes, bass, true, false);
    } else {
      hand = true;
      if (keyList.length > sounding.length && t - this.epStart > 30 && sounding.length) notes = keyList.slice().sort((a, b) => a - b);   /* arpeggio by hand */
      const pcs = new Set(notes.map(mod12));
      if (pcs.size >= 3) got = identify(pcs, mod12(notes[0])) || { kind: "many", name: [...pcs].map(plainNote).join(" "), pcs: [...pcs], noteNames: [...pcs].map(plainNote) };
      else if (pcs.size === 2) got = { kind: "two", iv: mod12(notes[notes.length - 1] - notes[0]), name: [...pcs].map(plainNote).join(" "), pcs: [...pcs], noteNames: [...pcs].map(plainNote) };
      else if (pcs.size === 1) got = { kind: "one", name: plainNote(notes[0]), pcs: [...pcs], noteNames: [...pcs].map(plainNote) };
    }
    return this.out(got, notes, bass, !!got, hand);
  }
  out(chord, notes, bass, live, hand) {
    const t = this.clock();
    let changed = false;
    if (chord && !sameChord(chord, this.shown)) { this.prevShown = this.shown; this.shown = chord; this.shownAt = t; changed = true; }
    if (chord && chord.kind === "chord") {
      const h = this.history[this.history.length - 1];
      const shape = notes.slice();
      if (!h || !sameChord(h.chord, chord)) {
        if (h && t - h.t < 140 && this.epStart === h.ep && this.epStart) this.history.pop();     /* a correction of the last one */
        if (!this.quiet) { this.history.push({ chord, notes: shape, bass, t, ep: this.epStart }); if (this.history.length > 8) this.history.shift(); }
      } else if (shape.length > h.notes.length && this.epStart === h.ep) h.notes = shape;
    }
    this.live = live;
    return { chord: this.shown, live, changed, notes, bass, keys: this.keys, pads: this.pads, hand, handKeys: this.pads.size ? [] : [...this.keys.keys()].sort((a, b) => a - b) };
  }
}

/* ---- the page's own small Coral37: mouse and computer keys, and the keyboard in its controller mode ----
 * It speaks the same messages as the real one, so the rest of the page needs only one way to listen. */
class Player {
  constructor(send) { this.send = send; this.pads = []; this.keys = []; this.now = new Map(); this.bass = null; this.vel = 96; }
  padDown(p, v = 100) { this.send([0x9c, p, v]); if (CHORD_PADS.includes(p)) { this.pads = this.pads.filter(x => x !== p).concat(p); this.make(); } else this.send([0x99, DRUM_OF_PAD[p], v]), this.send([0x89, DRUM_OF_PAD[p], 0]); }
  padUp(p) { this.send([0x8c, p, 0]); if (this.pads.includes(p)) { this.pads = this.pads.filter(x => x !== p); if (this.pads.length) this.make(); } }
  keyDown(k, v = 96) { this.vel = v; this.downAt = Date.now(); if (this.keys.includes(k)) this.keyUp(k); this.keys.push(k); this.send([0x9d, k, v]); this.make(k); }
  /* a very short click still lasts long enough to be heard and seen */
  tapUp(k) { const left = 70 - (Date.now() - (this.downAt || 0)); if (left > 0) setTimeout(() => this.keyUp(k), left); else this.keyUp(k); }
  keyUp(k) { if (!this.keys.includes(k)) return; this.keys = this.keys.filter(x => x !== k); this.send([0x8d, k, 0]); this.make(); }
  allUp() { for (const k of this.keys.slice()) this.keyUp(k); for (const p of this.pads.slice()) this.padUp(p); this.set([], null); }
  make(fresh) {
    if (!this.keys.length) { this.chordOn = false; return this.set([], null); }
    const q = qualityFromPads(this.pads);
    if (!q) { if (this.chordOn && fresh === undefined) return; this.chordOn = false; return this.set(this.keys, null, fresh); }
    this.chordOn = true;
    const root = this.keys[this.keys.length - 1], v = voicing(root, q);
    this.set(v.notes, v.bass);
  }
  set(notes, bass, fresh) {
    for (const n of [...this.now.keys()]) if (!notes.includes(n) || n === fresh) { this.send([0x80, n, 0]); this.now.delete(n); }
    for (const n of notes) if (!this.now.has(n)) { this.send([0x90, n, this.vel]); this.now.set(n, 1); }
    if (bass !== this.bass) { if (this.bass !== null) this.send([0x81, this.bass, 0]); if (bass !== null) this.send([0x91, bass, this.vel]); this.bass = bass; }
  }
}
/* the inversion that lies nearest to the middle of the keyboard and to the key */
function voicing(root, id) {
  const iv = Q[id].iv, centre = 60 + (root - 60) / 2;
  let best = null;
  for (let o = -24; o <= 24; o += 12) for (let r = 0; r < iv.length; r++) {
    const n = iv.map((i, k) => root + o + i + (k < r ? 12 : 0)).sort((a, b) => a - b);
    const d = Math.abs(n.reduce((s, x) => s + x, 0) / n.length - centre);
    if (!best || d < best.d - 1e-9) best = { d, notes: n };
  }
  return { notes: best.notes, bass: 31 + mod12(root - 31) };
}
const DRUM_OF_PAD = { 48: 36, 49: 38, 50: 39, 51: 42, 40: 46, 41: 47, 42: 37, 43: 56 };
