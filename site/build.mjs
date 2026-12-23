// Makes the website in docs/ and the README of each project from projects/*/project.json.
//   node site/build.mjs           write everything
//   node site/build.mjs --check   fail if docs/ or a README is out of date
// Needs Node 18 or newer and nothing else.
import { createHash } from "node:crypto";
import { existsSync, mkdirSync, readFileSync, readdirSync, writeFileSync } from "node:fs";
import { dirname, join, relative } from "node:path";
import { fileURLToPath } from "node:url";
import { wiringSvg } from "./wiring.mjs";
import { zip } from "./zip.mjs";

const ROOT = join(dirname(fileURLToPath(import.meta.url)), "..");
const REPO = "https://github.com/tanzir71/second-build";
const STAGES = ["Designed", "Tested on a computer", "Built once", "Built again by someone else"];
const STAGE_TEXT = [
  "The parts, steps and code are written down. Nothing has been checked yet.",
  "The code runs and its rules pass tests on a computer. No real parts yet.",
  "One person built it, and it worked. They told us what went wrong on the way.",
  "A second person built it from the guide alone. Now we call it finished.",
];
const TEXT = /\.(ino|h|cpp|py|mjs|js|html|scad|md|json|txt|svg)$/;
const LANG = { ino: "C++", h: "C++", cpp: "C++", py: "Python", js: "JavaScript", mjs: "JavaScript", html: "HTML", scad: "OpenSCAD" };
const CAPTION = "Picture from the 3D files, not a photo. Green parts are the ones you make.";

const esc = (s) => String(s).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;");
const read = (p) => readFileSync(join(ROOT, p));
const kb = (n) => `${Math.max(1, Math.round(n / 1024))} KB`;
const usd = (n) => `$${Number.isInteger(n) ? n : n.toFixed(2)}`;
const range = ([a, b]) => (a === b ? usd(a) : `${usd(a)} to ${usd(b)}`);
const cap = (s) => s[0].toUpperCase() + s.slice(1);
const plural = (n, one, many = one + "s") => `${n} ${n === 1 ? one : many}`;
const longDate = (d) => new Date(d + "T00:00:00Z").toLocaleDateString("en-GB", { day: "numeric", month: "long", year: "numeric", timeZone: "UTC" });
const span = (m) => (m < 60 ? `${m} minutes` : `${plural(Math.floor(m / 60), "hour")}${m % 60 >= 5 ? ` ${Math.round((m % 60) / 5) * 5} minutes` : ""}`);
const short = (m) => (m < 120 ? `${m} min` : `${Math.round(m / 60)} hours`);
const list = (dir) => readdirSync(join(ROOT, dir), { withFileTypes: true }).flatMap((e) =>
  e.name.startsWith(".") || e.name === "__pycache__" || e.name === "data" ? [] : e.isDirectory() ? list(`${dir}/${e.name}`) : [`${dir}/${e.name}`]).sort();

const projects = readdirSync(join(ROOT, "projects")).filter((d) => existsSync(join(ROOT, "projects", d, "project.json")))
  .map((d) => JSON.parse(read(`projects/${d}/project.json`))).sort((a, b) => a.order - b.order);

for (const p of projects) {
  const counted = new Set(p.partGroups.filter((g) => g.counts).map((g) => g.id));
  p.core = p.parts.filter((x) => counted.has(x.group));
  p.sum = (parts) => [0, 1].map((i) => Math.round(parts.reduce((s, x) => s + x.usd[i], 0)));
  p.cost = p.sum(p.core);
  // Stage 3 and 4 only count when project.json links to the build reports.
  p.builds = p.reports?.length || 0;
  p.stage = p.builds >= 2 ? 4 : p.builds === 1 ? 3 : p.tests.some((t) => t.state === "pass") ? 2 : 1;
  p.passed = p.tests.filter((t) => t.state === "pass").length;
  p.minutes = p.steps.reduce((s, x) => s + x.minutes, 0);
  p.dir = `projects/${p.slug}`;
  // "bare": every part you pay for is a board. No modules, no wires.
  p.bare = p.core.every((x) => /^board/.test(x.id));
  p.tags = [p.bare && "bare", p.offline && "offline", p.cost[1] <= 10 && "cheap"].filter(Boolean);
  p.needs = p.bare ? (p.core.length === 1 && p.core[0].qty === "1" ? "1 board" : "Boards only") : `${p.core.length} parts`;
  const bytes = {};
  for (const c of p.code) {
    const lang = LANG[c.path.split(".").pop()];
    if (lang) bytes[lang] = (bytes[lang] || 0) + read(`${p.dir}/${c.path}`).length;
  }
  const all = Object.values(bytes).reduce((s, n) => s + n, 0);
  p.langs = Object.entries(bytes).sort((a, b) => b[1] - a[1]).map(([name, n]) => [name, Math.round((n / all) * 1000) / 10]);
}
// The home page opens with six projects that take turns. Every visit gets another six, picked by chance from all of them.
// A browser with scripts turned off shows the same six each time: the ones with "featured": true come first.
const SHOWN = 6;
const slides = [...projects.filter((p) => p.featured), ...projects.filter((p) => !p.featured)];
// This runs before the page is drawn, so nobody sees the six change. It shuffles the list, keeps six, and lets the first picture load at once.
const SHUFFLE = `<script>(()=>{const t=document.currentScript.previousElementSibling,a=[...t.children];for(let i=a.length;i>1;){const j=Math.floor(Math.random()*i--);[a[i],a[j]]=[a[j],a[i]]}a.forEach((s,i)=>{if(i<${SHOWN}){s.hidden=false;t.append(s)}else s.remove()});const m=t.querySelector("img");m.loading="eager";m.fetchPriority="high"})()</script>`;
const anyBuilt = projects.some((p) => p.stage > 2);

// ---------- shared pieces ----------
const files = new Map(); // path in docs/ -> Buffer or string
const hashed = (path, data) => {
  const h = createHash("sha256").update(data).digest("hex").slice(0, 8);
  const name = path.replace(/(\.\w+)$/, `.${h}$1`);
  files.set(name, data);
  return name;
};
const fonts = Object.fromEntries(["text-400", "text-600", "mono-400"].map((f) => [f, hashed(`assets/${f}.woff2`, read(`site/fonts/${f}.woff2`))]));
files.set("assets/OFL.txt", read("site/fonts/OFL.txt"));
const css = hashed("assets/style.css", read("site/styles.css").toString().replace(/FONT\(([\w-]+)\)/g, (_, f) => `url(${fonts[f].replace("assets/", "")})`));
const js = hashed("assets/app.js", read("site/app.js"));
const MARK = (c = "currentColor") => `<svg width="20" height="20" viewBox="0 0 20 20" fill="none" aria-hidden="true"><rect x="7.75" y="1.75" width="10.5" height="10.5" rx="1.5" stroke="${c}" stroke-width="1.5"/><rect x="1" y="7" width="12" height="12" rx="2" fill="${c}"/></svg>`;
const icon = hashed("assets/icon.svg", MARK("#1F6B52").replace("<svg ", '<svg xmlns="http://www.w3.org/2000/svg" '));

