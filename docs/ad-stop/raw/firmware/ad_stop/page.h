// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Ad Stop</title>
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
<h1>Ad Stop</h1>
<style>.hours{display:flex;align-items:flex-end;gap:2px;height:64px;margin-top:14px}.hours i{flex:1;background:var(--bad);border-radius:2px 2px 0 0;min-height:2px}.hours i.none{background:var(--l)}
code{font:600 20px/1.3 ui-monospace,Consolas,monospace;overflow-wrap:anywhere}li code{font-size:14px;font-weight:400}.why{font-size:12px;color:var(--m)}</style>
<div class="card"><p class="muted" id="what">Asking the board…</p><p class="big" id="state">&nbsp;</p><p class="muted" id="today"></p>
<div class="hours" id="hours" role="img" aria-label="Names stopped in each of the last 24 hours"></div><p class="muted" style="margin-top:4px">Stopped in each of the last 24 hours</p>
<div class="row"><button class="second" data-pause="5">Pause 5 minutes</button><button class="second" data-pause="30">Pause 30 minutes</button><button id="go" hidden data-pause="0">Stop ads again</button></div>
<p id="say" class="muted" role="status"></p></div>

<h2>Use it</h2>
<div class="card"><p class="muted">Give your router or your phone this address as its DNS server:</p><p><code id="ip">…</code></p>
<p class="bad" id="moved" hidden></p><p class="muted" style="margin-top:6px">The build steps show where to type it. With the board off, no name is looked up.</p></div>

<h2>The lists</h2>
<div class="card"><p id="list">&nbsp;</p><p class="bad" id="note"></p>
<label for="url">Address of the big list</label><input id="url" inputmode="url" autocapitalize="off" spellcheck="false">
<div class="row"><button class="second" id="fetch">Fetch it now</button></div></div>

<h2>Try a name</h2>
<form class="card" id="try"><label for="name" style="margin-top:0">Name of a site</label><input id="name" autocapitalize="off" spellcheck="false" placeholder="ads.example.com" required>
<div class="row"><button class="second">What happens to it?</button><button class="second" type="button" data-list="allow">Always allow</button><button class="second" type="button" data-list="stop">Always stop</button></div>
<p class="muted" id="tried" style="margin-top:10px" role="status"></p></form>

<h2>The last names</h2>
<div class="card"><p class="muted">Names only, not who asked. They are in the board's memory and gone when it starts again. You need the key to see them.</p>
<div class="row"><button class="second" id="show">Show them</button><label style="margin:0;font-weight:400;display:flex;gap:6px;align-items:center"><input type="checkbox" id="keep" style="width:auto">Keep the last names</label></div>
<div id="mine" hidden><label>Stopped</label><ul id="stopped"></ul><label>Passed</label><ul id="passed"></ul><label>You always allow</label><ul id="allow"></ul><label>You always stop</label><ul id="stop"></ul></div></div>

<h2>DNS services</h2>
<form class="card" id="dns"><p class="muted" id="using">&nbsp;</p>
<label for="one">First</label><input id="one" inputmode="decimal" required><label for="two">Second, when the first is silent</label><input id="two" inputmode="decimal" required>
<div class="row"><button class="second">Save</button></div></form>

