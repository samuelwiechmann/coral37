// node desk/tests/seq_test.mjs     The rows of the sequencer: K2 step, K3 line or drum, K4 row; the pads on Drums; clear; the page follows the music
import { engine } from "./engine.mjs";

const e = await engine();
const x = e.x;
const B = { LEFT: 2, RIGHT: 3, OCTUP: 5, REPEAT: 7, SCALE: 8, PATCH: 12, PARA: 13, SEQ: 15, PLAY: 16, REC: 17 };
const btn = (b) => { x.web_smk_button(b, 1); e.ms(60); x.web_smk_button(b, 0); e.ms(250); };
const pad = (p, v = 90) => { x.desk_pad(p, v); e.ms(60); x.desk_pad(p, 0); e.ms(60); };
const chord = (p, k, t = 200) => {
    if (p >= 0) { x.desk_pad(p, 90); e.ms(50); }
    x.desk_key(k, 90); e.ms(t); x.desk_key(k, 0); e.ms(40);
    if (p >= 0) x.desk_pad(p, 0);
    e.ms(120);
};
const knob = (k, d) => { for (let i = 0; i < Math.abs(d); i++) { x.desk_knob(k, Math.sign(d)); e.ms(40); } };
const hit = (q, v = 90) => pad((q & 3) + 4 + (q >> 2) * 8, v);
const lum = (c) => ((c >> 16) & 255) + ((c >> 8) & 255) + (c & 255);

let fail = 0;
function ok(cond, text) {
    if (cond) {
        console.log("ok   " + text);
    } else {
        console.log("FAIL " + text);
        fail++;
    }
}

e.ms(6500);
btn(B.PATCH);
e.ms(1200);
btn(B.SEQ);

// --- 1. SCR_SQ stays as before ---
let s = e.state();
ok(s.knobs[2][0] === "Pattern" && s.knobs[2][1] === "A", "SCR_SQ K3 names Pattern A");
ok(s.knobs[1][0] === "Row" && s.knobs[1][1] === "Chords" && s.knobs[3][0] === "Sound", "SCR_SQ K2 names Row Chords, K4 its sound");
ok(s.pads[0][0] === "A" && s.pads[0][1] === "pattern" && s.pads[8][0] === "E", "SCR_SQ left pads are patterns");
knob(2, 1);
s = e.state();
ok(s.seq.pat === 1 && s.knobs[2][1] === "B", "SCR_SQ K3 switches pattern");
const snd = s.knobs[3][1];
knob(3, 1);
s = e.state();
ok(s.seq.trk === 0 && s.knobs[3][1] !== snd, "SCR_SQ K4 changes the sound, not the row");
knob(1, 1);
s = e.state();
ok(s.seq.trk === 1 && s.knobs[1][1] === "Bass", "SCR_SQ K2 switches row");
pad(2);
s = e.state();
ok(s.seq.pat === 2 && s.knobs[2][1] === "C", "SCR_SQ left pad selects pattern C");
pad(0);
knob(1, -1);

// --- 2. SCR_SQED Chords/Bass/Layer knobs and arrows ---
btn(B.PARA);
s = e.state();
ok(s.seq.trk === 0 && s.seq.nofr === 0 && s.seq.bar === 0 && s.seq.step === 0, "Chords opens with frame shown at 1:1");
ok(s.knobs[1][0] === "Step" && s.knobs[1][1] === "1", "Chords K2 names Step 1");
ok(s.knobs[2][0] === "Line" && s.knobs[2][1] === "1", "Chords K3 names Line 1");
ok(s.knobs[3][0] === "Row" && s.knobs[3][1] === "Chords", "Chords K4 names Row Chords");

