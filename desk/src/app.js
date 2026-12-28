"use strict";
{
const $ = (s) => document.querySelector(s), P = $("#panel");
const el = (cls, x, y, w, h, tag = "div") => { const e = document.createElement(tag); e.className = cls; for (const [k, v] of Object.entries({ x, y, w, h })) e.style.setProperty("--" + k, v); P.append(e); return e; };
const mem = { get(k, d) { try { return JSON.parse(localStorage.getItem("desk37-" + k)) ?? d; } catch { return d; } }, set(k, v) { try { localStorage.setItem("desk37-" + k, JSON.stringify(v)); } catch { /* works without */ } } };
const say = (t) => { $("#note").hidden = !t; $("#note span").textContent = t || ""; };
$("#note button").onclick = () => say("");

/* ---- the program ---- */
let taken = null, ctx = null, node = null, ready = false, testing = null;
let mode = "pc", switching = false, saveFlash = true, onReady = null, onSnap = null;
const noPanel = () => mode === "kb" || switching;
const faders = mem.get("faders2", [0, 0, 0, 127]);
const firstOpts = () => [...faders.map((v, i) => ["desk_fader", i, v]), ["desk_late_ms", mem.get("late", 0)], ["desk_volume", mem.get("loud", 30)]];
const send = (list) => {
  if (testing) list = list.filter(([f, , v]) => { const hit = f === "desk_key" || f === "desk_pad"; if (hit && v) testing.tap(); return !hit || !v; });
  if (list.length && ready) node.port.postMessage(list);
  for (const [f, a, b] of list) { show(f, a, b); learn.event(f, a, b); }
};
const db = (mode, run) => new Promise((ok) => { try { const r = indexedDB.open("coral37-desk", 1); r.onupgradeneeded = () => r.result.createObjectStore("s"); r.onerror = () => ok(null); r.onsuccess = () => { const q = run(r.result.transaction("s", mode).objectStore("s")); q.onsuccess = () => ok(q.result ?? null); q.onerror = () => ok(null); }; } catch { ok(null); } });
const unzip = async (b64) => new Response(new Blob([Uint8Array.from(atob(b64), (c) => c.charCodeAt(0))]).stream().pipeThrough(new DecompressionStream("gzip"))).arrayBuffer();
async function start() {
  if (ctx) return ctx.resume();
  ctx = new AudioContext({ sampleRate: 44100, latencyHint: 0 }); ctx.resume();
  const [wasm, flash] = await Promise.all([unzip(WASM), db("readonly", (s) => s.get("flash")), ctx.audioWorklet.addModule("data:text/javascript;charset=utf-8," + encodeURIComponent(WORKLET))]);
  node = new AudioWorkletNode(ctx, "coral37", { numberOfInputs: 0, outputChannelCount: [2] });
  const loaded = new Promise((ok) => { onReady = ok; });
  node.port.onmessage = ({ data: m }) => {
    if (m.ready) { ready = true; const f = onReady; onReady = null; f?.(); }
    if (m.error) { ready = false; say("The program in the page stopped. Reload the page."); console.error(m.error); const f = onReady; onReady = null; f?.(); }
    if (m.beat) { twin.beat(); if (follow.beat() === "no answer") toComputer("For this, the keyboard needs Coral37 0.15.0 or newer."); checkDiff(); checkGaps(); }
    if (m.lcd) { screen(m.lcd); twin.frame(m.lcd); }
    if (m.state) { const s = JSON.parse(m.state); lastAt = s.at || null; draw(s); lampState = s; lamps(); learn.state(s); teachShow(); quiet(s); checkDiff(); }
    if (m.flash && saveFlash) db("readwrite", (s) => s.put(m.flash, "flash"));
    if (m.snapshot !== undefined) { const f = onSnap; onSnap = null; f?.(m.snapshot); }
    if (m.sx) answer?.(m.sx); if (m.rec) taken?.push(m.rec); if (m.recEnd) recDone?.();
  };
  /* the faders stand where they stood; the volume too, at first at 30 % ("loud": since 0.12.4 the same number is louder, smk_desk.c desk_render, so an older number is not taken) */
  node.port.postMessage({ load: { wasm, flash, first: firstOpts() } });
  node.connect(ctx.destination); await loaded;
  if (typeof ctx.playbackStats?.underrunEvents === "number") underrunLast = ctx.playbackStats.underrunEvents;
}

/* ---- the panel ---- */
const keys = [], pads = [], knobs = [], fads = [], btns = [], wheels = [];
const held = new Map();                                             /* a pointer: what it lets go */
const press = (e, down, up, move) => { e.addEventListener("pointerdown", (v) => { if (v.button || noPanel()) return; v.preventDefault(); e.setPointerCapture?.(v.pointerId); start(); down(v); held.set(v.pointerId, { up, move, y: v.clientY }); }); };
addEventListener("pointermove", (v) => { const h = held.get(v.pointerId); if (h?.move) h.move(v, h); });
for (const t of ["pointerup", "pointercancel"]) addEventListener(t, (v) => { const h = held.get(v.pointerId); held.delete(v.pointerId); h?.up?.(); });
const vel = (v, e) => { const r = e.getBoundingClientRect(); return Math.round(50 + 65 * Math.min(1, Math.max(0, (v.clientY - r.top) / r.height))); };

const lcd = el("", 158, 24, 268, 268, "canvas"); lcd.width = lcd.height = 240; lcd.setAttribute("role", "img"); lcd.setAttribute("aria-label", "The screen of the keyboard");
const pen = lcd.getContext("2d"), img = pen.createImageData(240, 240), px = new Uint32Array(img.data.buffer);
function screen(u) { for (let i = 0; i < 57600; i++) { const s = u[i], c = (s >> 8) | (s & 255) << 8, r = c >> 11, g = c >> 5 & 63, b = c & 31; px[i] = 0xff000000 | (b << 3 | b >> 2) << 16 | (g << 2 | g >> 4) << 8 | (r << 3 | r >> 2); } pen.putImageData(img, 0, 0); }

const slot = (list, i, x, y, w, h, set, rest) => { const e = el("slot", x, y, w, h); list[i] = e; const go = (v) => { const r = e.getBoundingClientRect(); set(Math.min(1, Math.max(0, 1 - (v.clientY - r.top - r.height * .055) / (r.height * .89)))); }; press(e, go, rest, go); return e; };
slot(wheels, 0, 26, 24, 44, 210, (v) => send([["desk_bend", Math.round((v - .5) * 16383)]]), () => send([["desk_bend", 0]])).setAttribute("aria-label", "Pitch wheel");
slot(wheels, 1, 90, 24, 44, 210, (v) => send([["desk_mod", Math.round(v * 127)]])).setAttribute("aria-label", "Modulation wheel");
el("t", 16, 242, 64, 20).textContent = "Pitch"; el("t", 80, 242, 64, 20).textContent = "Mod"; wheels[0].style.setProperty("--v", .5); 

const NAMES = ["KNOB BANK", "FADER BANK", "<", ">", "OCTAVE -", "OCTAVE +", "ARP", "NOTE REPEAT", "SCALE", "CHORD", "GLOBE", "BT", "PATCH", "PARA", "FX", "SEQ", "SEQ PLAY", "SEQ REC"];
NAMES.forEach((n, i) => {
  const e = i < 6 ? el("cap", 158 + (i % 2) * 136, 304 + (i >> 1) * 38, 132, 34, "button") : el("cap", 1106 + (i - 6) % 6 * 46.5, 310 + (i > 11) * 54, 43.5, 48, "button");
  e.textContent = n; if (i > 5) e.style.fontSize = ".74em"; btns[i] = e;
  if (i === 11) { e.disabled = true; e.title = "Not needed here"; return; }
  press(e, () => send([["web_smk_button", i, 1]]), () => send([["web_smk_button", i, 0]]));
});
for (let i = 0; i < 8; i++) {
  const x = 446 + i * 81, e = el("knob", x + 12, 24, 54, 54); knobs[i] = { e, t: el("t", x, 88, 78, 74), a: 0 }; e.setAttribute("aria-label", "Knob " + (i + 1));
  /* four counts a click, as the real knob: a notch of a mouse is a click; a touchpad and a slow pull stop anywhere between */
  let rest = 0; e.addEventListener("wheel", (v) => { if (noPanel()) return; v.preventDefault(); start(); const d = -v.deltaY * (v.deltaMode ? 33 : 1); let n; if (Math.abs(d) >= 40) { n = 4 * Math.sign(d) * Math.max(1, Math.round(Math.abs(d) / 100)); rest = 0; } else { rest += d; n = Math.trunc(rest / 20); rest -= n * 20; } if (n) send([["desk_turn", i, n]]); }, { passive: false });
  press(e, () => { }, null, (v, h) => { const n = Math.trunc((h.y - v.clientY) / 2.5); if (n) { h.y -= n * 2.5; send([["desk_turn", i, n]]); } });
}
for (let p = 0; p < 16; p++) { const c = p % 8, e = el("pad", 446 + c * 81 + (c > 3 ? 4 : 0), 172 + (p >> 3) * 124 * 0.94, 74, 108, "button"); pads[p] = e; press(e, (v) => send([["desk_pad", p, vel(v, e)]]), () => send([["desk_pad", p, 0]])); }
for (let i = 0; i < 4; i++) { const x = 1106 + i * 70; slot(fads, i, x + 15, 24, 38, 190, (v) => send([["desk_fader", i, Math.round(v * 127)]])).setAttribute("aria-label", "Fader " + (i + 1)); fads[i].t = el("t f", x, 222, 69, 74); fads[i].style.setProperty("--v", faders[i] / 127); }
const WHITE = [0, 2, 4, 5, 7, 9, 11], KEYCAPS = "AWSEDFTGYHUJKOLP";
for (let k = 0; k < 37; k++) {
  const w = WHITE.indexOf(k % 12), o = Math.floor(k / 12) * 7, n = WHITE.filter((x) => x < k % 12).length, W = 1352 / 22;
  const e = w >= 0 ? el("k", 24 + (o + w) * W, 432, W - 4, 284) : el("k b", 24 + (o + n) * W - 19, 432, 38, 172); keys[k] = e; e.innerHTML = `<i>${KEYCAPS[k - 12] || ""}</i><b></b><u></u>`;
  press(e, (v) => send([["desk_key", k, vel(v, e)]]), () => send([["desk_key", k, 0]]));
}
/* what moves on the picture at once, without waiting for the program */
/* a finger on a key that is not in the scale: its dot, and the key that sounds instead (green runs into it from there). A note that sounds without a finger: a white dot */
let go = [], on = [];
function fingers() {
  const to = new Map(), is = (e, c, v) => e.classList.toggle(c, !!v);
  keys.forEach((e, k) => { const d = e.classList.contains("dn") ? go[k % 12] || 0 : 0; is(e, "mv", d); if (d) { const j = k + d; to.set(j < 0 ? j + 12 : j > 36 ? j - 12 : j, d > 0 ? "fl" : "fr"); } });
  keys.forEach((e, k) => { const t = to.get(k), own = e.classList.contains("dn") && !e.classList.contains("mv"); is(e, "fl", t === "fl" && !own); is(e, "fr", t === "fr" && !own); is(e, "snd", on.includes(k) && !t && !own); });
}
const sign = (n) => n[0] + n.slice(1).replace(/#/g, "♯").replace(/b/g, "♭");
let dirtyFaders = 0;
function show(f, a, b) {
  if (f === "desk_key") { keys[a].classList.toggle("dn", !!b); fingers(); }
  else if (f === "desk_pad") pads[a].classList.toggle("dn", !!b);
  else if (f === "web_smk_button") btns[a].classList.toggle("dn", !!b);
  else if (f === "desk_knob") knobs[a].e.style.setProperty("--a", (knobs[a].a += b * 15) + "deg");
  else if (f === "desk_turn") knobs[a].e.style.setProperty("--a", (knobs[a].a += b * 3.75) + "deg");
  else if (f === "desk_fader" || f === "desk_fader_rest") { faders[a] = b; fads[a].style.setProperty("--v", b / 127); clearTimeout(dirtyFaders); dirtyFaders = setTimeout(() => mem.set("faders2", faders), 500); }
  else if (f === "desk_bend") wheels[0].style.setProperty("--v", .5 + a / 16384);
  else if (f === "desk_mod") wheels[1].style.setProperty("--v", a / 127);
  else if (f === "desk_all_off") { for (const e of P.querySelectorAll(".dn")) e.classList.remove("dn"); fingers(); }
}
let volume = null;
const label = (box, n, v) => { const s = n + "\n" + v; if (box.s === s) return; box.s = s; box.textContent = ""; box.classList.toggle("off", !n && !v); const b = document.createElement("b"), i = document.createElement("i"); b.textContent = nice(n) || (v ? "" : "free"); i.textContent = v; box.append(b, i); };
const nice = (s) => /^[A-Z][A-Z ]+$/.test(s) ? s[0] + s.slice(1).toLowerCase() : s;
/* a pad's lamps as the colour that they were made from (tools/smk37/make_colors.py led, backwards), 0..1 as bright as they are */
function hue(c) {
  const v = [c >> 16 & 255, c >> 8 & 255, c & 255], t = Math.max(...v); if (!t) return v;
  const y = Math.min(1, Math.max(0, 2 * (Math.min(v[0], v[1]) - v[2]) / t)), l = [v[0], v[1] / (.72 + .18 * y), v[2] / .88], w = Math.max(...l), m = Math.min(1, Math.sqrt(t / 90));
  return l.map((x) => Math.sqrt(x / w) * m);
}
function draw(s) {
  const vol = parseInt(s.knobs[0][1]); if (mode === "pc" && !switching && vol !== volume) mem.set("loud", volume = vol);
  s.knobs.forEach(([n, v], i) => label(knobs[i].t, n, v)); s.faders.forEach(([n, v], i) => label(fads[i].t, n, v));
  s.leds.forEach((v, i) => btns[i].classList.toggle("on", !!v));
  /* the keys in the colours of the scale, as on the screen: major, minor, another chord, only in the scale, not in it; and their names */
  const tones = s.tint + "/" + s.tones; if (draw.tones !== tones) { draw.tones = tones; keys.forEach((e, k) => { const t = s.tint[k % 12]; e.classList.toggle("t", t > 0 && t < 5); e.classList.toggle("x", t === 5); if (t > 0 && t < 5) e.style.setProperty("--t", t > 3 ? "#fff" : "#" + s.tones[t - 1].toString(16).padStart(6, "0")); }); }
  P.classList.toggle("soft", s.soft?.[0] === 1);
  const at = [s.go, s.on, s.tint].join("/"); if (s.go && draw.at !== at) { draw.at = at; go = s.go; on = s.on; fingers(); }
  const nm = [s.names, s.go].join("/"); if (s.names && draw.nm !== nm) { draw.nm = nm; keys.forEach((e, k) => { const d = s.go[k % 12], n = sign(s.names[k % 12]), t = d && sign(s.names[(k + d + 12) % 12]); e.children[1].textContent = n; e.children[2].textContent = !d ? "" : d < 0 ? "‹" + t : t + "›"; }); }
  s.pads.forEach(([n, v], i) => {
    const e = pads[i], c = s.rgb[i], k = n + v + c; if (e.s === k) return; e.s = k;
    const l = hue(c), m = Math.max(...l), base = [58, 49, 46];
    e.style.setProperty("--c", `rgb(${l.map((x, j) => Math.round(base[j] * (1 - m) + 255 * x * (m > .6 ? 1 : .85))).join()})`);
    e.style.setProperty("--k", l[0] * .3 + l[1] * .59 + l[2] * .11 > .5 ? "#1b1615" : "#fff7e6");
    e.textContent = n; if (v) { const q = document.createElement("small"); q.textContent = v; e.append(q); }
  });
}

/* ---- the computer's own keys ---- */
const CODE = ["KeyA", "KeyW", "KeyS", "KeyE", "KeyD", "KeyF", "KeyT", "KeyG", "KeyY", "KeyH", "KeyU", "KeyJ", "KeyK", "KeyO", "KeyL", "KeyP"], down = new Set();
const PADK = { Digit1: 0, Digit2: 1, Digit3: 2, Digit4: 3, Digit5: 8, Digit6: 9, Digit7: 10, Digit8: 11, KeyV: 4, KeyB: 5, KeyN: 6, KeyM: 7 };
const typed = (c, v) => { if (noPanel()) return false; const k = CODE.indexOf(c); if (k >= 0) send([["desk_key", 12 + k, v]]); else if (c in PADK) send([["desk_pad", PADK[c], v]]); else return false; return true; };
addEventListener("keydown", (e) => { if (e.ctrlKey || e.altKey || e.metaKey || $("dialog[open]") && !testing) return; if (testing && e.code === "Space") { e.preventDefault(); if (!e.repeat) testing.tap(); return; } if (e.repeat) return; if (typed(e.code, 90)) { down.add(e.code); start(); } });
addEventListener("keyup", (e) => { if (down.delete(e.code)) typed(e.code, 0); });
addEventListener("blur", () => { for (const c of down) typed(c, 0); down.clear(); });

/* ---- the keyboard on the cable ---- */
/* Coral37 says on channels 13 and 14 what the hands do (link). A keyboard with other firmware sends plain notes (plain). */
const link = new Link(), plain = new Plain(mem.get("plain", null)), coral = (p) => /CoralFlower FM-1/i.test(p.name || ""), smk = (p) => /SMK-?37|MKE-?P37|Starrykey/i.test(p.name || "");
const there = (p) => p.state !== "disconnected", ours = (p) => there(p) && (coral(p) || smk(p)), other = (p) => there(p) && !coral(p) && !/through|loop|network|session/i.test(p.name || "");
let midi = null, port = null, midiOut = null, sure = false, heard = 0, since = 0;
/* the keyboard's own screen and lights show this page (twin.js), or the keyboard makes the sound and the page follows (follow.js) */
const twin = new Twin(), follow = new Follow(); let lampState = null, wanted = "", blink = false;
let gen = 0, lastAt = null, lastLoad = null, statAt = 0, shedLast = 0, shedAt = -1, underrunLast = null, pcGaps = 0;
function lamps() {
  if (!lampState || !twin.on) return; const l = [...lampState.leds], c = [...lampState.rgb], i = +wanted.slice(1);
  if (/^b\d/.test(wanted)) l[i] = blink ? 1 : 0; else if (/^p\d/.test(wanted)) c[i] = blink ? c[i] || 0x282828 : 0;
  twin.lights(l, c);
}
setInterval(() => { if (/^[bp]\d/.test(wanted)) { blink = !blink; lamps(); } }, 400);
const once = (k, t) => { if (!mem.get(k, false) && $("#note").hidden) { mem.set(k, true); say(t); } };
const kbOut = () => {
  if (midiOut && there(midiOut)) return (m) => midiOut.send(m);
  const o = midi && [...midi.outputs.values()].find((p) => coral(p) && there(p));
  if (o) { midiOut = o; return (m) => o.send(m); }
  return null;
};
function twinStart(o) {
  const may = midi.sysexEnabled !== false; if (may) twin.begin((m) => o.send(m));
  setTimeout(() => { if (!sure || twin.on || mode === "kb" || switching || !port) return; if (!may) once("noSysex", "You can play. The keyboard shows its own screen, because the browser does not let this page draw on it. To change that, click the symbol to the left of the address and allow MIDI control."); else once("oldTwin", "You can play. The keyboard shows its own screen. With Coral37 0.12.1 or newer it shows the same as this page."); }, 1500);
}
addEventListener("pagehide", () => { twin.end(); follow.end(); });
const isPlain = () => port && !sure && other(port);
const portShow = () => { $("#port").textContent = port ? "Keyboard connected" : "Connect the keyboard"; $("#port").classList.toggle("on", !!port); $("#from").hidden = !(port && sure); $("#teach").hidden = !isPlain(); };
const letGo = () => { link.reset(); plain.reset(); send([["desk_all_off"]]); };
function hear(p, e) {
  if (e.data[0] === 0xf0) {
    const f = follow.hear(e.data);
    if (f) {
      if (f.faders) {
        if (p !== port || !sure) { port = p; sure = true; }
        letGo(); portShow(); send([...f.faders.map((v, i) => ["desk_fader_rest", i, v]), ["desk_same"]]);
        once("follow", "The SMK-37 makes the sound now. Play on the keyboard. This page shows the same.");
      } else if (f.load) {
        if (f.load.shed > shedLast) { shedLast = f.load.shed; shedAt = performance.now(); }
        else if (f.load.shed < shedLast) shedLast = f.load.shed;
        lastLoad = f.load; showLoad(); checkDiff();
      }
      return;
    }
    const a = twin.hear(e.data); if (!a?.faders) return;
    if (p !== port || !sure) { port = p; sure = true; say(""); } letGo(); portShow(); send(a.faders.map((v, i) => ["desk_fader_rest", i, v])); lamps(); twin.flush(); return;
  }
  if (switching) return;
  if (e.data.length < 2 || e.data[0] >= 0xf0) return; const ch = (e.data[0] & 15) + 1, mine = coral(p) || smk(p), says = mine && (ch === 13 || ch === 14);
  if (p !== port && !sure && !says && !heard && other(p) && (smk(p) || !ours(port))) port = p;   /* some keyboards have several ports: the first that speaks counts */
  if (p !== port) { if (sure || !says) return; port = p; letGo(); }              /* an FM-1 has the same name: only the SMK-37 uses 13 and 14 */
  if (says && !sure) { sure = true; letGo(); if (!heard) say(""); portShow(); }
  if (!sure && other(p) && performance.now() - since < 400) return;              /* Coral37 answers in this time */
  heard++; const l = isPlain() ? plain.read(e.data) : link.read(e.data); if (plain.asks) taught(); if (l.length) send(l);
}
async function find() {
  if (port && port.state === "disconnected") {
    twin.off(); twin.out = null; midiOut = null;
    const wasKb = mode === "kb" || switching; follow.off(); follow.out = null;
    port = null; sure = false; heard = 0; letGo(); portShow();
    if (wasKb) await toComputer("The keyboard is gone. Check the cable. The page plays its own music again.");
    else say("The keyboard is gone. Check the cable. The page connects again by itself.");
  }
  if (port) return portShow();
  const all = [...midi.inputs.values()], mine = all.filter(ours), from = mine.length ? mine : all.filter(other); since = performance.now();
  for (const p of from) try { await p.open(); p.onmidimessage = (e) => hear(p, e); port ??= p; } catch { say("Another program uses the keyboard. Close that program, then click Connect the keyboard."); }
  if (port) { say(""); for (const o of midi.outputs.values()) if (ours(o)) try { await o.open(); o.send([0xbd, 3, 127]); if (coral(o)) { midiOut = o; twinStart(o); } } catch { /* the page can listen without it */ } const h = heard; setTimeout(() => { if (!port) return; portShow();
    if (isPlain()) { if (!Object.keys(plain.map).length) say("Play the keys now. To use the pads, knobs and faders too, click Set up the pads and knobs."); }
    else if (heard === h && !sure) say("The keyboard is connected, but it sends nothing. On the keyboard, press GLOBE and then the right arrow. Make sure that MIDI OUT is on."); }, 2000); }
  portShow();
}

/* ---- who makes the sound: Computer or SMK-37 ---- */
const sleep = (ms) => new Promise((ok) => setTimeout(ok, ms));
const setFrom = (v, dis) => { for (const i of document.querySelectorAll("#from input")) { i.checked = i.value === v; i.disabled = !!dis; } };
const recShow = () => { const off = mode === "kb" || switching; $("#mRec").disabled = off; $("#mRecNote").hidden = !off; };
const statLine = () => { $("#stat").hidden = !$("#statT").textContent && $("#statD").hidden; };
const statText = (t) => { $("#statT").textContent = t || ""; statLine(); };
const showPcStat = () => { $("#statD").hidden = true; statText(pcGaps > 0 ? `Gaps in the sound of this page: ${pcGaps}.` : ""); };
const pct = (n) => { if (n < 90) return `${n} %`; const s = document.createElement("span"); s.className = "hot"; s.textContent = `${n} % (${n > 100 ? "too much" : "nearly full"})`; return s; };
function showLoad() {
  if (mode !== "kb" || switching || !lastLoad) return;
  const now = performance.now(); if (now - statAt < 500) return; statAt = now;
  const l = lastLoad, t = $("#statT"); t.textContent = "";
  t.append("SMK-37 processor: ", pct(l.avg), ", highest ", pct(l.peak), `. Voices: ${l.voices}.`);
  if (l.late > 0) t.append(` Gaps in the sound: ${l.late} in the last second.`);
  if (shedAt >= 0 && now - shedAt <= 5000 && l.shed > 0) t.append(` Voices stopped to save time: ${l.shed}.`);
  statLine();
}
function checkDiff() {
  if (mode !== "kb" || switching || !follow.on) { $("#statD").hidden = true; statLine(); return; }
  const d = follow.differs(lastAt); if ($("#statD").hidden !== !d) { $("#statD").hidden = !d; statLine(); }
}
function checkGaps() {
  const u = ctx?.playbackStats?.underrunEvents; if (typeof u !== "number") return;
  if (underrunLast === null) { underrunLast = u; return; }
  if (mode === "pc" && !switching) { if (u > underrunLast) { pcGaps += u - underrunLast; underrunLast = u; showPcStat(); } }
  else underrunLast = u;
}
const releaseInput = () => { for (const c of down) typed(c, 0); down.clear(); for (const h of held.values()) h?.up?.(); held.clear(); };
const reboot = async (msg) => { try { await inTime(10000, (ok) => { ready = false; onReady = ok; node.port.postMessage(msg); }); } finally { onReady = null; } };
const snapshot = async () => { try { return await inTime(5000, (ok) => { onSnap = ok; node.port.postMessage({ snapshot: true }); }); } finally { onSnap = null; } };
async function toKeyboard(rematch = false) {
  if (busy || switching) return;
  if (!port || !sure) return setFrom("pc", false);
  const my = ++gen; let ask = null;
  try {
    await start(); if (my !== gen) return;
    if (taken) await stopRec(); if (my !== gen) return;
    releaseInput(); switching = true; setFrom("kb", true); P.classList.add("follow"); recShow(); $("#statD").hidden = true; say("");
    if (rematch) follow.end(); else twin.end();
    await sleep(400); if (my !== gen) return;
    if (!rematch) {
      await Music.list(askPage); if (my !== gen) return;
      const flash = await snapshot(); if (my !== gen) return;
      if (flash) await db("readwrite", (s) => s.put(flash, "flash"));
      if (my !== gen) return; saveFlash = false;
    }
    statText("The page reads the keyboard: 0 %");
    ask = await askerKeyboard(); if (my !== gen) return;
    const dump = await Music.save(ask, (n) => { if (my === gen) statText(`The page reads the keyboard: ${Math.round((n || 0) * 100)} %`); });
    ask.end(); ask = null; if (my !== gen) return;
    const list = dump.objects.map((o) => ({ ...o, bytes: Uint8Array.from(atob(o.data), (c) => c.charCodeAt(0)) }));
    await Music.load(askPage, list); if (my !== gen) return;
    await reboot({ again: true, raw: true }); if (my !== gen) return;
    const out = kbOut(); if (!out) throw new Error("The keyboard is not connected.");
    node.port.postMessage({ mute: true });
    mode = "kb"; switching = false; lastLoad = null; statAt = 0; shedLast = 0; shedAt = -1;
    setFrom("kb", false); recShow(); statText("Waiting for the SMK-37..."); follow.begin(out);
  } catch (e) {
    ask?.end?.(); if (my === gen) await toComputer(e.message || "Could not switch to the SMK-37.");
  } finally { ask?.end?.(); }
}
async function toComputer(reason = "", noTwin = false) {
  const my = ++gen; follow.end();
  mode = "pc"; switching = true; lastLoad = null; statAt = 0; shedLast = 0; shedAt = -1;
  setFrom("pc", true); P.classList.remove("follow"); $("#statD").hidden = true; statText("");
  try {
    if (node && !saveFlash) {
      const flash = await db("readonly", (s) => s.get("flash")); if (my !== gen) return;
      await reboot({ restore: flash, first: firstOpts() }); if (my !== gen) return;
      saveFlash = true;
    }
    if (node) node.port.postMessage({ mute: false });
    if (typeof ctx?.playbackStats?.underrunEvents === "number") underrunLast = ctx.playbackStats.underrunEvents;
  } catch (e) { console.error(e); if (node) node.port.postMessage({ mute: false }); }
  if (my !== gen) return;
  switching = false; setFrom("pc", false); recShow(); showPcStat();
  if (reason) say(reason);
  if (!noTwin && port && sure && !twin.out) { const out = kbOut(); if (out && midi?.sysexEnabled !== false) twin.begin(out); }
}
$("#from").addEventListener("change", (e) => {
  const v = e.target.value; if (busy || switching) return setFrom(mode, switching);
  if (v === "kb") toKeyboard(false); else if (mode === "kb") toComputer();
});
$("#rematch").onclick = () => toKeyboard(true);
async function connect(quiet) {
  if (!navigator.requestMIDIAccess) return say("This browser cannot talk to the keyboard. Open the page in Chrome or Edge.");
  try { midi ??= await navigator.requestMIDIAccess({ sysex: true }).catch(() => navigator.requestMIDIAccess()); } catch { return say("The browser is not allowed to use the keyboard. Click the symbol to the left of the address, allow MIDI, then click Connect the keyboard."); }
  midi.onstatechange = () => { clearTimeout(find.t); find.t = setTimeout(find, 250); };
  await find(); if (!port && quiet !== true) say("No keyboard found. Switch it on and check the USB cable. You can play here with the mouse until it appears.");
}
$("#port").onclick = connect;

/* ---- a keyboard without Coral37 shows its pads, knobs and faders ---- */
const TEACH = [["pad", 16, "Press the pads", "Press each pad one time. Start at the top left, and go to the right. Then do the same in the lower row."], ["knob", 8, "Turn the knobs", "Turn each knob to the right, by about half a turn. Start with K1."], ["fader", 4, "Move the faders", "Move each fader a little. Start with the left one."]];
let lesson = -1;
const dotsFor = (n, got) => { const d = $("#dots"); d.hidden = false; d.innerHTML = "<i></i>".repeat(n); for (let i = 0; i < got; i++) d.children[i].classList.add("h"); };
function teach(i) {
  lesson = i; if (i >= TEACH.length) { plain.learn(null); mem.set("plain", plain.map); lesson = -1; $("#dots").hidden = true; return dialog("The keyboard is ready", ["The pads, knobs and faders now do what the page shows.", "Click the other buttons in the page, for example GLOBE. The buttons of your keyboard do not reach this page."], ["Play", shut]); }
  const [kind, n, h, t] = TEACH[i]; plain.learn(kind, n); dialog(h, [t], null, ["Skip this", () => teach(i + 1)]); dotsFor(n, 0);
}
function taught() { const q = plain.asks; if (lesson < 0 || !q) return; dotsFor(q.n, q.got); if (q.got >= q.n) { const now = lesson; lesson = -1; setTimeout(() => { if ($("#tap").open) teach(now + 1); }, 700); } }
$("#teach").onclick = async () => { await start(); say(""); teach(0); };
$("#tap").addEventListener("close", () => { lesson = -1; if (plain.asks) { plain.learn(null); mem.set("plain", plain.map); } });

/* ---- the music as a file ---- */
let answer = null, saved = 0, recDone = null, busy = false;
const mSay = (t) => { $("#mSay").textContent = t || ""; }, day = () => { const d = new Date(), z = (n) => String(n).padStart(2, "0"); return `${d.getFullYear()}-${z(d.getMonth() + 1)}-${z(d.getDate())} ${z(d.getHours())}.${z(d.getMinutes())}`; };
const give = (data, type, name) => { const a = document.createElement("a"), u = URL.createObjectURL(new Blob([data], { type })); a.href = u; a.download = name; a.click(); setTimeout(() => URL.revokeObjectURL(u), 60000); };
const inTime = (ms, f) => new Promise((ok, no) => { const t = setTimeout(() => no(new Error("There was no answer. Make sure that the keyboard is on and connected.")), ms); f((v) => { clearTimeout(t); ok(v); }); });
const HEAD = [0x7d, 0x46, 0x4c], plainAnswer = (b, cmd) => { if (b[0] !== 0xf0 || b[4] !== cmd) throw new Error("There was no answer."); return b.slice(5, -1); };
const askPage = async (cmd, a) => { const b = await inTime(3000, (ok) => { answer = ok; node.port.postMessage({ sx: [...HEAD, cmd, ...a] }); }); answer = null; return plainAnswer(b, cmd); };
async function askerKeyboard() {                                   /* these questions need their own permission in the browser */
  let m; try { m = await navigator.requestMIDIAccess({ sysex: true }); } catch { throw new Error("The browser is not allowed to read the music. Click the symbol to the left of the address and allow MIDI."); }
  const i = [...m.inputs.values()].find((p) => coral(p) && there(p) && (!port || p.id === port.id)), o = [...m.outputs.values()].find((p) => coral(p) && there(p)); if (!i || !o) throw new Error("The keyboard is not connected.");
  await i.open(); await o.open(); let wait = null; const hearIt = (e) => { const d = e.data; if (wait && d[0] === 0xf0 && HEAD.every((x, k) => d[k + 1] === x) && d[4] === wait.cmd) wait.ok(Array.from(d)); }; i.addEventListener("midimessage", hearIt);
  const ask = async (cmd, a) => { try { return plainAnswer(await inTime(4000, (ok) => { wait = { cmd, ok }; o.send([0xf0, ...HEAD, cmd, ...a, 0xf7]); }), cmd); } finally { wait = null; } };
  ask.end = () => i.removeEventListener("midimessage", hearIt); return ask;
}
const onKeyboard = () => $("#where input:checked").value === "kb";
async function job(f) {
  if (busy || switching) return; busy = true; for (const b of ["#mSave", "#mOpen"]) $(b).disabled = true; let ask = null, out = null;
  try {
    await start(); const kb = onKeyboard();
    if (mode === "kb") { await toComputer("", kb); if (kb) await sleep(400); }
    else if (kb && twin.out) { out = twin.out; twin.end(); await sleep(400); }        /* the keyboard is itself meanwhile */
    if (kb && !out) out = kbOut();
    ask = kb ? await askerKeyboard() : askPage; await f(ask, (n) => mSay(`${Math.round(n * 100)} %`));
  } catch (e) { mSay(e.message); }
  ask?.end?.(); if (out && port && mode === "pc") twin.begin(out); busy = false; for (const b of ["#mSave", "#mOpen"]) $(b).disabled = false;
}
const saveIt = async (ask, tell, name) => { give(JSON.stringify(await Music.save(ask, tell)), "application/json", `${name} ${day()}.json`); };
$("#music").onclick = async () => { mSay(""); const [k, p] = document.querySelectorAll("#where input"); k.disabled = !port || isPlain(); if (!k.disabled) k.checked = true; else p.checked = true; recShow(); $("#tunes").showModal(); await start(); };
$("#mShut").onclick = () => $("#tunes").close();
$("#mSave").onclick = () => job(async (ask, tell) => { await saveIt(ask, tell, "Coral37 music"); mSay("Saved. The file is in your downloads."); });
$("#mOpen").onclick = () => { $("#mFile").value = ""; $("#mFile").click(); };
$("#mFile").onchange = async () => {
  const f = $("#mFile").files[0]; if (!f) return; let l; try { l = Music.read(await f.text()); } catch (e) { return mSay(e.message); }
  const kb = onKeyboard(); if (!confirm(`The music ${kb ? "on the keyboard" : "in this page"} is replaced by the file "${f.name}". The page first saves the music that is there now to another file. Continue?`)) return;
  job(async (ask, tell) => {
    await saveIt(ask, tell, "Coral37 music before"); const left = await Music.load(ask, l, tell); if (!kb) node.port.postMessage({ again: true });
    mSay((kb ? "Done. The keyboard starts again with the new music." : "Done. Press SEQ, then SEQ PLAY.") + (left ? " The sounds of the patterns come from an older version. Choose them again with K6." : ""));
  });
};
async function stopRec() {
  const t = taken; if (!t) return;
  await inTime(3000, (ok) => { recDone = ok; node.port.postMessage({ rec: false }); }).catch(() => {});
  recDone = taken = null; saved++; $("#mRec").textContent = "Record the sound"; $("#music").classList.remove("rec");
  give(Music.wav(t, ctx.sampleRate), "audio/wav", `Coral37 sound ${day()}.wav`);
}
$("#mRec").onclick = async () => {
  if (mode === "kb" || switching) return; await start();
  if (!taken) { taken = []; node.port.postMessage({ rec: true }); $("#mRec").textContent = "Stop and save"; $("#music").classList.add("rec"); return mSay("It records. You can close this window and play."); }
  await stopRec(); mSay("Saved. The sound file is in your downloads.");
};

/* ---- how late the sound comes ---- */
const lateShow = () => { const l = mem.get("late", null); $("#late").textContent = l === null ? "Measure the delay" : `Delay: ${l} ms`; };
const PERIOD = 700, N = 20;
function dialog(h, lines, a, b) { $("#th").textContent = h; $("#tb").textContent = ""; for (const l of lines) { const p = document.createElement("p"); p.textContent = l; $("#tb").append(p); } [["#t1", a], ["#t2", b]].forEach(([q, x]) => { $(q).hidden = !x; if (x) { $(q).textContent = x[0]; $(q).onclick = x[1]; } }); $("#dots").hidden = true; if (!$("#tap").open) $("#tap").showModal(); }
const shut = () => $("#tap").close();
$("#tap").addEventListener("close", () => { testing?.stop(); testing = null; });
$("#late").onclick = async () => { await start(); dialog("How late is the sound?", ["You will hear a steady click in your headphones.", "Press any key or pad of the keyboard with every click. The space bar works too. Follow what you hear, and do not look at the screen."], ["Start the clicks", measure], ["Close", shut]); };
function measure() {
  dialog("Press with every click", ["The first four clicks are only for getting into the beat."], null, ["Stop", shut]);
  const dots = $("#dots"); dots.hidden = false; dots.innerHTML = "<i></i>".repeat(N - 4);
  /* when a moment of the sound's clock is handed over, in the page's clock: the least of many looks */
  let off = Infinity; const look = () => { off = Math.min(off, performance.now() - ctx.currentTime * 1000); }; for (let i = 0; i < 50; i++) look(); const eye = setInterval(look, 20);
  const t0 = ctx.currentTime + 1, at = [], taps = [], osc = [];
  for (let i = 0; i < N; i++) { const o = ctx.createOscillator(), g = ctx.createGain(), t = t0 + i * PERIOD / 1000; at.push(t * 1000); o.frequency.value = i % 4 ? 1100 : 1650; g.gain.setValueAtTime(.32, t); g.gain.exponentialRampToValueAtTime(.001, t + .05); o.connect(g).connect(ctx.destination); o.start(t); o.stop(t + .06); osc.push(o); }
  const end = setTimeout(() => {
    const ms = lateness(at.map((t) => t + off), taps, PERIOD); testing.stop(); testing = null;
    if (ms === null) return dialog("That was not even enough", ["Try again. Wait until you feel the beat, then press with it."], ["Try again", measure], ["Close", shut]);
    mem.set("late", ms); lateShow(); send([["desk_late_ms", Math.min(400, ms)]]);
    dialog(`About ${ms} milliseconds`, [ms <= 40 ? "This feels immediate. You can play everything." : ms <= 90 ? "You can feel this a little. Slow chords and the round are fine." : "You hear each note clearly after you press it. With wireless headphones, most of this delay is in the wireless connection, and no page can remove it. For fast playing, use headphones with a cable.",
      "The round and the sequencer now take this delay off. What you play goes on the step that you heard."], ["Done", shut], ["Measure again", measure]);
  }, 1000 + N * PERIOD + 400);
  testing = { tap() { const t = performance.now(); taps.push(t); const i = Math.round((t - off - at[0]) / PERIOD - .2) - 4; dots.children[i]?.classList.add("h"); }, stop() { clearTimeout(end); clearInterval(eye); for (const o of osc) try { o.stop(); } catch { /* over */ } } };
}

/* ---- learn: a slim card above the keyboard; learn.js knows what comes next, and here it is drawn ---- */
const learn = new Learn.Machine({ now: () => performance.now(), kept: mem.get("learn", null), save: (k) => mem.set("learn", k),
  env: () => ({ port: !!port, plain: isPlain(), has: (kind) => !!port && (!isPlain() || kind === "key" || Object.values(plain.map).some((m) => m[0] === kind)), page: { menu: $("#tunes").open, rec: !!taken, saved } }) });
const ring = el("ring", 0, 0, 0, 0); ring.hidden = true;
const RINGS = { b: (i) => btns[i], p: (i) => pads[i], n: (i) => knobs[i].e, f: (i) => fads[i], k: (i) => keys[i] };
function mark(m) {
  wanted = m; blink = true; lamps();
  for (const e of document.querySelectorAll(".mark")) e.classList.remove("mark"); if (m[0] === "#") $(m).classList.add("mark");
  ring.hidden = !m || m[0] === "#"; if (ring.hidden) return; let r;
  if (m === "keys") r = [18, 428, 1364, 292]; else if (m === "drums") r = [770, 166, 325, 236];
  else {
    const i = +m.slice(1), g = RINGS[m[0]](i).style, v = (k) => parseFloat(g.getPropertyValue("--" + k)); r = [v("x"), v("y"), v("w"), v("h")];
    if (m[0] === "n") r = [v("x") - 12, 18, 78, 140]; else if (m[0] === "f") r = [v("x") - 15, 18, 68, 278];       /* with the name and the value below */
    else if (m[0] === "k" && r[3] > 200) { r[1] += 178; r[3] -= 178; }                                                   /* a white key: its free part */
    r = [r[0] - 6, r[1] - 6, r[2] + 12, r[3] + 12];
  }
  ["x", "y", "w", "h"].forEach((k, i) => ring.style.setProperty("--" + k, r[i]));
}
const rich = (e, t) => { e.textContent = ""; t.split("*").forEach((x, i) => { if (!x) return; if (i % 2) { const b = document.createElement("b"); b.textContent = x; e.append(b); } else e.append(x); }); };
/* the first steps on the keyboard's own screen (GLOBE held starts and ends them) would ask for something else at the same time */
let quietOnce = false;
function quiet(s) { if (!s?.tour || !learn.on || quietOnce || mode === "kb") return; quietOnce = true; send([["web_smk_button", 10, 1]]); setTimeout(() => send([["web_smk_button", 10, 0]]), 1200); }
let shownStep = "";
function teachShow() {
  const v = learn.look(), k = JSON.stringify(v); if (k === shownStep) return; shownStep = k; mark(v?.mark ?? ""); if (!v) return;
  $("#where37 b").textContent = v.name; $("#where37 span").textContent = v.count; $("#step").classList.toggle("done", !!v.done); rich($("#say37"), v.text);
  const s = $("#sSkip"); s.hidden = !!v.end && !v.next; s.textContent = v.end ? Learn.COURSES[v.next]?.name : v.done ? "Next" : "Skip"; $("#sBack").textContent = v.end ? "All courses" : "Back";
}
const card = (what) => { $("#card").hidden = !what; $("#menu").hidden = what !== "menu"; $("#step").hidden = what !== "step"; $("#learn").setAttribute("aria-expanded", String(!!what)); if (what !== "step") learn.close(); teachShow(); };
function courses() {
  const box = $(".courses"); box.textContent = "";
  for (const [id, c] of Object.entries(Learn.COURSES)) {
    const at = learn.at(id), b = document.createElement("button"), t = document.createElement("b"), i = document.createElement("small"); b.className = "course"; b.dataset.id = id; t.textContent = c.name; i.textContent = at ? `go on at step ${at + 1} of ${c.steps.length}` : c.time; b.append(t, i); b.onclick = () => course(id); box.append(b);
    if (at) { const r = document.createElement("button"); r.className = "line again"; r.textContent = "From the start"; r.setAttribute("aria-label", c.name + ", from the start"); r.onclick = () => course(id, 0); box.append(r); }
  }
  card("menu");
}
async function course(id, i) { say(""); await start(); learn.open(id, i); card("step"); quietOnce = false; quiet(learn.s); $("#sSkip").focus({ preventScroll: true }); }
const shutCard = () => { card(null); $("#learn").focus(); };
$("#learn").onclick = () => $("#card").hidden ? courses() : shutCard(); $("#mClose").onclick = $("#sClose").onclick = shutCard;
$("#sBack").onclick = () => { const at = $("#sBack"); if (learn.end || !learn.i) { courses(); $(".course").focus(); } else { learn.back(); at.focus(); } teachShow(); };
$("#sSkip").onclick = () => { if (learn.end) { const n = learn.look().next; if (n) course(n); else shutCard(); } else learn.skip(); teachShow(); };
setInterval(() => { if (learn.on) { learn.tick(); teachShow(); } }, 120);

/* ---- the first click: a browser gives sound only after one ---- */
const begin = async (quiet) => { $("#start").close(); try { await start(); } catch (e) { console.error(e); say("The sound could not start. Open the page in Chrome or Edge."); return false; } connect(quiet); return true; };
$("#go").onclick = () => begin(false); $("#first").onclick = async () => { if (await begin(true)) course("first"); };
$("#start").addEventListener("cancel", (e) => e.preventDefault());
lateShow(); portShow(); $("#start").showModal();
window.desk = { send, link, hear, learn, twin, follow, get ready() { return ready; }, get ctx() { return ctx; } };      /* for the tests */
}
