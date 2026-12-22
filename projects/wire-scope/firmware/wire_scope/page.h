// Made by tools/embed.mjs from page/index.html. Do not edit here.
#pragma once
static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Wire Scope</title>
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
<h1>Wire Scope</h1>
<div class="card"><p class="muted" id="what">Asking the board…</p>
<canvas id="view" style="display:block;width:100%;margin-top:10px;touch-action:pan-y;cursor:crosshair"></canvas>
<p class="muted" style="display:flex;justify-content:space-between"><span id="from"></span><span id="to"></span></p>
<div class="row"><button class="second small" id="in">Zoom in</button><button class="second small" id="out">Zoom out</button><button class="second small" id="left">Earlier</button><button class="second small" id="right">Later</button><button class="second small" id="all">All</button></div>
<p class="muted" id="mark" style="margin-top:10px">Tap the picture in two places to measure the time between them.</p>
<p id="say" class="muted" role="status"></p></div>
<div class="card"><ul id="stats"></ul><p class="muted" style="margin-top:8px"><a href="capture.vcd">Save as a file for PulseView or GTKWave</a></p></div>
<h2>Capture</h2>
<div class="card"><p class="bad" style="font-size:14px">Only for signals of 3.3 volts or less. 5 volts damages the board.</p>
<label for="rate">How often it looks</label><select id="rate"></select>
<label for="ms">For how long</label><select id="ms"></select>
<label for="chan">Channels</label><select id="chan"></select>
<label for="trig">Start</label><select id="trig"></select>
<div class="row"><button id="go">Capture</button></div></div>
<h2>Read a channel as serial text</h2>
<div class="card"><label for="sch">Channel</label><select id="sch"></select>
<label for="baud">Speed, in baud</label><select id="baud"></select>
<div class="row"><button class="second" id="read">Read</button></div>
<pre id="text" style="white-space:pre-wrap;overflow-wrap:anywhere;margin:12px 0 0;font:14px/1.5 ui-monospace,Consolas,monospace"></pre><p class="muted" id="hex" style="overflow-wrap:anywhere"></p></div>
<h2>A signal to try it with</h2>
<div class="card"><p class="muted">The board can make a signal on its pin D26. Join D26 to a channel pin with one jumper wire.</p>
<label for="test">Pin D26 sends</label><select id="test"><option value="0">Nothing</option><option value="1">A square wave, 1,000 times a second</option><option value="2">The text "Wire Scope" at 9600 baud</option></select>
<div class="row"><button class="second" id="settest">Set</button></div></div>
</main>
<script>
const $ = (s) => document.querySelector(s);
const PIN = ["RX2", "TX2", "D18", "D19", "D21", "D22", "D23", "D4"];
const RATES = [1000000, 500000, 200000, 100000, 50000, 20000, 10000, 5000, 2000, 1000];
const LENGTHS = [1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000];
const num = (n) => n.toLocaleString("en");
const say = (text, ok) => { $("#say").textContent = text; $("#say").className = ok ? "ok" : "bad"; };
// 0.000104 seconds becomes "104 µs"
const span = (sec) => sec === 0 ? "0" : sec < 0.001 ? +(sec * 1e6).toPrecision(4) + " µs" : sec < 1 ? +(sec * 1e3).toPrecision(4) + " ms" : +sec.toPrecision(4) + " s";
const fill = (sel, list, text, keep) => { const old = keep ? $(sel).value : null; $(sel).innerHTML = list.map((v) => '<option value="' + v + '">' + text(v) + "</option>").join(""); if (old !== null && list.map(String).includes(old)) $(sel).value = old; };
fill("#rate", RATES, (r) => num(r) + " times a second");
$("#rate").value = "100000";
const lengths = () => fill("#ms", LENGTHS.filter((m) => m <= (+$("#rate").value >= 200000 ? 200 : 10000)), (m) => m < 1000 ? m + " thousandths of a second" : m / 1000 + (m === 1000 ? " second" : " seconds"), true);
$("#rate").onchange = lengths;
lengths();
$("#ms").value = "100";
fill("#chan", [1, 2, 3, 4, 5, 6, 7, 8], (n) => n === 1 ? "1 only (pin RX2)" : "1 to " + n);
$("#chan").value = "8";
fill("#trig", [0, 1, 2, 3, 4, 5, 6, 7, 8, 11, 12, 13, 14, 15, 16, 17, 18], (v) => v === 0 ? "At once" : "When channel " + (v % 10) + (v < 10 ? " goes high" : " goes low"));
fill("#sch", [0, 1, 2, 3, 4, 5, 6, 7, 8], (v) => v ? v + " (pin " + PIN[v - 1] + ")" : "None");
fill("#baud", [300, 1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200], num);
$("#baud").value = "9600";

