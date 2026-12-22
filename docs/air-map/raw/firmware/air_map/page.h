// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Air Map</title>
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
<h1>Air Map</h1>
<div class="card"><p class="big" id="now">Asking the board…</p><p class="muted" id="sub"></p>
<div class="row"><button id="look">Look again</button></div></div>
<h2>How crowded each channel is</h2>
<div class="card"><div class="bars" id="bars"></div><p class="muted" style="margin-top:12px">A tall bar is a crowded channel. A network also fills the channels next to its own, so the bars count those too. Routers should use 1, 6 or 11.</p></div>
<h2>Which one is yours?</h2>
<div class="card"><label for="mine" style="margin-top:0">Your own Wi-Fi</label><select id="mine"><option value="">I will not say</option></select>
<p class="muted" style="margin-top:6px">Then the board leaves your own network out of the count, and can tell you whether a move is worth it.</p></div>
<h2>Networks here</h2>
<div class="card"><ul id="nets"><li class="muted">Nothing yet.</li></ul></div>
<p class="muted" id="foot" style="margin-top:16px">The board hears 2.4 GHz only. It cannot see the 5 GHz band.</p>
</main>
<script>
const $ = (s) => document.querySelector(s);
const esc = (s) => s.replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]));
const strength = (r) => r >= -55 ? "strong" : r >= -72 ? "medium" : "weak";
let named = false;
async function load() {
  let s;
  try { s = await (await fetch("api/state", { cache: "no-store" })).json(); }
  catch (e) { $("#now").textContent = "No answer from the board"; $("#now").className = "big bad"; $("#sub").textContent = "Join the Wi-Fi \"AirMap\" again."; return; }
  $("#look").disabled = s.looking;
  if (s.ago < 0) { $("#now").textContent = "Looking…"; $("#sub").textContent = "The first look takes about four seconds."; return; }
  $("#now").className = "big " + (s.move ? "bad" : "ok");
  $("#now").textContent = !s.now ? "Use channel " + s.best : s.move ? "Move from channel " + s.now + " to " + s.best : s.now === s.best ? "Stay on channel " + s.now : "Channel " + s.now + " is fine";
  $("#sub").textContent = (!s.now ? "It is the quietest of 1, 6 and 11 here. " : s.move ? "Channel " + s.best + " is clearly quieter. Change it in your router's settings. " : "No other channel is clearly quieter. ") +
    s.nets.length + (s.nets.length === 1 ? " network" : " networks") + " heard, " + (s.looking ? "looking again now." : s.ago < 60 ? "just now." : Math.round(s.ago / 60) + " min ago.");
  const top = Math.max(100, ...s.score);
  $("#bars").innerHTML = s.score.map((v, i) => "<div>" + (s.count[i] || "") + '<i class="' + (v ? "" : "none") + '" style="height:' + Math.round(v / top * 85) + "%;" + (i + 1 === s.best ? "background:var(--ok)" : i + 1 === s.now ? "" : "background:var(--ls)") + '"></i>' + (i + 1 === s.best || i + 1 === s.now ? "<b>" + (i + 1) + "</b>" : i + 1) + "</div>").join("");
  const nets = s.nets.slice().sort((a, b) => b[2] - a[2]);
  $("#nets").innerHTML = nets.length ? nets.map(([n, c, r]) => "<li><span>" + (n ? esc(n) : '<span class="muted">(no name)</span>') + (n && n === s.mine ? ' <span class="pill">yours</span>' : "") + '<br><span class="muted">' + strength(r) + ", " + r + " dBm</span></span><b>channel " + c + "</b></li>").join("") : '<li class="muted">No network heard.</li>';
  if (!named || document.activeElement !== $("#mine")) {
    const seen = [...new Set(nets.map((n) => n[0]).filter(Boolean))];
    if (s.mine && !seen.includes(s.mine)) seen.unshift(s.mine);
    $("#mine").innerHTML = '<option value="">I will not say</option>' + seen.map((n) => '<option value="' + esc(n) + '"' + (n === s.mine ? " selected" : "") + ">" + esc(n) + "</option>").join("");
    named = true;
  }
}
$("#look").onclick = async () => { $("#look").disabled = true; await fetch("api/look", { method: "POST" }); setTimeout(load, 4500); };
$("#mine").onchange = async () => { await fetch("api/mine", { method: "POST", body: new URLSearchParams({ name: $("#mine").value }) }); load(); };
load();
setInterval(load, 5000);
</script>
</html>
)PAGE";
