// A Chrome of its own (empty profile, no window) that opens desk/index.html from the disk, for the tests.
import { spawn } from "node:child_process"; import { mkdtempSync, rmSync } from "node:fs"; import { tmpdir } from "node:os"; import { join } from "node:path"; import { pathToFileURL, fileURLToPath } from "node:url";
export async function chrome(file = fileURLToPath(new URL("../index.html", import.meta.url)), size = "1440,900") {
  const dir = mkdtempSync(join(tmpdir(), "desk37-")), port = 9300 + Math.floor(Math.random() * 600);
  const p = spawn(process.env.CHROME || "C:/Program Files/Google/Chrome/Application/chrome.exe", ["--headless=new", `--remote-debugging-port=${port}`, `--user-data-dir=${dir}`, `--window-size=${size}`, "--mute-audio", "--no-first-run", "about:blank"], { stdio: "ignore" });
  let t; for (let i = 0; i < 60 && !t; i++) { await new Promise((r) => setTimeout(r, 200)); try { t = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find((x) => x.type === "page"); } catch { /* not yet */ } }
  const ws = new WebSocket(t.webSocketDebuggerUrl); await new Promise((r) => (ws.onopen = r)); let n = 0; const wait = new Map(), errors = [];
  ws.onmessage = (e) => { const m = JSON.parse(e.data); if (m.id) { wait.get(m.id)?.(m); wait.delete(m.id); } else if (m.method === "Runtime.exceptionThrown") errors.push(m.params.exceptionDetails.exception?.description || m.params.exceptionDetails.text); else if (m.method === "Runtime.consoleAPICalled" && m.params.type === "error") errors.push(m.params.args.map((a) => a.value ?? a.description).join(" ")); };
  const cmd = (method, params = {}) => new Promise((r) => { wait.set(++n, r); ws.send(JSON.stringify({ id: n, method, params })); });
  const run = async (x) => { const r = (await cmd("Runtime.evaluate", { expression: x, awaitPromise: true, returnByValue: true, userGesture: true })).result; if (r.exceptionDetails) throw new Error(r.exceptionDetails.exception?.description || r.exceptionDetails.text); return r.result.value; };
  await cmd("Runtime.enable"); await cmd("Page.enable");
  /* a keyboard of paper: midi(status, a, b) speaks as the SMK-37 does; nothing real is touched */
  await cmd("Page.addScriptToEvaluateOnNewDocument", { source: `window.fake={sent:[],i:{name:"CoralFlower FM-1",state:"connected",async open(){}},o:{name:"CoralFlower FM-1",state:"connected",async open(){},send(m){fake.sent.push([...m])}},a:null};navigator.requestMIDIAccess=async()=>fake.a={inputs:new Map([["i",fake.i]]),outputs:new Map([["o",fake.o]])};window.midi=(...m)=>fake.i.onmidimessage({data:new Uint8Array(m)});` });
  const open = async () => { await cmd("Page.navigate", { url: pathToFileURL(file).href }); await new Promise((r) => setTimeout(r, 900)); };
  await open();
  return { run, cmd, errors, open, wait: (ms) => new Promise((r) => setTimeout(r, ms)),
    async shot(to) { const { writeFileSync } = await import("node:fs"); writeFileSync(to, Buffer.from((await cmd("Page.captureScreenshot", { format: "png" })).result.data, "base64")); },
    async close() { await cmd("Browser.close"); await new Promise((r) => { p.on("exit", r); setTimeout(r, 3000); }); await new Promise((r) => setTimeout(r, 300)); try { rmSync(dir, { recursive: true, force: true, maxRetries: 5 }); } catch { /* Windows holds a file */ } } };
}
