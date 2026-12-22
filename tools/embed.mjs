// Puts each phone page into its firmware, so there is one source for both.
//   node tools/embed.mjs          writes every page.h
//   node tools/embed.mjs --check  fails when a page.h is out of date
import { existsSync, readdirSync, readFileSync, writeFileSync } from "node:fs";

const read = (path) => readFileSync(new URL(`../projects/${path}`, import.meta.url), "utf8");
const pages = [
  {
    from: "remote/index.html and remote/doorhand.js",
    to: "door-hand/firmware/door_hand/page.h",
    page() {
      const html = read("door-hand/remote/index.html");
      const page = html.replace('<script src="doorhand.js"></script>', () => "<script>\n" + read("door-hand/remote/doorhand.js") + "</script>");
      if (page === html) throw new Error("door-hand: script tag not found");
      return page;
    },
  },
];
// Every other project that has page/index.html and one firmware folder gets that page packed into it.
for (const slug of readdirSync(new URL("../projects/", import.meta.url)).sort()) {
  const here = new URL(`../projects/${slug}/`, import.meta.url);
  if (slug === "door-hand" || !existsSync(new URL("page/index.html", here)) || !existsSync(new URL("firmware/", here))) continue;
  const sketches = readdirSync(new URL("firmware/", here));
  if (sketches.length !== 1) throw new Error(`${slug}: expected one folder in firmware/`);
  pages.push({ from: "page/index.html", to: `${slug}/firmware/${sketches[0]}/page.h`, page: () => read(`${slug}/page/index.html`) });
}

let stale = 0;
for (const p of pages) {
  const page = p.page();
  if (page.includes(')PAGE"')) throw new Error(`${p.to}: the page would end the C++ string`);
  const out = `// Made by tools/embed.mjs from ${p.from}. Do not edit here.\n#pragma once\nstatic const char PAGE[] PROGMEM = R"PAGE(` + page + ')PAGE";\n';
  const file = new URL(`../projects/${p.to}`, import.meta.url);
  if (process.argv[2] !== "--check") writeFileSync(file, out);
  else if (!existsSync(file) || readFileSync(file, "utf8") !== out) { console.error(`${p.to} is out of date: run node tools/embed.mjs`); stale++; }
}
if (process.argv[2] === "--check") {
  if (stale) process.exit(1);
  console.log("every page.h is up to date");
}
