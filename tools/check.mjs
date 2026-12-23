// node tools/check.mjs    Checks that the pages, the guides and the code agree.
import { existsSync, readFileSync, readdirSync, statSync } from "node:fs";
import { dirname, join, normalize } from "node:path";
import { fileURLToPath } from "node:url";
import { spawnSync } from "node:child_process";

const ROOT = join(dirname(fileURLToPath(import.meta.url)), "..");
const at = (...p) => join(ROOT, ...p);
const text = (...p) => readFileSync(at(...p), "utf8");
let checks = 0;
const wrong = [];
const check = (good, message) => { checks++; if (!good) wrong.push(message); };
const NEED = ["slug", "order", "name", "line", "version", "facts", "costNote", "alt", "why", "does", "limits", "safety", "partGroups", "parts", "tools", "wiring", "steps", "problems", "tests", "log", "sources", "prices", "code"];
const COLOURS = ["red", "black", "yellow", "blue", "green", "orange", "purple", "white"];

// the list of projects by other people: each needs a name, a line, what to buy, who made it and a web address
{
  const others = JSON.parse(text("site", "elsewhere.json"));
  check(Array.isArray(others) && others.length > 0, "site/elsewhere.json: the list is empty");
  for (const e of others) {
    for (const f of ["name", "by", "what", "need", "url"]) check(typeof e[f] === "string" && e[f].trim().length > 0, `site/elsewhere.json: "${e.name}" has no "${f}"`);
    check(/^https:\/\//.test(e.url || ""), `site/elsewhere.json: "${e.name}" needs an https address`);
    // under each: our own version of the idea and how it differs, or one sentence on why there is none
    if (e.ours !== undefined) {
      check(typeof e.ours === "string" && existsSync(at("projects", e.ours, "project.json")), `site/elsewhere.json: "${e.name}" names "${e.ours}" as our version, and there is no such project`);
      check(typeof e.oursNote === "string" && e.oursNote.trim().length > 0, `site/elsewhere.json: "${e.name}" has no "oursNote": how our version differs`);
      check(e.gap === undefined, `site/elsewhere.json: "${e.name}" has both "ours" and "gap"`);
    } else {
      check(typeof e.gap === "string" && e.gap.split(". ").length > 1, `site/elsewhere.json: "${e.name}" needs "ours" or "gap": our own version, or two sentences or more on why there is none`);
    }
  }
  check(new Set(others.map((e) => e.url)).size === others.length, "site/elsewhere.json: one address is there twice");
}

for (const dir of readdirSync(at("projects"))) {
  if (!existsSync(at("projects", dir, "project.json"))) continue;
  const p = JSON.parse(text("projects", dir, "project.json")), say = (m) => `${dir}: ${m}`;
  for (const f of NEED) check(p[f] !== undefined, say(`"${f}" is missing`));
  check(p.slug === dir, say("slug and folder name differ"));
  // nothing on this site may need a soldering iron
  check(p.noSolder === true, say('set "noSolder": true. Every project has to work with no soldering'));
  check(!p.tools.some((t) => /solder/i.test(t)), say("a soldering iron is in the tools"));
  const groups = new Set(p.partGroups.map((g) => g.id)), ids = p.parts.map((x) => x.id);
  check(new Set(ids).size === ids.length, say("two parts have the same id"));
  for (const x of p.parts) {
    check(groups.has(x.group), say(`part ${x.id} is in no group`));
    check(x.usd?.length === 2 && x.usd[0] <= x.usd[1], say(`part ${x.id} needs a low and a high price`));
    check(x.find && Array.isArray(x.instead), say(`part ${x.id} needs "find" and "instead"`));
  }
  const shown = new Set();
  for (const s of p.steps) {
    check(s.do.length && s.check && s.minutes > 0, say(`step "${s.title}" needs "do", "check" and "minutes"`));
    for (const w of s.wiring || []) { check(p.wiring[w], say(`step "${s.title}" shows a wiring block that is not there`)); shown.add(w); }
    if (s.image) check(p.alt[s.image], say(`picture ${s.image} has no description`));
    if (s.app) check(p.app, say(`step "${s.title}" shows the button of a page the project does not have`));
  }
  if (p.app) check(p.app.label && existsSync(at("projects", dir, p.app.path, "index.html")), say(`"app" needs a label and a folder with index.html`));
  p.wiring.forEach((b, i) => {
    check(shown.has(i), say(`wiring block "${b.board}" is in no step`));
    for (const m of b.modules) for (const pin of m.pins) check(COLOURS.includes(pin[2]), say(`wire colour ${pin[2]} is not known`));
  });
  for (const t of p.tests) check(t.state === "open" || (t.state === "pass" && t.how), say(`test "${t.what}" needs a state, and "how" when it passed`));
  for (const c of p.code) check(existsSync(at("projects", dir, c.path)), say(`${c.path} does not exist`));
  for (const n of ["hero", "hero-small", "exploded", "exploded-small"]) check(existsSync(at("projects", dir, "images", n + ".webp")), say(`images/${n}.webp does not exist`));
  for (const s of [...p.sources, ...p.prices]) check(/^https?:\/\//.test(s.url), say(`"${s.title || s.item}" needs a link`));

  // every pin in config.h is in the drawing, and the other way round
  const config = p.code.find((c) => c.path.endsWith("config.h"));
  if (config) {
    const onBoard = /PIN_(LED|RGB)\b/; // lights that are already on the board
    const code = [...text("projects", dir, config.path).matchAll(/#define\s+(PIN_\w+)\s+(\d+)/g)].filter((m) => !onBoard.test(m[1]));
    const drawn = new Set(JSON.stringify(p.wiring).match(/GPIO \d+/g)?.map((s) => s.slice(5)));
    for (const [, name, n] of code) check(drawn.has(n), say(`${name} is GPIO ${n} in config.h but not in the wiring`));
    for (const n of drawn) check(code.some((m) => m[2] === n), say(`GPIO ${n} is in the wiring but not in config.h`));
  }
}

// links inside the site
const html = (d) => readdirSync(at(d), { withFileTypes: true }).flatMap((e) => e.isDirectory() ? (e.name === "raw" ? [] : html(`${d}/${e.name}`)) : e.name.endsWith(".html") ? [`${d}/${e.name}`] : []);
for (const f of existsSync(at("docs")) ? html("docs") : []) {
  const page = text(f);
  check((page.match(/<h1/g) || []).length === 1, `${f}: needs one h1`);
  for (const [, link] of page.matchAll(/(?:href|src)="([^"]+)"/g)) {
    if (/^(https?:|data:|mailto:)/.test(link)) continue;
    const [path, hash] = link.split("#");
    let target = path ? normalize(join(dirname(f), path)) : f;
    if (existsSync(at(target)) && statSync(at(target)).isDirectory()) target = join(target, "index.html");
    check(existsSync(at(target)), `${f}: ${link} leads nowhere`);
    if (hash && existsSync(at(target))) check(text(target).includes(`id="${hash}"`), `${f}: ${link} has no such place`);
  }
}
for (const cmd of [["tools/embed.mjs", "--check"], ["site/build.mjs", "--check"]]) {
  const r = spawnSync(process.execPath, [at(cmd[0]), cmd[1]], { encoding: "utf8" });
  check(r.status === 0, `${cmd[0]}: ${(r.stderr || r.stdout).trim()}`);
}
console.log(wrong.length ? wrong.join("\n") + `\n${wrong.length} of ${checks} checks failed` : `${checks} checks passed`);
process.exit(wrong.length ? 1 : 0);
