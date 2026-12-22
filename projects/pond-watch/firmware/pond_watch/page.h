// The phone page. One small file, no internet needed, no outside links.
#pragma once
static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Pond Watch</title>
<style>
body{font:16px/1.5 system-ui,sans-serif;margin:0;background:#f5f7f7;color:#14191b}
main{max-width:30rem;margin:auto;padding:16px}
h1{font-size:18px;margin:0 0 12px}h2{font-size:15px;margin:24px 0 8px}
.c{background:#fff;border:1px solid #dce2e3;border-radius:8px;padding:12px 16px}
.r{display:flex;justify-content:space-between;gap:12px;padding:8px 0;border-top:1px solid #e8ecec}
.r:first-child{border:0}.r b{font-weight:600;text-align:right}
.a{border-left:4px solid #b3372f;margin-bottom:12px}
button{font:inherit;padding:9px 14px;border:1px solid #c3cccd;border-radius:6px;background:#fff;margin:0 6px 6px 0}
button:focus-visible,input:focus-visible{outline:3px solid #1f6b52;outline-offset:1px}
label{display:block;margin:10px 0 2px}input{font:inherit;width:100%;box-sizing:border-box;padding:8px;border:1px solid #c3cccd;border-radius:6px}
p{margin:6px 0}.m{color:#556064;font-size:14px}svg{width:100%;height:90px;display:block}
</style><main><h1>Pond Watch</h1><div id="al"></div><div class="c" id="now">Reading the pond...</div>
<h2>Air pump</h2><div class="c"><p id="why"></p><button data-m="auto">Automatic</button><button data-m="on">On, 12 hours</button><button data-m="off">Off, 2 hours</button></div>
<h2>Today</h2><div class="c"><svg id="g" viewBox="0 0 288 90" preserveAspectRatio="none" role="img" aria-label="Water temperature today"></svg><p class="m" id="gl"></p><p id="days"></p></div>
<h2>Settings</h2><form class="c" id="f"></form><p class="m" id="msg" role="status"></p></main>
<script>
const $=i=>document.getElementById(i),F=[["start","Night run starts (hour, 0 to 23)"],["stop","Night run stops (hour, 0 to 23)"],["hot","Warn when water is hotter than (C)"],["cold","Warn when water is colder than (C)"],["oxygen","Oxygen probe fitted (0 = no, 1 = yes)"],["ssid","Home Wi-Fi name (empty = none)"],["pass","Home Wi-Fi password"],["topic","Phone alert address (empty = none)"]];
let key=localStorage.k||"";
const n=(v,u)=>v==null?"No reading":v+u;
async function send(p,b){if(!key){key=prompt("Key written on the box")||"";localStorage.k=key}
const r=await fetch(p,{method:"POST",headers:{"X-Key":key,"Content-Type":"application/x-www-form-urlencoded"},body:new URLSearchParams(b)});
if(r.status==403){key="";localStorage.removeItem("k")}$("msg").textContent=await r.text();load()}
function row(a,b){const d=document.createElement("div");d.className="r";const s=document.createElement("span"),e=document.createElement("b");s.textContent=a;e.textContent=b;d.append(s,e);return d}
async function load(){let s;try{s=await(await fetch("/api/now")).json()}catch(e){$("msg").textContent="No answer from the box. Stand closer and join its Wi-Fi again.";return}
$("now").replaceChildren(row("Water near the top",n(s.top," C")),row("Water near the bottom",n(s.deep," C")),...(s.fitted?[row("Oxygen",n(s.oxygen," mg/L"))]:[]),row("Water level",s.low?"Low":"OK"),row("Battery",n(s.battery," V")),row("Clock",s.time||"Not set"));
$("why").textContent=(s.pump?"On. ":"Off. ")+s.why+(s.left?" ("+Math.ceil(s.left/60)+" minutes left)":"")+".";
$("al").replaceChildren(...s.alerts.map(t=>{const d=document.createElement("div");d.className="c a";d.textContent=t;return d}));
if(!$("f").children.length)form(s.set);if(!s.time&&key)clock()}
function clock(){const d=new Date();return send("/api/clock",{y:d.getFullYear(),mo:d.getMonth()+1,d:d.getDate(),h:d.getHours(),mi:d.getMinutes(),s:d.getSeconds()})}
function form(v){const f=$("f");for(const[k,t]of F){const l=document.createElement("label"),i=document.createElement("input");l.textContent=t;l.htmlFor=i.id=i.name=k;i.value=v[k]??"";if(k=="pass")i.type="password";f.append(l,i)}
const p=document.createElement("p"),b=document.createElement("button"),c=document.createElement("button");b.textContent="Save";c.type="button";c.textContent="Set clock from this phone";c.onclick=clock;p.append(b,c);f.append(p);f.onsubmit=e=>{e.preventDefault();send("/api/settings",Object.fromEntries(new FormData(f)))}}
document.querySelectorAll("[data-m]").forEach(b=>b.onclick=()=>send("/api/pump",{mode:b.dataset.m}));
async function graph(){const t=(await(await fetch("/api/log")).text()).trim().split("\n").slice(1).map(l=>l.split(",")).filter(c=>c[1]);
const ds=await(await fetch("/api/days")).json();$("days").replaceChildren(...ds.slice(-7).map(d=>{const a=document.createElement("a");a.href="/api/log?day="+d;a.download=d+".csv";a.textContent=d+".csv ";return a}));
if(t.length<2){$("gl").textContent="The line starts after 20 minutes.";return}
const v=t.map(c=>+c[1]),lo=Math.min(...v)-.5,hi=Math.max(...v)+.5,x=c=>{const[h,m]=c.split(":");return(+h*60+ +m)/5};
$("g").innerHTML='<polyline fill="none" stroke="#1f6b52" stroke-width="2" vector-effect="non-scaling-stroke" points="'+t.map((c,i)=>x(c[0]).toFixed(1)+","+(85-80*(v[i]-lo)/(hi-lo)).toFixed(1)).join(" ")+'"/>';
$("gl").textContent="Water near the top, midnight to midnight. Lowest "+Math.min(...v)+" C, highest "+Math.max(...v)+" C."}
load();graph();setInterval(load,10000);
</script></html>)HTML";