knob(1, 2);
s = e.state();
ok(s.seq.bar === 0 && s.seq.step === 2 && s.knobs[1][1] === "3", "Chords K2 moves step right");
knob(1, 6);
s = e.state();
ok(s.seq.bar === 1 && s.seq.step === 0 && s.knobs[2][1] === "2", "Chords K2 wraps into next bar");
knob(1, -1);
s = e.state();
ok(s.seq.bar === 0 && s.seq.step === 7, "Chords K2 wraps back into previous bar");
btn(B.RIGHT);
s = e.state();
ok(s.seq.bar === 1 && s.seq.step === 0, "Chords right arrow moves step");
btn(B.LEFT);
s = e.state();
ok(s.seq.bar === 0 && s.seq.step === 7, "Chords left arrow moves step back");

// K3 line across bars with different step counts
knob(1, -5); // bar 0, step 2 of 8 (beat 2)
knob(2, 1);  // bar 1, step 2 of 8
s = e.state();
ok(s.seq.bar === 1 && s.seq.step === 2, "Chords K3 moves down one line");
knob(5, 2);  // bar 1 STEPS: 8 -> 12 -> 16 (step 2 -> 4)
s = e.state();
ok(s.knobs[5][1] === "16" && s.seq.step === 4, "bar 1 set to 16 steps");
knob(2, -1); // back to bar 0 (8 steps)
s = e.state();
ok(s.seq.bar === 0 && s.seq.step === 2, "K3 up 16->8 grid keeps same time in bar");
knob(2, 1);  // down to bar 1 (16 steps)
s = e.state();
ok(s.seq.bar === 1 && s.seq.step === 4, "K3 down 8->16 grid keeps same time in bar");
knob(1, 8);  // bar 1, step 12 of 16 (beat 4)
knob(2, 1);  // down to bar 2 (8 steps)
s = e.state();
ok(s.seq.bar === 2 && s.seq.step === 6, "K3 down 16->8 at beat 4 lands on step 6, not bar 3");
knob(2, -1); // back to bar 1 (16 steps)
s = e.state();
ok(s.seq.bar === 1 && s.seq.step === 12, "K3 up 8->16 at beat 4 lands on step 12");

// K3 with OCT+ held copies bar; K2 with PARA moves chord; K2 with SCALE erases
knob(2, -1); // bar 0, step 6 of 8
knob(1, -6); // bar 0, step 0
chord(2, 12);
s = e.state();
ok(s.seq.ev[0] === 1, "chord written at bar 0 step 0");
x.web_smk_button(B.OCTUP, 1); e.ms(60);
knob(2, 1);
x.web_smk_button(B.OCTUP, 0); e.ms(120);
s = e.state();
ok(s.seq.ev[0] === 2 && s.seq.bar === 1, "K3 with OCT+ held copies bar");

knob(2, -1); // bar 0, step 0
x.web_smk_button(B.PARA, 1); e.ms(60);
knob(1, 2);
x.web_smk_button(B.PARA, 0); e.ms(120);
s = e.state();
ok(s.seq.step === 2 && s.seq.ev[0] === 2 && s.knobs[1][0] === "Step", "K2 with PARA held moves chord and stays on page");

x.web_smk_button(B.PARA, 1); e.ms(60);
knob(2, 2); // move chord down 2 bars (0 -> 1 -> 2, preserving time in bar)
x.web_smk_button(B.PARA, 0); e.ms(120);
s = e.state();
ok(s.seq.bar === 2 && s.seq.step === 2 && s.seq.ev[0] === 2 && s.knobs[1][0] === "Step", "K3 with PARA held moves chord across lines");
x.web_smk_button(B.PARA, 1); e.ms(60);
knob(2, -2);
x.web_smk_button(B.PARA, 0); e.ms(120);

x.web_smk_button(B.SCALE, 1); e.ms(60);
knob(1, 1);
x.web_smk_button(B.SCALE, 0); e.ms(120);
s = e.state();
ok(s.seq.ev[0] === 1, "K2 with SCALE held erases chord");

