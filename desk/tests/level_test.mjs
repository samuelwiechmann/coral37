// node desk/tests/level_test.mjs [part] [file.wasm]     How loud it is: the filter and the distortion against the sound without them, the volumes of the hands and of the sequencer's rows. No browser.
import { engine } from "./engine.mjs"; import { pathToFileURL } from "node:url";
const part = process.argv[2], wasm = process.argv[3] ? pathToFileURL(process.argv[3]) : undefined, fs = 44100, on = (f) => engine(wasm, f);
let bad = 0, n = 0; const ok = (c, t, x = "") => { n++; if (!c) bad++; console.log(c ? "ok  " : "FAIL", t, x); };
/* loudness: BS.1770's weighting */
const bq = (b, a) => { let p = 0, q = 0, u = 0, v = 0; return (x) => { const y = b[0] * x + b[1] * p + b[2] * q - a[0] * u - a[1] * v; q = p; p = x; v = u; u = y; return y; }; };
const kw = () => { let K = Math.tan(Math.PI * 1681.9744509555 / fs), Q = 0.7071752369554, V = 10 ** (3.99984385397 / 20), W = V ** 0.4996667741545, a = 1 + K / Q + K * K; const s = bq([(V + W * K / Q + K * K) / a, 2 * (K * K - V) / a, (V - W * K / Q + K * K) / a], [2 * (K * K - 1) / a, (1 - K / Q + K * K) / a]); K = Math.tan(Math.PI * 38.13547087602 / fs); Q = 0.5003270373238; a = 1 + K / Q + K * K; const h = bq([1, -2, 1], [2 * (K * K - 1) / a, (1 - K / Q + K * K) / a]); return (x) => h(s(x)); };
const hear = (e, ms) => { let p = 0, k = 0, pk = 0; const w = [kw(), kw()]; for (let i = 0; i < ms * 44.1; i += 441, k += 441) e.render(441).forEach((o, c) => { for (const v of o) { p += w[c](v) ** 2; pk = Math.max(pk, Math.abs(v)); } }); return { db: 10 * Math.log10(p / k + 1e-12), pk: 20 * Math.log10(pk + 1e-9) }; };
const press = (e, b) => { e.x.web_smk_button(b, 1); e.ms(80); e.x.web_smk_button(b, 0); e.ms(200); }, fader = (e, i, v) => { e.x.web_smk_fader(i, v > 63 ? v - 60 : v + 60); e.ms(60); e.x.web_smk_fader(i, v); e.ms(200); };
const chord = (e, key, vel = 90) => { if (vel) { e.x.web_smk_pad(1, 90); e.ms(40); } e.x.web_smk_key(key, vel); if (!vel) e.x.web_smk_pad(1, 0); };
const go = (e, home) => { for (let i = 0; i < 4 && e.state().mode !== (home ? "home" : "SEQUENCER"); i++) press(e, 15); };
/* GLOBE, the page of the chords, LOUDNESS: Steady, Gentle (as at the first start), Strong, Raw */
const auto = (e, to) => { press(e, 10); const at = () => e.state().knobs[7]; for (let i = 0; i < 9 && at()[0] !== "LOUDNESS"; i++) { e.x.desk_knob(3, 1); e.ms(100); } const was = at(); if (was[0] !== "LOUDNESS") throw Error("no LOUDNESS"); for (let i = 0; i < 3; i++) { e.x.desk_knob(7, -1); e.ms(60); } for (let i = 0; i < 3 && at()[1] !== to; i++) { e.x.desk_knob(7, 1); e.ms(100); } const is = at(); press(e, 10); return [was, is]; };
const cases = {
  async effects() {
    const sounds = [0, 4, 7, 11, 23], SET = ["Raw", "Strong", "Gentle", "Steady"], lift = {}, drop = {};
    for (const set of SET) { let up = [], down = [];
      for (const s of sounds) for (const what of ["chord", "low"]) {
        if (set !== "Steady" && set !== "Gentle" && s !== 0 && s !== 11) continue;
        const at = async (i, v) => { const e = await on(); e.ms(6500); auto(e, set); if (s) { e.x.desk_knob(3, s); e.ms(300); } if (i >= 0) fader(e, i, v); if (what === "chord") chord(e, 12); else e.x.web_smk_key(3, 90); return hear(e, 1300).db; };
        const dry = await at(-1); for (const v of [40, 80, 110]) { down.push(await at(0, v) - dry); up.push(await at(1, v) - dry); }
      }
      lift[set] = up; drop[set] = down; }
    const far = (l) => Math.max(...l.map(Math.abs)), top = (l) => Math.max(...l), mean = (l) => l.reduce((x, y) => x + y, 0) / l.length, tx = (l) => `${Math.min(...l).toFixed(1)} .. ${top(l).toFixed(1)}`;
    ok(far(drop.Steady) < 3, "LOUDNESS Steady: the filter up to 110 of 127 is about as loud as without it (dB)", tx(drop.Steady)); ok(far(lift.Steady) < 4, "Steady: the distortion too (dB)", tx(lift.Steady));
    ok(Math.min(...drop.Gentle) > -7 && top(drop.Gentle) < 3, "Gentle, as it starts: the filter a little quieter (dB)", tx(drop.Gentle)); ok(Math.min(...lift.Gentle) > 1 && top(lift.Gentle) < 10, "Gentle: the distortion a little louder (dB)", tx(lift.Gentle));
    const pick = (l) => l.length === 12 ? l : [...l.slice(0, 6), ...l.slice(18, 24)];
    const m = SET.map((k) => mean(pick(lift[k]))); ok(m[0] > m[1] + 2 && m[1] > m[2] + 1 && m[2] > m[3] + 1, "Raw, Strong, Gentle, Steady: the distortion is less and less louder (dB)", m.map((x) => x.toFixed(1)).join(" "));
  },
  async smooth() {
    /* a fader pulled down to nothing under a held chord: the sound follows, it does not dive and come back */
    for (const [i, name] of [[1, "distortion"], [0, "filter"]]) for (const s of [2, 11, 23]) for (const [step, sec] of [[2, "3"], [8, "0.75"]]) for (const set of ["Gentle", "Steady"]) {
      const mk = async (v) => { const e = await on(); e.ms(6500); auto(e, set); e.x.desk_knob(3, s); e.ms(300); fader(e, i, v); chord(e, 12); hear(e, 1200); return e; };
      const [e, d] = [await mk(120), await mk(0)], l = []; for (let v = 120; v >= -80; v -= step) { e.x.web_smk_fader(i, Math.max(0, v)); l.push(hear(e, 50).db - hear(d, 50).db); }
      const low = Math.min(...l.slice(Math.ceil(l.length / 2))), end = Math.abs(l[l.length - 1]), step1 = l.slice(1).map((x, k) => Math.abs(x - l[k])), jump = Math.max(...step1), late = Math.max(...step1.slice(step1.length / 3 | 0));   /* (at the very start the correction catches up with a sound that swells: one step) */
      ok(i ? low > -2 && end < .3 && jump < 3.5 && late < 1.5 : end < .5 && jump < 4, `${name} (${set}, sound ${s}) down in ${sec} s: no dive, no jump (lowest, end, largest step in dB)`, [low, end, jump].map((x) => x.toFixed(1)).join(" "));
    }
    const e = await on(); e.ms(6500); const [was, is] = auto(e, "Strong"); ok(was.slice(0, 2).join() === "LOUDNESS,Gentle" && is[1] === "Strong", "LOUDNESS starts at Gentle", was.slice(0, 2).join(" ")); e.ms(6000);
    const g = await on(e.flash()); g.ms(6500); ok(auto(g, "Strong")[0][1] === "Strong", "and is kept over a power-off"); press(g, 12); g.ms(400); ok(auto(g, "Gentle")[0][1] === "Strong", "PATCH leaves it");
  },
  async strikes() {
    /* a quiet high note, then a hard low one: what was turned up for the first must not hit the second */
    const run = async (i, v, rest) => { const e = await on(); e.ms(6500); auto(e, "Steady"); if (i >= 0) fader(e, i, v); for (let k = 0; k < 3; k++) { e.x.web_smk_key(33, 30); e.ms(600); e.x.web_smk_key(33, 0); e.ms(100); } e.ms(rest); e.x.web_smk_key(0, 127); const a = hear(e, 40), b = hear(e, 400); return [a, b]; };
    for (const [i, v, name] of [[0, 112, "filter"], [1, 127, "distortion"]]) for (const rest of [0, 4000]) { const d = await run(-1, 0, rest), f = await run(i, v, rest); ok(f[0].pk - d[0].pk < 3 && f[1].pk - d[1].pk < 3 && f[1].db - d[1].db > -4, `${name}: a hard note after quiet ones, ${rest} ms later: no jump (dB)`, [f[0].pk - d[0].pk, f[1].pk - d[1].pk, f[1].db - d[1].db].map((x) => x.toFixed(1)).join(" ")); }
    /* a rhythm with a held chord: the chord does not pump. The same eight half seconds with and without the filter */
    const e = await on(), d = await on(); for (const q of [e, d]) { q.ms(6500); fader(q, 0, q === e ? 112 : 0); q.x.desk_knob(3, 23); q.ms(300); chord(q, 12); press(q, 16); q.ms(2000); }
    const l = []; for (let i = 0; i < 8; i++) l.push(hear(e, 500).db - hear(d, 500).db); ok(Math.max(...l) - Math.min(...l) < 3, "a rhythm and a chord under the filter: even (dB)", l.map((x) => x.toFixed(1)).join(" ")); chord(e, 12, 0);
    fader(e, 0, 0); press(e, 16); e.ms(4000); ok(hear(e, 300).pk < -84, "after it: silence (at most the last step of the sound flickers, as before)");
  },
  async page() {
    /* what the page plays: the volume as a computer needs it, never over the top, and the same samples without delay */
    const at = async (v, busy) => { const e = await on(); e.ms(6500); e.x.desk_volume(v); if (busy) { fader(e, 1, 127); press(e, 16); } e.ms(300); chord(e, 12, 110); const q = { ...e, render(n) { e.x.desk_render(n); return [e.x.web_out_l(), e.x.web_out_r()].map((p) => new Float32Array(e.x.memory.buffer, p, n).slice()); } }; return hear(q, 2500); };
    const l = []; for (const v of [0, 5, 12, 20, 30, 45, 70, 100]) l.push(await at(v)); const db = l.map((x) => x.db), t = db.map((x) => x.toFixed(0)).join(" ");
    ok(db[0] < -100, "the page's volume at 0: silence"); ok(db.every((x, i) => !i || x > db[i - 1] + .3), "each step up is louder", t); ok(db[3] > -27 && db[3] < -18, "20 %: easy to hear", db[3].toFixed(1)); ok(db[5] > -18 && db[5] < -12, "45 %: as loud as a video (-14)", db[5].toFixed(1));
    const b = await at(100, true); ok(b.pk <= -.9 && l[7].pk <= -.9, "100 %, everything at once: the limiter holds the top (dBFS)", b.pk.toFixed(1));
  },
  async hands() {
    const e = await on(), st = () => e.state(), f = () => st().faders.map(([a, b]) => a + " " + b).join(", "); e.ms(6500);
    press(e, 15); press(e, 17); for (let i = 0; i < 60 && !st().seq.rec; i++) e.ms(50); chord(e, 12); e.ms(100); for (let i = 0; i < 100 && st().seq.count; i++) e.ms(50); e.ms(1700); chord(e, 12, 0); e.ms(100); press(e, 17); e.ms(300); if (!st().leds[16]) press(e, 16); e.ms(300);
    const both = hear(e, 2200).db; ok(both > -80, "a pattern with a chord plays", both.toFixed(1)); press(e, 1); while (!/^Chords/.test(st().faders[0][0])) press(e, 1);
    ok(/^Chords row/.test(f()), "in the sequencer the faders are the rows", f()); fader(e, 0, 0); fader(e, 1, 0); fader(e, 2, 0); e.ms(2500); ok(hear(e, 2200).db < both - 30, "all rows down: the pattern is silent", hear(e, 1500).db.toFixed(1));
    e.x.web_smk_key(17, 90); ok(hear(e, 500).db < both - 25, "with the row open, a key plays at the row's volume"); e.x.web_smk_key(17, 0); e.ms(400);
    press(e, 15); ok(/^Chords volume 75%, Bass volume 69%/.test(f()), "on the main screen they are the hands'", f()); e.x.web_smk_key(17, 90); const own = hear(e, 500).db; e.x.web_smk_key(17, 0); e.ms(1500); ok(own > both - 14, "there a key sounds as always, the rows are still down", own.toFixed(1)); ok(hear(e, 2200).db < both - 30, "and the pattern is still silent");
    chord(e, 12); ok(hear(e, 700).db > own - 2, "a chord with its bass over it"); chord(e, 12, 0); e.ms(500);
    fader(e, 0, 0); fader(e, 1, 0); e.x.web_smk_key(17, 90); ok(hear(e, 500).db < both - 25, "the hands' volume down: a key is silent"); e.x.web_smk_key(17, 0); go(e, false); fader(e, 0, 100); fader(e, 1, 100); go(e, true); e.ms(1200); const up = hear(e, 2200).db; ok(up > both - 14, "and the rows up again: the pattern sounds, without its drums", up.toFixed(1));
    fader(e, 0, 60); fader(e, 1, 40); if (st().leds[16]) press(e, 16); go(e, true); e.ms(6000); const a = f(), g = await on(e.flash()); g.ms(6500); while (!/^Chords/.test(g.state().faders[0][0])) press(g, 1); ok(g.state().faders.map(([x, y]) => x + " " + y).join(", ") === a, "both are kept over a power-off", a);
    go(g, false); ok(/^Chords row 7[78]%, Bass row 7[78]%/.test(g.state().faders.map(([x, y]) => x + " " + y).join(", ")), "the rows' too", g.state().faders.map((x) => x[1]).join()); go(g, true);
    press(g, 12); g.ms(300); while (!/^Chords/.test(g.state().faders[0][0])) press(g, 1); ok(/^Chords volume 75%, Bass volume 69%/.test(g.state().faders.map((x) => x.slice(0, 2).join(" ")).join(", ")), "PATCH: as at the first start");
  },
};
for (const [k, f] of Object.entries(cases)) if (!part || part === k) await f();
console.log(bad ? `${bad} of ${n} FAILED` : `all ${n} checks passed`); process.exit(bad ? 1 : 0);
