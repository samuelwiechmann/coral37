// node desk/tests/rows_test.mjs [coral37.wasm]     The sequencer's rows: K4 the sound, the faders for the row marked, what is kept; GLOBE's page. No browser, about 30 seconds.
import { pathToFileURL } from "node:url"; import { engine } from "./engine.mjs";
const url = process.argv[2] ? pathToFileURL(process.argv[2]) : undefined, LOUD = process.argv.includes("--loud"); let n = 0, bad = 0;
const ok = (c, t, m = "") => { n++; bad += !c; console.log(c ? "ok  " : "FAIL", t, m); };
const GLOBE = 10, PATCH = 12, PARA = 13, SEQ = 15, PLAY = 16, REC = 17, KICK = 4, SNARE = 5;
const start = async (flash) => {
  const e = await engine(url, flash), x = e.x; e.ms(6500);
  const u = { e, x, st: () => e.state(), ms: (t) => e.ms(t), btn: (b) => { x.web_smk_button(b, 1); e.ms(60); x.web_smk_button(b, 0); e.ms(300); }, kn: (k, d) => { x.desk_knob(k - 1, d); e.ms(80); }, fa: (i, v) => { x.desk_fader(i, v); e.ms(80); },
    lv(t = 4400) { let a = 0, m = 0, d = 0, l = 0; for (let i = 0; i < t * 44.1 / 128; i++) for (const v of e.render(128)[0]) a += v * v, d += (v - l) ** 2, l = v, m++; return [10 * Math.log10(a / m + 1e-12), 10 * Math.log10(d / (a + 1e-12) + 1e-12)]; },
    faders: () => e.state().faders.map((f) => f.join(" ")), take(drums, chord) { u.btn(SEQ); u.btn(REC); while (e.state().seq.count) e.ms(10); e.ms(30); if (chord) for (const k of [12, 16, 19]) x.desk_key(k, 100); if (drums) for (let i = 0; i < 4; i++) { const p = i & 1 ? SNARE : KICK; x.desk_pad(p, 110); e.ms(60); x.desk_pad(p, 0); e.ms(400); } else e.ms(1500); for (const k of [12, 16, 19]) x.desk_key(k, 0); u.btn(REC); e.ms(2500); if (!e.state().seq.play) u.btn(PLAY); e.ms(4000); } };
  if (!flash) u.btn(PATCH), e.ms(800); x.desk_volume(80); return u; };