// Hidden frame on Chords: K2 and K3 show frame first without moving
btn(B.PLAY);
btn(B.REC);
btn(B.REC);
s = e.state();
ok(s.seq.nofr === 1 && s.knobs[1][1] === "-", "hidden frame on Chords shows Step -");
const bKeep = s.seq.bar;
knob(2, 1);
s = e.state();
ok(s.seq.nofr === 0 && s.seq.bar === bKeep, "Chords K3 first turn only shows hidden frame");
btn(B.REC);
btn(B.REC);
const sKeep = e.state().seq.step;
knob(1, 1);
s = e.state();
ok(s.seq.nofr === 0 && s.seq.step === sKeep, "Chords K2 first turn only shows hidden frame");
btn(B.PLAY);

// K4 switches rows; Drums starts hidden, others shown; pattern unchanged on SCR_SQED
knob(3, 1);
s = e.state();
ok(s.seq.trk === 1 && s.seq.nofr === 0 && s.seq.pat === 0, "K4 to Bass shows frame");
knob(3, 1);
s = e.state();
ok(s.seq.trk === 2 && s.seq.nofr === 0, "K4 to Layer shows frame");
knob(3, 1);
s = e.state();
ok(s.seq.trk === 3 && s.seq.nofr === 1, "K4 to Drums hides frame");
knob(3, -1);
s = e.state();
ok(s.seq.trk === 2 && s.seq.nofr === 0, "K4 back to Layer shows frame");
knob(3, 1);
btn(B.PARA); // back to SCR_SQ on Drums
btn(B.PARA); // open Drums from SCR_SQ
s = e.state();
ok(s.seq.trk === 3 && s.seq.nofr === 1, "opening Drums from SCR_SQ starts with frame hidden");

// --- 3. Drums knobs and arrows ---
ok(s.knobs[1][0] === "Step" && s.knobs[1][1] === "-", "Drums K2 names Step - while hidden");
ok(s.knobs[2][0] === "Drum" && s.knobs[2][1] === "Kick", "Drums K3 names Drum Kick");
ok(s.knobs[3][0] === "Row" && s.knobs[3][1] === "Drums", "Drums K4 names Row Drums");

knob(2, 1);
s = e.state();
ok(s.seq.lane === 1 && s.knobs[2][1] === "Snare" && s.seq.nofr === 1, "Drums K3 picks Snare and keeps frame hidden");
knob(2, 4);
s = e.state();
ok(s.seq.lane === 6 && s.knobs[2][1] === "Mid tom", "Drums K3 picks Mid tom (pad 5)");
knob(2, 5);
s = e.state();
ok(s.seq.lane === 9 && s.knobs[2][1] === "Bell", "Drums K3 clamps at Bell (pad 7)");
knob(2, -10);
s = e.state();
ok(s.seq.lane === 0 && s.knobs[2][1] === "Kick", "Drums K3 clamps at Kick (pad 0)");

// Non-pad lane (Low tom, lane 5 via upper key F#4 = ek 18) counts as pad 5
x.desk_key(18, 90); e.ms(60); x.desk_key(18, 0); e.ms(60);
s = e.state();
ok(s.seq.lane === 5 && s.knobs[2][1] === "Low tom", "upper key picks non-pad lane Low tom");
knob(2, 1);
s = e.state();
ok(s.seq.lane === 8 && s.knobs[2][1] === "Rim", "Drums K3 from Low tom goes to Rim (pad 6)");
x.desk_key(18, 90); e.ms(60); x.desk_key(18, 0); e.ms(60);
knob(2, -1);
s = e.state();
ok(s.seq.lane === 4 && s.knobs[2][1] === "Open hat", "Drums K3 left from Low tom goes to Open hat (pad 4)");
knob(2, -10);

btn(B.RIGHT);
s = e.state();
ok(s.seq.bar === 1 && s.seq.nofr === 1, "Drums right arrow changes bar while stopped");
btn(B.RIGHT);
s = e.state();
ok(s.seq.bar === 0, "Drums arrow wraps over track bars");