// Small line drawings, all on a 16 by 16 grid.
const ICON = {
  search: '<circle cx="7" cy="7" r="4.5"/><path d="M10.5 10.5 14 14"/>',
  git: '<circle cx="4.5" cy="3.5" r="1.5"/><circle cx="4.5" cy="12.5" r="1.5"/><circle cx="11.5" cy="5.5" r="1.5"/><path d="M4.5 5v6M11.5 7c0 2.6-3.2 2.4-7 3.6"/>',
  warn: '<path d="M8 2.5 14 13H2L8 2.5ZM8 6.5v3M8 11.2v.1"/>',
  down: '<path d="m4 6 4 4 4-4"/>',
  right: '<path d="M3 8h10M9 4l4 4-4 4"/>',
  out: '<path d="M6.5 3.5H3.5v9h9v-3M9.5 3.5h3v3M12.5 3.5 7.5 8.5"/>',
  left: '<path d="M13 8H3M7 4 3 8l4 4"/>',
  pause: '<path d="M5.5 3.5v9M10.5 3.5v9"/>',
  play: '<path d="M5 3.5v9l7-4.5-7-4.5Z"/>',
  plug: '<path d="M6 2v3M10 2v3M4.5 5h7v2.5a3.5 3.5 0 0 1-7 0V5ZM8 11v3"/>',
  book: '<path d="M8 4.2C6.5 3 4.5 2.8 2.5 3v9.2c2-.2 4 0 5.5 1.2 1.5-1.2 3.5-1.4 5.5-1.2V3c-2-.2-4 0-5.5 1.2ZM8 4.2v9.2"/>',
  list: '<path d="m2.5 4.5 1 1 2-2M2.5 10.5l1 1 2-2M8 4.5h5.5M8 10.5h5.5"/>',
  steps: '<path d="M2 13h3v-3h3V7h3V4h3"/>',
  code: '<path d="M5.5 4.5 2 8l3.5 3.5M10.5 4.5 14 8l-3.5 3.5"/>',
  cube: '<path d="M8 1.8 13.5 5v6L8 14.2 2.5 11V5L8 1.8ZM2.5 5 8 8.2 13.5 5M8 8.2v6"/>',
  people: '<circle cx="6" cy="5.5" r="2.3"/><path d="M1.8 13.5c.3-2.4 2-3.7 4.2-3.7s3.9 1.3 4.2 3.7M10.8 3.4a2.3 2.3 0 0 1 0 4.3M12.3 10c1.2.5 1.8 1.7 2 3.5"/>',
  download: '<path d="M8 2.5v8M4.8 7.5 8 10.7l3.2-3.2M3 13.5h10"/>',
  clock: '<circle cx="8" cy="8" r="5.8"/><path d="M8 4.8V8l2.2 1.4"/>',
  wrench: '<path d="M10.4 2.4a3.4 3.4 0 0 0-4 4.4l-4 4a1.6 1.6 0 1 0 2.3 2.3l4-4a3.4 3.4 0 0 0 4.4-4l-2 2-1.9-.5-.5-1.9 1.7-2.3Z"/>',
  power: '<path d="M9 1.8 3.5 9H8l-1 5.2L12.5 7H8l1-5.2Z"/>',
  globe: '<circle cx="8" cy="8" r="5.8"/><path d="M2.2 8h11.6M8 2.2c1.8 1.6 2.6 3.5 2.6 5.8S9.8 12.2 8 13.8C6.2 12.2 5.4 10.3 5.4 8S6.2 3.8 8 2.2Z"/>',
  scale: '<path d="M8 2.5v11M4.5 13.5h7M3 4.5h10M3.2 4.5 1.5 9a1.9 1.9 0 0 0 3.6 0L3.2 4.5ZM12.8 4.5 11 9a1.9 1.9 0 0 0 3.6 0l-1.8-4.5Z"/>',
  check: '<path d="m3.5 8.5 3 3 6-7"/>',
  done: '<circle cx="8" cy="8" r="5.8"/><path d="m5.5 8.2 1.8 1.8 3.2-3.8"/>',
  circle: '<circle cx="8" cy="8" r="5.8"/>',
  tag: '<path d="M2.5 2.5h5l6 6-5 5-6-6v-5Z"/><circle cx="5.3" cy="5.3" r=".6"/>',
  folder: '<path d="M2 4.5c0-.6.4-1 1-1h3l1.5 1.5H13c.6 0 1 .4 1 1v6c0 .6-.4 1-1 1H3c-.6 0-1-.4-1-1v-7.5Z"/>',
  file: '<path d="M4 2h5l3 3v8.5a.5.5 0 0 1-.5.5h-7a.5.5 0 0 1-.5-.5v-11A.5.5 0 0 1 4 2ZM9 2v3h3"/>',
  copy: '<rect x="5.5" y="5.5" width="8" height="8" rx="1.2"/><path d="M10.5 5.5v-2a1 1 0 0 0-1-1h-6a1 1 0 0 0-1 1v6a1 1 0 0 0 1 1h2"/>',
  open: '<path d="M9 3h4v4M13 3 7.5 8.5M11 9.5v3a.5.5 0 0 1-.5.5h-7a.5.5 0 0 1-.5-.5v-7a.5.5 0 0 1 .5-.5h3"/>',
};
const ic = (n, size = 16) => `<svg class="ic" width="${size}" height="${size}" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">${ICON[n]}</svg>`;

const image = {};
for (const p of projects) for (const n of ["hero", "exploded"]) for (const s of ["", "-small"]) {
  image[`${p.slug}/${n}${s}`] = hashed(`${p.slug}/${n}${s}.webp`, read(`${p.dir}/images/${n}${s}.webp`));
}
const picture = (p, n, up, sizes, eager) => `<img src="${up}${image[`${p.slug}/${n}-small`]}" srcset="${up}${image[`${p.slug}/${n}-small`]} 640w, ${up}${image[`${p.slug}/${n}`]} 1200w" sizes="${sizes}" width="1200" height="900" alt="${esc(p.alt[n])}"${eager ? "" : ' loading="lazy"'}>`;
const bar = (stage) => `<span class="bar" aria-hidden="true">${STAGES.map((_, i) => `<i${i < stage ? ' class="on"' : ""}></i>`).join("")}</span>`;
const report = (p) => `${REPO}/issues/new?template=build-report.yml${p ? `&amp;title=${encodeURIComponent(p.name + ": ")}` : ""}`;
const ask = (p) => `${REPO}/issues/new?template=problem.yml&amp;title=${encodeURIComponent(p.name + ": ")}`;
const langs = (p) => (p.langs.length ? `<section><h2>Languages</h2><div class="langbar" aria-hidden="true">${p.langs.map(([, n], i) => `<i class="l${i}" style="flex-grow:${n}"></i>`).join("")}</div>
<ul class="legend">${p.langs.map(([name, n], i) => `<li><i class="l${i}"></i>${name} <span class="data">${n}%</span></li>`).join("")}</ul></section>` : "");

