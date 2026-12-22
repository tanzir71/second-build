// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Net Log</title>
<style>
:root{--g:#f6f8f8;--s:#fff;--l:#dce2e3;--ls:#c3ccce;--i:#14191b;--m:#556064;--ok:#1f6b52;--oks:#e7f0ec;--bad:#a4322a;--bads:#f9e9e7}
*{box-sizing:border-box}body{margin:0;background:var(--g);color:var(--i);font:16px/1.5 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
main{max-width:560px;margin:0 auto;padding:16px 16px 40px}h1{font-size:18px;margin:6px 0 14px}h2{font-size:16px;margin:26px 0 8px}p{margin:0}
.card{background:var(--s);border:1px solid var(--l);border-radius:10px;padding:16px}.card+.card{margin-top:10px}
.big{font-size:28px;line-height:1.2;font-weight:700}.muted{color:var(--m);font-size:14px}.bad{color:var(--bad)}.ok{color:var(--ok)}
ul{list-style:none;margin:0;padding:0}li{display:flex;justify-content:space-between;align-items:center;gap:12px;padding:10px 0;border-top:1px solid var(--l)}li:first-child{border-top:0}
li>span:first-child{min-width:0;overflow-wrap:anywhere}li b{white-space:nowrap}
button,input,select,textarea{font:inherit;color:inherit}
button{padding:10px 14px;border-radius:8px;border:1px solid var(--i);background:var(--i);color:#fff;cursor:pointer}
button.second{background:var(--s);color:var(--i);border-color:var(--ls)}button.small{padding:6px 10px;font-size:14px}button:disabled{opacity:.5}
input,select,textarea{padding:9px 10px;border:1px solid var(--ls);border-radius:8px;width:100%;background:var(--s)}
label{display:block;font-size:14px;font-weight:600;margin:12px 0 4px}.row{display:flex;gap:8px;flex-wrap:wrap;margin-top:12px}
.bars{display:flex;align-items:flex-end;gap:8px;height:130px}.bars div{flex:1;display:flex;flex-direction:column;justify-content:flex-end;height:100%;text-align:center;font-size:12px;color:var(--m)}
.bars i{display:block;background:var(--bad);border-radius:3px 3px 0 0;min-height:2px}.bars i.none{background:var(--l)}
.pill{display:inline-block;font-size:12px;font-weight:600;padding:1px 8px;border-radius:999px;background:var(--oks);color:var(--ok)}.pill.bad{background:var(--bads);color:var(--bad)}
#say{min-height:21px;margin-top:10px}
</style>
<main>
<h1>Net Log</h1>
<div class="card"><p class="big" id="now">Asking the board…</p><p class="muted" id="sub"></p></div>
<h2>The last 7 days</h2>
<div class="card"><div class="bars" id="bars"></div><p class="muted" id="total" style="margin-top:12px"></p></div>
<h2>Every outage</h2>
<div class="card"><ul id="list"><li class="muted">Nothing yet.</li></ul></div>
<div class="row"><button class="second" id="save">Save the list as a file</button></div>
<p class="muted" id="foot" style="margin-top:16px"></p>
</main>
<script>
const $ = (s) => document.querySelector(s);
const dur = (s) => s < 3600 ? Math.max(1, Math.round(s / 60)) + " min" : Math.floor(s / 3600) + " h " + String(Math.round(s % 3600 / 60)).padStart(2, "0") + " min";
const when = (t) => new Date(t * 1000).toLocaleString(undefined, { weekday: "short", day: "numeric", month: "short", hour: "2-digit", minute: "2-digit" });
const WHAT = { 1: "The Wi-Fi was gone", 2: "No internet. The Wi-Fi was fine" };
let state;
async function load() {
  try { state = await (await fetch("api/state", { cache: "no-store" })).json(); }
  catch (e) { $("#now").textContent = "No answer from the board"; $("#now").className = "big bad"; $("#sub").textContent = "Is this phone on the same Wi-Fi as the board?"; return; }
  const s = state;
  $("#now").textContent = s.down ? "No internet for " + dur(s.down) : "The internet is working";
  $("#now").className = "big " + (s.down ? "bad" : "ok");
  $("#sub").textContent = s.down ? "You can read this page, so the Wi-Fi is fine. The fault is behind the router." : "Checked every " + s.every + " seconds.";
  const list = s.list.slice().reverse();
  $("#list").innerHTML = list.length ? list.map(([a, b, w]) => "<li><span>" + when(a) + '<br><span class="muted">' + (WHAT[w] || "") + "</span></span><b>" + dur(b - a) + "</b></li>").join("") : '<li class="muted">Nothing yet.</li>';
  // seven bars: seconds without internet on each of the last seven days, in this phone's time
  const now = new Date(), days = [];
  for (let i = 6; i >= 0; i--) {
    const d0 = new Date(now.getFullYear(), now.getMonth(), now.getDate() - i).getTime() / 1000, d1 = d0 + 86400;
    days.push({ name: new Date(d0 * 1000).toLocaleDateString(undefined, { weekday: "short" }), off: s.list.reduce((n, [a, b]) => n + Math.max(0, Math.min(b, d1) - Math.max(a, d0)), 0) });
  }
  const top = Math.max(3600, ...days.map((d) => d.off));
  $("#bars").innerHTML = days.map((d) => "<div>" + (d.off ? dur(d.off) : "") + '<i class="' + (d.off ? "" : "none") + '" style="height:' + Math.round(d.off / top * 90) + '%"></i>' + d.name + "</div>").join("");
  const week = s.list.filter(([a, b]) => b > Date.now() / 1000 - 7 * 86400), sum = week.reduce((n, [a, b]) => n + b - a, 0);
  $("#total").textContent = week.length ? "In 7 days: " + week.length + (week.length === 1 ? " outage, " : " outages, ") + dur(sum) + " in all. The longest: " + dur(Math.max(...week.map(([a, b]) => b - a))) + "." : "No outage in the last 7 days.";
  $("#foot").textContent = (s.now ? "" : "The board does not know the time yet. ") + (s.waiting ? s.waiting + " outages wait for the clock. " : "") + "An outage shorter than " + s.every * 2 + " seconds is not written down.";
}
$("#save").onclick = () => {
  if (!state) return;
  const rows = ["from,to,minutes,what"].concat(state.list.map(([a, b, w]) => [new Date(a * 1000).toISOString(), new Date(b * 1000).toISOString(), Math.round((b - a) / 60), w === 1 ? "wifi gone" : "no internet"].join(",")));
  const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob([rows.join("\n") + "\n"], { type: "text/csv" }));
  a.download = "internet-outages.csv";
  a.click();
};
load();
setInterval(load, 30000);
</script>
</html>
)PAGE";
