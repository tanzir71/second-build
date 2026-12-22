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
const TEXT = /\.(ino|h|cpp|py|mjs|js|html|scad|md|json|txt)$/;

const esc = (s) => String(s).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;");
const read = (p) => readFileSync(join(ROOT, p));
const kb = (n) => `${Math.max(1, Math.round(n / 1024))} KB`;
const usd = (n) => `$${Number.isInteger(n) ? n : n.toFixed(2)}`;
const range = ([a, b]) => (a === b ? usd(a) : `${usd(a)} to ${usd(b)}`);
const cap = (s) => s[0].toUpperCase() + s.slice(1);
const longDate = (d) => new Date(d + "T00:00:00Z").toLocaleDateString("en-GB", { day: "numeric", month: "long", year: "numeric", timeZone: "UTC" });
const list = (dir) => readdirSync(join(ROOT, dir), { withFileTypes: true }).flatMap((e) =>
  e.name.startsWith(".") || e.name === "__pycache__" || e.name === "data" ? [] : e.isDirectory() ? list(`${dir}/${e.name}`) : [`${dir}/${e.name}`]).sort();

const projects = readdirSync(join(ROOT, "projects")).filter((d) => existsSync(join(ROOT, "projects", d, "project.json")))
  .map((d) => JSON.parse(read(`projects/${d}/project.json`))).sort((a, b) => a.order - b.order);

for (const p of projects) {
  const counted = new Set(p.partGroups.filter((g) => g.counts).map((g) => g.id));
  p.core = p.parts.filter((x) => counted.has(x.group));
  p.cost = [0, 1].map((i) => Math.round(p.core.reduce((s, x) => s + x.usd[i], 0)));
  // Stage 3 and 4 only count when project.json links to the build reports.
  p.stage = p.reports?.length >= 2 ? 4 : p.reports?.length === 1 ? 3 : p.tests.some((t) => t.state === "pass") ? 2 : 1;
  p.dir = `projects/${p.slug}`;
}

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

const image = {};
for (const p of projects) for (const n of ["hero", "exploded"]) for (const s of ["", "-small"]) {
  image[`${p.slug}/${n}${s}`] = hashed(`${p.slug}/${n}${s}.webp`, read(`${p.dir}/images/${n}${s}.webp`));
}
const picture = (p, n, up, sizes, eager) => `<img src="${up}${image[`${p.slug}/${n}-small`]}" srcset="${up}${image[`${p.slug}/${n}-small`]} 640w, ${up}${image[`${p.slug}/${n}`]} 1200w" sizes="${sizes}" width="1200" height="900" alt="${esc(p.alt[n])}"${eager ? "" : ' loading="lazy"'}>`;
const status = (p) => `<div class="status"><div class="bar" aria-hidden="true">${STAGES.map((_, i) => `<i${i < p.stage ? ' class="on"' : ""}></i>`).join("")}</div><span>${STAGES[p.stage - 1]}</span></div>`;
const report = (p) => `${REPO}/issues/new?template=build-report.yml${p ? `&title=${encodeURIComponent(p.name + ": ")}` : ""}`;

