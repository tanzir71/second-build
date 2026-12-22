// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Site Watch</title>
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
<h1>Site Watch</h1>
<div class="card"><p class="big" id="now">Asking the board…</p><p class="muted" id="sub"></p></div>
<h2>Addresses</h2>
<div class="card"><ul id="sites"><li class="muted">None yet. Add one below.</li></ul></div>
<h2>Add an address</h2>
<form class="card" id="add">
<label for="name">Name</label><input id="name" maxlength="24" required placeholder="My shop">
<label for="url">Address</label><input id="url" maxlength="120" required inputmode="url" placeholder="https://example.org">
<label for="key">Key</label><input id="key" inputmode="numeric" maxlength="6" required placeholder="6 digits">
<p class="muted" style="margin-top:6px">The board shows its key over USB when you send: status</p>
<div class="row"><button>Add</button></div><p id="say" class="muted" role="status"></p>
</form>
<h2>Outages</h2>
<div class="card"><ul id="list"><li class="muted">Nothing yet.</li></ul></div>
</main>
<script>
const $ = (s) => document.querySelector(s);
const esc = (s) => s.replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]));
const dur = (s) => s < 3600 ? Math.max(1, Math.round(s / 60)) + " min" : Math.floor(s / 3600) + " h " + String(Math.round(s % 3600 / 60)).padStart(2, "0") + " min";
const when = (t) => new Date(t * 1000).toLocaleString(undefined, { weekday: "short", day: "numeric", month: "short", hour: "2-digit", minute: "2-digit" });
const answer = (c) => c === 0 ? "not tried yet" : c < 0 ? "no answer" : "answer " + c;
const key = $("#key");
key.value = sessionStorage.getItem("key") || "";
async function post(path, data) {
  sessionStorage.setItem("key", key.value);
  const r = await fetch(path, { method: "POST", body: new URLSearchParams({ ...data, key: key.value }) });
  $("#say").textContent = await r.text();
  $("#say").className = r.ok ? "ok" : "bad";
  if (r.ok) load();
  return r.ok;
}
async function load() {
  let s;
  try { s = await (await fetch("api/state", { cache: "no-store" })).json(); }
  catch (e) { $("#now").textContent = "No answer from the board"; $("#now").className = "big bad"; $("#sub").textContent = "Is this phone on the same Wi-Fi as the board?"; return; }
  const down = s.sites.filter((x) => x.down).length;
  $("#now").textContent = !s.sites.length ? "Nothing to watch yet" : s.offline ? "The board has no internet" : down ? down + " of " + s.sites.length + (down === 1 ? " is down" : " are down") : s.sites.length === 1 ? "It answers" : "All " + s.sites.length + " answer";
  $("#now").className = "big " + (s.offline || down ? "bad" : "ok");
  $("#sub").textContent = s.offline ? "Nothing is counted as down while the board itself is cut off." : "Tried every " + s.every + " seconds. Two misses in a row count as down.";
  $("#sites").innerHTML = s.sites.length ? s.sites.map((x, i) => "<li><span><b>" + esc(x.name) + "</b> " + (x.down ? '<span class="pill bad">down ' + dur(x.down) + "</span>" : x.code ? '<span class="pill">up</span>' : "") +
    '<br><span class="muted">' + esc(x.url) + "<br>" + answer(x.code) + (x.code ? ", " + x.ms + " ms" : "") + '</span></span><button class="second small" data-i="' + i + '">Remove</button></li>').join("") : '<li class="muted">None yet. Add one below.</li>';
  const list = s.list.slice().reverse();
  $("#list").innerHTML = list.length ? list.map(([a, b, w]) => "<li><span>" + esc((s.sites[w] || { name: "?" }).name) + '<br><span class="muted">' + when(a) + "</span></span><b>" + dur(b - a) + "</b></li>").join("") : '<li class="muted">Nothing yet.</li>';
}
$("#sites").onclick = (e) => {
  const b = e.target.closest("[data-i]");
  if (!b) return;
  if (!key.value) { $("#say").textContent = "Type the key first."; $("#say").className = "bad"; key.focus(); return; }
  if (confirm("Remove this address and its outages?")) post("api/remove", { i: b.dataset.i });
};
$("#add").onsubmit = async (e) => {
  e.preventDefault();
  if (await post("api/add", { name: $("#name").value.trim(), url: $("#url").value.trim() })) { $("#name").value = ""; $("#url").value = ""; }
};
load();
setInterval(load, 20000);
</script>
</html>
)PAGE";
