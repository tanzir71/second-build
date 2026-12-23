// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Meter Eye</title>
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
<h1>Meter Eye</h1>
<style>.thin{display:flex;align-items:flex-end;gap:2px;height:90px}.thin i{flex:1;background:var(--ok);border-radius:2px 2px 0 0;min-height:2px}.thin i.none{background:var(--l)}
.ends{display:flex;justify-content:space-between;font-size:12px;color:var(--m);margin-top:4px}</style>
<div class="card"><p class="muted" id="what">Asking the board…</p><p class="big" id="now">&nbsp;</p><p class="muted" id="today"></p><p id="say" class="muted" role="status"></p></div>
<div class="card" id="money" hidden><p class="muted">Left on the meter</p><p class="big" id="left">&nbsp;</p><p class="muted" id="lasts"></p></div>

<h2>The last 24 hours</h2>
<div class="card"><div class="thin" id="hours" role="img" aria-label="Units used in each of the last 24 hours"></div><div class="ends"><span id="h0"></span><span>now</span></div><p class="muted" id="hoursNote" style="margin-top:8px"></p></div>

<h2>The last 31 days</h2>
<div class="card"><div class="thin" id="days" role="img" aria-label="Units used on each of the last 31 days"></div><div class="ends"><span>31 days ago</span><span>today</span></div><p class="muted" id="daysNote" style="margin-top:8px"></p></div>

<h2>Months</h2>
<div class="card"><ul id="months"></ul></div>

<h2>Prepaid balance</h2>
<form class="card" id="balance"><label for="taka" style="margin-top:0">What the meter shows now, in Taka</label><input id="taka" inputmode="decimal" placeholder="412.50">
<div class="row"><button class="second">Count down from here</button><button class="second" type="button" id="forget">Forget it</button></div>
<p class="muted" style="margin-top:10px">Type it again after every recharge. The board cannot see your recharges.</p></form>

<h2>The meter</h2>
<form class="card" id="meter"><label for="imp" style="margin-top:0">Blinks for one unit</label><input id="imp" inputmode="numeric" required>
<p class="muted" style="margin-top:4px">Printed next to the blinking light, as "imp/kWh".</p>
<label for="price">Price of one unit, in Taka</label><input id="price" inputmode="decimal" placeholder="8.50">
<label for="warn">Warn when less than this is left, in Taka</label><input id="warn" inputmode="decimal" placeholder="100">
<div class="row"><button class="second">Save</button></div></form>

<h2>The sensor</h2>
<div class="card"><p id="sensor">&nbsp;</p><p class="bad" id="stuck"></p></div>

<h2>Start again</h2>
<div class="card"><p class="muted">Sets every count back to zero. The settings stay.</p><div class="row"><button class="second" id="clear">Start the count again</button></div></div>

