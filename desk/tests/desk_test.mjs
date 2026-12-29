// node desk/tests/desk_test.mjs     The program behind the page and the USB link. No browser, about 20 seconds.
import { engine } from "./engine.mjs"; import { createRequire } from "node:module"; import { readFileSync } from "node:fs";
const src = readFileSync(new URL("../src/link.js", import.meta.url), "utf8"), mod = { exports: {} }; new Function("module", src)(mod); const { Link, Plain, lateness } = mod.exports;
const { Music } = (() => { const m = { exports: {} }; new Function("module", readFileSync(new URL("../src/music.js", import.meta.url), "utf8"))(m); return m.exports; })();
let bad = 0, n = 0; const ok = (c, t, x = "") => { n++; if (!c) bad++; if (!c || !ok.quiet) console.log(c ? "ok  " : "FAIL", t, x); };
const cases = [];

cases.push(async function delay() {
  const e = await engine(), t = []; e.ms(2500); e.x.desk_knob(0, 40); e.ms(200);
  for (let i = 0; i < 40; i++) {
    e.ms(1500 + (i * 7) % 15); const f = i % 2 ? ["desk_pad", 4] : ["desk_key", 12 + i % 12]; let base = 0; for (let k = 0; k < 8; k++) for (const v of e.render(128)[0]) base = Math.max(base, Math.abs(v));
    e.x[f[0]](f[1], 110); let at = -1; for (let q = 0; q < 60 && at < 0; q++) { const l = e.render(128)[0]; const j = l.findIndex((v) => Math.abs(v) > base * 1.5 + .0008); if (j >= 0) at = q * 128 + j; } t.push(at / 44.1); e.ms(200); e.x[f[0]](f[1], 0);
  }
  const s = [...t].sort((a, b) => a - b); ok(s[0] >= 0 && s[39] < 12, "a key or a pad sounds within 12 ms inside the program", `middle ${s[20].toFixed(1)} ms, longest ${s[39].toFixed(1)} ms`);
});
cases.push(async function load() {
  const e = await engine(); e.ms(2500); e.x.web_smk_pad(2, 100); for (const k of [0, 4, 7, 12, 16, 19]) e.x.desk_key(k, 100); e.x.web_smk_button(16, 1); e.ms(50); e.x.web_smk_button(16, 0); const c = [];
  for (let i = 0; i < 6000; i++) { const t = performance.now(); e.render(128); if (i % 9 === 0) e.state(); c.push(performance.now() - t); e.midiOut(); }
  c.sort((a, b) => a - b); ok(c[5940] < 1.0, "a block of 2.9 ms is ready in time while a chord and a rhythm play", `middle ${c[3000].toFixed(3)} ms, 99 % under ${c[5940].toFixed(3)} ms, longest ${c[5999].toFixed(2)} ms`);
});
// the same presses at the same moments with the link between: "kb" is the keyboard, "pg" the page
async function pair() { const kb = await engine(), pg = await engine(), link = new Link(); const pump = () => { for (const p of kb.midiOut()) for (const [f, a, b] of link.read([p >> 8 & 255, p >> 16 & 255, p >> 24 & 255])) pg.x[f](a, b); pg.midiOut(); }; const go = (ms) => { for (let i = 0; i < ms; i += 5) { kb.x.web_step(5); while (kb.x.web_avail() > 500) kb.x.web_render(400); pump(); pg.x.web_step(5); while (pg.x.web_avail() > 500) pg.x.web_render(400); } }; go(2500); return { kb, pg, link, go }; }
/* (not compared: the lights, and with them the steps of the round. A note close to the edge of a step can fall on the other side) */
const same = (a, b) => { const x = a.state(), y = b.state(); for (const s of [x, y]) { delete s.rgb; delete s.round; s.leds[17] = 0; } const p = JSON.stringify(x), q = JSON.stringify(y); return p === q ? "" : Object.keys(x).filter((k) => JSON.stringify(x[k]) !== JSON.stringify(y[k])).map((k) => k + ": " + JSON.stringify(x[k]) + " / " + JSON.stringify(y[k])).join("; ").slice(0, 700); };
function rng(s) { return (k) => { s = (Math.imul(s, 1664525) + 1013904223) >>> 0; return Math.floor(s / 4294967296 * k); }; }
for (let seed = 1; seed <= 8; seed++) cases.push(async function session() {
  const { kb, pg, go } = await pair(), r = rng(seed * 977), x = kb.x; let steps = 0, first = "";
  for (let i = 0; i < 4; i++) x.web_smk_fader(i, 127 - i * 20); go(300);
  for (let i = 0; i < 160 && !first; i++) {
    const w = r(10), k = r(37), p = r(16);
    if (w < 3) { x.web_smk_key(k, 30 + r(90)); go(40 + r(200)); x.web_smk_key(k, 0); }
    else if (w < 5) { x.web_smk_pad(p, 40 + r(80)); go(60 + r(200)); x.web_smk_pad(p, 0); }
    else if (w < 7) x.web_smk_enc(r(8), r(2) ? 1 + r(2) : -1 - r(2));
    else if (w < 8) x.web_smk_fader(r(4), r(128));
    else { const b = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 13, 14, 15, 16, 17][r(17)]; x.web_smk_button(b, 1); go(50 + r(80)); x.web_smk_button(b, 0); }
    go(120); steps++; if (i % 8 === 7) { go(1800); let d = same(kb, pg); if (d) { go(40); d = same(kb, pg); } /* (a note can end a moment later there) */ if (d) first = `after step ${i}: ${d}`; }
  }
  /* (GLOBE has the switch MIDI OUT: off, a keyboard says nothing, and the page cannot follow) */
  if (first) { const e = kb; if (e.state().mode !== "GLOBAL") { x.web_smk_button(12, 1); go(60); x.web_smk_button(12, 0); go(200); x.web_smk_button(10, 1); go(60); x.web_smk_button(10, 0); go(200); } for (let i = 0; i < 24 && kb.state().knobs[4][0] !== "MIDI OUT"; i++) { x.web_smk_button(3, 1); go(60); x.web_smk_button(3, 0); go(100); } const m = kb.state().knobs[4]; if (m[0] === "MIDI OUT" && m[1] === "Off") { console.log(`     session ${seed} switched MIDI OUT off at that point`); first = ""; } }
  ok(!first, `random session ${seed}: the page does what the keyboard does (${steps} steps)`, first);
});
cases.push(async function controller() {
  const { kb, pg, go, link } = await pair(), x = kb.x, btn = (b) => { x.web_smk_button(b, 1); go(60); x.web_smk_button(b, 0); go(120); };
  btn(11); ok(link.mode === 1, "BT on the keyboard: the page knows it"); ok(pg.state().mode === "home", "the page plays on");
  const loud = () => { let m = 0; for (let i = 0; i < 40; i++) { for (const v of pg.render(128)[0]) m = Math.max(m, Math.abs(v)); } return m; };
  go(500); x.web_smk_key(12, 100); go(60); ok(loud() > .002, "a key sounds in the page while the keyboard itself is silent"); x.web_smk_key(12, 0); go(200);
  btn(5); btn(5); x.web_smk_key(12, 100); go(60); ok((pg.x.desk_state(), pg.state().leds[5]) === 1 && [...link.held.values()].includes(12), "OCTAVE twice: the same key, moved only once"); x.web_smk_key(12, 0); go(200); btn(4); btn(4);
  const t = () => pg.state().knobs[7][1], a = t(); x.web_smk_enc(7, 5); go(400); ok(t() === parseInt(a) + 5 + " BPM", "a knob in controller mode turns by its clicks", a + " to " + t());
  x.web_smk_enc(7, -60); go(2500); const b = parseInt(t()); x.web_smk_enc(7, -3); go(400); ok(parseInt(t()) < b, "also past the end of its range", b + " to " + t());
  btn(12); ok(link.mode === 0, "PATCH: playing again");
});
cases.push(async function late() {
  const hit = async (comp, what, D = 200) => { const e = await engine(), x = e.x; e.ms(2500); for (let i = 0; i < 4; i++) x.desk_fader(i, i === 3 ? 127 : 0); x.desk_late_ms(comp ? D : 0); x.web_smk_button(17, 1); e.ms(60); x.web_smk_button(17, 0); e.ms(400);
    const step = 300, tap = (ms, f, a) => { x[f](a, 100); e.ms(40); x[f](a, 0); e.ms(ms - 40); };          /* 100 bpm: a step is 300 ms */
    tap(step * 8 + D, what === "key" ? "desk_key" : "desk_pad", what === "key" ? 12 : 4);                       /* the first starts it; then one round later the player hits step 4, D late */
    e.ms(step * 3); x[what === "key" ? "desk_key" : "desk_pad"](what === "key" ? 16 : 5, 100); e.ms(40); x[what === "key" ? "desk_key" : "desk_pad"](what === "key" ? 16 : 5, 0); e.ms(100);
    const s = e.state(); return s; };
  const lit = (s) => s.rgb.map((c, i) => [c, i]).filter(([c, i]) => (i % 8) < 4 && ((c >> 16 & 255) !== (c & 255) || (c >> 8 & 255) !== (c & 255))).map(([, i]) => (i > 7 ? i - 4 : i) + 1).sort().join();
  const a = lit(await hit(true, "key")), b = lit(await hit(false, "key")); ok(a === "1,4" && b === "1,5", "the round: a note played 200 ms late lands on the step that was heard", `with ${a}, without ${b}`);
  const c = lit(await hit(true, "key", 294)); ok(c === "1,4", "294 ms late too", c);
  /* a drum in the round is only heard: how loud each step is, two rounds later */
  const drum = async (comp) => { const e = await engine(), x = e.x, D = 294, hit = (p) => { x.desk_pad(p, 100); e.ms(40); x.desk_pad(p, 0); }; e.ms(6500); for (let i = 0; i < 4; i++) x.desk_fader(i, i === 3 ? 127 : 0); x.desk_late_ms(comp ? D : 0); x.web_smk_button(17, 1); e.ms(60); x.web_smk_button(17, 0); e.ms(400);
    hit(4); e.ms(2400 * 2 + 900 + D - 40); hit(5); e.ms(2400 * 2 - 900 - D - 40); return Array.from({ length: 8 }, () => { let q = 0; for (let i = 0; i < 30; i++) for (const c of e.render(441)) for (const v of c) q += v * v; return q; }); };
  const top = (l) => l.map((v, i) => [v, i + 1]).sort((p, q) => q[0] - p[0]).slice(0, 2).map((p) => p[1]).sort().join(), k = top(await drum(true)), k0 = top(await drum(false)); ok(k === "1,4" && k0 === "1,5", "and a drum", `with ${k}, without ${k0}`);
  /* the same in the sequencer: a take played late, against one played in time */
  const take = async (D, comp) => { const e = await engine(), x = e.x, btn = (b) => { x.web_smk_button(b, 1); e.ms(60); x.web_smk_button(b, 0); e.ms(200); }; e.ms(6500); x.desk_late_ms(comp ? D : 0); btn(15); btn(17); for (let i = 0; i < 100 && !e.state().seq.rec; i++) e.ms(20); while (e.state().seq.count) e.ms(5);
    e.ms(1200 + D); x.desk_key(16, 100); x.desk_pad(4, 100); e.ms(120); x.desk_key(16, 0); x.desk_pad(4, 0); e.ms(2600 - D); btn(17); e.ms(300); if (e.state().leds[16]) btn(16); const see = () => { btn(13); btn(7); const p = e.state().rgb.join(); btn(7); btn(13); return p; };   /* (NOTE REPEAT: all 16 steps of Drums) */
    const row = [see()]; for (let i = 0; i < 4; i++) { x.desk_knob(1, 1); e.ms(150); row.push(see()); } return row.join("|"); };
  const [t0, t1, t2] = await Promise.all([take(0, false), take(294, true), take(294, false)]); ok(t0 === t1 && t0 !== t2, "the sequencer: a take played 294 ms late is the same as one in time; without the correction it is not");
});
cases.push(async function labels() {
  const e = await engine(), x = e.x, st = () => e.state(), btn = (b) => { x.web_smk_button(b, 1); e.ms(60); x.web_smk_button(b, 0); e.ms(150); }; e.ms(2500);
  const turn = (where) => { for (let i = 0; i < 8; i++) { const a = st().knobs[i]; if (!a[0]) continue; x.desk_knob(i, 1); e.ms(100); let b = st().knobs[i]; if (b[1] === a[1]) { x.desk_knob(i, -2); e.ms(100); b = st().knobs[i]; } if (a[1]) ok(b[0] === a[0] && b[1] !== a[1], `${where}, knob ${i + 1} "${a[0]}": its value follows`, `${a[1]} to ${b[1]}`); } };
  ok.quiet = true; btn(8); turn("first set"); btn(0); turn("second set"); btn(0); btn(14); ok(st().mode === "EFFECTS", "FX opens", st().mode); turn("FX"); btn(14); x.desk_knob(3, -3); e.ms(200); btn(13); ok(st().mode === "SOUND", "PARA opens", st().mode); ok(st().pads[0][0] !== "DIM", "the sound editor: the pads are its sections", st().pads[0][0]); btn(13); btn(17); ok(st().mode === "round" && st().pads[15][0] === "STAY" && st().faders[1][0] === "Long", "the round's names"); turn("round"); btn(17);
  for (let i = 0; i < 4; i++) { const a = st().faders[i]; if (!a[0]) continue; for (const v of [30, 90]) { x.desk_fader(i, v); e.ms(120); const b = st().faders[i]; ok(b[0] === a[0] && Math.abs(parseInt(b[1]) - v * 100 / 127) < 2.5, `fader ${i + 1} "${a[0]}"`, b[1] + " for " + v); } } ok.quiet = false;
  btn(1); ok(st().faders.map((f) => f[0]).join() === "Chords volume,Bass volume,Drums volume,", "FADER BANK: the volumes");
  let ok54 = false; for (let i = 0; i < 60 && !ok54; i++) { x.desk_knob(3, st().sound === "GRAND PIANO" ? 1 : 1); e.ms(60); ok54 = st().sound === "CAT"; } ok(ok54 && st().pads[13][0] === "MEW" && st().pads[4][0] === "KICK", "the cat: four of the pads show its calls, four are drums", st().pads.map((p) => p[0]).join(" "));
  btn(15); const s0 = st().knobs; x.desk_knob(1, 1); e.ms(60); x.desk_knob(2, 1); e.ms(60); const s1 = st().knobs; x.desk_knob(3, 1); e.ms(60); const s2 = st().knobs; ok(s0[1][0] === "Row" && s0[3][0] === "Sound" && s0[2][1] === "A" && s1[1][1] === "Bass" && s1[3][0] === "Sound" && s1[2][1] === "B" && s2[1][1] === "Bass" && s2[3][1] !== s1[3][1], "the sequencer: K2 the row, K3 the pattern, K4 the sound", s1.slice(1, 4).join(" "));
});
cases.push(async function keeps() {
  const e = await engine(); e.ms(2500); e.x.desk_knob(3, -4); e.ms(5000); const s = e.state().sound, f = await engine(undefined, e.flash()); f.ms(2500); ok(s !== "GRAND PIANO" && f.state().sound === s, "opened again: the sound that was left", s);
});
cases.push(async function music() {
  const asks = (e) => async (cmd, a) => { const x = e.x, b = [0x7d, 0x46, 0x4c, cmd, ...a]; new Uint8Array(x.memory.buffer, x.desk_sx(), b.length).set(b); const n = x.desk_sx_run(b.length); return Array.from(new Uint8Array(x.memory.buffer, x.desk_sx_out(), n)).slice(5, -1); };
  const a = await engine(), x = a.x, btn = (e, b) => { e.x.web_smk_button(b, 1); e.ms(60); e.x.web_smk_button(b, 0); e.ms(150); }; a.ms(2500);
  btn(a, 15); btn(a, 17); a.ms(2350); for (const [k, p] of [[12, 4], [16, 5], [19, 7]]) { x.desk_key(k, 100); x.desk_pad(p, 100); a.ms(300); x.desk_key(k, 0); x.desk_pad(p, 0); a.ms(200); } btn(a, 17); a.ms(300); btn(a, 16); x.desk_knob(5, 2); btn(a, 6); a.ms(300);
  const loud = (e) => { let m = 0; for (let i = 0; i < 700; i++) for (const v of e.render(128)[0]) m = Math.max(m, Math.abs(v)); return m; }, row = (e) => e.state().knobs[5].join(" ");
  const file = JSON.stringify(await Music.save(asks(a))), l = Music.read(file); ok(l.filter((o) => o.id >= 50 && o.id < 56 && o.size).length >= 1 && !l.some((o) => o.id === 30), "the music of the keyboard, read into a file", file.length + " letters");
  const b = await engine(); b.ms(2500); btn(b, 15); const was = row(b); ok(await Music.load(asks(b), l) === 0, "a file put into another one"); const c = await engine(undefined, b.flash()); c.ms(2500); btn(c, 15);
  ok(row(c) === row(a) && row(a) !== was && c.state().leds[6] === 1, "started again: the row's sound and its arpeggio are there", `${was} to ${row(c)}`); const still = loud(c); c.x.desk_volume(50); btn(c, 16); const play = loud(c); ok(still < .0005 && play > .02, "and SEQ PLAY plays the pattern", still.toFixed(5) + " to " + play.toFixed(3));
  let e1 = ""; try { Music.read(file.replace(/"data":"[^"]{4}/g, '"data":"Bxyz')); } catch (e) { e1 = e.message; } let e2 = ""; try { Music.read("{}"); } catch (e) { e2 = e.message; } ok(/damaged/.test(e1) && /not a music/.test(e2), "a damaged file and a strange one are refused before anything is written", e1 + " " + e2);
  const w = new DataView(Music.wav([[new Float32Array([0, 1]), new Float32Array([-1, .5])]], 44100)); ok(w.byteLength === 52 && w.getInt16(46, true) === -32767 && w.getInt16(48, true) === 32767, "a sound file: both sides in turn");
});
cases.push(async function volume() {
  const e = await engine(); let good = true; for (const p of [0, 12, 50, 77, 100]) { e.x.desk_volume(p); e.ms(60); good &&= e.state().knobs[0][1] === p + "%"; } ok(good, "the page's own volume at the start");
});
cases.push(async function drums() {
  const hit = async (round, pads, vel = 60) => { const e = await engine(), x = e.x, btn = (b) => { x.web_smk_button(b, 1); e.ms(60); x.web_smk_button(b, 0); e.ms(150); }; e.ms(2500);
    if (pads) { btn(10); if (e.state().knobs[5][0] !== "PADS") return e.state().knobs[5][0]; x.desk_knob(5, pads); e.ms(100); const v = e.state().knobs[5][1]; btn(10); hit.said = v; }
    x.desk_fader(3, 127); if (round) btn(17); else x.desk_fader(3, 0); e.ms(400); x.desk_pad(4, vel); let m = 0; for (let i = 0; i < 80; i++) for (const v of e.render(128)[0]) m = Math.max(m, Math.abs(v)); return m; };
  const a = await hit(0), b = await hit(1); ok(Math.abs(a / b - 1) < .1, "the round's drums are as loud as the others, with fader 4 at the top", (20 * Math.log10(b / a)).toFixed(1) + " dB");
  const d = await hit(0, 0, 14), c = await hit(0, 1, 14); ok(c > d * 1.1 && hit.said === "Feather", "GLOBE, PADS: one step lighter, the same hit is louder", hit.said + " " + (20 * Math.log10(c / d)).toFixed(1) + " dB");
});
cases.push(async function off() {
  const e = await engine(); e.ms(2500); e.x.desk_knob(0, 30); for (const k of [3, 7, 10]) e.x.desk_key(k, 100); e.x.desk_pedal(1); e.x.desk_bend(4000); e.ms(800); e.x.desk_all_off(); e.ms(9000); let m = 0; for (const v of e.render(1024)[0]) m = Math.max(m, Math.abs(v)); ok(m < .001, "the cable is pulled while keys and pedal are down: silence", m.toFixed(5));
});
cases.push(async function tapping() {
  const c = Array.from({ length: 20 }, (_, i) => i * 700), r = rng(5), t = (d, w) => c.map((x) => x + d + r(w) - w / 2);
  for (const d of [15, 90, 180, 320]) ok(Math.abs(lateness(c, t(d, 50), 700) - d) < 16, `the delay test finds ${d} ms`, lateness(c, t(d, 50), 700)); ok(lateness(c, t(100, 690), 700) === null && lateness(c, [5], 700) === null, "and refuses what is uneven or too little");
});
cases.push(async function plain() {
  const j = (x) => JSON.stringify(x), p = new Plain(), r = (...m) => p.read(m);
  ok(j(r(0x90, 60, 90)) === '[["desk_key",12,90]]' && j(r(0x80, 60, 0)) === '[["desk_key",12,0]]', "other firmware: a key"); ok(r(0x99, 36, 90)[0][0] !== "desk_pad" && (r(0x89, 36, 0), r(0x90, 60, 0)).length === 0, "nothing hangs, and a pad is not guessed");
  p.reset(); p.learn("pad", 16); for (let i = 0; i < 16; i++) { r(0x99, 36 + i, 80); r(0x99, 36 + i, 0); } ok(p.asks.got === 16, "sixteen pads shown");
  p.learn("knob", 8); for (let i = 0; i < 8; i++) for (let q = 0; q < 9; q++) r(0xb0, 70 + i, i === 7 ? 1 : i === 6 ? 65 : 20 + q); ok(p.asks.got === 8, "eight knobs shown");
  p.learn("fader", 4); for (let i = 0; i < 4; i++) for (const v of [3, 9, 20]) r(0xb0, 20 + i, v); r(0xb0, 70, 40); ok(p.asks.got === 4, "four faders shown, a knob in between changes nothing"); p.learn(null);
  const q = new Plain(JSON.parse(j(p.map))), u = (...m) => j(q.read(m)); ok(u(0x99, 44, 70) === '[["desk_pad",8,70]]' && u(0xa9, 44, 50) === '[["desk_press",8,50]]' && u(0xd9, 33) === '[["desk_press",8,33]]', "kept: a pad and its pressure");
  ok(u(0xb0, 21, 99) === '[["desk_fader",1,99]]' && u(0xb0, 77, 1) === '[["desk_knob",7,1]]' && u(0xb0, 77, 127) === '[["desk_knob",7,-1]]' && u(0xb0, 76, 65) === '[["desk_knob",6,1]]' && u(0xb0, 76, 62) === '[["desk_knob",6,-2]]', "faders, and knobs that say how far they went");
  ok(u(0xb0, 70, 60) === "[]" && u(0xb0, 70, 61) === '[["desk_knob",0,1]]' && u(0xb0, 70, 59) === '[["desk_knob",0,-2]]' && (u(0xb0, 70, 126), u(0xb0, 70, 127), u(0xb0, 70, 127)) === '[["desk_knob",0,1]]', "knobs that say where they stand, also at the end");
  ok(u(0xe0, 0, 64) === '[["desk_bend",0]]' && u(0xb0, 1, 9) === '[["desk_mod",9]]' && u(0xb0, 64, 127) === '[["desk_pedal",1]]', "wheels and pedal");
  /* the pitch: OCTAVE in the page follows the keyboard, and no key stays down */
  const e = await engine(); e.ms(2500); const go = (m) => { for (const [f, a, b] of q.read(m)) { e.x[f](a, b); e.ms(30); } }; e.midiOut(); const heard = (n) => { go([0x90, n, 100]); e.ms(60); const on = e.midiOut().filter((x) => (x >> 8 & 255) === 0x90 && x >>> 24).map((x) => x >> 16 & 255); go([0x80, n, 0]); e.ms(60); return on; };
  const want = [48, 84, 91, 108, 60, 40, 24, 72], got = want.map(heard); ok(got.every((g, i) => g.length === 1 && g[0] === want[i]), "every octave of the keyboard sounds at its own pitch", j(got));
});
const part = process.argv[2]; for (const f of cases) if (!part || f.name === part || part === "rest" && f.name !== "session") await f();
console.log(bad ? `${bad} of ${n} FAILED` : `all ${n} checks passed`); process.exit(bad ? 1 : 0);