let s = null, a = 0, b = 1, marks = [];
const view = $("#view"), ROW = 34, PAD = 44;
function draw() {
  if (!s) return;
  const chans = [0, 1, 2, 3, 4, 5, 6, 7].filter((c) => s.mask >> c & 1), wide = view.clientWidth, high = Math.max(chans.length, 1) * ROW + 8, dpr = window.devicePixelRatio || 1;
  view.style.height = high + "px";
  view.width = Math.round(wide * dpr);
  view.height = Math.round(high * dpr);
  const g = view.getContext("2d");
  g.scale(dpr, dpr);
  g.clearRect(0, 0, wide, high);
  g.font = "12px system-ui,sans-serif";
  const x = (t) => PAD + (t - a) * (wide - PAD) / (b - a);
  chans.forEach((c, row) => {
    const top = row * ROW + 8, y = (lv) => top + (lv ? 2 : ROW - 12);
    g.fillStyle = "#556064";
    g.fillText(c + 1 + " " + PIN[c], 0, top + ROW / 2);
    let lv = s.first >> c & 1, i = 0;
    while (i < s.changes.length && s.changes[i][0] <= a) lv = s.changes[i++][1] >> c & 1;
    g.beginPath();
    g.moveTo(PAD, y(lv));
    for (; i < s.changes.length && s.changes[i][0] < b; i++) {
      const now = s.changes[i][1] >> c & 1;
      if (now === lv) continue;
      const px = x(s.changes[i][0]);
      g.lineTo(px, y(lv));
      g.lineTo(px, y(now));
      lv = now;
    }
    g.lineTo(wide, y(lv));
    g.strokeStyle = "#14191b";
    g.lineWidth = 1.5;
    g.stroke();
  });
  g.strokeStyle = "#0b5cab";
  g.setLineDash([4, 3]);
  for (const m of marks) if (m >= a && m <= b) { g.beginPath(); g.moveTo(x(m), 0); g.lineTo(x(m), high); g.stroke(); }
  g.setLineDash([]);
  $("#from").textContent = span(a / s.rate);
  $("#to").textContent = span(b / s.rate);
  if (marks.length === 2) {
    const d = Math.abs(marks[1] - marks[0]) / s.rate;
    $("#mark").textContent = d ? "Between the two marks: " + span(d) + ". Something that takes this long happens " + num(+(1 / d).toPrecision(4)) + " times a second." : "The two marks are in the same place.";
  } else $("#mark").textContent = marks.length ? "First mark at " + span(marks[0] / s.rate) + ". Tap a second place." : "Tap the picture in two places to measure the time between them.";
}
const setView = (na, nb) => { const w = Math.max(Math.min(nb - na, s.samples), 8); a = Math.max(0, Math.min(na, s.samples - w)); b = a + w; draw(); };
$("#in").onclick = () => s && setView(a + (b - a) / 4, b - (b - a) / 4);
$("#out").onclick = () => s && setView(a - (b - a) / 2, b + (b - a) / 2);
$("#left").onclick = () => s && setView(a - (b - a) / 2, b - (b - a) / 2);
$("#right").onclick = () => s && setView(a + (b - a) / 2, b + (b - a) / 2);
$("#all").onclick = () => s && setView(0, s.samples);
view.onclick = (e) => {
  if (!s || !s.samples) return;
  const r = view.getBoundingClientRect(), t = a + (e.clientX - r.left - PAD) * (b - a) / (r.width - PAD);
  if (t < a) return;
  if (marks.length === 2) marks = [];
  marks.push(Math.round(t));
  draw();
};
window.onresize = draw;