function page(path, { title, description, body, up, scripts = true }) {
  const html = (size) => `<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>${esc(title)}</title>
<meta name="description" content="${esc(description)}">
<meta property="og:title" content="${esc(title)}">
<meta property="og:description" content="${esc(description)}">
<meta name="theme-color" content="#F6F8F8">
<link rel="icon" href="${up}${icon}" type="image/svg+xml">
<link rel="stylesheet" href="${up}${css}">
<body data-root="${up || "./"}">
<a class="skip" href="#main">Skip to content</a>
<header class="top wrap"><a class="brand" href="${up || "./"}">${MARK()}Second Build</a><nav aria-label="Site"><a href="${up || "./"}#projects">Projects</a><a class="wide" href="${up || "./"}#status">Build status</a><a class="wide" href="${up || "./"}#add">Add a project</a><a href="${REPO}">GitHub</a></nav></header>
<main id="main">
${body}
</main>
<footer class="foot"><div class="wrap"><p>Everything here is free to copy, change and sell, under the MIT licence.</p><p>This page is ${size}. Pages you open are kept for when you have no internet.</p></div></footer>
<script src="${up}${js}" defer></script>
</html>
`;
  // Honest size: this page, its style, script, fonts and the largest version of each picture, before compression.
  const draft = html("000 KB");
  const used = [css, js, icon, fonts["text-400"], fonts["text-600"]];
  if (/class="data|<code|<pre/.test(draft)) used.push(fonts["mono-400"]);
  for (const [key, name] of Object.entries(image)) if (!key.endsWith("-small") && draft.includes(name)) used.push(name);
  const total = Buffer.byteLength(draft) + used.reduce((s, f) => s + Buffer.byteLength(files.get(f)), 0);
  files.set(path, html(kb(total)));
}

const TABS = [["", "Overview"], ["parts", "Parts"], ["build", "Build"], ["files", "Files"], ["problems", "Problems"]];
function projectPage(p, tab, body, description) {
  const up = tab ? "../../" : "../";
  const base = tab ? "../" : "./";
  const count = { parts: p.parts.length, build: `${p.steps.length} steps`, files: p.code.length };
  const tabs = TABS.map(([id, label]) => `<a href="${base}${id && id + "/"}"${id === tab ? ' aria-current="page"' : ""}>${label}${count[id] ? ` <span>${count[id]}</span>` : ""}</a>`).join("");
  const name = TABS.find(([id]) => id === tab)[1];
  page(`${p.slug}/${tab && tab + "/"}index.html`, {
    title: tab ? `${name}: ${p.name}. Second Build` : `${p.name}. Second Build`, description, up,
    body: `<div class="wrap crumbs"><a href="${up}#projects">Projects</a><span aria-hidden="true">/</span><b>${esc(p.name)}</b></div>
<div class="tabs"><nav class="wrap" aria-label="${esc(p.name)}">${tabs}</nav></div>
${tab ? `<h1 class="hide">${esc(p.name)}: ${name.toLowerCase()}</h1>\n` : ""}${body(up, base)}`,
  });
}

// ---------- home ----------
page("index.html", {
  title: "Second Build: useful hardware you can build yourself", up: "",
  description: "Hardware projects with a parts list, local substitutes, wiring, code and a guide that shows how to check every step.",
  body: `<section class="wrap intro"><h1>Useful hardware you can build yourself</h1>
<p class="lead">Each project has a parts list with things you can use instead, the wiring, the code, and a guide that shows how to check every step. No printer, no internet at the workbench and little money are normal here.</p></section>
<section class="wrap cards" id="projects" aria-label="Projects">
${projects.map((p, i) => `<a class="card" href="${p.slug}/">${picture(p, "hero", "", "(min-width: 900px) 352px, 100vw", i === 0)}<span class="words"><strong>${esc(p.name)}</strong><span>${esc(p.line)}</span></span><span class="data">${range(p.cost)} · ${esc(p.facts.time)}</span>${status(p)}</a>`).join("\n")}
</section>
<section class="band" id="status"><div class="wrap"><h2>${projects.some((p) => p.stage > 2) ? "Who has built what" : "Nobody has built these yet"}</h2>
<p class="measure">The designs are drawn, the programs compile and the tests pass. That is not the same as a thing that works on your table. A project is finished here when a second person has built it from the guide alone. You could be the first.</p>
<table class="ladder"><thead><tr><th scope="col">Project</th>${STAGES.map((s) => `<th scope="col">${s}</th>`).join("")}</tr></thead><tbody>
${projects.map((p) => `<tr><th scope="row"><a href="${p.slug}/">${esc(p.name)}</a></th>${STAGES.map((s, i) => `<td data-label="${s}"${i < p.stage ? ' class="done"' : ""}>${i < p.stage ? "Done" : "Open"}</td>`).join("")}</tr>`).join("\n")}
</tbody></table>
<a class="button second" href="${report()}">Tell us about your build</a></div></section>
<section class="wrap add" id="add"><h2>Add a project</h2><p class="measure muted">Every project is one folder with a list of parts, wires, steps and problems. The pages are made from that list, so a new project needs no design work. The <a href="${REPO}/blob/main/CONTRIBUTING.md">guide for contributors</a> is on GitHub.</p></section>`,
});

// ---------- project pages ----------
const items = (a) => `<ul class="dash">${a.map((s) => `<li>${esc(s)}</li>`).join("")}</ul>`;
const linkify = (s) => esc(s).replace(/`([^`]+)`/g, "<code>$1</code>");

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
  const zipNote = `Download all files <span class="soft">${kb(pack.length)}</span>`;

  const facts = Object.entries(p.facts).map(([k, v]) => `<div><dt>${cap(k)}</dt><dd>${esc(v)}</dd></div>`).join("");
  projectPage(p, "", (up) => `<section class="wrap head">
