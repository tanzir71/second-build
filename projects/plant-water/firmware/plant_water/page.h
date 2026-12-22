// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Plant Water</title>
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
<h1>Plant Water</h1>
<div class="card"><p class="muted" id="what">Asking the board…</p><p class="big" id="soil">&nbsp;</p><p class="muted" id="rule"></p>
<div class="row"><button id="now">Water now</button><button class="second" id="go" hidden>I looked. Go on</button></div><p id="say" class="muted" role="status"></p></div>
<h2>The last 24 hours</h2>
<div class="card"><div class="bars" id="bars"></div><p class="muted" style="margin-top:8px">One bar an hour, the newest on the right. A full bar is as wet as water.</p></div>
<h2>Waterings</h2>
<div class="card"><ul id="log"><li class="muted">None yet.</li></ul></div>
<h2>Settings</h2>
<form class="card" id="form">
<label for="below">Water when the soil is below, in percent</label><input id="below" type="number" min="5" max="90" required>
<label for="seconds">Seconds the pump runs</label><input id="seconds" type="number" min="1" max="30" required>
<label for="gap">Shortest time between two waterings, in minutes</label><input id="gap" type="number" min="10" max="1440" required>
<label for="max">Most waterings in 24 hours</label><input id="max" type="number" min="1" max="12" required>
<label for="key">Key</label><input id="key" inputmode="numeric" maxlength="6" required placeholder="6 digits">
<p class="muted" style="margin-top:6px">The board shows its key over USB when you send: status</p>
<div class="row"><button>Save</button></div>
</form>
</main>
<script>
const $ = (s) => document.querySelector(s);
const key = $("#key"), say = (text, ok) => { $("#say").textContent = text; $("#say").className = ok ? "ok" : "bad"; };
key.value = sessionStorage.getItem("key") || "";
let filled = false;
const ago = (s) => s < 120 ? "just now" : s < 7200 ? Math.floor(s / 60) + " min ago" : s < 172800 ? Math.floor(s / 3600) + " hours ago" : Math.floor(s / 86400) + " days ago";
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
  const stopped = s.fault === 2 || s.fault === 3, blind = s.moisture < 0;
  const mins = Math.ceil(s.wait / 60);
  $("#what").textContent = s.fault === 3 ? "Stopped. The board started again twice while the pump ran. Use a stronger charger and a short cable, or give the pump its own batteries."
    : stopped ? "Stopped. Three waterings did not make the soil wetter. Is the tank empty, or the tube out of the pot?"
    : !s.calibrated ? "The sensor is not set up yet. The guide shows how: dry, then wet."
    : blind ? (s.up < 12 ? "Reading the sensor…" : "No reading from the sensor. Check its three wires.")
    : s.state === 1 ? "The pump runs." : s.state === 2 ? "Watered. The water is spreading." : s.moisture < s.below ? (s.today >= s.max ? "Dry. It has reached the most waterings for 24 hours." : s.wait > 0 ? "Dry. It waits " + mins + " more " + (mins === 1 ? "minute" : "minutes") + " before it waters." : "Dry. It waters now.") : "Fine.";
  $("#what").className = stopped || (blind && s.up >= 12) ? "bad" : "muted";
  $("#soil").textContent = blind ? "Soil: –" : "Soil: " + s.moisture + " %";
  $("#rule").textContent = "It waters below " + s.below + " %, for " + s.seconds + " seconds. " + s.today + " of at most " + s.max + " in the last 24 hours.";
  $("#go").hidden = !stopped;
  $("#bars").innerHTML = s.hours.map((h) => "<div><i" + (h < 0 ? ' class="none" style="height:2px"' : ' style="height:' + Math.max(2, h) + '%;background:' + (h < s.below ? "var(--bad)" : "var(--ok)") + '"') + "></i></div>").join("");
  $("#log").innerHTML = s.log.length ? s.log.map((w) => "<li><span>" + ago(w.ago) + (w.hand ? ", by hand" : "") + "</span><b>" + (w.before < 0 ? "–" : "at " + w.before + " %") + "</b></li>").join("") : '<li class="muted">None yet.</li>';
  if (!filled) { for (const k of ["below", "seconds", "gap", "max"]) $("#" + k).value = s[k]; filled = true; }
}
$("#now").onclick = async () => { if (await post("api/water", {})) load(); };
$("#go").onclick = async () => { if (await post("api/go", {})) load(); };
$("#form").onsubmit = async (e) => {
  e.preventDefault();
  if (await post("api/set", { below: $("#below").value, seconds: $("#seconds").value, gap: $("#gap").value, max: $("#max").value })) { filled = false; load(); }
};
load();
setInterval(load, 4000);
</script>
</html>
)PAGE";
