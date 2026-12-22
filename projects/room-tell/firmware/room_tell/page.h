// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Room Tell</title>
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
<h1>Room Tell</h1>
<div class="card"><p class="muted" id="what">Asking the board…</p><p class="muted" id="others"></p><p id="say" class="muted" role="status"></p></div>
<div id="list"></div>
<h2>Near this board now</h2>
<div class="card"><p class="muted">To follow a new thing, hold it against this board. Only things that are very close are shown.</p><ul id="near"></ul></div>
<h2>This board</h2>
<div class="card"><label for="room">The room this board is in</label><input id="room" maxlength="15" placeholder="Kitchen">
<div class="row"><button id="saveroom" class="second">Save the name</button></div></div>
<h2>Key</h2>
<div class="card"><label for="key">Needed to change anything</label><input id="key" inputmode="numeric" maxlength="6" placeholder="6 digits">
<p class="muted" style="margin-top:6px">The board shows its key over USB when you send: status</p></div>
</main>
<script>
const $ = (s) => document.querySelector(s);
const esc = (s) => String(s).replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]));
const key = $("#key"), say = (text, ok) => { $("#say").textContent = text; $("#say").className = ok ? "ok" : "bad"; };
key.value = sessionStorage.getItem("key") || "";
const dur = (s) => s < 90 ? s + " s" : s < 5400 ? Math.round(s / 60) + " min" : s < 172800 ? Math.round(s / 3600) + " hours" : Math.round(s / 86400) + " days";
let roomTyped = false;
$("#room").oninput = () => { roomTyped = true; };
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
  $("#what").className = s.same || !s.named ? "bad" : "muted";
  $("#what").textContent = s.same ? "Another board has the same room name as this one: " + s.room + ". Give each board its own name, below."
    : !s.named ? "This board has no room name yet. Give it one below." : "This board is in: " + s.room + ".";
  $("#others").innerHTML = s.rooms.length ? "Other boards: " + s.rooms.map((r) => '<a href="http://' + esc(r.ip) + '/">' + esc(r.name) + "</a>").join(", ") + "."
    : "No other board heard yet. With one board it tells you: here, or not here.";
  if (!roomTyped && s.named) $("#room").value = s.room;
  $("#list").innerHTML = s.things.map((x) => {
    const rows = x.heard.slice().sort((a, b) => b.rssi - a.rssi).map((h) => "<li><span>" + esc(h.room) + "</span><b>signal " + h.rssi + "</b></li>");
    if (x.state === 1) rows.push("<li><span>There for</span><b>" + dur(x.since) + "</b></li>");
    if (x.state === 2) rows.push("<li><span>Last heard</span><b>" + dur(x.ago) + " ago</b></li>");
    return '<div class="card"><p class="muted">' + esc(x.name) + '</p><p class="big' + (x.state === 1 ? "" : " muted") + '">' +
      (x.state === 1 ? esc(x.room) : x.state === 2 ? "No board hears it" : "Not heard yet") + "</p>" +
      (x.state === 0 ? '<p class="muted">Its battery may be flat, or it is out of reach of every board.</p>' : "") +
      "<ul>" + rows.join("") + "</ul>" +
      '<div class="row"><button class="second small" data-name="' + x.id + '" data-now="' + esc(x.name) + '">Rename</button><button class="second small" data-forget="' + x.id + '">Forget it</button></div></div>';
  }).join("") || '<div class="card"><p class="muted">No thing is followed yet. Hold a key tag against this board and look below.</p></div>';
  $("#near").innerHTML = s.near.slice().sort((a, b) => b.rssi - a.rssi).map((n) => "<li><span>" + esc(n.name || "No name") + '<br><span class="muted">' + n.id + ", signal " + n.rssi + "</span></span>" +
    (n.fixed ? '<button class="small" data-add="' + n.id + '" data-now="' + esc(n.name) + '">Follow it</button>' : '<span class="muted">changes its address,<br>cannot be followed</span>') + "</li>").join("")
    || '<li><span class="muted">Nothing new is close.</span></li>';
}
document.body.onclick = async (e) => {
  const n = e.target.closest("[data-name]"), f = e.target.closest("[data-forget]"), a = e.target.closest("[data-add]");
  if (n || a) {
    const name = prompt("A name for this thing, up to 15 letters", (n || a).dataset.now.slice(0, 15));
    if (name && await post("api/add", { id: (n || a).dataset.name || (n || a).dataset.add, name: name.trim() })) load();
  }
  if (f && confirm("Forget this thing on every board?") && await post("api/forget", { id: f.dataset.forget })) load();
};
$("#saveroom").onclick = async () => { if (await post("api/room", { name: $("#room").value.trim() })) roomTyped = false; };
load();
setInterval(load, 3000);
</script>
</html>
)PAGE";