knob(1, 1);
s = e.state();
ok(s.seq.nofr === 0 && s.seq.step === 0 && s.knobs[1][1] === "1", "Drums K2 first turn only shows frame");
knob(1, 1);
s = e.state();
ok(s.seq.step === 1 && s.knobs[1][1] === "2", "Drums K2 moves step right");
knob(1, 15);
s = e.state();
ok(s.seq.bar === 1 && s.seq.step === 0, "Drums K2 wraps into next playing bar");
knob(1, 16);
s = e.state();
ok(s.seq.bar === 0 && s.seq.step === 0, "Drums K2 wraps back to bar 0");
knob(1, -1);
s = e.state();
ok(s.seq.bar === 1 && s.seq.step === 15, "Drums K2 wraps backward to end of bar 1");
knob(1, 1); // bar 0, step 0

// --- 4. Drums pads (8 steps + 8 drums, NOTE REPEAT d16, lights, desk names) ---
s = e.state();
ok(s.seq.d16 === 0 && s.leds[B.REPEAT] === 0, "Drums starts in 8-step + drums mode, NOTE REPEAT LED off");
ok(s.pads[0][0] === "1" && s.pads[0][1] === "step" && s.pads[11][0] === "8" && s.pads[11][1] === "step", "left pads report steps 1-8");
ok(s.pads[4][0] === "KICK" && s.pads[5][0] === "SNARE" && s.pads[15][0] === "BELL", "right pads report drum names");

// Right pad with frame shown: picks drum and toggles hit at bar/step
hit(1);
s = e.state();
ok(s.seq.lane === 1 && (s.seq.hits[1] & 1) !== 0, "right pad picks Snare and sets hit at frame step");
hit(1);
s = e.state();
ok((s.seq.hits[1] & 1) === 0, "right pad again removes Snare hit at frame step");
hit(0);
e.ms(150);
s = e.state();
ok(s.seq.lane === 0 && (s.seq.hits[0] & 1) !== 0, "right pad picks Kick and sets hit at step 0");
ok(lum(s.rgb[4]) > lum(s.rgb[5]), "picked drum pad LED is brighter than other drum pads");

// Left pads: steps 1-8 of picked drum, with strength
pad(2); // q=2 -> step 2
pad(8); // q=4 -> step 4
s = e.state();
ok((s.seq.hits[0] & (1 << 2)) !== 0 && (s.seq.hits[0] & (1 << 4)) !== 0, "left pads set steps 3 and 5 (q=2, q=4)");
pad(2);
s = e.state();
ok((s.seq.hits[0] & (1 << 2)) === 0, "left pad again removes step 3");

pad(1, 10); // soft hit on step 1
pad(3, 90); // loud hit on step 3
e.ms(100);
s = e.state();
ok((s.seq.hits[0] & (1 << 1)) !== 0 && (s.seq.hits[0] & (1 << 3)) !== 0 && lum(s.rgb[3]) > lum(s.rgb[1]), "left pads keep hit strength (loud brighter than soft)");
pad(1);
pad(3);

// Second half (steps 9-16)
knob(1, 8); // step 8
s = e.state();
ok(s.seq.step === 8 && s.pads[0][0] === "9" && s.pads[8][0] === "13" && s.pads[11][0] === "16", "left pads shift to steps 9-16 when step >= 8");
pad(0); // q=0 -> step 8
pad(9); // q=5 -> step 13
s = e.state();
ok((s.seq.hits[0] & (1 << 8)) !== 0 && (s.seq.hits[0] & (1 << 13)) !== 0, "left pads edit steps 9 and 14 in second half");

// Right pad with frame hidden only plays & picks (no hit change)
btn(B.PLAY);
e.ms(80);
btn(B.PLAY);
s = e.state();
ok(s.seq.nofr === 1, "SEQ PLAY hides frame on Drums");
hit(2); // Clap
s = e.state();
ok(s.seq.lane === 2 && s.seq.hits[2] === 0, "right pad with hidden frame picks Clap without adding a hit");

