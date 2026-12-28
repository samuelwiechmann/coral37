// Tests the chord names and the note states of the teaching page. Run: node tests/core_test.mjs
import { readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
const here = dirname(fileURLToPath(import.meta.url));
const html = readFileSync(join(here, "../index.html"), "utf8");
const src = html.match(/<script id="core">([\s\S]*?)<\/script>/)[1];
const C = new Function(src + ";return {identify,makeChord,noteInChord,qualityFromPads,voiceMoves,Reader,Player,voicing,Q,QUALITIES,PAD,CHORD_PADS,mod12};")();
let n = 0, bad = 0;
const ok = (c, m) => { n++; if (!c) { bad++; console.log("FAIL " + m); } };
const eq = (a, b, m) => ok(JSON.stringify(a) === JSON.stringify(b), `${m}: got ${JSON.stringify(a)}, expected ${JSON.stringify(b)}`);
const PC = { C: 0, D: 2, E: 4, F: 5, G: 7, A: 9, B: 11 };
const pc = s => C.mod12(PC[s[0]] + (s[1] === "#" ? 1 : s[1] === "b" ? -1 : 0));
const nm = s => { const l = s.split(" ").map(pc), c = C.identify(l, l[0]); return c && c.name.replace(/♭/g, "b").replace(/♯/g, "#"); };

// 1. names from a table that was written by hand
for (const [notes, name] of [
  ["C E G", "C"], ["E G C", "C/E"], ["G C E", "C/G"], ["A C E", "Am"], ["C E A", "Am/C"], ["A C F", "F/A"], ["G B D", "G"],
  ["C Eb G", "Cm"], ["C F G", "Csus4"], ["G C D", "Gsus4"], ["C D G", "Csus2"], ["C E G A", "C6"], ["A C E G", "Am7"], ["E G A C", "Am7/E"],
  ["C Eb G A", "Cm6"], ["A C Eb G", "Am7b5"], ["G B D F", "G7"], ["B D F G", "G7/B"], ["F G B D", "G7/F"], ["C E G B", "Cmaj7"], ["B C E G", "Cmaj7/B"],
  ["D F A C", "Dm7"], ["C Eb G B", "Cm(maj7)"], ["C D E G", "Cadd9"], ["G C D E", "Cadd9/G"], ["C D Eb G", "Cmadd9"], ["C D E G Bb", "C9"], ["C D E G B", "Cmaj9"],
  ["A B C E G", "Am9"], ["C D E G A", "C6/9"], ["C F G Bb", "C7sus4"], ["B D F", "Bdim"], ["B D F G#", "Bdim7"], ["C E G#", "Caug"], ["C E Bb", "C7"],
  ["Eb G Bb", "Eb"], ["Ab C Eb", "Ab"], ["C# E G#", "C#m"], ["F# A C#", "F#m"], ["Bb D F", "Bb"], ["Bb Db F", "Bbm"], ["F# A# C#", "F#"], ["Db F Ab", "Db"], ["G# B D#", "G#m"],
  ["G B D E", "G6"], ["G C D F", "G7sus4"], ["C E G Bb Db", "C7b9"], ["C C# D", null], ["C D E F#", null], ["C D E Bb", "C9"],
]) eq(nm(notes), name, notes);
eq(C.identify([0, 4, 10], 0).noteNames.join(" "), "C E B♭", "only the notes that were played");
// 2. how the notes are written
for (const [r, q, w] of [["C", "min", "C E♭ G"], ["A", "maj", "A C♯ E"], ["Eb", "min", "E♭ G♭ B♭"], ["G", "7", "G B D F"], ["C", "7", "C E G B♭"], ["F", "min", "F A♭ C"], ["D", "9", "D E F♯ A C"],
  ["B", "maj", "B D♯ F♯"], ["C", "dim7", "C E♭ G♭ A"], ["E", "aug", "E G♯ C"], ["F", "sus4", "F B♭ C"], ["Bb", "maj7", "B♭ D F A"], ["B", "m7b5", "B D F A"]])
  eq(C.makeChord(pc(r), q).noteNames.join(" "), w, r + q);
// 3. every chord, every root, every inversion: the root and the kind are found again with the bass as the hint
for (const q of C.QUALITIES) for (let r = 0; r < 12; r++) {
  const c = C.identify(q.iv.map(i => r + i), null, r);
  ok(c && c.root === r && c.q === q.id, `hint ${r} ${q.id}`);
  for (const nn of C.makeChord(r, q.id).noteNames) ok(/^[A-G][♯♭]?$/.test(nn), `spelling ${r} ${q.id} ${nn}`);
  const s = new Set(C.makeChord(r, q.id).noteNames.map(x => x[0])); ok(s.size >= Math.min(3, q.iv.length), `letters ${r} ${q.id}`);
}
for (const q of ["maj", "min", "7", "maj7"]) for (let r = 0; r < 12; r++) for (const b of C.Q[q].iv) {
  const c = C.identify(C.Q[q].iv.map(i => r + i), C.mod12(r + b)); ok(c.root === r && c.q === q && !!c.over === b > 0, `inversion ${r} ${q} ${b}`);
}
// 4. the pads, compared with what the firmware shows in the emulator
const P = C.PAD;
for (const [p, q] of [[[P.DIM], "dim"], [[P.MIN], "min"], [[P.MAJ], "maj"], [[P.SUS], "sus4"], [[P.P6], "6"], [[P.m7], "7"], [[P.M7], "maj7"], [[P.P9], "add9"], [[P.MIN, P.m7], "m7"], [[P.MIN, P.M7], "mmaj7"],
  [[P.MIN, P.P6], "m6"], [[P.MIN, P.P9], "madd9"], [[P.MAJ, P.m7], "7"], [[P.SUS, P.m7], "7sus4"], [[P.DIM, P.m7], "m7b5"], [[P.DIM, P.P6], "dim7"], [[P.m7, P.P9], "9"], [[P.M7, P.P9], "maj9"], [[P.P6, P.P9], "69"],
  [[P.MIN, P.m7, P.P9], "m9"], [[P.MAJ, P.MIN], "min"], [[P.MIN, P.MAJ], "maj"], [[P.SUS, P.P9], "sus4add9"], [[], null]]) eq(C.qualityFromPads(p), q, "pads " + p);
// 5. stayed and moved
const mv = (a, b) => C.voiceMoves(a, b);
eq(mv([57, 60, 64], [57, 60, 65]), { stay: [57, 60], moves: [[64, 65]], gone: [], fresh: [] }, "Am to F");
eq(mv([57, 60, 65], [55, 60, 64]).moves, [[57, 55], [65, 64]], "F to C");
eq(mv([55, 60, 64], [58, 60, 64, 67]).fresh.length, 1, "one more note");
eq(mv([57, 60, 64], [53, 57, 60]), { stay: [57, 60], moves: [], gone: [64], fresh: [53] }, "a long jump is no movement");
eq(mv([], [60, 64, 67]).fresh, [60, 64, 67], "from nothing");

// 6. the simulated keyboard. s: "wait" in ms, or messages in hexadecimal digits as the emulator wrote them
class Sim {
  constructor() { this.t = 1000; this.r = new C.Reader(() => this.t); this.names = []; }
  go(...s) { for (const x of s) if (typeof x === "number") { for (let e = this.t + x; this.t < e;) { this.t = Math.min(e, this.t + 10); this.see(); } } else for (const m of x.trim().split(/\s+/)) { this.r.feed(m.match(/../g).map(h => parseInt(h, 16))); } this.t += 10; return this.see(); }
  see() { const o = this.r.read(); if (o.live && o.chord && this.names[this.names.length - 1] !== o.chord.name) this.names.push(o.chord.name); this.o = o; return o; }
}
{ // recorded: hand chord C E G, each new key strikes the old notes again
  const s = new Sim(); s.go("9D3C5A 903C5A", 20, "9D405A 803C00 903C5A 90405A", 20, "9D435A 803C00 804000 903C5A 90405A 90435A", 20);
  eq(s.names, ["C", "C E", "C"], "hand"); eq(s.o.chord.kind, "chord", "hand kind"); eq(s.o.handKeys, [60, 64, 67], "hand keys");
  s.go("8D3C00 803C00 8D4000 804000 8D4300 804300", 50); ok(!s.o.live && !s.o.notes.length, "hand ends");
}
{ // recorded: the pad changes while the key is held
  const s = new Sim(); s.go("9C2E5A AC2E6E", 20, "9D3C5A 90375A 903C5A 90405A 91245A", 60, "9C2D5A 804000 903F5A AC2D6E", 40, "8C2E00", 60); eq(s.names, ["C", "Cm"], "pad change");
  s.go("8D3C00 803700 803C00 803F00 812400", 20, "8C2D00"); ok(!s.o.live, "ends");
}
{ // recorded: legato, the common note is not sent again
  const s = new Sim(); s.go("9C2E5A", 20, "9D3C5A 90375A 903C5A 90405A 91245A", 60, "9D415A 803700 803C00 804000 903C5A 90415A 90455A 812400 91295A", 60, "8D3C00", 200, "8D4100 803C00 804100 804500 812900", 20);
  eq(s.names, ["C", "F"], "legato"); ok(!s.o.notes.length, "legato ends");
}
const ARP = "90395A,40,803900,40,903C5A,40,803C00,40,90405A,40,804000,40".split(",").map(x => /^\d\d$/.test(x) ? +x : x);
{ // recorded: arpeggio with the chord type kept, no pad held: A minor, then F minor
  const s = new Sim(); s.go("9C2D5A", 20, "8C2D00", 40, "9D395A 90395A 91215A", 40, "803900", 40, "903C5A", 40, "803C00", 40, "90405A", 40, "804000", 40, ...ARP, ...ARP, ...ARP, ...ARP, "90395A", 40,
    "9D355A 812100 91295A", 40, "803900", 40, "90385A", 40, "803800", 40, "903C5A", 40, "803C00", 40, "90355A", 40, "803500", 40, "90385A", 40, "803800");
  eq(s.names, ["Am", "Fm"], "arpeggio is steady"); eq(s.r.history.length, 2, "arpeggio history");
}
{ // recorded: arpeggio by hand
  const s = new Sim(); s.go("9D3C5A 903C5A 9D405A 9D435A 803C00", 40, "90405A", 40, "804000", 40, "90435A", 40, "804300", 40, "903C5A", 40, "803C00", 40, "90405A", 40, "804000", 40); eq(s.names.filter(x => x !== "C"), [], "arpeggio by hand");
}
{ // arpeggio from the recorder with an unknown chord type: G7, without any key or pad
  const s = new Sim(); s.go("91215A 90395A", 60, "803900", 20, "903C5A", 60, "803C00", 20, "90405A", 60, "804000", 20); eq(s.names[s.names.length - 1], "Am", "arpeggio without hands");
  s.go("812100 911F5A 90375A", 50, "803700", 10, "903B5A", 50, "803B00", 10, "903E5A", 50, "803E00", 10, "90415A", 50, "804100", 10, ...Array(3).fill(["90375A", 50, "803700", 10, "903B5A", 50, "803B00", 10, "903E5A", 50, "803E00", 10, "90415A", 50, "804100", 10]).flat());
  eq(s.names[s.names.length - 1], "G7", "G7 without hands");
}
{ // recorded: the recorder plays A minor and F, and a melody on top does not change the name
  const s = new Sim(); s.go("903964 903C64 904064 912164", 200, "9D475A 90475A", 200, "8D4700 804700", 100, "803900 803C00 804000 812100", 30, "903564 903964 903C64 912964", 300); eq(s.names, ["Am", "F"], "melody over the recorder");
}
{ // recorded: the pedal keeps C, then G is played over it
  const s = new Sim(); s.go("BD407F", "9C2E5A", 20, "9D3C5A 90375A 903C5A 90405A 91245A", 20, "8D3C00", 200, "9D375A 803700 90375A 903B5A 903E5A 812400 911F5A", 200); ok(s.o.live, "pedal sounds");
  s.go("8D3700", 100, "BD4000 803700 803B00 803C00 803E00 804000 811F00", 20); ok(!s.o.live, "pedal ends");
}
{ // a lost note off in the chord: the next chord is right, and the note goes away
  const s = new Sim(); s.go("9C2E5A", 20, "9D3C5A 90375A 903C5A 90405A 91245A", 200, "8D3C00 803700 803C00 812400", 100, "9D415A 903C5A 90415A 90455A 91295A", 500); eq(s.names, ["C", "F"], "lost note off, next name"); ok(!s.r.notes.has(64), "lost note off is dropped");
}
{ // lost note offs of a hand chord and of keys
  const s = new Sim(); s.go("9D3C5A 903C5A 9D405A 90405A 9D435A 90435A", 100, "8D3C00 8D4000 8D4300 803C00 804300", 900); eq(s.r.notes.size, 0, "lost note off by hand");
  s.go("9D3C5A 903C5A", 50, "803C00", 3000); eq(s.r.keys.size, 0, "lost key");
  s.go("9D3C5A 903C5A 9D3C00 903C00", 30); ok(!s.o.live && !s.r.keys.size, "velocity 0 ends a note");
}
{ // a pad whose note off was lost does not spoil later chords
  const s = new Sim(); s.go("9C2E5A", 20, "9D3C5A 90375A 903C5A 90405A 91245A", 100, "8D3C00 803700 803C00 804000 812400", 50, "9D395A 90395A 903C5A 90405A 91215A", 300); eq(s.names[s.names.length - 1], "Am", "lost pad");
}
{ // the mode changes while notes sound
  const s = new Sim(); s.go("9C2E5A 9D3C5A 90375A 903C5A 90405A 91245A", 50, "BD0301", 20); ok(!s.r.notes.size && !s.r.keys.size && !s.r.pads.size && !s.o.live, "mode change clears"); eq(s.r.mode, 1, "mode 1"); s.go("BD0300", 20); eq(s.r.mode, 0, "mode 0");
  s.go("9D3C5A 903C5A BD0300", 10); ok(s.o.live, "the same mode again clears nothing");
}
{ // quick changes: the page's own player, random hands, 400 chords; then everything is let go
  let seed = 7; const rnd = k => (seed = (seed * 1103515245 + 12345) & 0x7fffffff) % k; let wrong = 0, total = 0;
  for (const drop of [0, 3]) {
    const s = new Sim(), pl = new C.Player(m => { if (drop && (m[0] & 0xf0) === 0x80 && rnd(100) < drop) return; s.r.feed(m); });
    for (let i = 0; i < 400; i++) {
      const p = [[P.MAJ], [P.MIN], [P.SUS], [P.DIM], [P.m7], [P.M7], [P.MIN, P.m7], [P.P9], [P.P6]][rnd(9)], k = 48 + rnd(37);
      p.forEach(x => pl.padDown(x)); pl.keyDown(k); s.t += 15; s.see(); s.t += 40 + rnd(60); s.see();
      const want = C.makeChord(C.mod12(k), C.qualityFromPads(p)).name; total++; if (!s.o.chord || s.o.chord.name !== want) { wrong++; if (!drop) console.log("quick", want, s.o.chord && s.o.chord.name); }
      pl.keyUp(k); p.forEach(x => pl.padUp(x)); s.t += 10; s.see();
    }
    pl.allUp(); for (let i = 0; i < 1300; i++) { s.t += 50; s.see(); }
    ok(!s.r.notes.size && !s.r.bass.size && !s.r.keys.size && !s.r.pads.size, "nothing hangs, lost " + drop);
    console.log(`quick changes, ${drop} % of the note offs lost: ${wrong} of ${total} names wrong`); ok(wrong <= (drop ? total * .08 : 0), "quick changes " + drop); wrong = total = 0;
  }
}
console.log(bad ? `${bad} of ${n} checks failed` : `all ${n} checks passed`); process.exit(bad ? 1 : 0);
