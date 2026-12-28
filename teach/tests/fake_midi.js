// A simulated keyboard for the browser. Paste it into the console of the open page, then click "Connect the keyboard".
// It follows MIDI.md. fake.go("9C2E5A 9D3C5A ...") sends messages, fake.fail = "deny" | "busy" | "none" simulates a fault.
window.fake = {
  fail: "", sent: [], mode: 0,
  input: { name: "CoralFlower FM-1", type: "input", state: "connected", onmidimessage: null, async open() { if (fake.fail === "busy") throw new Error("in use"); return this; } },
  output: { name: "CoralFlower FM-1", type: "output", state: "connected", async open() { return this; }, send(m) { fake.sent.push([...m]); if (m[0] === 0xbd && m[1] === 3 && m[2] === 127) setTimeout(() => fake.go("ED0040 BD0100 BD4000 BD030" + fake.mode), 5); } },
  go(s) { for (const m of s.trim().split(/\s+/)) this.input.onmidimessage?.({ data: Uint8Array.from(m.match(/../g).map(x => parseInt(x, 16))) }); },
  plug(on) { this.input.state = this.output.state = on ? "connected" : "disconnected"; this.access.onstatechange?.({ port: this.input }); },
};
fake.access = { get inputs() { return new Map(fake.fail === "none" ? [] : [["i", fake.input]]); }, get outputs() { return new Map([["o", fake.output]]); }, onstatechange: null };
Object.defineProperty(navigator, "requestMIDIAccess", { configurable: true, value: async () => { if (fake.fail === "deny") throw new DOMException("no", "SecurityError"); return fake.access; } });