function page(path, { title, description, body, up, notice = "" }) {
  const home = up || "./";
  const html = (size) => `<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>${esc(title)}</title>
<meta name="description" content="${esc(description)}">
<meta property="og:title" content="${esc(title)}">
<meta property="og:description" content="${esc(description)}">
<meta name="theme-color" content="#14191B">
<link rel="icon" href="${up}${icon}" type="image/svg+xml">
<link rel="stylesheet" href="${up}${css}">
<body data-root="${home}">
<a class="skip" href="#main">Skip to content</a>
<header class="top"><div class="wrap"><a class="brand" href="${home}">${MARK()}Second Build</a>
<form class="search" action="${home}#projects" role="search" hidden><label class="hide" for="q">Search projects</label>${ic("search")}<input id="q" name="q" type="search" placeholder="Search projects" autocomplete="off"><kbd aria-hidden="true">/</kbd></form>
<nav aria-label="Site"><a href="${home}#projects">Projects</a><a class="wide" href="${home}#status">Build status</a><a class="wide" href="${home}#add">Add a project</a><a class="gh" href="${REPO}">${ic("git")}GitHub</a></nav></div></header>
${notice}<main id="main">
${body}
</main>
<footer class="foot"><div class="wrap"><div class="about"><p class="brand">${MARK()}Second Build</p><p>Everything here is free to copy, change and sell, under the MIT licence.</p><p>This page is ${size}. Pages you open are kept for when you have no internet.</p></div>
<nav aria-label="Projects"><h2>Projects</h2><a href="${home}#projects">All projects</a><a href="${home}#status">Who has built what</a><a href="${home}#just-the-board">Just the board</a><a href="${home}#elsewhere">By other people</a></nav>
<nav aria-label="Take part"><h2>Take part</h2><a href="${report()}">Tell us about your build</a><a href="${home}#add">Add a project</a><a href="${REPO}/issues/new/choose">Ask a question</a></nav>
<nav aria-label="Source"><h2>Source</h2><a href="${REPO}">GitHub</a><a href="${REPO}/blob/main/CONTRIBUTING.md">Guide for contributors</a><a href="${REPO}/blob/main/LICENSE">MIT licence</a></nav></div></footer>
<script src="${up}${js}" defer></script>
</html>
`;
  // Honest size: this page, its style, script, fonts and the largest version of each picture, before compression.
  const draft = html("000 KB");
  const used = [css, js, icon, fonts["text-400"], fonts["text-600"]];
  if (/class="[^"]*data|<code|<pre|<kbd/.test(draft)) used.push(fonts["mono-400"]);
  for (const [key, name] of Object.entries(image)) if (!key.endsWith("-small") && draft.includes(name)) used.push(name);
  const total = Buffer.byteLength(draft) + used.reduce((s, f) => s + Buffer.byteLength(files.get(f)), 0);
  files.set(path, html(kb(total)));
}

const TABS = [["", "Overview", "book"], ["parts", "Parts", "list"], ["build", "Build", "steps"], ["files", "Files", "code"], ["problems", "Problems", "warn"]];
function projectPage(p, tab, body, description) {
  const up = tab ? "../../" : "../";
  const base = tab ? "../" : "./";
  const count = { parts: p.parts.length, build: plural(p.steps.length, "step"), files: p.code.length, problems: p.problems.length };
  const tabs = TABS.map(([id, label, i]) => `<a href="${base}${id && id + "/"}"${id === tab ? ' aria-current="page"' : ""}>${ic(i)}${label}${count[id] ? ` <span class="count">${count[id]}</span>` : ""}</a>`).join("");
  const name = TABS.find(([id]) => id === tab)[1];
  page(`${p.slug}/${tab && tab + "/"}index.html`, {
    title: tab ? `${name}: ${p.name}. Second Build` : `${p.name}. Second Build`, description, up,
    body: `<div class="pbar"><div class="wrap"><div class="ptop"><p class="crumbs">${ic("cube")}<a href="${up}#projects">Projects</a><span aria-hidden="true">/</span><a class="cur" href="${base}">${esc(p.name)}</a><span class="pill">Version ${esc(p.version)}</span></p>
<p class="pact"><a class="button second" href="${report(p)}">${ic("people")}Tell us about your build <span class="count">${p.builds}</span></a><a class="button second" href="${REPO}/tree/main/${p.dir}">${ic("git")}GitHub</a></p></div>
<nav class="tabs" aria-label="${esc(p.name)}">${tabs}</nav></div></div>
${body(up, base)}`,
  });
}
const pageHead = (p, name, text) => `<header class="pagehead"><h1>${name}<span class="hide"> for ${esc(p.name)}</span></h1><p class="muted">${text}</p></header>`;

