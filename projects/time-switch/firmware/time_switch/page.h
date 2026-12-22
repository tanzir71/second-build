// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Time Switch</title>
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
<h1>Time Switch</h1>
<div class="card"><p class="muted" id="what">Asking the board…</p><p class="big" id="state">&nbsp;</p><p class="muted" id="next"></p>
<div class="row"><button id="flip">Switch</button><button class="second" id="half">On for 30 minutes</button></div><p id="say" class="muted" role="status"></p></div>
<h2>Times</h2>
<div class="card"><ul id="rules"><li class="muted">Asking the board…</li></ul></div>
<h2>Add a time</h2>
<form class="card" id="add">
<label for="time">Time</label><input id="time" type="time" required>
<label for="to">What it does</label><select id="to"><option value="on">Switch on</option><option value="off">Switch off</option></select>
<label>Days</label><div class="row" id="days" style="margin-top:0"></div>
<label for="key">Key</label><input id="key" inputmode="numeric" maxlength="6" required placeholder="6 digits">
<p class="muted" style="margin-top:6px">The board shows its key over USB when you send: status</p>
<div class="row"><button>Add</button></div>
</form>
</main>
<script>
const $ = (s) => document.querySelector(s);
const DAYS = ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"];
const key = $("#key"), say = (text, ok) => { $("#say").textContent = text; $("#say").className = ok ? "ok" : "bad"; };
key.value = sessionStorage.getItem("key") || "";
$("#days").innerHTML = DAYS.map((d, i) => '<label style="margin:0;font-weight:400;display:flex;gap:4px;align-items:center"><input type="checkbox" style="width:auto" checked value="' + (1 << i) + '">' + d + "</label>").join("");
const clock = (m) => String(Math.floor(m / 60)).padStart(2, "0") + ":" + String(m % 60).padStart(2, "0");
const daysText = (b) => b === 127 ? "every day" : b === 31 ? "Monday to Friday" : b === 96 ? "Saturday and Sunday" : DAYS.filter((d, i) => b >> i & 1).join(", ");
const span = (m) => m < 60 ? m + " min" : m < 1440 ? Math.floor(m / 60) + " h " + (m % 60) + " min" : Math.floor(m / 1440) + " days";
let on = false;
async function post(path, data) {
  if (!key.value) { say("Type the key first. It is at the bottom of this page.", false); key.focus(); return false; }
  sessionStorage.setItem("key", key.value);
  try {
    const r = await fetch(path, { method: "POST", body: new URLSearchParams({ ...data, key: key.value }) });
    say(await r.text(), r.ok);
    return r.ok;
  } catch (e) { say("No answer from the board.", false); return false; }
}
async function load() {
  let s;
  try { s = await (await fetch("api/state", { cache: "no-store" })).json(); }
  catch (e) { $("#what").textContent = "No answer from the board. Is this phone on the same Wi-Fi?"; $("#what").className = "bad"; return; }
  on = s.on;
  $("#what").textContent = s.set ? "The board's clock: " + s.clock : "The board has no time yet. It needs the internet once. The times wait until then.";
  $("#what").className = s.set ? "muted" : "bad";
  $("#state").textContent = s.on ? "On" : "Off";
  $("#flip").textContent = s.on ? "Switch off" : "Switch on";
  $("#next").textContent = (s.left >= 0 ? "Off by itself in " + span(s.left) + ". " : s.hand ? "By hand. " : "") + (s.next >= 0 ? "Next: " + (s.nextOn ? "on" : "off") + " in " + span(s.next) + "." : s.rules.length ? "" : "No times yet. Add one below.");
  $("#rules").innerHTML = s.rules.length ? s.rules.map((r, i) => ({ r, i })).sort((a, b) => a.r.minute - b.r.minute).map(({ r, i }) =>
    "<li><span><b>" + clock(r.minute) + " " + (r.on ? "on" : "off") + '</b><br><span class="muted">' + daysText(r.days) + '</span></span><button class="second small" data-remove="' + i + '">Remove</button></li>').join("") : '<li class="muted">No times yet.</li>';
}
$("#flip").onclick = async () => { if (await post("api/switch", { to: on ? "off" : "on" })) load(); };
$("#half").onclick = async () => { if (await post("api/switch", { minutes: 30 })) load(); };
$("#rules").onclick = async (e) => {
  const r = e.target.closest("[data-remove]");
  if (r && await post("api/remove", { i: r.dataset.remove })) load();
};
$("#add").onsubmit = async (e) => {
  e.preventDefault();
  const days = [...document.querySelectorAll("#days input:checked")].reduce((a, c) => a + Number(c.value), 0);
  if (await post("api/add", { time: $("#time").value, to: $("#to").value, days })) load();
};
load();
setInterval(load, 5000);
</script>
</html>
)PAGE";
