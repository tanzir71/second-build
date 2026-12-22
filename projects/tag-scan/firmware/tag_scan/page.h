// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Tag Scan</title>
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
<h1>Tag Scan</h1>
<div class="card"><p class="big" id="big">Asking the board…</p><p class="muted" id="sub" style="margin-top:6px"></p></div>
<h2>Near you now</h2>
<div class="card"><ul id="near"><li class="muted">…</li></ul></div>
<h2>Heard earlier</h2>
<div class="card"><ul id="gone"><li class="muted">…</li></ul></div>
<div class="row"><button class="second" id="clear">Empty the list and start again</button></div>
<p id="say" class="muted" role="status"></p>
<h2>If one is flagged</h2>
<div class="card muted">
<p>It may be yours, or belong to someone you live or travel with. Rule those out first.</p>
<p style="margin-top:8px">To find it, walk around with the board: "Very close" means within a step or two. Look in bags, coat pockets and under car seats.</p>
<p style="margin-top:8px">A phone can make most trackers ring. On Android: Settings, Safety and emergency, Unknown tracker alerts. An iPhone warns by itself.</p>
<p style="margin-top:8px">If you think someone is following you with it, go somewhere safe that is not your home and call the police.</p>
</div>
</main>
<script>
const $ = (s) => document.querySelector(s);
const KIND = ["", "AirTag", "On Apple's Find My network", "Tile", "Samsung SmartTag", "On Google's Find My Device network", "Chipolo", "Pebblebee"];
const span = (s) => s < 90 ? s + " s" : s < 5400 ? Math.round(s / 60) + " min" : Math.floor(s / 3600) + " h " + Math.round(s % 3600 / 60) + " min";
const where = (r) => r >= -60 ? "Very close" : r >= -75 ? "In this room" : "Further away";
function row(t, flagAfter, near) {
  const flagged = near && t.min >= flagAfter;
  return "<li><span><b>" + KIND[t.kind] + '</b> <span class="pill' + (flagged ? " bad" : "") + '">heard in ' + t.min + " min</span><br>" +
    '<span class="muted">' + (near ? where(t.rssi) + " · " : "") + "last heard " + span(t.last) + " ago · address ends in " + t.id + "</span></span></li>";
}
async function load() {
  let s;
  try { s = await (await fetch("api/state", { cache: "no-store" })).json(); }
  catch (e) { $("#big").textContent = "No answer from the board"; $("#big").className = "big bad"; $("#sub").textContent = "Is this phone on the Wi-Fi of the board?"; return; }
  const near = s.tags.filter((t) => t.last < 120).sort((a, b) => b.min - a.min), gone = s.tags.filter((t) => t.last >= 120).sort((a, b) => a.last - b.last);
  const flagged = near.filter((t) => t.min >= s.flagAfter);
  $("#big").textContent = flagged.length ? (flagged.length === 1 ? "1 tracker has" : flagged.length + " trackers have") + " stayed near you" : near.length ? (near.length === 1 ? "1 tracker" : near.length + " trackers") + " near, none for long" : "No tracker near you";
  $("#big").className = "big " + (flagged.length ? "bad" : "ok");
  $("#sub").textContent = "Listening for " + span(s.up) + ". " + s.messages.toLocaleString("en") + " Bluetooth messages heard." + (s.up > 60 && !s.messages ? " None at all: that is unusual. Start the board again." : "");
  $("#near").innerHTML = near.length ? near.map((t) => row(t, s.flagAfter, true)).join("") : '<li class="muted">None.</li>';
  $("#gone").innerHTML = gone.length ? gone.map((t) => row(t, s.flagAfter, false)).join("") : '<li class="muted">None.</li>';
}
$("#clear").onclick = async () => {
  if (!confirm("Empty the list? Do this when you set off, to see what comes along.")) return;
  try { const r = await fetch("api/clear", { method: "POST" }); $("#say").textContent = await r.text(); $("#say").className = r.ok ? "ok" : "bad"; }
  catch (e) { $("#say").textContent = "No answer from the board."; $("#say").className = "bad"; }
  load();
};
load();
setInterval(load, 5000);
</script>
</html>
)PAGE";