// ---------- home ----------
const words = (p) => esc([p.name, p.line, ...(p.topics || [])].join(" ").toLowerCase());
const card = (p, more = "") => `<a class="card" href="${p.slug}/" data-tags="${p.tags.join(" ")}" data-text="${words(p)}"${more}><span class="shot">${picture(p, "hero", "", "(min-width: 1240px) 230px, (min-width: 1000px) 24vw, (min-width: 640px) 32vw, 48vw")}<span class="pill onpic">${esc(p.needs)}</span></span>
<span class="body"><strong>${esc(p.name)}</strong><span class="line">${esc(p.line)}</span>
<span class="facts">${bar(p.stage)}<span class="hide">Stage ${p.stage} of 4: ${STAGES[p.stage - 1]}. </span><b>${range(p.cost)}</b><span class="when">${esc(p.facts.time.split(",")[0])}</span></span></span></a>`;
const slide = (p, i) => `<li class="slide"${i < SHOWN ? "" : " hidden"}><a class="feature" href="${p.slug}/">${picture(p, "hero", "", "(min-width: 900px) 560px, 100vw", false)}<span class="body"><span class="label"><span class="hide" data-nth>Project ${Math.min(i, SHOWN - 1) + 1} of ${Math.min(SHOWN, slides.length)}. </span>${esc(p.needs)} · no soldering</span><strong>${esc(p.name)}</strong><span class="line">${esc(p.line)}</span>${bar(p.stage)}
<span class="meta"><span>${STAGES[p.stage - 1]} · ${range(p.cost)} · ${esc(p.facts.time)}</span><span class="go">See the project${ic("right")}</span></span></span></a></li>`;
const inGrid = [...projects].sort((a, b) => b.stage - a.stage || a.order - b.order);
const tile = `<a class="card tile" href="#add" data-tile><span>${ic("cube", 24)}<strong>Add a project</strong><span class="line">One folder with the parts, the steps, your code and four pictures.</span></span></a>`;
const chip = (id, label, n, more = "") => (id !== "all" && (!n || n === projects.length) ? "" : `<button type="button" class="chip" data-filter="${id}" aria-pressed="${id === "all"}"${more}>${label} <span>${n}</span></button>`);
const tagged = (t) => projects.filter((p) => p.tags.includes(t)).length;
// Projects by other people. They are not ours and not tested by us: the page says so, and every link leaves the site.
const elsewhere = JSON.parse(read("site/elsewhere.json"));
// A tile for a project by other people. Under it: our own version of the idea, or why there is none.
const other = (e) => {
  const mine = e.ours && projects.find((p) => p.slug === e.ours);
  const below = mine
    ? `<a class="ours" href="${mine.slug}/"><span class="small"><span class="made">${ic("wrench", 14)}Our own version</span> <b>${esc(mine.name)}</b>${ic("right", 14)}</span><span class="small muted">${esc(e.oursNote || mine.line)}</span></a>`
    : `<p class="gap small muted"><b>${esc(e.gap.split(". ")[0])}.</b> ${esc(e.gap.split(". ").slice(1).join(". "))}</p>`;      // the first sentence stands out
  return `<li><a class="them" href="${esc(e.url)}" rel="noopener"><b>${esc(e.name)}${ic("out", 14)}</b><span class="small muted">${esc(e.what)}</span><span class="small need">${ic("cube", 14)}${esc(e.need)}<span class="by">by ${esc(e.by)}</span></span></a>${below}</li>`;
};
const ourVersions = new Set(elsewhere.filter((e) => e.ours).map((e) => e.ours)).size;

page("index.html", {
  title: "Second Build: small machines for real problems", up: "",
  description: "Hardware projects with a parts list, local substitutes, wiring, code and a guide that shows how to check every step.",
  notice: anyBuilt ? "" : `<p class="notice">${ic("warn")}<span>Nobody has built any of these on real hardware yet. Be the first, and tell us what happened. <a href="${report()}">How to report a build</a></span></p>\n`,
  body: `<section class="hero"><div class="wrap"><div class="pitch"><h1>Small machines for real problems, with plans anyone can follow.</h1>
<p class="lead">Every project has its parts list, build steps, code and tests. None of them needs a soldering iron. Each one also shows how far it has really got, from a first design to a build that a second person repeated.</p>
<p class="actions"><a class="button big" href="#projects">Browse the projects${ic("down")}</a><a class="button second big" href="#add">Add a project</a></p></div>
<div class="car" data-car role="group" aria-roledescription="carousel" aria-label="Projects to start with"><ul class="track">
${slides.map(slide).join("\n")}</ul>${SHUFFLE}
<div class="carnav" hidden><button type="button" class="carbtn" data-prev aria-label="The project before">${ic("left")}</button><span class="dots"></span>
<button type="button" class="carbtn" data-pause aria-label="Stop the projects from changing"><span class="playing">${ic("pause")}</span><span class="paused">${ic("play")}</span></button><button type="button" class="carbtn" data-next aria-label="The next project">${ic("right")}</button></div></div></div></section>
<section class="stats" aria-label="In numbers"><dl class="wrap"><div><dt>${plural(projects.length, "project").split(" ")[1]}</dt><dd class="made">${projects.length}</dd></div><div><dt>need only the board</dt><dd>${tagged("bare")}</dd></div><div><dt>for the cheapest build</dt><dd>${usd(Math.min(...projects.map((p) => p.cost[0])))}</dd></div><div><dt>built on real hardware so far</dt><dd>${projects.filter((p) => p.stage > 2).length}</dd></div></dl></section>
<section class="band ground" id="projects"><div class="wrap"><div class="sechead"><div><h2>Projects</h2><p class="muted small">Nothing here needs soldering. The ones closest to finished come first.</p></div>
<div class="chips" role="group" aria-label="Show" hidden>${chip("all", "All", projects.length)}${chip("bare", "Just the board", tagged("bare"), ' id="just-the-board"')}${chip("offline", "Works with no internet", tagged("offline"))}${chip("cheap", "$10 or less", tagged("cheap"))}</div></div>
<div class="cards">
${inGrid.map((p) => card(p)).join("\n")}
${tile}</div><p class="none muted" hidden>No project matches. <button type="button" class="linkish" data-clear>Show all projects</button></p></div></section>
<section class="band" id="elsewhere"><div class="wrap"><div class="sechead"><div><h2>Good projects by other people, and our own versions</h2><p class="muted small">${elsewhere.length} projects with the same idea: a ready-made board, and the software does the work. For ${elsewhere.filter((e) => e.ours).length} of them we wrote a version of our own, ${ourVersions} projects in all. They are in this list of plans, free, with their code and their tests, and they do less than the originals. Each tile says how. We have not built the originals. Each name goes to the makers' own page.</p></div></div>
<ul class="others">${elsewhere.map(other).join("\n")}</ul></div></section>
<section class="band ground"><div class="wrap"><h2>How a project gets finished</h2><p class="muted">A design is not finished until someone else has built it. Every project shows its stage.</p>
<ol class="ladder">${STAGES.map((s, i) => `<li>${bar(i + 1)}<span class="small muted">Stage ${i + 1}</span><b>${s}</b><p class="small muted">${STAGE_TEXT[i]}</p></li>`).join("")}</ol></div></section>
<section class="band" id="status"><div class="wrap"><h2>${anyBuilt ? "Who has built what" : "Who has built what: nobody yet"}</h2><p class="muted">This table changes when someone sends a build report. Reports that say it failed count too.</p>
<div class="box"><table class="built"><thead><tr><th scope="col">Project</th><th scope="col">Stage</th><th scope="col">Tests passed</th><th scope="col">Builds reported</th><th scope="col"><span class="hide">Report</span></th></tr></thead><tbody>
${projects.map((p) => `<tr><th scope="row"><a href="${p.slug}/">${esc(p.name)}</a></th><td data-label="Stage">${bar(p.stage)}${STAGES[p.stage - 1]}</td><td data-label="Tests passed">${p.passed} of ${p.tests.length}</td><td data-label="Builds reported">${p.builds || "None yet"}</td><td><a href="${report(p)}">Report your build</a></td></tr>`).join("\n")}
</tbody></table></div></div></section>
<section class="band dark" id="add"><div class="wrap"><div><h2>Add a project</h2><p>A project is one folder: a file that lists the parts and steps, your code, and four pictures. One command builds its pages and checks them.</p>
<p><a class="button light" href="${REPO}/blob/main/CONTRIBUTING.md">${ic("book")}Read the guide</a></p></div>
<pre class="term"><code><b>git clone ${REPO}</b>
<b>mkdir projects/my-project</b>   <i># project.json, code, pictures</i>
<b>node site/build.mjs</b>         <i># builds the pages</i>
<b>node tools/check.mjs</b>        <i># checks parts, pins and links</i></code></pre></div></section>`,
});

