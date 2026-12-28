// Puts the page into one file, desk/index.html. Run: node desk/src/build.mjs   (nothing comes from the internet)
import { readFileSync, writeFileSync } from "node:fs"; import { gzipSync } from "node:zlib";
import { dirname, join } from "node:path"; import { fileURLToPath } from "node:url";
const d = dirname(fileURLToPath(import.meta.url)), f = (n) => readFileSync(join(d, n), "utf8");
const data = `const WASM = "${gzipSync(readFileSync(join(d, "coral37.wasm")), { level: 9 }).toString("base64")}";\nconst WORKLET = ${JSON.stringify(f("worklet.js")).replaceAll("</", "<\\/")};`;
let p = f("page.html"); for (const [m, t] of [["STYLE", f("style.css")], ["LINK", f("link.js")], ["TWIN", f("twin.js")], ["FOLLOW", f("follow.js")], ["MUSIC", f("music.js")], ["LEARN", f("learn.js")], ["DATA", data], ["APP", f("app.js")]]) { if (!p.includes(`/*${m}*/`)) throw m; p = p.replace(`/*${m}*/`, () => "\n" + t); }
writeFileSync(join(d, "../index.html"), p); console.log("desk/index.html", p.length);
