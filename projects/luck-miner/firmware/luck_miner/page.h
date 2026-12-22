// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Luck Miner</title>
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
<h1>Luck Miner</h1>
<div class="card"><p class="muted" id="what">Asking the board…</p><p class="big" id="rate">&nbsp;</p><p class="muted" id="odds"></p></div>
<div class="card"><ul>
<li><span>Shares the pool took</span><b id="acc">–</b></li>
<li><span>Shares it refused</span><b id="rej">–</b></li>
<li><span>Best try so far</span><b id="best">–</b></li>
<li><span>A share needs</span><b id="need">–</b></li>
<li><span>A block needs</span><b id="net">–</b></li>
<li><span>Tries since it started</span><b id="tries">–</b></li>
<li><span>Running for</span><b id="up">–</b></li>
<li><span>Pool</span><b id="pool" style="white-space:normal;overflow-wrap:anywhere;text-align:right">–</b></li>
<li><span>A prize would go to</span><b id="addr" style="white-space:normal;overflow-wrap:anywhere;text-align:right;font-weight:400">–</b></li>
</ul></div>
<p class="muted" style="margin-top:14px">This is a lottery ticket. It will almost surely never win. A share is a near miss that shows the pool the board works. It pays nothing, and may come only once a day.</p>
</main>
<script>
const $ = (s) => document.querySelector(s);
const n = (x) => Math.round(x).toLocaleString("en");
const one = (x) => x.toFixed(1).replace(/\.0$/, "");
const short = (x) => x >= 1e15 ? one(x / 1e15) + " thousand million million" : x >= 1e12 ? one(x / 1e12) + " million million" : x >= 1e9 ? one(x / 1e9) + " thousand million" : x >= 1e6 ? one(x / 1e6) + " million" : x >= 100 ? n(x) : x >= 1 ? one(x) : x > 0 ? x.toPrecision(2) : "0";
const span = (s) => s >= 172800 ? Math.floor(s / 86400) + " days" : s >= 7200 ? Math.floor(s / 3600) + " hours" : s >= 120 ? Math.floor(s / 60) + " minutes" : s + " seconds";
const WHY = ["The board has no Wi-Fi.", "No Bitcoin address yet. Send it over the USB cable: address and your address.", "Asking the pool for work…", "Speed", "The pool refused the address. Check it over USB with: status", "No answer from the pool. The board tries again soon."];
async function load() {
  let s;
  try { s = await (await fetch("api/state", { cache: "no-store" })).json(); }
  catch (e) { $("#what").textContent = "No answer from the board. Is this phone on the same Wi-Fi?"; $("#what").className = "bad"; return; }
  const on = s.mode === 3;
  $("#what").textContent = WHY[s.mode] || "";
  $("#what").className = on || s.mode === 2 ? "muted" : "bad";
  $("#rate").textContent = on ? n(s.rate) + " tries a second" : "Not mining";
  const years = s.rate > 0 && s.network > 0 ? s.network * 4294967296 / s.rate / 31557600 : 0;
  $("#odds").textContent = on && years ? "At this speed one block takes about " + short(years) + " years on average." : "";
  if (s.blocks) { $("#odds").textContent = "A try was good enough for a whole block. Look at the pool's page for your address."; $("#odds").className = "ok"; }
  $("#acc").textContent = n(s.accepted);
  $("#rej").textContent = n(s.rejected);
  $("#best").textContent = short(s.best);
  $("#need").textContent = short(s.need);
  $("#net").textContent = s.network ? short(s.network) : "–";
  $("#tries").textContent = short(s.tries);
  $("#up").textContent = span(s.up);
  $("#pool").textContent = s.pool;
  $("#addr").textContent = s.address || "no address yet";
}
load();
setInterval(load, 5000);
</script>
</html>
)PAGE";