// ---------- project pages ----------
const extra = (p) => { const g = p.partGroups.filter((x) => !x.counts && p.parts.some((y) => y.group === x.id)); return g.length ? ` Not in the price: ${g.map((x) => x.name.toLowerCase()).join("; ")}.` : ""; };
const dashes = (a) => `<ul class="dash">${a.map((s) => `<li>${esc(s)}</li>`).join("")}</ul>`;
const linkify = (s) => esc(s).replace(/`([^`]+)`/g, "<code>$1</code>");
const caution = (s) => `<div class="caution"><b>${ic("warn")}Caution</b><p>${esc(s)}</p></div>`;
const wires = (b) => `<div class="wires"><h3>${esc(b.board)}</h3>${b.modules.map((m) => `<table><caption>${esc(m.name)}</caption><thead><tr><th scope="col">From</th><th scope="col">To</th><th scope="col">Wire</th><th scope="col">Note</th></tr></thead><tbody>${m.pins.map(([a, z, c, n]) => `<tr><td class="data">${esc(a)}</td><td>${esc(z)}</td><td><i class="dot ${c}"></i>${c}</td><td class="muted">${esc(n || "")}</td></tr>`).join("")}</tbody></table>`).join("")}</div>`;

for (const p of projects) {
  const zipName = `${p.slug}-${p.version}.zip`;
  const allFiles = list(p.dir).filter((f) => !f.endsWith("README.md"));
  const rel = (f) => relative(p.dir, f).replace(/\\/g, "/");
  const readme = projectReadme(p);
  const pack = zip([
    ...allFiles.filter((f) => !f.includes("/images/") || f.endsWith("exploded.webp") || f.endsWith("hero.webp")).map((f) => [`${p.slug}/${rel(f)}`, read(f)]),
    [`${p.slug}/README.md`, readme],
    [`${p.slug}/LICENSE`, read("LICENSE")],
    ...p.wiring.map((b, i) => [`${p.slug}/wiring-${i + 1}.svg`, wiringSvg(b, `Wiring of ${p.name}: ${b.board}`)]),
  ], p.log[0].date);
  files.set(`${p.slug}/${zipName}`, pack);
  const caption = esc(p.caption || CAPTION);
  // A project whose work is a web page gets that page on the site too.
  if (p.app) for (const f of list(`${p.dir}/${p.app.path}`)) files.set(`${p.slug}/app/${relative(`${p.dir}/${p.app.path}`, f).replace(/\\/g, "/")}`, read(f));
  const stageNote = [
    "Stage 1 of 4: designed. Nothing has been tested yet.",
    "Stage 2 of 4: tested on a computer. Nobody has built it on real hardware yet. You could be the first.",
    "Stage 3 of 4: built once. A second build from the guide alone would finish it.",
    "Stage 4 of 4: built again by someone else, from the guide alone.",
  ][p.stage - 1];
  const waiting = ["Waiting for the tests.", "Waiting for the first build report.", "Waiting for a second build."];
  const FACT = { time: "clock", skill: "wrench", power: "power", internet: "globe" };

  projectPage(p, "", (up) => `<section class="phero"><div class="wrap"><h1>${esc(p.name)}</h1><p class="sub">${esc(p.line)}</p>
