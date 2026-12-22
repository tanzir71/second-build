// Puts the phone page of Door Hand into the firmware, so there is one source for both.
//   node tools/embed.mjs          writes page.h
//   node tools/embed.mjs --check  fails when page.h is out of date
import { readFileSync, writeFileSync } from "node:fs";
const dir = new URL("../projects/door-hand/", import.meta.url);
const html = readFileSync(new URL("remote/index.html", dir), "utf8");
const js = readFileSync(new URL("remote/doorhand.js", dir), "utf8");
const page = html.replace('<script src="doorhand.js"></script>', () => "<script>\n" + js + "</script>");
if (page === html) throw new Error("script tag not found");
if (page.includes(')PAGE"')) throw new Error("page would end the C++ string");
const out = "// Made by tools/embed.mjs from remote/index.html and remote/doorhand.js. Do not edit here.\n#pragma once\nstatic const char PAGE[] PROGMEM = R\"PAGE(" + page + ")PAGE\";\n";
const file = new URL("firmware/door_hand/page.h", dir);
if (process.argv[2] === "--check") {
  if (readFileSync(file, "utf8") !== out) { console.error("page.h is out of date: run node tools/embed.mjs"); process.exit(1); }
  console.log("page.h is up to date");
} else writeFileSync(file, out);
