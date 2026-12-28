// Puts the parts of the page into one file. Run: node src/build.mjs
import { readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path"; import { fileURLToPath } from "node:url";
const d = dirname(fileURLToPath(import.meta.url)), f = n => readFileSync(join(d, n), "utf8");
let p = f("page.html"); for (const [m, n] of [["STYLE", "style.css"], ["CORE", "core.js"], ["SYNTH", "synth.js"], ["LESSONS", "lessons.js"], ["APP", "app.js"]]) p = p.replace(`/*${m}*/`, () => "\n" + f(n));
writeFileSync(join(d, "../index.html"), p); console.log("index.html", p.length);