<div class="pgrid"><figure>${picture(p, "hero", up, "(min-width: 1000px) 792px, 100vw", true)}<figcaption>${(p.topics || []).length ? `<span class="topics">${p.topics.map((t) => `<span class="topic">${esc(t.toLowerCase())}</span>`).join("")}</span>` : ""}<span>${caption}</span></figcaption></figure>
<div class="nums">${bar(p.stage)}
<p class="big made">${range(p.cost)}</p><p class="small muted">${esc(p.costNote)}</p>
<p class="big">${p.builds}</p><p class="small muted">${p.builds === 1 ? "build" : "builds"} reported so far</p>
<p class="big">${esc(p.facts.time)}</p><p class="small muted">to build it</p>
<p class="stack"><a class="button big" href="build/">Start building</a>${p.app ? `<a class="button second big" href="app/" target="_blank" rel="noopener">${esc(p.app.label)}${ic("open")}</a>` : ""}<a class="button second big" href="parts/">${ic("list")}Parts list <span class="soft data">${plural(p.parts.length, "part")}</span></a><a class="button second big" href="${zipName}" download>${ic("download")}Download all files <span class="soft data">${kb(pack.length)}</span></a></p>
<p class="note">${ic("clock")}<span>${stageNote}</span></p></div></div></div></section>
<div class="band ground"><div class="wrap columns"><div class="main">
<section class="box" id="need"><header class="boxhead">${ic("list")}<h2>What you need</h2><span class="aside">${plural(p.core.length, "part")}, ${range(p.cost)}</span></header>
<ul class="rows needlist">${p.core.slice(0, 7).map((x) => `<li><span class="nq data">${esc(x.qty)}</span><span>${esc(x.name)}</span><span class="min">${range(x.usd)}</span></li>`).join("")}${p.core.length > 7 ? `<li><span class="nq data"></span><a href="parts/">and ${plural(p.core.length - 7, "more part")}</a><span></span></li>` : ""}</ul>
<p class="boxfoot"><a class="button" href="parts/">${ic("list")}Open the parts list</a><span class="small muted">It is on its own page: where to find each part, what to use instead, and boxes to tick.${extra(p)}</span></p></section>
<article class="box"><header class="boxhead">${ic("book")}<b>README</b><nav class="jump" aria-label="In this guide"><a href="#why">Why</a><a href="#does">What it does</a><a href="#limits">What it cannot do</a><a href="#safety">Safety</a></nav></header><div class="prose">
<h2 id="why">Why</h2>${p.why.map((s) => `<p>${esc(s)}</p>`).join("")}
<h2 id="does">What it does</h2><ul class="ticks">${p.does.map((s) => `<li>${ic("check")}${esc(s)}</li>`).join("")}</ul>
<h2 id="limits">What it cannot do</h2>${dashes(p.limits)}
<h2 id="safety">Safety</h2>${p.safety.map(caution).join("")}
${(p.notes || []).map((n) => `<h2>${esc(n.title)}</h2>${n.text.map((s) => `<p>${esc(s)}</p>`).join("")}`).join("")}</div></article>
<section class="box" id="tests"><header class="boxhead">${ic("done")}<h2>Tests</h2><span class="aside">${p.passed} passed, ${p.tests.length - p.passed} open</span></header>
<ul class="rows tests">${p.tests.map((t) => `<li class="${t.state}">${ic(t.state === "pass" ? "done" : "circle")}<b>${esc(t.what)}</b><span class="how">${esc(t.how || "Not done yet")}</span><span class="pill ${t.state}">${t.state === "pass" ? `${ic("check", 12)}Passed` : "Open"}</span></li>`).join("")}</ul></section>
<section class="box"><header class="boxhead">${ic("steps")}<h2>Build steps</h2><span class="aside">${plural(p.steps.length, "step")}, about ${span(p.minutes)}</span></header>
<ol class="rows steplist">${p.steps.map((s, i) => `<li><span class="data">${String(i + 1).padStart(2, "0")}</span><a href="build/#step-${i + 1}">${esc(s.title)}</a><span class="min">${short(s.minutes)}</span></li>`).join("")}</ol></section>
</div><aside class="side">
<section><h2>About</h2><dl class="about">${Object.entries(p.facts).map(([k, v]) => `<div><dt>${ic(FACT[k] || "circle")}${cap(k)}</dt><dd>${esc(v)}</dd></div>`).join("")}<div><dt>${ic("scale")}Licence</dt><dd>MIT. Free to copy, change and sell</dd></div></dl></section>
<section><h2>Ways to build it</h2>${p.partGroups.map((g) => { const parts = p.parts.filter((x) => x.group === g.id); return `<div class="box tier"><p class="small muted">${esc(g.name)}</p><p class="price">${range(p.sum(parts))}${g.counts ? "" : " more"}</p><p class="small">${esc(g.note || "What you need to build it.")}</p><p class="small muted">${ic("list")}${plural(parts.length, "part")}</p><a class="button second" href="parts/#g-${g.id}">See the ${parts.length === 1 ? "part" : "parts"}</a></div>`; }).join("")}</section>
<section><h2>Build status</h2><ol class="status">${STAGES.map((s, i) => `<li${i < p.stage ? ' class="on"' : ""}>${ic(i < p.stage ? "done" : "circle")}<span>${i < p.stage ? `<b>${s}</b>` : s}${i === p.stage - 1 ? ` <span class="pill pass">${ic("check", 12)}Now</span>` : ""}${i === p.stage ? `<small>${waiting[i - 1]}</small>` : i === 3 && p.stage < 4 ? "<small>A project is finished here when this is done.</small>" : ""}</span></li>`).join("")}</ol></section>
<section><h2>Versions</h2>${p.log.map((l, i) => `<p class="version">${ic("tag")}<span class="data">${esc(l.version)}</span>${i ? "" : `<span class="pill pass">${ic("check", 12)}Latest</span>`}<span class="muted">${longDate(l.date)}</span></p><p class="small muted">${esc(l.text)}</p>`).join("")}</section>
${langs(p)}
<section><h2>Sources</h2><details><summary>${plural(p.sources.length, "source")} and what we used from each</summary><ul class="sources">${p.sources.map((s) => `<li><a href="${esc(s.url)}">${esc(s.title)}</a><span>${esc(s.used)}</span></li>`).join("")}</ul></details></section>
</aside></div></div>`, p.line);

  // parts
  const part = (x) => `<li data-part="${x.id}" data-low="${x.usd[0]}" data-high="${x.usd[1]}"${p.core.includes(x) ? " data-counts" : ""}><input type="checkbox" id="p-${x.id}" aria-label="I have it: ${esc(x.name)}">
<div class="what"><label for="p-${x.id}">${esc(x.name)}</label><p>${esc(x.find)}</p>${x.instead.map((s) => `<p class="or">Or use: ${esc(s)}</p>`).join("")}</div>
<span class="qty data">${esc(x.qty)}</span><span class="price">${range(x.usd)}</span></li>`;
  const priceRow = (x) => `<li><span>${esc(x.item)}</span><b class="data">${esc(x.price)}</b><a href="${esc(x.url)}">${esc(x.shop)}</a></li>`;
  projectPage(p, "parts", () => `<div class="band ground"><div class="wrap work">
${pageHead(p, "Parts", "Tick what you already have. The list remembers on this phone or computer. Prices are our estimates in US dollars, for one piece from a small shop.")}<div class="main">
${p.partGroups.map((g) => { const parts = p.parts.filter((x) => x.group === g.id); return `<section class="box group" id="g-${g.id}"><header class="boxhead"><h2>${esc(g.name)}</h2><span class="pill">${plural(parts.length, "part")}</span><span class="aside data">${range(p.sum(parts))}</span></header>${g.note ? `<p class="gnote small muted">${esc(g.note)}</p>` : ""}<ul class="parts">${parts.map(part).join("\n")}</ul></section>`; }).join("\n")}
</div><aside class="side">
<section class="box pad" id="list" data-project="${p.slug}" data-name="${esc(p.name)}"><p class="small muted">Still to buy</p><p class="total big made" aria-live="polite">${range(p.cost)}</p><div class="meter" aria-hidden="true"><i></i></div><p class="small muted" data-ticked>${plural(p.core.length, "part")} in the main list. Tick what you have.</p><button class="button second" type="button" data-copy hidden>${ic("copy")}Copy the shopping list</button><a class="button" href="../build/">Go to the build steps</a></section>
<section class="box pad"><h2>Tools you need</h2><ul class="icons">${p.tools.map((t) => `<li>${ic("wrench")}${esc(t)}</li>`).join("")}</ul></section>
<section class="box pad"><h2>Prices we saw</h2><p class="small muted">Checked on ${longDate(p.log[0].date)}. Prices change, so treat them as a guide.</p><ul class="prices">${p.prices.slice(0, 4).map(priceRow).join("")}</ul>${p.prices.length > 4 ? `<details><summary>See all ${p.prices.length} prices</summary><ul class="prices">${p.prices.slice(4).map(priceRow).join("")}</ul></details>` : ""}</section>
</aside></div></div>`, `Parts for ${p.name}, with prices and what you can use instead.`);

  // build
  const offline = ["", "parts/", "build/", "files/", "problems/"].map((t) => `../${t}`);
  projectPage(p, "build", (up) => `<div class="band ground"><div class="wrap work">
