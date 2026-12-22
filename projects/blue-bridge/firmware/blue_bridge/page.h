// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Blue Bridge</title>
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
<h1>Blue Bridge</h1>
<div class="card"><p class="muted" id="what">Asking the board…</p><p class="muted" id="link"></p><p id="say" class="muted" role="status"></p></div>
<div id="list"></div>
<h2>Key</h2>
<div class="card"><label for="key">Needed to name or hide a sensor</label><input id="key" inputmode="numeric" maxlength="6" placeholder="6 digits">
<p class="muted" style="margin-top:6px">The board shows its key over USB when you send: status</p></div>
</main>
<script>
const $ = (s) => document.querySelector(s);
const esc = (s) => String(s).replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]));
const key = $("#key"), say = (text, ok) => { $("#say").textContent = text; $("#say").className = ok ? "ok" : "bad"; };
key.value = sessionStorage.getItem("key") || "";
const n2 = (v) => (v / 100).toFixed(1);
const ago = (s) => s < 90 ? s + " s ago" : s < 5400 ? Math.round(s / 60) + " min ago" : Math.round(s / 3600) + " hours ago";
const HAS = { T: 1, H: 2, B: 4, V: 8, P: 16, L: 32, M: 64, C: 128, O: 256, MO: 512 };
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
  $("#what").className = "muted";
  $("#what").textContent = s.sensors.length ? s.sensors.length + (s.sensors.length === 1 ? " sensor" : " sensors") + ". " + s.messages.toLocaleString("en") + " Bluetooth messages heard."
    : s.messages ? "No sensor heard yet. " + s.messages.toLocaleString("en") + " Bluetooth messages heard, none from a sensor it can read." : "No Bluetooth message heard yet.";
  $("#link").textContent = ["No broker set. This page works without one.", "Broker " + s.broker + ": not connected. It tries again.", "Broker " + s.broker + ": asking…", "Broker " + s.broker + ": connected.", "Broker " + s.broker + " said no: " + s.why + "."][s.mqtt] + (s.dropped ? " The list is full: " + s.dropped + " readings were left out." : "");
  $("#link").className = s.mqtt === 4 || s.dropped ? "bad" : "muted";
  $("#list").innerHTML = s.sensors.map((x) => {
    const rows = [];
    if (x.has & HAS.H) rows.push(["Humidity", n2(x.h) + " %"]);
    if (x.has & HAS.P) rows.push(["Pressure", n2(x.p) + " hPa"]);
    if (x.has & HAS.L) rows.push(["Light", Math.round(x.l / 100) + " lux"]);
    if (x.has & HAS.M) rows.push(["Moisture", n2(x.m) + " %"]);
    if (x.has & HAS.C) rows.push(["Carbon dioxide", x.c + " ppm"]);
    if (x.has & HAS.O) rows.push(["Door or window", x.o ? "open" : "closed"]);
    if (x.has & HAS.MO) rows.push(["Motion", x.mo ? "yes" : "no"]);
    if (x.has & HAS.B) rows.push(["Battery", x.b + " %" + (x.has & HAS.V ? ", " + (x.mv / 1000).toFixed(2) + " V" : "")]);
    else if (x.has & HAS.V) rows.push(["Battery", (x.mv / 1000).toFixed(2) + " V"]);
    rows.push(["Heard", ago(x.ago) + ", signal " + x.rssi]);
    const locked = x.kind.includes("encrypted"), first = x.has & HAS.T || locked ? null : rows.shift();
    const big = x.has & HAS.T ? n2(x.t) + " °C" : locked ? "Encrypted" : first[1].replace(/^./, (c) => c.toUpperCase());
    return '<div class="card"><p class="muted">' + esc(x.name || "Sensor " + x.id.slice(8)) + " · " + esc(x.kind) + '</p><p class="big' + (x.ago > 900 ? " muted" : "") + '">' + big + "</p>" +
      (locked ? '<p class="muted">This sensor locks its messages. Blue Bridge cannot read it.</p>' : first ? '<p class="muted">' + first[0] + "</p>" : "") +
      "<ul>" + rows.map(([a, b]) => "<li><span>" + a + "</span><b>" + b + "</b></li>").join("") + "</ul>" +
      '<div class="row"><button class="second small" data-name="' + x.id + '" data-now="' + esc(x.name) + '">Name it</button><button class="second small" data-forget="' + x.id + '">Hide it</button></div></div>';
  }).join("");
}
$("#list").onclick = async (e) => {
  const n = e.target.closest("[data-name]"), f = e.target.closest("[data-forget]");
  if (n) {
    const name = prompt("A name for this sensor, up to 20 letters", n.dataset.now);
    if (name && await post("api/name", { id: n.dataset.name, name: name.trim() })) load();
  }
  if (f && confirm("Hide this sensor? It stays hidden when it is heard again.") && await post("api/hide", { id: f.dataset.forget })) load();
};
load();
setInterval(load, 5000);
</script>
</html>
)PAGE";