<figure>${picture(p, "hero", up, "(min-width: 1000px) 704px, 100vw", true)}<figcaption>Picture from the 3D files, not a photo. Green parts are the ones you make.</figcaption></figure>
<div class="summary"><div><h1>${esc(p.name)}</h1><p class="muted">${esc(p.line)}</p></div>
<p class="cost"><strong>${range(p.cost)}</strong><span>${esc(p.costNote)}</span></p>
${status(p)}
<dl class="facts">${facts}</dl>
<p class="actions"><a class="button" href="build/">Start building</a><a class="button second" href="${zipName}" download>${zipNote}</a></p></div></section>
<div class="band"><div class="wrap columns"><div class="main">
<section><h2>Why</h2>${p.why.map((s) => `<p>${esc(s)}</p>`).join("")}</section>
<section><h2>What it does</h2>${items(p.does)}</section>
<section><h2>What it cannot do</h2>${items(p.limits)}</section>
<section id="safety"><h2>Safety</h2>${p.safety.map((s) => `<p class="stop">${esc(s)}</p>`).join("")}</section>
${(p.notes || []).map((n) => `<section><h2>${esc(n.title)}</h2>${n.text.map((s) => `<p>${esc(s)}</p>`).join("")}</section>`).join("")}
</div><div class="side">
<section><h2>Tests</h2><ul class="tests">${p.tests.map((t) => `<li><b>${esc(t.what)}</b><span class="${t.state}">${t.state === "pass" ? "Passed" : "Open"}</span><p>${esc(t.how || "Not done yet")}</p></li>`).join("")}</ul>
<p class="small"><a href="${report(p)}">Built it? Tell us what happened</a></p></section>
<section><h2>Versions</h2>${p.log.map((l) => `<p class="data">${esc(l.version)} &nbsp;${longDate(l.date)}</p><p class="small muted">${esc(l.text)}</p>`).join("")}</section>
<section><h2>Sources</h2><details><summary>${p.sources.length} sources and what we used</summary><ul class="sources">${p.sources.map((s) => `<li><a href="${esc(s.url)}">${esc(s.title)}</a><span>${esc(s.used)}</span></li>`).join("")}</ul></details></section>
</div></div></div>`, p.line);

  // parts
  const part = (x) => `<li data-part="${x.id}" data-low="${x.usd[0]}" data-high="${x.usd[1]}"${p.core.includes(x) ? " data-counts" : ""}><input type="checkbox" id="p-${x.id}" aria-label="I have it: ${esc(x.name)}">
<div class="what"><label for="p-${x.id}">${esc(x.name)}</label><p>${esc(x.find)}</p>${x.instead.map((s) => `<p class="or">Or: ${esc(s)}</p>`).join("")}</div>
<span class="num"><span class="price data">${range(x.usd)}</span><span class="qty data">${esc(x.qty)}</span></span></li>`;
  projectPage(p, "parts", () => `<div class="wrap columns work"><div class="main">