async function post(path, data) {
  try {
    const r = await fetch(path, { method: "POST", body: new URLSearchParams(data) });
    say(await r.text(), r.ok);
    return r.ok;
  } catch (e) { say("No answer from the board.", false); return false; }
}
async function load(keepView) {
  try { s = await (await fetch("api/state", { cache: "no-store" })).json(); }
  catch (e) { $("#what").textContent = "No answer from the board. Is this phone on the same Wi-Fi?"; $("#what").className = "bad"; return; }
  $("#what").className = s.full ? "bad" : "muted";
  $("#what").textContent = !s.rate ? "Nothing captured yet. Choose below and tap Capture."
    : "Captured " + span(s.samples / s.rate) + " at " + num(s.rate) + " times a second. " + num(s.changes.length) + (s.changes.length === 1 ? " change." : " changes.") + (s.full ? " It stopped early: the wires changed more often than the board has room for. Look less often, or at fewer channels." : "");
  $("#stats").innerHTML = [0, 1, 2, 3, 4, 5, 6, 7].filter((c) => s.mask >> c & 1 && s.rate).map((c) => {
    const m = s.stats[c];
    return "<li><span>" + (c + 1) + " · pin " + PIN[c] + "</span><b>" + (m.rises + m.falls === 0 ? "stays " + (s.first >> c & 1 ? "high" : "low") : m.hz100 ? num(m.hz100 / 100) + " a second, " + Math.round(100 * m.high / s.samples) + " % high" : num(m.rises + m.falls) + (m.rises + m.falls === 1 ? " change" : " changes")) + "</b></li>";
  }).join("") || '<li><span class="muted">No capture yet.</span></li>';
  $("#test").value = s.test;
  $("#sch").value = s.serial.ch;
  if (s.serial.ch) $("#baud").value = s.serial.baud;
  $("#text").textContent = !s.serial.ch ? "" : s.serial.slow ? "" : s.serial.text;
  $("#hex").textContent = !s.serial.ch ? "" : s.serial.slow ? "This capture looks too seldom for " + num(s.serial.baud) + " baud. Capture again, at least " + num(s.serial.baud * 4) + " times a second."
    : !s.serial.bytes ? "No serial text found on channel " + s.serial.ch + "."
    : (s.serial.cut ? "The capture began in the middle of a text. The first " + s.serial.cut + (s.serial.cut === 1 ? " byte was" : " bytes were") + " left out. " : "") + num(s.serial.bytes) + (s.serial.bytes === 1 ? " byte" : " bytes") + (s.serial.bad ? ", " + s.serial.bad + " with a bad end, so the speed may be wrong" : "") + ". As numbers: " + s.serial.hex;
  $("#hex").className = s.serial.ch && (s.serial.slow || s.serial.bad) ? "bad" : "muted";
  if (!keepView) { marks = []; a = 0; b = Math.max(s.samples, 8); }
  draw();
}
$("#go").onclick = async () => {
  const trig = +$("#trig").value;
  $("#go").disabled = true;
  say(trig ? "Waiting for channel " + trig % 10 + "…" : "Capturing…", true);
  const ok = await post("api/capture", { rate: $("#rate").value, ms: $("#ms").value, mask: (1 << +$("#chan").value) - 1, trig: trig % 10, edge: trig > 10 ? "fall" : "rise" });
  $("#go").disabled = false;
  if (ok) load();
};
$("#read").onclick = async () => { if (await post("api/serial", { ch: $("#sch").value, baud: $("#baud").value })) load(true); };
$("#settest").onclick = () => post("api/test", { mode: $("#test").value });
load();
</script>
</html>
)PAGE";