${pageHead(p, "Build", "Do the steps in order. Each one ends with a check, so you find a mistake before the next step hides it.")}<div class="main">
<section class="box pad" id="progress"><p class="prow"><b data-done aria-live="polite">${plural(p.steps.length, "step")}</b><span class="small muted" data-left>About ${span(p.minutes)}</span></p><div class="meter" aria-hidden="true"><i></i></div><p class="small links" hidden><button type="button" class="linkish" data-openall>Open all steps</button><button type="button" class="linkish" data-print>Print the guide</button></p></section>
<ol class="steps" data-project="${p.slug}">
${p.steps.map((s, i) => `<li id="step-${i + 1}" data-minutes="${s.minutes}"><span class="n data" aria-hidden="true">${i + 1}</span><details${i ? "" : " open"}><summary><h2>${esc(s.title)}</h2><span class="min">${ic("clock")}${short(s.minutes)}</span><span class="pill pass donepill">${ic("check", 12)}Done</span>${ic("down")}</summary>
<div class="step"><ol class="do">${s.do.map((d) => `<li>${linkify(d)}</li>`).join("")}</ol>
${(s.wiring || []).map((w) => wires(p.wiring[w])).join("")}
${s.app && p.app ? `<p class="applink"><a class="button" href="../app/" target="_blank" rel="noopener">${esc(p.app.label)}${ic("open")}</a><span class="small muted">It opens in a new tab.</span></p>` : ""}
${s.image ? `<figure>${picture(p, s.image, up, "(min-width: 1000px) 700px, 100vw")}<figcaption><span>${caption}</span></figcaption></figure>` : ""}
<div class="check"><b>${ic("done")}Check before you go on</b><p>${linkify(s.check)}</p></div>${s.wrong ? `<p class="wrong small">${ic("warn")}<span>If it goes wrong: ${linkify(s.wrong)}</span></p>` : ""}
<p class="markrow"><label class="button second mark"><input type="checkbox" aria-label="Step ${i + 1} is done: ${esc(s.title)}">${ic("check")}<span class="off">Mark this step done</span><span class="on">Done. Undo</span></label><span class="small muted" data-hint hidden>The next step opens by itself.</span></p></div></details></li>`).join("\n")}
</ol></div><aside class="side">
<section class="box pad" id="first"><h2>Before you start</h2><ul class="icons"><li>${ic("clock")}${esc(p.facts.time)}. About ${span(p.minutes)} of work.</li><li>${ic("wrench")}${esc(p.facts.skill)}.</li><li>${ic("list")}<span><span data-have data-project="${p.slug}" data-core="${p.core.map((x) => x.id).join(" ")}">${plural(p.core.length, "part")} to have ready.</span> <a href="../parts/">See the parts</a></span></li></ul></section>
<section class="box pad"><h2>Safety</h2>${p.safety.slice(0, 2).map((s) => `<div class="caution"><p>${esc(s)}</p></div>`).join("")}<p class="small"><a href="../#safety">Read all of it</a></p></section>
<section class="box pad"><h2>Stuck?</h2><p class="small muted">${plural(p.problems.length, "known problem")} ${p.problems.length === 1 ? "has" : "have"} a fix written down. If yours is new, tell us and we add it.</p><p class="pair"><a class="button second" href="../problems/">${ic("warn")}See the problems</a><a class="button second" href="${ask(p)}">Ask a question</a></p></section>
<section class="box pad" id="offline" data-pages="${offline.join(" ")}" hidden><h2>No internet where you build?</h2><p class="small muted">Keep this whole project on your device, or print this page.</p><button class="button second" type="button" data-keep>Keep it on this device</button></section>
</aside></div></div>`, `Build ${p.name} step by step, with a check after every step.`);

  // files
  const folders = new Map();
  for (const c of p.code) {
    const cut = c.path.lastIndexOf("/"), folder = c.path.slice(0, cut), name = c.path.slice(cut + 1);
    if (!folders.has(folder)) folders.set(folder, []);
    const data = read(`${p.dir}/${c.path}`);
    files.set(`${p.slug}/raw/${c.path}`, data);
    folders.get(folder).push(`<li><a href="../raw/${esc(c.path)}"${TEXT.test(c.path) ? " data-show" : " download"} data-size="${kb(data.length)}">${ic("file")}<span class="path data">${esc(name)}</span><span class="is">${esc(c.what)}</span><span class="size data">${kb(data.length)}</span></a></li>`);
  }
  projectPage(p, "files", () => `<div class="band ground"><div class="wrap work">
${pageHead(p, "Files", "The code, the part files and the tests. Click a file to read it here.")}<div class="main">
<section class="box browser"><p class="boxhead">${ic("tag")}<span class="data">${esc(p.version)}</span><span class="grow">${esc(p.log[0].text.split(". ")[0].replace(/\.$/, ""))}.</span><span class="aside">${longDate(p.log[0].date)}</span></p>
<ul class="tree">${[...folders].map(([f, rows]) => `<li class="folder">${ic("folder")}<span class="data">${esc(f)}</span><span class="aside data">${plural(rows.length, "file")}</span></li>\n${rows.join("\n")}`).join("\n")}</ul></section>
</div><aside class="side">
<section class="box pad"><h2>Everything in one file</h2><p class="small muted">Code, part files and this guide as a zip. It works with no internet once you have it.</p><a class="button big" href="../${zipName}" download>${ic("download")}Download all files</a><p class="small muted data">${zipName} · ${kb(pack.length)}</p></section>
${p.langs.length ? `<div class="box pad">${langs(p)}</div>` : ""}
<section class="box pad"><h2>Licence</h2><ul class="icons"><li>${ic("scale")}MIT. You can copy, change and sell this, as long as you keep the licence text.</li></ul></section>
</aside></div></div>`, `Code, part files and tests for ${p.name}.`);

  // problems
  const first = ["Did the check at the end of each step pass?", ...(p.wiring.length ? ["Is every wire where the wiring table says it goes?"] : []), ...(p.code.some((c) => c.path.endsWith(".ino")) ? ["Is the USB cable one that carries data? Many only charge."] : [])];
  projectPage(p, "problems", () => `<div class="band ground"><div class="wrap work">
