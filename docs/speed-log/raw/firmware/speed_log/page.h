// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Speed Log</title>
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
<h1>Speed Log</h1>
<style>.thin{display:flex;align-items:flex-end;gap:2px;height:90px}.thin i{flex:1;background:var(--ok);border-radius:2px 2px 0 0;min-height:2px}
.thin i.slow{background:var(--bad)}.thin i.fail{background:var(--bads);height:100%}.thin i.none{background:var(--l)}
.ends{display:flex;justify-content:space-between;font-size:12px;color:var(--m);margin-top:4px}</style>
<div class="card"><p class="big" id="now">Asking the board…</p><p id="sub"></p><p class="muted" id="sub2" style="margin-top:6px"></p></div>

<h2>The last 24 hours</h2>
<div class="card"><div class="thin" id="day" role="img" aria-label="The speed of every test in the last 24 hours"></div><div class="ends"><span>24 hours ago</span><span>now</span></div>
<p class="muted" id="dayNote" style="margin-top:8px"></p></div>

<h2>By hour of the day</h2>
<div class="card"><div class="thin" id="hours" role="img" aria-label="The middle speed in each hour of the day, over the last week"></div><div class="ends"><span>00</span><span>06</span><span>12</span><span>18</span><span>23</span></div>
<p class="muted" id="hoursNote" style="margin-top:8px"></p></div>

