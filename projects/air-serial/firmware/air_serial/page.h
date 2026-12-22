// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Air Serial</title>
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
<h1>Air Serial</h1>
<div class="card"><p class="muted" id="what">Asking the board…</p>
<pre id="log" style="margin:10px 0 0;height:46vh;overflow:auto;white-space:pre-wrap;overflow-wrap:anywhere;background:#14191b;color:#e9eef0;border-radius:8px;padding:10px;font:13px/1.45 ui-monospace,Consolas,monospace"></pre>
<div class="row"><select id="show" style="width:auto" aria-label="Show as"><option value="text">Show as text</option><option value="hex">Show as numbers</option></select><button class="second small" id="clear">Clear the page</button><a class="muted" href="log.txt" style="align-self:center">Save what was heard</a></div>
<p id="say" class="muted" role="status"></p></div>
<h2>Send</h2>
<div class="card"><label for="text">Text for the other device</label><input id="text" autocomplete="off" autocapitalize="off" spellcheck="false">
<label for="end">After it</label><select id="end"><option value="lf">A new line</option><option value="crlf">Return and new line</option><option value="cr">Return</option><option value="none">Nothing</option><option value="hex">Nothing. The text above is hex, such as 1b 5b 41</option></select>
<div class="row"><button id="send">Send</button></div></div>
<h2>Speed</h2>
<div class="card"><label for="baud">Baud, the same as the other device</label><select id="baud"></select>
<div class="row"><button class="second" id="setspeed">Set the speed</button></div></div>
<h2>Key</h2>
<div class="card"><label for="key">Needed to send, and to set the speed</label><input id="key" inputmode="numeric" maxlength="6" placeholder="6 digits">
<p class="muted" style="margin-top:6px">The board shows its key over USB when you send: status</p></div>
</main>
<script>
const $ = (s) => document.querySelector(s);
const num = (n) => n.toLocaleString("en");
const key = $("#key"), say = (text, ok) => { $("#say").textContent = text; $("#say").className = ok ? "ok" : "bad"; };
key.value = sessionStorage.getItem("key") || "";
$("#baud").innerHTML = [300, 1200, 2400, 4800, 9600, 19200, 38400, 57600, 74880, 115200, 230400, 460800, 921600].map((b) => '<option value="' + b + '">' + num(b) + "</option>").join("");
let raw = "", have = 0, first = true, speedShown = false;           // raw: one sign for each byte heard
const log = $("#log");
// what the page shows for the bytes: text with the odd ones as dots, or two hex digits for each
const shown = () => $("#show").value === "hex"
  ? raw.replace(/[\s\S]/g, (c) => c.charCodeAt(0).toString(16).padStart(2, "0") + (c === "\n" ? "\n" : " "))
  : raw.replace(/\r/g, "").replace(/[^\n\t\x20-\x7e\xa0-\xff]/g, "·");
function paint() {
  const atEnd = log.scrollHeight - log.scrollTop - log.clientHeight < 40;
  log.textContent = shown();
  if (atEnd) log.scrollTop = log.scrollHeight;
}
$("#show").onchange = paint;
$("#clear").onclick = () => { raw = ""; paint(); };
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
  try { s = await (await fetch("api/state?from=" + have, { cache: "no-store" })).json(); }
  catch (e) { $("#what").textContent = "No answer from the board. Is this phone on the same Wi-Fi?"; $("#what").className = "bad"; return; }
  $("#what").className = "muted";
  $("#what").textContent = num(s.speed) + " baud. " + num(s.total) + " bytes heard, " + num(s.sent) + " sent." + (s.tcp === 2 ? " A program is connected to port " + s.port + "." : s.tcp === 1 ? " Port " + s.port + " is open for programs." : "");
  if (!speedShown) { $("#baud").value = s.speed; speedShown = true; }
  if (s.total < have) { raw += "\n[the board started again]\n"; have = 0; return; }
  const end = s.start + s.text.length;
  if (end > have) {
    if (s.start > have && !first) raw += "\n[" + num(s.start - have) + " bytes came too fast and are not shown]\n";
    raw += s.text.slice(Math.max(have - s.start, 0));
    have = end;
    if (raw.length > 60000) raw = raw.slice(-50000);
    paint();
  }
  first = false;
}
$("#send").onclick = async () => {
  const end = $("#end").value, text = $("#text").value;
  if (await post("api/send", end === "hex" ? { hex: text } : { text, end })) { $("#text").value = ""; $("#text").focus(); load(); }
};
$("#text").onkeydown = (e) => { if (e.key === "Enter") $("#send").click(); };
$("#setspeed").onclick = () => post("api/speed", { baud: $("#baud").value });
load();
setInterval(load, 700);
</script>
</html>
)PAGE";