${p.partGroups.map((g) => `<section><h2>${esc(g.name)}</h2>${g.note ? `<p class="muted">${esc(g.note)}</p>` : ""}<ul class="parts">${p.parts.filter((x) => x.group === g.id).map(part).join("\n")}</ul></section>`).join("\n")}
</div><div class="side">
<section class="box" id="list" data-project="${p.slug}" data-name="${esc(p.name)}"><p class="small muted">Still to buy</p><p class="total" aria-live="polite">${p.core.length} parts, ${range(p.cost)}</p><p class="small muted">Tick what you have. This page remembers it on your device.</p><button class="button" type="button" data-copy hidden>Copy shopping list</button></section>
<section><h3>Prices we saw, December 2026</h3><ul class="prices">${p.prices.map((x) => `<li><a href="${esc(x.url)}">${esc(x.item)}</a><b>${esc(x.price)}</b><span>${esc(x.shop)}</span></li>`).join("")}</ul><p class="small muted">The dollar prices in the list are our estimates for one piece from a small shop.</p></section>
</div></div>`, `Parts for ${p.name}, with prices and what you can use instead.`);

  // build
  const minutes = p.steps.reduce((s, x) => s + x.minutes, 0);
  const offline = ["", "parts/", "build/", "files/", "problems/"].map((t) => `../${t}`);
  projectPage(p, "build", (up) => `<div class="wrap columns work"><div class="main">
<ol class="steps" data-project="${p.slug}">
${p.steps.map((s, i) => `<li data-minutes="${s.minutes}"><input type="checkbox" id="s-${i + 1}" aria-label="Step ${i + 1} is done: ${esc(s.title)}"><details${i ? "" : " open"}><summary><span class="data">${i + 1}</span><h2>${esc(s.title)}</h2><span class="min">${s.minutes < 120 ? `${s.minutes} min` : `${Math.round(s.minutes / 60)} hours`}</span></summary>
<div class="step"><ol>${s.do.map((d) => `<li>${linkify(d)}</li>`).join("")}</ol>
${(s.wiring || []).length ? `<div class="wiring">${s.wiring.map((w) => wiringSvg(p.wiring[w], `Wiring: ${p.wiring[w].board}`)).join("")}</div>` : ""}
${s.image ? `<figure>${picture(p, s.image, up, "(min-width: 1000px) 640px, 100vw")}<figcaption>Picture from the 3D files, not a photo.</figcaption></figure>` : ""}
<div class="check"><b>Check</b><p>${linkify(s.check)}</p>${s.wrong ? `<p class="small">${linkify(s.wrong)}</p>` : ""}</div></div></details></li>`).join("\n")}
</ol></div><div class="side">
<section id="progress" aria-live="polite"><h2>${p.steps.length} steps</h2><p class="small muted">About ${Math.round(minutes / 60)} hours. Ticks stay on this device.</p></section>
<section id="first"><h3>First, the safety part</h3><p class="small muted">${esc(p.safety[0])}</p><p class="small"><a href="../#safety">Read all of it</a></p></section>
<section><h3>Tools</h3><ul class="plain">${p.tools.map((t) => `<li>${esc(t)}</li>`).join("")}</ul></section>
<section id="offline" data-pages="${offline.join(" ")}" hidden><h3>No internet where you build?</h3><p class="small muted">Keep this whole project on your device, or print this page.</p><button class="button second" type="button" data-keep>Keep it on this device</button></section>
</div></div>`, `Build ${p.name} step by step, with a check after every step.`);

  // files
  const folders = new Map();
  for (const c of p.code) {
    const [folder, ...rest] = c.path.split("/");
    if (!folders.has(folder)) folders.set(folder, []);
    const data = read(`${p.dir}/${c.path}`);
    files.set(`${p.slug}/raw/${c.path}`, data);
    folders.get(folder).push(`<li><a href="../raw/${esc(c.path)}"${TEXT.test(c.path) ? " data-show" : " download"}><span class="file"><span class="path data">${esc(rest.join("/"))}</span><span class="is">${esc(c.what)}</span></span><span class="size data">${kb(data.length)}</span></a></li>`);
  }
  projectPage(p, "files", () => `<div class="wrap work files">