const near = (a, b, d) => Math.abs(a - b) < d;
// GLOBE's page
const a = await start(); a.btn(GLOBE); for (let i = 0; i < 3; i++) a.kn(2, 1); const page = a.st().knobs[1][1]; a.btn(GLOBE); a.btn(PATCH); a.ms(500); a.btn(GLOBE); ok(page === "Play" && a.st().knobs[1][1] === page, "GLOBE opens on the page it was left on, after PATCH too", page); a.ms(8000);
{ const b = await start(a.e.flash()); b.btn(GLOBE); ok(b.st().knobs[1][1] === page, "and after a restart", b.st().knobs[1][1]); } a.btn(GLOBE);
// K4 on the sequencer
a.btn(SEQ); const s0 = a.st().knobs[3]; a.kn(4, 3); const s1 = a.st().knobs[3]; ok(s0[0] === "Sound" && s0[1] !== s1[1] && a.st().seq.trk === 0, "K4 changes the sound of the row", `${s0[1]} to ${s1[1]}`);
const px = () => new Uint16Array(a.x.memory.buffer, a.x.web_fb(), 57600).slice(200 * 240, 212 * 240).join(); const open = px(); a.ms(1700); ok(px() !== open, "the list is gone a moment later"); a.kn(2, 1); ok(a.st().seq.trk === 1, "K2 marks the row"); a.kn(2, -1);
// each row, each pattern its own
for (const i of [0, 1, 3]) a.fa(i, 1); a.fa(0, 100); const f1 = a.faders(); a.kn(2, 1); const f2 = a.faders(); ok(/^Chords FLT 77%/.test(f1[0]) && /^Bass FLT 0%/.test(f2[0]) && f2[2].startsWith("Phaser"), "a fader is the marked row's", `${f1[0]} / ${f2[0]}`);
a.kn(2, -1); a.kn(3, 1); ok(/^Chords FLT 0%/.test(a.faders()[0]), "another pattern has its own"); a.kn(3, -1); ok(/^Chords FLT 77%/.test(a.faders()[0]), "and the first one keeps it");
a.btn(SEQ); ok(a.faders()[0].startsWith("Filter 0%"), "outside the sequencer the faders are for everything", a.faders()[0]);
// what is heard, all at once in several programs
const play = async (drums, chord, row, set = {}) => { const u = await start(); u.take(drums, chord); if (row) u.kn(2, row); for (const [i, v] of Object.entries(set)) u.fa(+i, v); u.ms(4400); return [...u.lv(), u]; };
const ALL = { 0: 127, 1: 127, 3: 127 };
const d0 = await play(1, 0, 0), d1 = await play(1, 0, 0, ALL), d2 = await play(1, 0, 3, ALL), c0 = await play(0, 1, 0), c1 = await play(0, 1, 3, ALL), c2 = await play(0, 1, 0, { 0: 127 }), c3 = await play(0, 1, 0, { 1: 127 }), c4 = await play(0, 1, 0, { 3: 127 });
const say = (...v) => v.map((q) => `${q[0].toFixed(1)}/${q[1].toFixed(1)}`).join("  ");
ok(d0[0] > -50 && near(d0[0], d1[0], 0.3) && near(d0[1], d1[1], 0.3), "the drums stay as they are under the chords' effects", say(d0, d1)); ok(!near(d0[1], d2[1], 1), "and change with their own", say(d2));
ok(c0[0] > -60 && near(c0[0], c1[0], 0.5) && near(c0[1], c1[1], 0.5), "the chords stay as they are under the drums' effects", say(c0, c1)); ok(c2[1] < c0[1] - 4, "the filter makes the chords darker", say(c0, c2)); ok(!near(c3[0], c0[0], 0.5) && near(c3[0], c0[0], 5), "the distortion, about as loud", say(c0, c3)); ok(c4[0] > c0[0], "the reverb", say(c0, c4));
{ const u = c3[2]; u.ms(3000); u.btn(PLAY); u.ms(9000); const v = await start(u.e.flash()); v.btn(SEQ); ok(/DST 100%/.test(v.faders()[1]) && v.st().seq.full[0], "kept over a restart, with the pattern", v.faders()[1]); }
if (LOUD) for (const t of [0, 1, 2, 4, 6, 9]) { const r = []; for (const set of [{}, { 1: 30 }, { 1: 64 }, { 1: 127 }, { 0: 64 }, { 0: 127 }, { 3: 64 }, { 3: 127 }]) { const u = await start(); u.btn(SEQ); u.kn(4, 1); for (let i = 1; i < t * 8; i++) u.kn(4, 1); const nm = u.st().knobs[3][1]; u.btn(SEQ); u.btn(SEQ); if (u.st().mode !== "SEQUENCER") u.btn(SEQ); u.x.web_smk_button; r.nm = nm; u.btn(REC); while (u.st().seq.count) u.ms(10); for (const k of [12, 16, 19]) u.x.desk_key(k, 100); u.ms(1500); for (const k of [12, 16, 19]) u.x.desk_key(k, 0); u.btn(REC); u.ms(2500); if (!u.st().seq.play) u.btn(PLAY); for (const [i, v] of Object.entries(set)) u.fa(+i, v); u.ms(6000); r.push(u.lv()[0].toFixed(1)); } console.log(r.nm.padEnd(14), "clean", r[0], "| dist 30 64 127:", r.slice(1, 4).join(" "), "| filter 64 127:", r.slice(4, 6).join(" "), "| reverb 64 127:", r.slice(6).join(" ")); }
console.log(bad ? `${bad} of ${n} FAILED` : `all ${n} checks passed`); process.exit(bad ? 1 : 0);
