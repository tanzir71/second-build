// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Clip Box</title>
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
<h1>Clip Box</h1>
<form class="card" id="put">
<label for="text" style="margin-top:0">A link, a note, a number</label>
<textarea id="text" rows="4" maxlength="2000" required placeholder="Type or paste here"></textarea>
<div class="row"><button>Put it in the box</button></div>
<p id="say" class="muted" role="status"></p>
</form>
<h2>In the box</h2>
<div class="card"><ul id="clips"><li class="muted">Asking the board…</li></ul></div>
<div class="row"><button class="second" id="clear">Empty the box</button></div>
<p class="muted" style="margin-top:18px" id="note">Everyone on this Wi-Fi can read and change the box. Do not put passwords in it.</p>
</main>
<script>
const $ = (s) => document.querySelector(s);
const say = (text, ok) => { $("#say").textContent = text; $("#say").className = ok ? "ok" : "bad"; };
const span = (s) => s < 60 ? "just now" : s < 5400 ? Math.round(s / 60) + " min ago" : Math.round(s / 3600) + " h ago";
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };
let shown = "";
// On a page without https the browser's copy function is switched off. This older way works everywhere.
function copy(text) {
  if (navigator.clipboard && window.isSecureContext) return navigator.clipboard.writeText(text).then(() => true, () => false);
  const t = el("textarea");
  t.value = text; t.style.position = "fixed"; t.style.opacity = "0";
  document.body.append(t); t.select();
  let ok = false;
  try { ok = document.execCommand("copy"); } catch (e) {}
  t.remove();
  return Promise.resolve(ok);
}
async function post(path, data) {
  try { const r = await fetch(path, { method: "POST", body: new URLSearchParams(data) }); say(await r.text(), r.ok); return r.ok; }
  catch (e) { say("No answer from the board.", false); return false; }
}
async function load() {
  let s;
  try { s = await (await fetch("api/state", { cache: "no-store" })).json(); }
  catch (e) { $("#clips").replaceChildren(el("li", "bad", "No answer from the board. Is this device on the same Wi-Fi?")); shown = ""; return; }
  const now = JSON.stringify(s.clips.map((c) => c.text));
  if (now === shown) { s.clips.forEach((c, i) => { const a = $("#clips").children[i]; if (a) a.querySelector(".muted").textContent = span(c.ago); }); return; }
  shown = now;
  // The texts are put on the page as text, never as HTML, so a text cannot do anything to the page.
  $("#clips").replaceChildren(...(s.clips.length ? s.clips.map((c, i) => {
    const li = el("li"), left = el("span"), right = el("span", "row");
    li.style.display = "block";
    right.style.cssText = "margin:8px 0 0;align-items:center";
    const body = el("span", null, c.text);
    body.style.cssText = "white-space:pre-wrap;display:block";
    left.append(body, el("span", "muted", span(c.ago)));
    const cp = el("button", "small", "Copy"), rm = el("button", "second small", "Remove");
    cp.onclick = async () => { cp.textContent = await copy(c.text) ? "Copied" : "Select it by hand"; setTimeout(() => (cp.textContent = "Copy"), 1500); };
    rm.onclick = async () => { if (await post("api/remove", { i })) load(); };
    right.append(cp);
    if (/^https?:\/\/\S+$/.test(c.text)) { const a = el("a", null, "Open"); a.href = c.text; a.rel = "noopener noreferrer"; a.target = "_blank"; right.append(a); }
    right.append(rm);
    li.append(left, right);
    return li;
  }) : [el("li", "muted", "Nothing yet.")]));
  $("#note").textContent = "Everyone on this Wi-Fi can read and change the box. Do not put passwords in it. " + (s.forget ? "A text is thrown away after " + s.forget + " hours, and all of them when the board loses power." : "The texts are gone when the board loses power.");
}
$("#put").onsubmit = async (e) => {
  e.preventDefault();
  if (await post("api/put", { text: $("#text").value })) { $("#text").value = ""; load(); }
};
$("#clear").onclick = async () => { if (confirm("Throw away every text in the box?") && await post("api/clear", {})) load(); };
load();
setInterval(load, 4000);
</script>
</html>
)PAGE";