${pageHead(p, "Problems", "What you might see, and what to do about it.")}<div class="main">
<section class="box"><p class="boxhead">${ic("done")}<b>${p.problems.length} with a fix</b><span class="muted">${ic("warn")}0 still open</span></p>
<ul class="rows problems">${p.problems.map((x) => `<li>${ic("warn")}<div><h2>${esc(x.see)}</h2><p>${esc(x.fix)}</p></div><span class="pill pass">${ic("check", 12)}Has a fix</span></li>`).join("")}</ul></section>
<section class="box pad"><h2>Something else went wrong?</h2><p class="small muted">Tell us what you saw and what you had done just before. We add the fix here so the next person does not get stuck.</p><p class="pair"><a class="button" href="${ask(p)}">Tell us what you saw</a><a class="button second" href="${REPO}/issues?q=${encodeURIComponent(p.name)}">See what others asked</a></p></section>
</div><aside class="side">
<section class="box pad"><h2>Check these first</h2><ul class="icons">${first.map((s) => `<li>${ic("done")}${s}</li>`).join("")}</ul></section>
<section class="box pad"><h2>Build reports</h2><p class="big">${p.builds}</p><p class="small muted">${p.builds ? "" : `Nobody has sent a build report for ${esc(p.name)} yet. `}A report that says it failed helps as much as one that says it worked.</p><a class="button second" href="${report(p)}">${ic("people")}Tell us about your build</a></section>
</aside></div></div>`, `What to do when ${p.name} does not work.`);
}

// ---------- README of each project, so that GitHub shows the full guide too ----------
function projectReadme(p) {
  const cell = (s) => String(s).replace(/\|/g, "\\|").replace(/\n/g, " ");
  const out = [`# ${p.name}`, "", p.line, "", `![${p.alt.hero}](images/hero.webp)`, "", p.caption || CAPTION, "",
    `**Build status: ${STAGES[p.stage - 1].toLowerCase()}.** ${p.stage < 3 ? "Nobody has built it on real hardware yet." : ""}`.trim(), "",
    `Cost: ${range(p.cost)} ${p.costNote} Time: ${p.facts.time.toLowerCase()}. Version ${p.version}.${p.noSolder ? " No soldering." : ""}`, "",
    "## Why", "", ...p.why.flatMap((s) => [s, ""]), "## What it does", "", ...p.does.map((s) => `- ${s}`), "", "## What it cannot do", "", ...p.limits.map((s) => `- ${s}`), "",
    "## Safety", "", ...p.safety.map((s) => `- ${s}`), "", "## Parts", ""];
  for (const g of p.partGroups) {
    out.push(`### ${g.name}`, "");
    if (g.note) out.push(g.note, "");
    out.push("| Part | Qty | Estimate | What to look for | Use instead |", "| --- | --- | --- | --- | --- |",
      ...p.parts.filter((x) => x.group === g.id).map((x) => `| ${cell(x.name)} | ${cell(x.qty)} | ${range(x.usd)} | ${cell(x.find)} | ${cell(x.instead.map(cap).join("<br>"))} |`), "");
  }
  out.push("Tools: " + p.tools.map((t, i) => (i && !/^(3D|USB)/.test(t) ? t[0].toLowerCase() + t.slice(1) : t)).join(", ") + ".", "");
  if (p.wiring.length) out.push("## Wiring", "");
  for (const b of p.wiring) {
    out.push(`### ${b.board}`, "", "| From | To | Wire | Note |", "| --- | --- | --- | --- |", ...b.modules.flatMap((m) => m.pins.map(([a, z, c, n]) => `| ${cell(a)} | ${cell(m.name)}: ${cell(z)} | ${c} | ${cell(n || "")} |`)), "");
  }
  out.push("## Build", "");
  p.steps.forEach((s, i) => {
    out.push(`### ${i + 1}. ${s.title}`, "", `About ${s.minutes} minutes.`, "", ...s.do.map((d, k) => `${k + 1}. ${d}`), "");
    if (s.image) out.push(`![${p.alt[s.image]}](images/${s.image}.webp)`, "");
    if (s.app && p.app) out.push(`The page is [${p.app.path}/index.html](${p.app.path}/index.html) in this folder. The project's page on the site has a button that opens it.`, "");
    out.push(`**Check:** ${s.check}`, "");
    if (s.wrong) out.push(s.wrong, "");
  });
  for (const n of p.notes || []) out.push(`## ${n.title}`, "", ...n.text.flatMap((s) => [s, ""]));
  out.push("## Problems", "", "| What you see | What to do |", "| --- | --- |", ...p.problems.map((x) => `| ${cell(x.see)} | ${cell(x.fix)} |`), "",
    "## Tests", "", "| Test | Result | How |", "| --- | --- | --- |", ...p.tests.map((t) => `| ${cell(t.what)} | ${t.state === "pass" ? "Passed" : "Open"} | ${cell(t.how || "Not done yet")} |`), "",
    "## Files", "", "| File | What it is |", "| --- | --- |", ...p.code.map((c) => `| [${c.path}](${c.path}) | ${cell(c.what)} |`), "",
    "## Prices we saw, December 2026", "", "| Part | Price | Shop |", "| --- | --- | --- |", ...p.prices.map((x) => `| [${cell(x.item)}](${x.url}) | ${x.price} | ${cell(x.shop)} |`), "",
    "## Sources", "", ...p.sources.map((s) => `- [${s.title}](${s.url}): ${s.used}`), "",
    "<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->", "");
  return out.join("\n");
}

// ---------- service worker ----------
const pages = [...files].filter(([f, d]) => typeof d === "string" && d.startsWith("<!doctype html>") && !f.includes("/app/"));
files.set("sw.js", read("site/sw.js").toString().replace("[/*CORE*/]", JSON.stringify(["./", css, js, icon, ...Object.values(fonts)])));
files.set(".nojekyll", "");

const wanted = new Map([...files].map(([f, d]) => [`docs/${f}`, Buffer.from(d)]));
for (const p of projects) wanted.set(`${p.dir}/README.md`, Buffer.from(projectReadme(p)));
// The list of projects in the main README sits between two marks and is written from the project files too.
{
  const rows = projects.map((p) => `| [${p.name}](${p.dir}) | ${p.line.replace(/\|/g, "\\|")} | ${p.needs[0].toUpperCase() + p.needs.slice(1)} | ${range(p.cost)} | ${STAGES[p.stage - 1]} |`);
  const table = ["<!-- projects -->", `${projects.length} projects. None of them needs a soldering iron.`, "", "| Project | What it does | You need | Parts, estimate | Build status |", "| --- | --- | --- | --- | --- |", ...rows, "<!-- /projects -->"].join("\n");
  const readme = read("README.md").toString();
  if (!/<!-- projects -->[^]*<!-- \/projects -->/.test(readme)) throw new Error("README.md: the marks <!-- projects --> and <!-- /projects --> are missing");
  wanted.set("README.md", Buffer.from(readme.replace(/<!-- projects -->[^]*<!-- \/projects -->/, () => table)));
}

// The build never deletes anything. It names files in docs/ that it no longer makes, so that you can.
const left = existsSync(join(ROOT, "docs")) ? list("docs").filter((f) => !wanted.has(f)) : [];
if (process.argv.includes("--check")) {
  const stale = [...wanted].filter(([f, d]) => !existsSync(join(ROOT, f)) || !read(f).equals(d)).map(([f]) => f);
  if (stale.length) { console.error("Out of date, run node site/build.mjs:\n" + stale.join("\n")); process.exit(1); }
  console.log(`docs/ is up to date: ${pages.length} pages.`);
} else {
  for (const [f, d] of wanted) { mkdirSync(dirname(join(ROOT, f)), { recursive: true }); writeFileSync(join(ROOT, f), d); }
  for (const [f, d] of pages) console.log(f.padEnd(34), d.match(/This page is (\d+ KB)/)[1]);
}
if (left.length) console.log(`\nNo longer used, you can delete these:\n${left.join("\n")}`);
if (process.argv.includes("--list")) writeFileSync(process.argv.at(-1), [...wanted.keys()].join("\n") + "\n");
