// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Wake Key</title>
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
<h1>Wake Key</h1>
<div class="card"><ul id="pcs"><li class="muted">Asking the board…</li></ul><p id="say" class="muted" role="status"></p></div>
<h2>Add a computer</h2>
<form class="card" id="add">
<label for="name">Name</label><input id="name" maxlength="24" required placeholder="Desk PC">
<label for="mac">Hardware address of its network socket</label><input id="mac" maxlength="24" required autocapitalize="characters" placeholder="3C:52:82:4A:10:9F">
<p class="muted" style="margin-top:6px">Windows: run "getmac /v" and take the address of the Ethernet line. The guide shows other systems.</p>
<label for="key">Key</label><input id="key" inputmode="numeric" maxlength="6" required placeholder="6 digits">
<p class="muted" style="margin-top:6px">The board shows its key over USB when you send: status</p>
<div class="row"><button>Add</button></div>
</form>
</main>
<script>
const $ = (s) => document.querySelector(s);
const esc = (s) => s.replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]));
const key = $("#key"), say = (text, ok) => { $("#say").textContent = text; $("#say").className = ok ? "ok" : "bad"; };
key.value = sessionStorage.getItem("key") || "";
async function post(path, data) {
  try {
    const r = await fetch(path, { method: "POST", body: new URLSearchParams(data) });
    say(await r.text(), r.ok);
    return r.ok;
  } catch (e) { say("No answer from the board.", false); return false; }
}
async function load() {
  let s;
  try { s = await (await fetch("api/state", { cache: "no-store" })).json(); }
  catch (e) { $("#pcs").innerHTML = '<li class="bad">No answer from the board. Is this phone on the same Wi-Fi?</li>'; return; }
  $("#pcs").innerHTML = s.pcs.length ? s.pcs.map((p, i) => "<li><span><b>" + esc(p.name) + '</b><br><span class="muted">' + p.mac + '</span></span><span class="row" style="margin:0;flex-wrap:nowrap"><button data-wake="' + i + '">Wake</button><button class="second small" data-remove="' + i + '">Remove</button></span></li>').join("") : '<li class="muted">No computer yet. Add one below.</li>';
}
$("#pcs").onclick = async (e) => {
  const w = e.target.closest("[data-wake]"), r = e.target.closest("[data-remove]");
  if (w) { w.disabled = true; await post("api/wake", { i: w.dataset.wake }); w.disabled = false; }
  if (r) {
    if (!key.value) { say("Type the key first.", false); key.focus(); return; }
    sessionStorage.setItem("key", key.value);
    if (confirm("Remove this computer from the list?") && await post("api/remove", { i: r.dataset.remove, key: key.value })) load();
  }
};
$("#add").onsubmit = async (e) => {
  e.preventDefault();
  sessionStorage.setItem("key", key.value);
  if (await post("api/add", { name: $("#name").value.trim(), mac: $("#mac").value.trim(), key: key.value })) { $("#name").value = ""; $("#mac").value = ""; load(); }
};
load();
</script>
</html>
)PAGE";