<p class="toolbar"><span class="small muted">Version ${esc(p.version)}. MIT licence.</span><a class="button second" href="${REPO}/tree/main/${p.dir}">Open on GitHub</a><a class="button" href="../${zipName}" download>${zipNote}</a></p>
${[...folders].map(([f, rows]) => `<section class="folder"><h2>${esc(f)}</h2><ul>${rows.join("\n")}</ul></section>`).join("\n")}
</div>`, `Code, 3D files and tests for ${p.name}.`);

  // problems
  projectPage(p, "problems", () => `<div class="wrap work"><dl class="problems">${p.problems.map((x) => `<div><dt>${esc(x.see)}</dt><dd>${esc(x.fix)}</dd></div>`).join("")}</dl>
<p class="muted">Something else? Write what you see, what you measured and which board you have.</p>
<p><a class="button second" href="${REPO}/issues/new?template=problem.yml&amp;title=${encodeURIComponent(p.name + ": ")}">Ask on GitHub</a></p></div>`, `What to do when ${p.name} does not work.`);
}

// ---------- README of each project, so that GitHub shows the full guide too ----------
function projectReadme(p) {
  const cell = (s) => String(s).replace(/\|/g, "\\|").replace(/\n/g, " ");
  const out = [`# ${p.name}`, "", p.line, "", `![${p.alt.hero}](images/hero.webp)`, "", "Picture from the 3D files, not a photo. Green parts are the ones you make.", "",
    `**Build status: ${STAGES[p.stage - 1].toLowerCase()}.** ${p.stage < 3 ? "Nobody has built it on real hardware yet." : ""}`.trim(), "",
    `Cost: ${range(p.cost)} ${p.costNote} Time: ${p.facts.time.toLowerCase()}. Version ${p.version}.`, "",
    "## Why", "", ...p.why.flatMap((s) => [s, ""]), "## What it does", "", ...p.does.map((s) => `- ${s}`), "", "## What it cannot do", "", ...p.limits.map((s) => `- ${s}`), "",
    "## Safety", "", ...p.safety.map((s) => `- ${s}`), "", "## Parts", ""];
  for (const g of p.partGroups) {
    out.push(`### ${g.name}`, "");
    if (g.note) out.push(g.note, "");
    out.push("| Part | Qty | Estimate | What to look for | Use instead |", "| --- | --- | --- | --- | --- |",
      ...p.parts.filter((x) => x.group === g.id).map((x) => `| ${cell(x.name)} | ${cell(x.qty)} | ${range(x.usd)} | ${cell(x.find)} | ${cell(x.instead.map(cap).join("<br>"))} |`), "");
  }
  out.push("Tools: " + p.tools.map((t, i) => (i && !/^(3D|USB)/.test(t) ? t[0].toLowerCase() + t.slice(1) : t)).join(", ") + ".", "", "## Wiring", "");
  for (const b of p.wiring) {
    out.push(`### ${b.board}`, "", "| From | To | Wire | Note |", "| --- | --- | --- | --- |", ...b.modules.flatMap((m) => m.pins.map(([a, z, c, n]) => `| ${cell(a)} | ${cell(m.name)}: ${cell(z)} | ${c} | ${cell(n || "")} |`)), "");
  }
  out.push("## Build", "");
  p.steps.forEach((s, i) => {
    out.push(`### ${i + 1}. ${s.title}`, "", `About ${s.minutes} minutes.`, "", ...s.do.map((d, k) => `${k + 1}. ${d}`), "");
    if (s.image) out.push(`![${p.alt[s.image]}](images/${s.image}.webp)`, "");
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
const pages = [...files].filter(([, d]) => typeof d === "string" && d.startsWith("<!doctype html>"));
files.set("sw.js", read("site/sw.js").toString().replace("[/*CORE*/]", JSON.stringify(["./", css, js, icon, ...Object.values(fonts)])));
files.set(".nojekyll", "");

const wanted = new Map([...files].map(([f, d]) => [`docs/${f}`, Buffer.from(d)]));
for (const p of projects) wanted.set(`${p.dir}/README.md`, Buffer.from(projectReadme(p)));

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
