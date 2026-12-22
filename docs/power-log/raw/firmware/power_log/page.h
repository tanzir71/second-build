// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Power Log</title>
<style>
  body { font: 16px/1.5 system-ui, sans-serif; margin: 0; background: #f6f8f8; color: #14191b; }
  main { max-width: 30rem; margin: auto; padding: 16px; }
  h1 { font-size: 18px; margin: 0 0 12px; }
  h2 { font-size: 15px; margin: 24px 0 8px; }
  p { margin: 0; }
  .c { background: #fff; border: 1px solid #dce2e3; border-radius: 8px; padding: 12px 16px; }
  .big { font-size: 26px; font-weight: 600; line-height: 1.2; }
  .m { color: #556064; font-size: 14px; margin-top: 4px; }
  .r { display: flex; justify-content: space-between; gap: 12px; padding: 8px 0; border-top: 1px solid #e8ecec; }
  .r:first-child { border: 0; }
  .r b { font-weight: 600; text-align: right; white-space: nowrap; }
  .bars { display: grid; grid-template-columns: repeat(7, 1fr); gap: 6px; height: 132px; }
  .bars div { display: flex; flex-direction: column; justify-content: flex-end; text-align: center; font-size: 12px; color: #556064; }
  .bars i { display: block; margin: 2px 0; background: #a4322a; border-radius: 3px 3px 0 0; }
  .bars .z i { background: #dce2e3; }
  .bars b { color: #14191b; font-weight: 600; }
  button { font: inherit; margin-top: 12px; padding: 9px 14px; border: 1px solid #c3ccce; border-radius: 6px; background: #fff; color: inherit; }
  button:focus-visible { outline: 3px solid #1f6b52; outline-offset: 1px; }
</style>
<main>
  <h1>Power Log</h1>
  <div class="c"><p class="big" id="head">Asking the board…</p><p class="m" id="sub"></p></div>
  <h2>The last 7 days</h2>
  <div class="c"><div class="bars" id="bars" role="img"></div><p class="m" id="week"></p></div>
  <h2>Every power cut</h2>
  <div class="c" id="list"></div>
  <button id="csv" hidden>Save the list as a file</button>
  <p class="m" id="foot" role="status"></p>
</main>
<script>
const $ = (i) => document.getElementById(i), DAY = 86400, pad = (n) => String(n).padStart(2, "0");
const dur = (s) => { const m = Math.round(s / 60); return m < 60 ? m + " min" : Math.floor(m / 60) + " h " + pad(m % 60) + " min"; };
const day = (t) => new Date(t * 1000).toLocaleDateString(undefined, { weekday: "short", day: "numeric", month: "short" });
const hm = (t) => { const d = new Date(t * 1000); return pad(d.getHours()) + ":" + pad(d.getMinutes()); };
const stamp = (t) => { const d = new Date(t * 1000); return d.getFullYear() + "-" + pad(d.getMonth() + 1) + "-" + pad(d.getDate()) + " " + hm(t); };
const off = (c) => c[1] - c[0] - c[2];   // a cut is [from, to, seconds the board ran in between with no clock]

// Seconds without power between two times. When the power came back for a while inside a cut
// and the board had no clock, we do not know when that was, so it is spread evenly over the cut.
function offBetween(cuts, a, b) {
  let s = 0;
  for (const c of cuts) {
    const lo = Math.max(a, c[0]), hi = Math.min(b, c[1]);
    if (hi > lo) s += (hi - lo) * off(c) / (c[1] - c[0]);
  }
  return s;
}

function row(text, value, note) {
  const d = document.createElement("div"), s = document.createElement("span"), e = document.createElement("b");
  d.className = "r";
  s.textContent = text;
  e.textContent = value;
  if (note) { const n = document.createElement("div"); n.className = "m"; n.textContent = note; s.append(n); }
  d.append(s, e);
  return d;
}

let last = null, said = "";
function show(s) {
  last = s;
  const now = s.now || Math.floor(Date.now() / 1000), cuts = s.cuts, since = now - s.up, newest = cuts[cuts.length - 1];
  $("head").textContent = "The power is on";
  $("sub").textContent = "Since " + day(since) + ", " + hm(since) + ". " +
    (newest ? "The last cut was on " + day(newest[0]) + ", from " + hm(newest[0]) + " to " + hm(newest[1]) + "." : "No power cut written down yet.");

  // one bar for each of the last seven days, on this phone's clock
  const bars = [];
  for (let i = 6; i >= 0; i--) {
    const d = new Date(now * 1000);
    d.setHours(0, 0, 0, 0);
    d.setDate(d.getDate() - i);
    const a = d.getTime() / 1000;
    d.setDate(d.getDate() + 1);
    bars.push([a, offBetween(cuts, a, d.getTime() / 1000)]);
  }
  const most = Math.max(...bars.map((b) => b[1]));
  const name = (a) => new Date(a * 1000).toLocaleDateString(undefined, { weekday: "short" });
  $("bars").replaceChildren(...bars.map(([a, sec]) => {
    const c = document.createElement("div"), n = document.createElement("b"), b = document.createElement("i"), t = document.createElement("span");
    if (!sec) c.className = "z";
    n.textContent = !sec ? "0" : sec < 3600 ? Math.max(1, Math.round(sec / 60)) + " m" : (sec / 3600).toFixed(1) + " h";
    b.style.height = (sec ? Math.max(3, Math.round(sec / most * 84)) : 2) + "px";
    t.textContent = name(a);
    c.append(n, b, t);
    return c;
  }));
  $("bars").setAttribute("aria-label", "Time without power on each day: " + bars.map(([a, sec]) => name(a) + " " + (sec ? dur(sec) : "none")).join(", "));
  const count = (days) => cuts.filter((c) => c[1] > now - days * DAY).length;
  const text = (days) => { const n = count(days); return n ? n + (n === 1 ? " cut, " : " cuts, ") + dur(offBetween(cuts, now - days * DAY, now)) + " without power" : "no cuts"; };
  $("week").textContent = "In 7 days: " + text(7) + ". In 30 days: " + text(30) + ".";

  const list = $("list");
  if (!cuts.length) list.textContent = "Nothing yet.";
  else list.replaceChildren(...cuts.slice().reverse().map((c) => row(
    day(c[0]) + ", " + hm(c[0]) + " to " + (day(c[1]) === day(c[0]) ? "" : day(c[1]) + ", ") + hm(c[1]), dur(off(c)),
    c[2] ? "The power came back for about " + dur(c[2]) + " in between. The board had no clock then, so it cannot say when." : "")));
  $("csv").hidden = !cuts.length;
  $("foot").textContent = said || ((s.clock === "internet" ? "The board gets the time from the internet." : s.clock === "phone" ? "The board got the time from a phone." :
    "The board has no clock yet. This page uses your phone's.") + " Times are right to about a minute. It keeps the last 200 cuts.");
}

$("csv").onclick = () => {
  const text = "start,end,minutes_off\n" + last.cuts.map((c) => stamp(c[0]) + "," + stamp(c[1]) + "," + Math.round(off(c) / 60)).join("\n") + "\n";
  const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob([text], { type: "text/csv" }));
  a.download = "power-cuts.csv";
  a.click();
};

async function load() {
  let s;
  try { s = await (await fetch("api/state")).json(); } catch (e) {
    $("head").textContent = "No answer from the board";
    $("sub").textContent = "Stand closer and join its Wi-Fi again.";
    return;
  }
  // After a power cut the board does not know the time. The first phone that opens this page tells it.
  if (!s.now) {
    try {
      const r = await fetch("api/clock", { method: "POST", headers: { "Content-Type": "application/x-www-form-urlencoded" }, body: "t=" + Math.floor(Date.now() / 1000) });
      if (r.ok) s = await (await fetch("api/state")).json(); else said = await r.text();
    } catch (e) {}
  } else said = "";
  show(s);
}
load();
setInterval(load, 30000);
</script>
</html>
)PAGE";