<h2>Slow and failed tests</h2>
<div class="card"><ul id="list"><li class="muted">None so far.</li></ul></div>
<div class="row"><button class="second" id="save">Save every test as a file</button></div>
<p class="muted" id="foot" style="margin-top:16px"></p>
</main>
<script>
const $ = (s) => document.querySelector(s);
const mbit = (v) => { const m = v / 100; return (m < 1 ? m.toFixed(2) : m < 100 ? m.toFixed(1) : String(Math.round(m))) + " Mbit/s"; };
const WHY = { 1: "No Wi-Fi", 2: "The test server did not answer", 3: "The test server sent no file", 4: "It stopped in the middle" };
const REAL = 1700000000;
const when = (t) => t < REAL ? "before the board knew the time" : new Date(t * 1000).toLocaleString(undefined, { weekday: "short", day: "numeric", month: "short", hour: "2-digit", minute: "2-digit" });
const two = (n) => String(n).padStart(2, "0");
const wait = (s) => s < 60 ? "under a minute" : Math.round(s / 60) + " min";
const middle = (list) => { const v = list.slice().sort((a, b) => a - b), n = v.length; return n ? (n % 2 ? v[(n - 1) / 2] : Math.floor((v[n / 2 - 1] + v[n / 2]) / 2)) : 0; };
// hours that follow each other, as "20:00 to 23:00"
function spans(hours) {
  const out = [];
  for (const h of hours) {
    if (out.length && out[out.length - 1][1] === h) out[out.length - 1][1] = h + 1;
    else out.push([h, h + 1]);
  }
  return out.map(([a, b]) => two(a) + ":00 to " + two(b) + ":00").join(" and ");
}
let state, missed = 0;
async function load() {
  try { state = await (await fetch("api/state", { cache: "no-store" })).json(); missed = 0; }
  catch (e) {
    if (++missed < 3 && state) return;          // the board does not answer while it runs a test
    $("#now").textContent = "No answer from the board"; $("#now").className = "big bad"; $("#sub").textContent = "Is this phone on the same Wi-Fi as the board?"; $("#sub2").textContent = ""; return;
  }
  const s = state, tests = s.tests, last = tests[tests.length - 1];
  const now = s.now || (last ? last[0] : 0);

  // the card at the top
  if (!last) {
    $("#now").textContent = "No test yet"; $("#now").className = "big";
    $("#sub").textContent = "The first test comes 20 seconds after the board has joined the Wi-Fi.";
    $("#sub2").textContent = "";
  } else {
    const [at, speed, ms, what, mark] = last;
    $("#now").textContent = mark === 3 ? "The last test failed" : mbit(speed) + (mark === 2 ? " or more" : "");
    $("#now").className = "big " + (mark === 3 || mark === 1 ? "bad" : "ok");
    $("#sub").textContent = mark === 3 ? WHY[what] + "."
      : mark === 1 ? "Slow: " + Math.round(speed * 100 / s.usual) + " % of the usual " + mbit(s.usual) + "."
      : mark === 2 ? "This is as fast as the board can measure to this server. Your line may be faster."
      : s.usual ? "The usual is " + mbit(s.usual) + "." : "It needs 8 good tests before it knows what is usual.";
    $("#sub2").textContent = "Tested " + when(at) + "." + (mark === 3 || what ? "" : " The server answered in " + (ms >= 255 ? "over 250" : ms) + " ms.") + " Next test in " + wait(s.next) + ".";
  }

  // every test of the last 24 hours
  const day = tests.filter((t) => t[0] >= now - 86400 && t[0] >= REAL), top = Math.max(1, ...day.map((t) => t[1]));
  $("#day").innerHTML = day.length ? day.map((t) => t[4] === 3 ? '<i class="fail"></i>' : '<i class="' + (t[4] === 1 ? "slow" : "") + '" style="height:' + Math.max(2, Math.round(t[1] / top * 100)) + '%"></i>').join("") : '<i class="none"></i>';
  const [n, good, failed, slow, best, worst, mid] = s.day;
  $("#dayNote").textContent = !n ? "No test in the last 24 hours."
    : n + (n === 1 ? " test. " : " tests. ") + (good ? "Fastest " + mbit(best) + ", middle " + mbit(mid) + ", slowest " + mbit(worst) + ". " : "")
      + (slow ? slow + " slow, in red. " : "") + (failed ? failed + " failed, in pale red." : "");

  // the middle speed in each hour of the day, over the last week, in this phone's time
  const byHour = Array.from({ length: 24 }, () => []);
  for (const t of tests) if (!t[3] && t[0] >= REAL && t[0] >= now - 7 * 86400) byHour[new Date(t[0] * 1000).getHours()].push(t[1]);
  const mids = byHour.map(middle), topHour = Math.max(1, ...mids), isSlow = (v) => v && s.usual && v * 100 < s.usual * s.slow;
  $("#hours").innerHTML = mids.map((v, h) => '<i class="' + (!byHour[h].length ? "none" : isSlow(v) ? "slow" : "") + '" style="height:' + (byHour[h].length ? Math.max(2, Math.round(v / topHour * 100)) : 2) + '%"></i>').join("");
  const have = mids.map((v, h) => [v, h]).filter(([v, h]) => byHour[h].length), slowHours = have.filter(([v]) => isSlow(v)).map(([v, h]) => h);
  if (have.length < 2) $("#hoursNote").textContent = "It needs a day of tests before this picture says anything.";
  else {
    const lo = have.reduce((a, b) => b[0] < a[0] ? b : a), hi = have.reduce((a, b) => b[0] > a[0] ? b : a);
    $("#hoursNote").textContent = (slowHours.length ? "Slow from " + spans(slowHours) + ". " : "No hour of the day is slow. ")
      + "Slowest hour: " + two(lo[1]) + ":00, about " + mbit(lo[0]) + ". Fastest: " + two(hi[1]) + ":00, about " + mbit(hi[0]) + ".";
  }

  // the list
  const bad = tests.filter((t) => t[4] === 1 || t[4] === 3).reverse().slice(0, 30);
  $("#list").innerHTML = bad.length ? bad.map(([at, speed, ms, what, mark]) => "<li><span>" + when(at) + '<br><span class="muted">'
    + (mark === 3 ? WHY[what] : "Slow: " + Math.round(speed * 100 / s.usual) + " % of the usual") + "</span></span><b>" + (mark === 3 ? "Failed" : mbit(speed)) + "</b></li>").join("") : '<li class="muted">None so far.</li>';

  $("#foot").textContent = "A test every " + Math.round(s.every / 60) + " minutes, up to " + (s.bytes / 1e6) + " MB each: " + Math.round(s.aday / 1000) + " MB a day at the most. "
    + "Since the board was switched on, the tests have used " + (s.used < 1000 ? "under 1" : Math.round(s.used / 1000)) + " MB. The file comes from " + s.server + "."
    + (s.limit ? " To that server, this board cannot measure more than about " + mbit(s.limit) + "." : "") + (s.now ? "" : " The board does not know the time yet.");
}
$("#save").onclick = () => {
  if (!state) return;
  const rows = ["time,mbit_per_second,answer_ms,what"].concat(state.tests.map(([at, speed, ms, what]) =>
    [at < REAL ? "" : new Date(at * 1000).toISOString(), what ? "" : (speed / 100).toFixed(2), what ? "" : ms, what ? WHY[what].toLowerCase() : "good"].join(",")));
  const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob([rows.join("\n") + "\n"], { type: "text/csv" }));
  a.download = "speed-tests.csv";
  a.click();
};
load();
setInterval(load, 20000);
</script>
</html>
)PAGE";
