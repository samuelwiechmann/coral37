// node desk/tests/plain_test.mjs [FOLDER]     The page in a real Chrome, with a simulated SMK-37 that has other firmware, and one with Coral37. About 40 seconds.
import { chrome } from "./chrome.mjs";
const c = await chrome(), to = process.argv[2]; let bad = 0; const ok = (g, t, x = "") => { if (!g) bad++; console.log(g ? "ok  " : "FAIL", t, x); };
const note = () => c.run("document.querySelector('#note').hidden ? '' : document.querySelector('#note span').textContent"), head = () => c.run("document.querySelector('#tap').open ? document.querySelector('#th').textContent : ''");
const shown = () => c.run("!document.querySelector('#teach').hidden"), down = () => c.run("[...document.querySelectorAll('.dn')].map(e=>e.className).join()");
const shot = (n) => to && c.shot(`${to}/${n}.png`), say = (...m) => c.run(`midi2(${m})`);
try {
  /* three ports, as the stock firmware has them; the second one repeats the first */
  await c.run("fake.i.name='SMK-37 Pro'; fake.o.name='SMK-37 Pro'; fake.j={name:'MIDIIN2 (SMK-37 Pro)',state:'connected',async open(){}}; navigator.requestMIDIAccess=async()=>fake.a={inputs:new Map([['j',fake.j],['i',fake.i]]),outputs:new Map([['o',fake.o]])}; window.midi2=(...m)=>{fake.i.onmidimessage({data:new Uint8Array(m)});fake.j.onmidimessage({data:new Uint8Array(m)})}; 1");
  await shot("start"); await c.run("document.querySelector('#go').click()"); await c.wait(4500);
  ok(await shown() && /Play the keys now/.test(await note()), "stock firmware: the keys play, and the page offers the set-up", await note()); await shot("offer");
  await c.run("window.n=0; const w=AudioWorkletNode; 1"); await say(0x90, 60, 100); ok(await down() === "k dn", "a key goes down once", await down()); await say(0x80, 60, 0); ok(await down() === "", "and up");
  await c.run("document.querySelector('#teach').click()"); await c.wait(300); ok(await head() === "Press the pads", "the pads first"); for (let i = 0; i < 16; i++) { await say(0x99, 36 + i, 90); await say(0x99, 36 + i, 0); if (i === 5) await shot("pads"); }
  await c.wait(900); ok(await head() === "Turn the knobs", "then the knobs", await head()); for (let i = 0; i < 8; i++) for (const v of [30, 31, 32]) await say(0xb0, 70 + i, v);
  await c.wait(900); ok(await head() === "Move the faders", "then the faders", await head()); await c.run("document.querySelector('#t2').click()"); await c.wait(300); ok(await head() === "The keyboard is ready", "a step can be skipped", await head()); await shot("ready"); await c.run("document.querySelector('#t1').click()"); await c.wait(300);
  await say(0x99, 41, 90); ok(await down() === "pad dn", "a pad", await down()); await say(0x99, 41, 0); const k = () => c.run("document.querySelectorAll('.knob')[7].style.getPropertyValue('--a')"); const a = await k(); await say(0xb0, 77, 40); ok(await k() !== a, "a knob", a + " to " + await k());
  ok((await c.run("localStorage.getItem('desk37-plain')")).length > 200, "the page keeps it"); await c.run("document.querySelector('#music').click()"); await c.wait(400); ok(await c.run("document.querySelector('#where input[value=kb]').disabled"), "music files: only the page's own"); await c.run("document.querySelector('#mShut').click()");
  /* the same cable, now Coral37: it says so on channel 14 */
  await c.run("midi(0x9d, 60, 90)"); await c.wait(200); ok(!(await shown()), "Coral37 speaks: the set-up goes away");
  await c.run("localStorage.setItem('desk37-oldTwin', 'true')");                /* (its hint about the screen: twin_page_test.mjs) */
  await c.open(); await c.run("document.querySelector('#go').click()"); await c.wait(500); await c.run("midi(0xbd, 3, 0)"); await c.wait(4000); ok(!(await shown()) && await note() === "", "with Coral37 the page is as before", await note());
  await c.run("midi(0x90, 60, 90)"); ok(await down() === "", "its chords on channel 1 are not played twice"); await c.run("midi(0x9d, 60, 90)"); ok(await down() === "k dn", "a key of Coral37"); 
  ok(!c.errors.length, "no errors", c.errors.join());
} finally { await c.close(); }
console.log(bad ? bad + " FAILED" : "all checks passed"); process.exit(bad ? 1 : 0);
