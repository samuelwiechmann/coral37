// node desk/tests/twin_test.mjs     The keyboard shows what the page shows: two copies of the program with twin.js and link.js between. No browser, about 30 seconds.
import { engine } from "./engine.mjs"; import { readFileSync, writeFileSync } from "node:fs";
const load = (n) => { const m = { exports: {} }; new Function("module", readFileSync(new URL("../src/" + n, import.meta.url), "utf8"))(m); return m.exports; }, { Twin } = load("twin.js"), { Link } = load("link.js"), { Music } = load("music.js");
let bad = 0, n = 0; const ok = (c, t, x = "") => { n++; if (!c) bad++; console.log(c ? "ok  " : "FAIL", t, x); };
const fb = (e) => new Uint16Array(e.x.memory.buffer, e.x.web_fb(), 57600), BYTES = [0, 0, 2, 3, 3, 1, 2, 3, 3, 3, 3, 3, 2, 2, 3, 1];
async function pair() {
  const kb = await engine(), pg = await engine(), link = new Link(); let t = 0, sx = [], cable = true; const q = [], st = { bytes: 0, big: 0, frames: [], fresh: null, held: 0, other: [] };
  const twin = new Twin(() => t), hands = (l) => { for (const [f, a, b] of l) pg.x[f](a, b); };
  const say = (m) => { st.bytes += m.length; if (m[4] === 0x12) st.big += m.length; for (let i = 0; i < m.length; i += 3) { const c = m.slice(i, i + 3), end = i + 3 >= m.length; q.push((end ? 4 + c.length : 4) | c[0] << 8 | (c[1] || 0) << 16 | (c[2] || 0) << 24); } };
  const pump = () => {
    /* about 400 kB a second of MIDI bytes; what finds no room waits */
    for (let i = 0; i < 700 && q.length && cable; i++) { if (!kb.x.web_midi_in(q[0] >>> 0)) break; q.shift(); }
    for (const p of kb.midiOut()) { if (!cable) continue; const b = [p >> 8 & 255, p >> 16 & 255, p >> 24 & 255], c = p & 15; if (c >= 4 && c <= 7) { sx.push(...b.slice(0, BYTES[c])); if (c > 4) { const r = twin.hear(sx); if (r?.faders) { link.reset(); r.faders.forEach((v, i) => hands([["desk_fader_rest", i, v]])); lamps(); twin.frame(fb(pg).slice()); } if (!r) st.other.push(sx); sx = []; } } else hands(link.read(b)); }
    pg.midiOut();
  };
  const lamps = () => { const s = pg.state(); twin.lights(s.leds, s.rgb); }; let w = -1, k = 0;
  const go = (ms) => { for (let i = 0; i < ms; i += 5) { t += 5; for (const e of [kb, pg]) { e.x.web_step(5); while (e.x.web_avail() > 500) e.x.web_render(400); } pump(); if (++k % 5 === 0) { lamps(); if (pg.x.web_lcd_writes() !== w) { w = pg.x.web_lcd_writes(); const b0 = st.big; twin.frame(fb(pg).slice()); if (st.big > b0) st.frames.push(st.big - b0); } } if (t % 1000 === 0) twin.beat(); } };
  go(2500); return { kb, pg, link, twin, st, go, say, cable: (v) => { cable = v; if (!v) q.length = 0; } };
}
const diff = (a, b) => { const x = fb(a), y = fb(b); let d = 0; for (let i = 0; i < 57600; i++) d += x[i] !== y[i]; return d; };
const diffTo = (u, b) => { const y = fb(b); let d = 0; for (let i = 0; i < 57600; i++) d += u[i] !== y[i]; return d; };
/* the screen moves (colours fade): equal at one moment of the next two seconds is equal */
const alike = (p) => { let best = 1e9; for (let i = 0; i < 80 && best; i++) { p.go(25); const a = p.pg.state(), b = p.kb.state(), l = JSON.stringify([a.rgb, a.leds]) === JSON.stringify([b.rgb, b.leds]) ? 0 : 1; best = Math.min(best, diff(p.kb, p.pg) + l); } return best; };
const btn = (p, b) => { p.kb.x.web_smk_button(b, 1); p.go(80); p.kb.x.web_smk_button(b, 0); p.go(150); }, loud = (e) => { let m = 0; for (let i = 0; i < 40; i++) for (const v of e.render(128)[0]) m = Math.max(m, Math.abs(v)); return m; };
const cases = {
  async pictures() {
    const u = new Uint16Array(57600), kb = await engine(); kb.ms(2500); let s = 7; const r = (k) => { s = (Math.imul(s, 1664525) + 1013904223) >>> 0; return Math.floor(s / 4294967296 * k); }; let good = 0; const p = await pair(); p.twin.begin(p.say); p.go(300);
    for (let i = 0; i < 24; i++) { for (let k = 0; k < 12; k++) { const x = r(230), y = r(230), w = 1 + r(240 - x), h = 1 + r(240 - y), m = r(4), c = r(65536); for (let j = y; j < y + h; j++) for (let q = x; q < x + w; q++) u[j * 240 + q] = m === 0 ? c : m === 1 ? c + r(3) : m === 2 ? c ^ (q >> 2) : r(65536); }
      const f = p.twin.frame; p.twin.frame = () => {}; f.call(p.twin, u.slice()); for (let k = 0; k < 400 && p.twin.busy; k++) p.go(5); p.twin.frame = f; const d = diffTo(u, p.kb); if (d) console.log("     picture", i, "differs at", d, "points", p.twin.busy ? "(late)" : ""); good += Buffer.compare(Buffer.from(u.buffer), Buffer.from(fb(p.kb).slice().buffer)) === 0; }
    ok(good === 24, "24 random pictures arrive as they were sent, pixel for pixel", good);
  },
  async same() {
    const p = await pair(), { kb, pg, go, st } = p, x = kb.x; x.web_smk_fader(0, 90); x.web_smk_fader(3, 20); x.web_smk_enc(3, 5); go(400); pg.x.desk_knob(3, 4); pg.x.web_smk_button(10, 1); go(80); pg.x.web_smk_button(10, 0); go(400); ok(diff(kb, pg) > 500, "before: two different screens", diff(kb, pg));
    const v = pg.state().faders.map(String).join(); p.twin.begin(p.say); go(500); ok(p.twin.on && alike(p) === 0, "the keyboard shows the screen, the pads' colours and the buttons' lights of the page");
    ok(pg.state().faders.map(String).join() === v, "the places of the faders are known, and nothing changed by that"); x.web_smk_fader(1, 100); go(200); ok(Math.abs(parseInt(pg.state().faders[1][1]) - 79) < 3, "a fader that moves", pg.state().faders[1]);
    const bad = []; const see = (w) => { const d = alike(p); if (d) bad.push(w + " " + d); };
    x.web_smk_pad(1, 90); go(60); x.web_smk_key(12, 100); go(200); const a = loud(kb), b = loud(pg); ok(a < 1e-6 && b > .002, "a chord sounds in the page only", a.toFixed(5) + " " + b.toFixed(3)); see("chord"); x.web_smk_key(12, 0); x.web_smk_pad(1, 0); go(300);
    for (const [w, k] of [["globe", 10], ["page 2", 3], ["globe off", 10], ["fx", 14], ["fx off", 14], ["para", 13], ["para off", 13], ["seq", 15], ["seq play", 16], ["seq stop", 16], ["seq off", 15], ["round", 17], ["round off", 17], ["scale", 8], ["scale off", 8], ["knob bank", 0]]) { btn(p, k); see(w); }
    x.web_smk_enc(3, 2); go(100); see("another sound"); x.web_smk_enc(0, 6); go(100); see("volume"); ok(!bad.length, "every screen is the same on both", bad.join(", "));
    btn(p, 11); ok(p.twin.on && kb.state().mode !== "controller" && alike(p) === 0, "BT changes nothing here");
    const f = [...st.frames].sort((a, b) => a - b); console.log(`     one picture: middle ${(f[f.length >> 1] / 1000).toFixed(1)} kB, largest ${(f[f.length - 1] / 1000).toFixed(1)} kB`);
    const b0 = st.bytes; go(4000); console.log(`     at rest: ${((st.bytes - b0) / 4000).toFixed(1)} kB a second`); btn(p, 16); const b1 = st.bytes; go(4000); console.log(`     while a rhythm plays: ${((st.bytes - b1) / 4000).toFixed(1)} kB a second`); btn(p, 16);
    const snd = kb.state().sound; p.twin.end(); go(400); x.web_smk_key(12, 100); go(100); ok(!p.twin.on && loud(kb) > .0005 && kb.state().sound === snd && diff(kb, pg) > 500, "the page closes: the keyboard plays by itself, with its own screen"); x.web_smk_key(12, 0); go(200);
  },
  async rough() {
    const p = await pair(), { kb, go } = p; p.pg.x.desk_knob(3, 4); p.pg.x.desk_knob(7, 9); p.twin.begin(p.say); go(600); p.cable(false); go(7000); ok(diff(kb, p.pg) > 100, "the page says nothing for 5 seconds: the keyboard plays by itself");
    p.cable(true); go(7000); ok(p.twin.on && alike(p) === 0, "it speaks again: the same screen again without help");
    { const l = await pair(); let k = 0; l.twin.begin((m) => { if (m[4] !== 0x70 || k++) l.say(m); }); l.go(4500); ok(l.twin.on && k === 2 && alike(l) === 0, "the first question is lost: the page asks again"); }
    const old = Twin.wrap(0x70, [1, 0, 0]); ok(JSON.stringify(Twin.open(old).body) === "[1,0,0]" && Twin.open([0xf0, 1, 2, 3, 4]) === null, "messages of others are left alone");
    const q = new Twin(() => 0); q.begin(() => {}); q.frame(new Uint16Array(57600)); q.lights([1], [1]); for (let i = 0; i < 9; i++) q.beat(); ok(!q.on && !q.busy, "an older version does not answer: nothing is sent to it");
  },
  async music() {
    const p = await pair(), { kb, go, say, st } = p; p.twin.begin(p.say); go(500);
    const ask = async (cmd, a) => { st.other.length = 0; say([0xf0, 0x7d, 0x46, 0x4c, cmd, ...a, 0xf7]); for (let i = 0; i < 400 && !st.other.some((b) => b[4] === cmd); i++) go(5); const b = st.other.find((b) => b[4] === cmd); if (!b) throw new Error("no answer to " + cmd); return b.slice(5, -1); };
    let l = []; try { l = Music.read(JSON.stringify(await Music.save(ask))); } catch (e) { l = [String(e)]; } if (/no answer/.test(l[0])) console.log("     (the emulated keyboard has no transport for the music's questions: not tested here)"); else ok(l.length > 1, "the music of the keyboard can be read meanwhile", l.length);
  },
};
const part = process.argv[2]; for (const [k, f] of Object.entries(cases)) if (!part || k === part) await f();
console.log(bad ? `${bad} of ${n} FAILED` : `all ${n} checks passed`); process.exit(bad ? 1 : 0);