<h2>Key</h2>
<div class="card"><label for="key" style="margin-top:0">Key for changes</label><input id="key" inputmode="numeric" maxlength="6" placeholder="6 digits">
<p class="muted" style="margin-top:6px">The board shows its key over USB when you send: status</p></div>
</main>
<script>
const $ = (s) => document.querySelector(s);
const key = $("#key"), say = (text, ok) => { $("#say").textContent = text; $("#say").className = ok ? "ok" : "bad"; window.scrollTo({ top: 0, behavior: "smooth" }); };
key.value = sessionStorage.getItem("key") || "";
const num = (n) => n.toLocaleString("en");
const ago = (s) => s < 3600 ? "less than an hour ago" : s < 172800 ? Math.floor(s / 3600) + " hours ago" : Math.floor(s / 86400) + " days ago";
const WHY = ["on no list", "you allow it", "your own list", "short list", "big list", "kept here"];
let typed = false, shown = false;
async function post(path, data, quiet) {
  if (!key.value) { say("Type the key first. It is at the bottom of this page.", false); key.focus(); return null; }
  sessionStorage.setItem("key", key.value);
  try {
    const r = await fetch(path, { method: "POST", body: new URLSearchParams({ ...data, key: key.value }) });
    const text = await r.text();
    if (!quiet || !r.ok) say(text, r.ok);
    return r.ok ? text : null;
  } catch (e) { say("No answer from the board.", false); return null; }
}
async function load() {
  let s;
  try { s = await (await fetch("api/state", { cache: "no-store" })).json(); }
  catch (e) { $("#what").textContent = "No answer from the board. Is this phone on the same Wi-Fi?"; $("#what").className = "bad"; return; }
  const day = s.hours.reduce((a, h) => [a[0] + h[0], a[1] + h[1]], [0, 0]);
  $("#what").textContent = "Ad Stop has run for " + (s.up < 7200 ? Math.floor(s.up / 60) + " minutes" : s.up < 172800 ? Math.floor(s.up / 3600) + " hours" : Math.floor(s.up / 86400) + " days");
  $("#what").className = "muted";
  $("#state").textContent = s.paused ? "Paused for " + Math.ceil(s.paused / 60) + " min" : "Stopping ads";
  $("#state").className = s.paused ? "big bad" : "big";
  $("#go").hidden = !s.paused;
  $("#today").textContent = day[0] ? num(day[1]) + " of " + num(day[0]) + " questions stopped in the last 24 hours: " + Math.round(100 * day[1] / day[0]) + " in 100." : "No device has asked yet. Give a device the address below.";
  const top = Math.max(1, ...s.hours.map((h) => h[1]));
  $("#hours").innerHTML = s.hours.map((h) => '<i class="' + (h[1] ? "" : "none") + '" style="height:' + Math.round(100 * h[1] / top) + '%"></i>').join("");
  $("#ip").textContent = s.ip || "The board is not on the Wi-Fi";
  $("#moved").hidden = !s.was;
  $("#moved").textContent = s.was ? "The board's address was " + s.was + " before. Devices that still use the old one cannot look up names. Tell your router to always give the board the same address." : "";
  const l = s.list;
  $("#list").textContent = (l.busy ? "A new list is coming in: " + num(l.loaded) + " names so far. " : "") +
    (l.names ? "Big list: " + num(l.names) + " names" + (l.when && s.now ? ", fetched " + ago(s.now - l.when) : "") + ". " : "No big list yet. ") + "Short list in the program: " + s.short + " names.";
  $("#note").textContent = l.note;
  if (!typed) { $("#url").value = l.url; $("#one").value = s.dns[0]; $("#two").value = s.dns[1]; }
  $("#using").textContent = "In use now: " + s.dns[s.using] + ". " + (s.unanswered ? num(s.unanswered) + " questions got no answer from a service." : "");
  $("#keep").checked = s.keep;
}
const row = (n, text, button, attr) => "<li><span><code>" + n + '</code><br><span class="why">' + text + "</span></span>" + (button ? '<button class="second small" data-' + attr + '="' + n + '">' + button + "</button>" : "") + "</li>";
const none = '<li class="muted">None.</li>';
async function mine() {
  const text = await post("api/mine", {}, true);
  if (text === null) return;
  let m;
  try { m = JSON.parse(text); } catch (e) { say("The board gave no names.", false); return; }
  shown = true;
  $("#mine").hidden = false;
  $("#stopped").innerHTML = m.stopped.map((n) => row(n[0] + (n[2] ? "" : "…"), WHY[n[1]] || "", n[2] && n[1] !== 5 ? "Allow" : "", "allow")).join("") || none;
  $("#passed").innerHTML = m.passed.map((n) => row(n[0] + (n[2] ? "" : "…"), WHY[n[1]] || "", n[2] ? "Stop" : "", "stop")).join("") || none;
  $("#allow").innerHTML = m.allow.map((n) => row(n, "and every name under it", "Remove", "unallow")).join("") || none;
  $("#stop").innerHTML = m.stop.map((n) => row(n, "and every name under it", "Remove", "unstop")).join("") || none;
}
document.addEventListener("click", async (e) => {
  const b = e.target.closest("button");
  if (!b) return;
  const d = b.dataset;
  let done = null;
  if (d.pause !== undefined) done = await post("api/pause", { minutes: d.pause });
  else if (d.allow) done = await post("api/allow", { name: d.allow, on: 1 });
  else if (d.stop) done = await post("api/stop", { name: d.stop, on: 1 });
  else if (d.unallow) done = await post("api/allow", { name: d.unallow, on: 0 });
  else if (d.unstop) done = await post("api/stop", { name: d.unstop, on: 0 });
  else if (d.list) { if ($("#name").value.trim()) done = await post("api/" + d.list, { name: $("#name").value, on: 1 }); else $("#name").focus(); }
  else if (b.id === "fetch") { done = await post("api/list", { url: $("#url").value }); typed = false; }
  else if (b.id === "show") return mine();
  else return;
  if (done !== null) { load(); if (shown) mine(); }
});
$("#try").onsubmit = async (e) => {
  e.preventDefault();
  try {
    const r = await fetch("api/test", { method: "POST", body: new URLSearchParams({ name: $("#name").value }) });
    $("#tried").textContent = await r.text();
    $("#tried").className = r.ok ? "muted" : "bad";
  } catch (x) { $("#tried").textContent = "No answer from the board."; $("#tried").className = "bad"; }
};
$("#dns").onsubmit = async (e) => { e.preventDefault(); if (await post("api/dns", { one: $("#one").value, two: $("#two").value }) !== null) { typed = false; load(); } };
$("#keep").onchange = async () => { if (await post("api/keep", { on: $("#keep").checked ? 1 : 0 }) === null) load(); else if (shown) mine(); };
for (const id of ["url", "one", "two"]) $("#" + id).oninput = () => { typed = true; };
load();
setInterval(load, 5000);
</script>
</html>
)PAGE";
