// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Glow Strip</title>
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
<h1>Glow Strip</h1>
<style>.sw{display:flex;gap:8px;flex-wrap:wrap;margin-top:10px}.sw button{width:44px;height:44px;padding:0;border-radius:50%;border:2px solid #c3ccce}
.sw button[aria-pressed=true]{outline:3px solid #14191b;outline-offset:2px}.pick button[aria-pressed=true]{background:#14191b;color:#fff;border-color:#14191b}
input[type=range]{width:100%;padding:0;height:36px}input[type=color]{width:64px;height:44px;padding:2px}.days label{display:inline-flex;align-items:center;gap:4px;margin:6px 10px 0 0;font-weight:400}
.days input{width:auto}</style>
<div class="card"><p class="big" id="now">…</p><p class="muted" id="what">Asking the board…</p>
<div class="row"><button id="on">On</button><button class="second" id="off">Off</button></div>
<p id="say" class="muted" role="status"></p></div>
<h2>Colour</h2>
<div class="card"><div class="sw" id="swatches"></div>
<label for="colour">Any other colour</label><input id="colour" type="color" value="#ff9329">
<label for="bright">Brightness <span id="brightn" class="muted"></span></label><input id="bright" type="range" min="1" max="100" value="40"></div>
<h2>Look</h2>
<div class="card"><div class="row pick" id="modes" style="margin-top:0"></div></div>
<h2>Sleep timer</h2>
<div class="card"><p class="muted" id="sleepsay">Off after a while. It fades out in the last minute.</p>
<div class="row" id="sleeps"></div></div>
<h2>Wake-up light</h2>
<div class="card"><p class="muted" id="wakesay"></p>
<label for="time">Be awake at</label><input id="time" type="time" value="06:30" required>
<label for="lead">The light starts</label><select id="lead"><option value="10">10 minutes before</option><option value="20" selected>20 minutes before</option><option value="30">30 minutes before</option><option value="45">45 minutes before</option><option value="60">60 minutes before</option></select>
<div class="days" id="days"></div>
<div class="row"><button class="second" id="wakeon">Save and switch on</button><button class="second" id="wakeoff">Switch off</button></div></div>
<h2>Key</h2>
<div class="card"><label for="key">Needed to change anything</label><input id="key" inputmode="numeric" maxlength="6" placeholder="6 digits">
<p class="muted" style="margin-top:6px">The board shows its key over USB when you send: status</p></div>
</main>
<script>
const $ = (s) => document.querySelector(s);
const key = $("#key"), say = (text, ok) => { $("#say").textContent = text; $("#say").className = ok ? "ok" : "bad"; };
key.value = localStorage.getItem("key") || "";
const COLOURS = [["ff9329", "Warm white"], ["ffffff", "White"], ["ff2a12", "Red"], ["ff7a00", "Orange"], ["ffd400", "Yellow"], ["22dd33", "Green"], ["00c8ff", "Sky"], ["2244ff", "Blue"], ["b040ff", "Purple"], ["ff3ea5", "Pink"]];
const MODES = ["Steady", "Colours", "Candle", "Breathe"], DAYS = ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"];
$("#swatches").innerHTML = COLOURS.map(([c, n]) => '<button data-c="' + c + '" style="background:#' + c + '" aria-label="' + n + '" title="' + n + '"></button>').join("");
$("#modes").innerHTML = MODES.map((m, i) => '<button class="second" data-m="' + i + '">' + m + "</button>").join("");
$("#sleeps").innerHTML = [15, 30, 60, 120].map((m) => '<button class="second small" data-s="' + m + '">' + (m < 60 ? m + " min" : m / 60 + " h") + "</button>").join("") + '<button class="second small" data-s="0">Stop the timer</button>';
$("#days").innerHTML = DAYS.map((d, i) => '<label><input type="checkbox" data-d="' + i + '" checked>' + d + "</label>").join("");
let clockSent = false, touched = 0, wakeShown = false;
async function post(path, data, quiet) {
  if (!key.value) { say("Type the key first. It is at the bottom of this page.", false); key.focus(); return false; }
  localStorage.setItem("key", key.value);
  try {
    const r = await fetch(path, { method: "POST", body: new URLSearchParams({ ...data, key: key.value }) });
    const text = await r.text();
    if (!quiet || !r.ok) say(text, r.ok);
    if (r.ok) load();
    return r.ok;
  } catch (e) { say("No answer from the board.", false); return false; }
}
const left = (s) => s >= 3600 ? Math.floor(s / 3600) + " h " + Math.floor(s % 3600 / 60) + " min" : s >= 60 ? Math.ceil(s / 60) + " min" : s + " seconds";
const daysText = (d) => d === 127 ? "every day" : d === 31 ? "Monday to Friday" : d === 96 ? "Saturday and Sunday" : DAYS.filter((x, i) => d >> i & 1).join(", ");
function paint(s) {
  $("#now").textContent = s.waking ? "Morning light" : s.on ? "On" : "Off";
  const power = "About " + s.ma + " mA by our sum." + (s.kept < 100 ? " Dimmed to " + Math.max(s.kept, 1) + "% of what you asked, to stay under " + s.limit + " mA." : "");
  $("#what").className = s.wire ? "muted" : "bad";
  $("#what").textContent = !s.wire ? "The wire to the strip did not start. Send status over USB." : s.lights + " lights. " + (s.on || s.waking ? power : "");
  $("#sleepsay").textContent = s.sleep ? "Off in " + left(s.sleep) + "." : "Off after a while. It fades out in the last minute.";
  $("#wakesay").className = s.wake.on && s.clock === "not set" ? "bad" : "muted";
  $("#wakesay").textContent = (s.wake.on ? "On: " + s.wake.time + ", " + daysText(s.wake.days) + ". " : "Off. ") +
    (s.clock === "not set" ? "The board does not know the time yet. Type the key and open this page again." : "The board's clock says " + s.clock + ".");
  document.querySelectorAll("#modes button").forEach((b) => b.setAttribute("aria-pressed", String(+b.dataset.m === s.mode)));
  document.querySelectorAll("#swatches button").forEach((b) => b.setAttribute("aria-pressed", String(b.dataset.c === s.colour)));
  if (Date.now() - touched > 3000) {                       // not while a finger is on the slider
    $("#bright").value = s.bright; $("#brightn").textContent = s.bright;
    $("#colour").value = "#" + s.colour;
  }
  if (!wakeShown) {
    wakeShown = true;
    $("#time").value = s.wake.time; $("#lead").value = s.wake.lead;
    document.querySelectorAll("#days input").forEach((c) => c.checked = !!(s.wake.days >> +c.dataset.d & 1));
  }
}
async function load() {
  let s;
  try { s = await (await fetch("api/state", { cache: "no-store" })).json(); }
  catch (e) { $("#what").textContent = "No answer from the board. Is this phone on the same Wi-Fi?"; $("#what").className = "bad"; return; }
  paint(s);
  if (!clockSent && key.value) {                           // the phone tells the board the time, so it needs no internet for that
    clockSent = true;
    fetch("api/clock", { method: "POST", body: new URLSearchParams({ unix: Math.floor(Date.now() / 1000), zone: -new Date().getTimezoneOffset(), key: key.value }) }).catch(() => {});
  }
}
$("#on").onclick = () => post("api/look", { to: "on" });
$("#off").onclick = () => post("api/look", { to: "off" });
$("#swatches").onclick = (e) => { const c = e.target.dataset.c; if (c) { touched = 0; post("api/look", { colour: c, mode: 0, to: "on" }, true); } };
$("#modes").onclick = (e) => { const m = e.target.dataset.m; if (m) post("api/look", { mode: m, to: "on" }, true); };
$("#sleeps").onclick = (e) => { const m = e.target.dataset.s; if (m) post("api/sleep", { minutes: m }); };
let wait = 0;
const soon = (data) => { touched = Date.now(); clearTimeout(wait); wait = setTimeout(() => post("api/look", data, true), 150); };
$("#bright").oninput = () => { $("#brightn").textContent = $("#bright").value; soon({ bright: $("#bright").value }); };
$("#colour").oninput = () => soon({ colour: $("#colour").value.slice(1), mode: 0, to: "on" });
const wakeForm = (to) => {
  let days = 0;
  document.querySelectorAll("#days input").forEach((c) => { if (c.checked) days |= 1 << +c.dataset.d; });
  return { to, time: $("#time").value, lead: $("#lead").value, days };
};
$("#wakeon").onclick = () => { if (!$("#time").value) { say("Set the time first.", false); return; } post("api/wake", wakeForm("on")); };
$("#wakeoff").onclick = () => post("api/wake", wakeForm("off"));
load();
setInterval(load, 3000);
</script>
</html>
)PAGE";