<h2>Key</h2>
<div class="card"><label for="key" style="margin-top:0">Key for changes</label><input id="key" inputmode="numeric" maxlength="6" placeholder="6 digits">
<p class="muted" style="margin-top:6px">The board shows its key over USB when you send: status</p></div>
</main>
<script>
const $ = (s) => document.querySelector(s);
const key = $("#key"), say = (text, ok) => { $("#say").textContent = text; $("#say").className = ok ? "ok" : "bad"; window.scrollTo({ top: 0, behavior: "smooth" }); };
key.value = sessionStorage.getItem("key") || "";
const MONTHS = ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"];
const num = (n) => Math.round(n).toLocaleString("en");
const units = (n) => (n < 10 ? n.toFixed(2) : n < 1000 ? n.toFixed(1) : num(n)) + (n === 1 ? " unit" : " units");
const taka = (hundredths) => "Tk " + num(hundredths / 100);
const plain = (hundredths) => hundredths ? String(hundredths / 100) : "";
let typed = false;
async function post(path, data) {
  if (!key.value) { say("Type the key first. It is at the bottom of this page.", false); key.focus(); return false; }
  sessionStorage.setItem("key", key.value);
  try {
    const r = await fetch(path, { method: "POST", body: new URLSearchParams({ ...data, key: key.value }) });
    say(await r.text(), r.ok);
    return r.ok;
  } catch (e) { say("No answer from the board.", false); return false; }
}
function bars(id, list) {
  const top = Math.max(1, ...list);
  $(id).innerHTML = list.map((n) => '<i class="' + (n ? "" : "none") + '" style="height:' + Math.round(100 * n / top) + '%"></i>').join("");
}
async function load() {
  let s;
  try { s = await (await fetch("api/state", { cache: "no-store" })).json(); }
  catch (e) { $("#what").textContent = "No answer from the board. Is this phone on the same Wi-Fi?"; $("#what").className = "bad"; return; }
  const u = (blinks) => blinks / s.imp, cost = (blinks) => s.price ? ", about " + taka(u(blinks) * s.price) : "";
  $("#what").textContent = s.now ? "Your home draws" : "Your home draws (the board does not know the time yet, so it cannot sort the count into days)";
  $("#what").className = "muted";
  $("#now").textContent = s.watts < 0 ? "Waiting for two blinks" : num(s.watts) + " W";
  $("#today").textContent = "Today: " + units(u(s.today)) + cost(s.today) + ".";
  $("#money").hidden = !s.has;
  if (s.has) {
    $("#left").textContent = !s.price ? "?" : s.left <= 0 ? "Nothing" : "About " + taka(s.left);
    $("#left").className = s.low ? "big bad" : "big";
    $("#lasts").textContent = !s.price ? "Set the price of a unit below. Then it can count down." :
      s.left <= 0 ? "By this count the money is used up. Look at the meter." :
      s.days10 < 0 ? "After one whole day of counting it can say how long this lasts." :
      "About " + (s.days10 / 10) + " days at the rate of the last week.";
  }
  bars("#hours", s.hours);
  const hourNow = Math.floor(s.local / 3600) % 24, best = s.hours.indexOf(Math.max(...s.hours));
  $("#h0").textContent = s.now ? ((hourNow + 1) % 24) + ":00 yesterday" : "24 hours ago";
  $("#hoursNote").textContent = Math.max(...s.hours) ? "Each bar is one hour. The highest: " + units(u(s.hours[best])) + (s.now ? ", in the hour from " + ((hourNow - 23 + best + 24) % 24) + ":00." : ".") : "Nothing counted yet.";
  bars("#days", s.days);
  const top = Math.max(...s.days), counted = s.days.filter((n) => n).length;
  $("#daysNote").textContent = top ? "Each bar is one day. The highest: " + units(u(top)) + ". " + (s.perDay ? "The last week: " + units(u(s.perDay)) + " a day" + cost(s.perDay) + "." : "") : "Nothing counted yet.";
  const rows = [];
  for (let back = 0; back < 12; back++) {
    const n = s.months[11 - back], m = s.monthAt - back;
    if (!s.monthAt || (!n && back > 0)) continue;
    rows.push("<li><span>" + MONTHS[m % 12] + " " + Math.floor(m / 12) + (back ? "" : ", so far") + "</span><b>" + units(u(n)) + cost(n) + "</b></li>");
  }
  $("#months").innerHTML = rows.join("") || '<li class="muted">The board does not know the time yet.</li>';
  $("#sensor").textContent = (s.ago < 0 ? "No blink seen in the last half hour. " : "Last blink: " + (s.ago < 2 ? "just now" : s.ago < 120 ? s.ago + " seconds ago" : Math.round(s.ago / 60) + " minutes ago") + ". ") +
    num(s.blinks) + " counted since the board started, " + num(s.thrown) + " thrown away.";
  $("#stuck").textContent = s.stuck ? "The sensor sees light all the time. Turn its screw until its own small light is off between the blinks, and cover it with dark tape." : "";
  if (!typed) { $("#imp").value = s.imp; $("#price").value = plain(s.price); $("#warn").value = plain(s.warn); }
}
$("#balance").onsubmit = async (e) => { e.preventDefault(); if (!$("#taka").value.trim()) { $("#taka").focus(); return; } if (await post("api/balance", { taka: $("#taka").value })) { $("#taka").value = ""; load(); } };
$("#forget").onclick = async () => { if (await post("api/balance", { taka: "" })) load(); };
$("#meter").onsubmit = async (e) => { e.preventDefault(); if (await post("api/set", { imp: $("#imp").value, price: $("#price").value, warn: $("#warn").value })) { typed = false; load(); } };
$("#clear").onclick = async () => { if (confirm("Set every count back to zero?") && await post("api/clear", {})) load(); };
for (const id of ["imp", "price", "warn"]) $("#" + id).oninput = () => { typed = true; };
load();
setInterval(load, 5000);
</script>
</html>
)PAGE";