// NOTE REPEAT switches d16 (all 16 pads steps)
btn(B.REPEAT);
s = e.state();
ok(s.seq.d16 === 1 && s.leds[B.REPEAT] === 1, "NOTE REPEAT turns on d16 and its LED");
ok(s.pads[0][0] === "1" && s.pads[4][0] === "5" && s.pads[15][0] === "16" && s.pads[15][1] === "step", "d16 reports 16 steps on pads");
pad(14); // step 14 of Clap
s = e.state();
ok((s.seq.hits[2] & (1 << 14)) !== 0, "d16 pad 14 sets step 15 of Clap");
btn(B.REPEAT);
s = e.state();
ok(s.seq.d16 === 0 && s.leds[B.REPEAT] === 0 && s.pads[4][0] === "KICK", "NOTE REPEAT again restores 8 steps + drums");

// --- 5. Clear (SEL / SCALE) on Drums ---
hit(0); // pick Kick (frame still hidden, no edit); bar 0 Kick has steps 0, 4, 8, 13
knob(1, 1); // show frame at step 8
s = e.state();
ok(s.seq.nofr === 0 && s.seq.step === 8 && (s.seq.hits[0] & (1 << 8)) !== 0, "frame shown on Kick step 8");
btn(B.SCALE); // clear single step
s = e.state();
ok((s.seq.hits[0] & (1 << 8)) === 0 && (s.seq.hits[0] & 1) !== 0 && (s.seq.hits[0] & (1 << 4)) !== 0, "SEL with frame shown clears only current step");

btn(B.PLAY); e.ms(80); btn(B.PLAY); // hide frame (bar 0)
btn(B.SCALE); // clear whole bar for Kick
s = e.state();
ok(s.seq.hits[0] === 0 && (s.seq.hits[2] & (1 << 14)) !== 0, "SEL with frame hidden clears picked drum in bar, keeps other drums");

// --- 6. Page follows music on Drums & arrow stops following ---
knob(1, 1); // show frame
btn(B.RIGHT); // bar 1
s = e.state();
ok(s.seq.nofr === 0 && s.seq.bar === 1, "on bar 1 with frame shown before PLAY");
btn(B.PLAY);
s = e.state();
ok(s.seq.play === 1 && s.seq.nofr === 1 && s.seq.bar === 0, "PLAY hides frame and jumps to bar 0");
let sawBar1 = false;
for (let i = 0; i < 40; i++) {
    e.ms(100);
    if (e.state().seq.bar === 1) { sawBar1 = true; break; }
}
ok(sawBar1, "Drums page follows playing bar to bar 1");
btn(B.LEFT); // back to bar 0 while playing -> must show frame and stop following
s = e.state();
ok(s.seq.nofr === 0 && s.seq.bar === 0, "Drums arrow while playing shows frame and changes bar");
let jumped = false;
for (let i = 0; i < 30; i++) {
    e.ms(100);
    if (e.state().seq.bar !== 0) { jumped = true; break; }
}
ok(!jumped, "Drums page stays on arrow-picked bar while frame is shown");
btn(B.PLAY);

// --- 7. Recording drums on Drums page hides frame and records hits ---
s = e.state();
ok(s.seq.nofr === 0, "frame shown before REC on Drums");
const evBefore = s.seq.ev[3];
btn(B.REC);
s = e.state();
ok(s.seq.rec === 1 && s.seq.nofr === 1, "REC on Drums starts recording and hides frame");
for (let i = 0; i < 40 && e.state().seq.count; i++) e.ms(100);
hit(0); e.ms(250);
hit(1); e.ms(250);
hit(3); e.ms(250);
btn(B.REC);
btn(B.PLAY);
s = e.state();
ok(s.seq.rec === 0 && s.seq.ev[3] > evBefore, "recording drums with pads adds hits");

if (fail) {
    console.log(fail + " failed");
    process.exit(1);
}
console.log("all passed");
