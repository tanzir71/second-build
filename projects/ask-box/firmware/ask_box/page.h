// The parent's page on the box: listen to saved questions, then delete them.
#pragma once
static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Ask Box</title>
<style>body{font:16px/1.5 system-ui,sans-serif;margin:0;background:#f5f7f7;color:#14191b}main{max-width:28rem;margin:auto;padding:20px 16px}
h1{font-size:18px}li{background:#fff;border:1px solid #dce2e3;border-radius:8px;padding:12px;margin-bottom:8px}ul{padding:0;list-style:none}
audio{width:100%}button{font:inherit;padding:10px 14px;border:1px solid #c3cccd;border-radius:6px;background:#fff}p{color:#556064}</style>
<main><h1>Questions kept for you</h1><p>These stay on the box only. Delete them after you have answered.</p><ul id="l"></ul>
<button id="d">Delete all</button><p id="m" role="status"></p></main><script>
const l=document.getElementById("l"),m=document.getElementById("m");
async function load(){const n=await(await fetch("/jar")).json();l.replaceChildren(...n.map((x,i)=>{const e=document.createElement("li"),a=document.createElement("audio");a.controls=true;a.preload="none";a.src="/play?n="+x;e.append("Question "+(i+1),a);return e}));m.textContent=n.length?"":"Nothing here."}
document.getElementById("d").onclick=async()=>{if(!confirm("Delete all questions?"))return;const r=await fetch("/empty",{method:"POST",headers:{"X-Ask":"1"}});await load();m.textContent=await r.text()};load()</script></html>)HTML";
