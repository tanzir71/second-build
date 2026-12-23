// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Far Chat</title>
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
<h1>Far Chat</h1>
<style>.m{max-width:86%;width:fit-content;padding:10px 13px;border-radius:14px;margin:8px 0;background:#fff;border:1px solid #dce2e3;overflow-wrap:anywhere}
.m.mine{margin-left:auto;background:#14191b;color:#fff;border-color:#14191b}.m b{display:block;font-size:14px;margin-bottom:2px}
.m small{display:block;opacity:.72;font-size:13px;margin-top:4px}#list{min-height:40px}</style>
<div class="card"><p class="muted" id="what">Asking the board…</p>
<p class="bad" id="warn" hidden style="margin-top:8px">This board still uses the public group word. Anyone with this program can read along. Give your boards their own word over USB.</p></div>
<div id="list"></div>
<div class="card"><label for="name">Your name</label><input id="name" maxlength="15" autocomplete="off">
<label for="text">Message</label><textarea id="text" rows="2"></textarea>
<p class="muted" id="left" style="margin-top:4px"></p>
<div class="row"><button id="send">Send</button></div>
<p id="say" class="muted" role="status"></p></div>
</main>
<script>
const $ = (s) => document.querySelector(s);
const say = (text, ok) => { $("#say").textContent = text; $("#say").className = ok ? "ok" : "bad"; };
const bytes = (t) => new TextEncoder().encode(t).length;
const boards = (n) => n + (n === 1 ? " board" : " boards");
const ago = (s) => s < 60 ? "just now" : s < 3600 ? Math.floor(s / 60) + " min ago" : s < 86400 ? Math.floor(s / 3600) + " h ago" : Math.floor(s / 86400) + " d ago";
$("#name").value = localStorage.getItem("name") || "";
function count() {
  const n = bytes($("#text").value.trim());
  $("#left").textContent = n ? n + " of 200 bytes" : "";
  $("#left").className = n > 200 ? "bad" : "muted";
  $("#send").disabled = n > 200;
}
$("#text").oninput = count;
let drawn = "";
function draw(list) {
  const key = JSON.stringify(list);
  if (key === drawn) return;
  const atEnd = !drawn || innerHeight + scrollY > document.body.scrollHeight - 160;
  drawn = key;
  const box = $("#list");
  box.textContent = "";
  if (!list.length) { const p = document.createElement("p"); p.className = "muted"; p.textContent = "No messages yet."; box.append(p); }
  for (const m of list) {
    const d = document.createElement("div"), who = document.createElement("b"), note = document.createElement("small");
    d.className = m.mine ? "m mine" : "m";
    who.textContent = m.mine ? "You" : m.from;
    note.textContent = ago(m.ago) + " · " + (m.mine ? (m.passed ? "passed on by " + boards(m.passed) : "no board has passed it on yet") : (m.through ? "came through " + boards(m.through) : "heard directly"));
    d.append(who, document.createTextNode(m.text), note);
    box.append(d);
  }
  if (atEnd) scrollTo(0, document.body.scrollHeight);
}
async function load() {
  let s;
  try { s = await (await fetch("api/state", { cache: "no-store" })).json(); }
  catch (e) { $("#what").textContent = "No answer from the board. Is this phone still on the board's Wi-Fi?"; $("#what").className = "bad"; return; }
  $("#what").className = s.radio ? "muted" : "bad";
  $("#what").textContent = !s.radio ? "The radio of this board is not working. Send status over USB."
    : (s.reach ? boards(s.reach).replace(/^(\d+) /, "$1 other ") + " in reach." : "No other board in reach right now.") + " This one is " + s.ap + ".";
  $("#warn").hidden = !!s.own;
  draw(s.messages);
}
$("#send").onclick = async () => {
  const name = $("#name").value.trim(), text = $("#text").value.trim();
  if (!name) { say("Type your name first.", false); $("#name").focus(); return; }
  if (!text) { say("Write something first.", false); $("#text").focus(); return; }
  localStorage.setItem("name", name);
  try {
    const r = await fetch("api/send", { method: "POST", body: new URLSearchParams({ name, text }) });
    say(await r.text(), r.ok);
    if (r.ok) { $("#text").value = ""; count(); load(); }
  } catch (e) { say("No answer from the board.", false); }
};
load();
setInterval(load, 2500);
</script>
</html>
)PAGE";
