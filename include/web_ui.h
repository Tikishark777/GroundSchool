#pragma once
#include <Arduino.h>

// The settings page, served by the clock itself.
static const char WEB_UI[] PROGMEM = R"SCHOOL(
<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#08140d"><title>Ground School</title>
<style>
:root{color-scheme:dark;--bg:#08140d;--card:#0f2117;--line:#234a31;--ink:#e8f7ec;--muted:#93b9a0;--accent:#5cff7a;--gold:#ffc24a;--field:#0a1a11}
*{box-sizing:border-box}[hidden]{display:none!important}
body{margin:0;background:var(--bg);color:var(--ink);font:16px/1.5 system-ui,-apple-system,"Segoe UI",sans-serif}
.wrap{max-width:620px;margin:auto;padding:0 16px}
header{display:flex;justify-content:space-between;align-items:center;gap:10px;padding:18px 16px 10px}
h1{font-size:1.3rem;margin:0;letter-spacing:-.02em}
#status{font-size:12px;color:var(--muted);border:1px solid var(--line);border-radius:99px;padding:4px 11px}
#status.on{color:#9fe0b0;border-color:#346b50}
nav{position:sticky;top:0;z-index:2;background:var(--bg);border-bottom:1px solid var(--line)}
nav .wrap{display:flex;gap:2px}
nav button{flex:1;background:none;border:0;border-bottom:3px solid transparent;border-radius:0;color:var(--muted);padding:12px 2px;font-size:14px}
nav button[aria-selected=true]{color:var(--ink);border-bottom-color:var(--accent)}
main{padding-top:16px;padding-bottom:110px}
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:18px;margin-bottom:14px}
h2{font-size:12px;text-transform:uppercase;letter-spacing:.12em;color:var(--muted);margin:0 0 12px}
label{display:block;font-size:14px;font-weight:600;margin:12px 0 5px}
input,select,button{font:inherit}
input,select{width:100%;min-height:46px;padding:10px 12px;color:var(--ink);background:var(--field);border:1px solid var(--line);border-radius:10px}
input:focus-visible,select:focus-visible,button:focus-visible{outline:2px solid var(--accent);outline-offset:2px}
button{min-height:44px;padding:10px 16px;border:0;border-radius:10px;background:var(--accent);color:#04200c;font-weight:700;cursor:pointer}
button.quiet,.result{background:#19352a;color:var(--ink)}
button.wide{width:100%;margin-top:12px}
.two{display:grid;grid-template-columns:1fr 1fr;gap:12px}
.sw{display:flex;align-items:center;justify-content:space-between;gap:14px;font-weight:400;padding:11px 0;margin:0;border-top:1px solid var(--line)}
.sw b{display:block;font-size:15px}.sw small,p,.hint{color:var(--muted);font-size:13px;margin:6px 0 0}
.sw input{width:22px;height:22px;min-height:0;flex:none;accent-color:var(--accent)}
.hero{text-align:center;padding:24px 18px}
.hero .big{font-size:3.1rem;font-weight:800;line-height:1.1;color:var(--gold)}
.hero .name{font-size:1.15rem;font-weight:700}
canvas{width:100%;height:auto;display:block;background:var(--field);border-radius:10px}
dl{display:grid;grid-template-columns:auto 1fr;gap:8px 16px;margin:0;font-size:14px}dt{color:var(--muted)}dd{margin:0;text-align:right;overflow-wrap:anywhere}
.msg{font-size:13px;color:var(--muted);margin-top:10px}.msg.bad{color:#f4a79d}
.setup{border-color:var(--gold)}
.result{display:block;width:100%;text-align:left;margin-top:6px;font-weight:500}
details summary{cursor:pointer;color:var(--muted);font-size:14px;margin-top:12px}
#savebar{position:fixed;left:0;right:0;bottom:0;background:#0b1b12;border-top:1px solid var(--line);padding:12px 0 calc(12px + env(safe-area-inset-bottom))}
#savebar .wrap{display:flex;align-items:center;gap:12px}#saveMsg{flex:1;margin:0}
footer{color:var(--muted);font-size:12px;text-align:center;padding:14px}
.rule{margin-top:10px}
@media(max-width:420px){.two{grid-template-columns:1fr}}
</style></head><body>
<header class="wrap"><h1>Ground School</h1><span id="status">Connecting…</span></header>
<nav><div class="wrap" role="tablist"><button type="button" role="tab" data-tab="home">Home</button><button type="button" role="tab" data-tab="place">Location</button><button type="button" role="tab" data-tab="screens">Screens</button><button type="button" role="tab" data-tab="radar">Radar</button><button type="button" role="tab" data-tab="wifi">Wi-Fi</button></div></nav>
<main class="wrap">
<section data-panel="home" hidden>
<div class="card hero"><div class="name" id="site">Ground School</div><p id="lastLabel">Waiting for aircraft data</p><div class="big" id="big">—</div><p id="small"></p></div>
<div class="card"><h2>Status</h2><dl><dt>Aircraft data</dt><dd id="feed">—</dd><dt>Seen today</dt><dd id="today">—</dd><dt>Weather station</dt><dd id="weather">—</dd><dt>Address</dt><dd id="address">—</dd></dl></div>
</section>
<section data-panel="place" hidden>
<div class="card"><h2>Where are you?</h2><label for="search">Street address, town or city</label><input id="search" maxlength="100" placeholder="Address, town or airport"><button type="button" class="wide quiet" id="searchBtn">Search</button><div id="results"></div></div>
<div class="card"><h2>Your place</h2><label for="siteName">Name</label><input id="siteName" maxlength="64"><div class="two"><div><label for="lat">Latitude</label><input id="lat" inputmode="decimal"></div><div><label for="lon">Longitude</label><input id="lon" inputmode="decimal"></div></div><p>Distances, directions and Look Up are measured from here, so your street address gives the best results. What you search for is sent to OpenStreetMap.</p></div>
<div class="card"><h2>Weather airport</h2><label for="station">Airport code</label><input id="station" maxlength="4" autocapitalize="characters" placeholder="Leave empty for the nearest"><p>For example KSEA. If it has not reported lately, the nearest airport is shown instead.</p></div>
</section>
<section data-panel="screens" hidden>
<div class="card"><h2>Theme</h2><label for="theme">Look, both screens</label><select id="theme"><option value="0">Phosphor</option><option value="1">Tower</option><option value="2">Glass Cockpit</option><option value="3">Night Red</option><option value="4">Warbird 1944</option></select><p id="themeNote"></p></div>
<div class="card"><h2>Right screen</h2><label for="rightScreen">Shows</label><select id="rightScreen"><option value="0">A rotation</option><option value="1">Radar</option><option value="2">Zulu and local clock</option><option value="3">Aircraft card</option><option value="4">Look Up</option><option value="5">Wind over the runway</option><option value="6">Spotter's log</option><option value="7">Weather report</option><option value="8">METAR as written</option><option value="9">METAR in plain words</option></select><div id="rWrap"><label class="sw"><span><b>Radar</b></span><input type="checkbox" id="r1"></label><label class="sw"><span><b>Zulu and local clock</b></span><input type="checkbox" id="r2"></label><label class="sw"><span><b>Aircraft card</b></span><input type="checkbox" id="r3"></label><label class="sw"><span><b>Look Up</b></span><input type="checkbox" id="r4"></label><label class="sw"><span><b>Wind over the runway</b></span><input type="checkbox" id="r5"></label><label class="sw"><span><b>Spotter's log</b></span><input type="checkbox" id="r6"></label><label class="sw"><span><b>Weather report</b></span><input type="checkbox" id="r7"></label><label class="sw"><span><b>METAR as written</b></span><input type="checkbox" id="r8"></label><label class="sw"><span><b>METAR in plain words</b></span><input type="checkbox" id="r9"></label></div></div>
<div class="card"><h2>Left screen</h2><label for="leftScreen">Shows</label><select id="leftScreen"><option value="0">A rotation</option><option value="1">Radar</option><option value="2">Zulu and local clock</option><option value="3">Aircraft card</option><option value="4">Look Up</option><option value="5">Wind over the runway</option><option value="6">Spotter's log</option><option value="7">Weather report</option><option value="8">METAR as written</option><option value="9">METAR in plain words</option></select><div id="lWrap"><label class="sw"><span><b>Radar</b></span><input type="checkbox" id="l1"></label><label class="sw"><span><b>Zulu and local clock</b></span><input type="checkbox" id="l2"></label><label class="sw"><span><b>Aircraft card</b></span><input type="checkbox" id="l3"></label><label class="sw"><span><b>Look Up</b></span><input type="checkbox" id="l4"></label><label class="sw"><span><b>Wind over the runway</b></span><input type="checkbox" id="l5"></label><label class="sw"><span><b>Spotter's log</b></span><input type="checkbox" id="l6"></label><label class="sw"><span><b>Weather report</b></span><input type="checkbox" id="l7"></label><label class="sw"><span><b>METAR as written</b></span><input type="checkbox" id="l8"></label><label class="sw"><span><b>METAR in plain words</b></span><input type="checkbox" id="l9"></label></div></div>
<div class="card"><h2>Rotation</h2><label for="rotateSeconds">Seconds each</label><input id="rotateSeconds" type="number" min="10" max="60"><label class="sw"><span><b>Swap the two screens</b></span><input type="checkbox" id="swap"></label></div>
<div class="card"><h2>Time</h2><label for="clock24">Local clock</label><select id="clock24"><option value="0">12 hour</option><option value="1">24 hour</option></select></div>
<div class="card"><h2>Night mode</h2><label class="sw"><span><b>Change at night</b><small>Both screens</small></span><input type="checkbox" id="nightOn"></label><div id="nightWrap"><div class="two"><div><label for="nightStart">From</label><input type="time" id="nightStart"></div><div><label for="nightEnd">Until</label><input type="time" id="nightEnd"></div></div><label for="nightAction">At night</label><select id="nightAction"><option value="0">Use the Night Red theme</option><option value="1">Half brightness</option><option value="2">Quarter brightness</option><option value="3">Screens off</option></select></div></div>
<div class="card"><h2>Screen alignment</h2><p>Turn a picture slightly if a screen sits crooked in your housing.</p><div class="two"><div><label for="tiltLeft">Left screen</label><select id="tiltLeft"><option value="-10">10° left</option><option value="-9">9° left</option><option value="-8">8° left</option><option value="-7">7° left</option><option value="-6">6° left</option><option value="-5">5° left</option><option value="-4">4° left</option><option value="-3">3° left</option><option value="-2">2° left</option><option value="-1">1° left</option><option value="0">Straight</option><option value="1">1° right</option><option value="2">2° right</option><option value="3">3° right</option><option value="4">4° right</option><option value="5">5° right</option><option value="6">6° right</option><option value="7">7° right</option><option value="8">8° right</option><option value="9">9° right</option><option value="10">10° right</option></select></div><div><label for="tiltRight">Right screen</label><select id="tiltRight"><option value="-10">10° left</option><option value="-9">9° left</option><option value="-8">8° left</option><option value="-7">7° left</option><option value="-6">6° left</option><option value="-5">5° left</option><option value="-4">4° left</option><option value="-3">3° left</option><option value="-2">2° left</option><option value="-1">1° left</option><option value="0">Straight</option><option value="1">1° right</option><option value="2">2° right</option><option value="3">3° right</option><option value="4">4° right</option><option value="5">5° right</option><option value="6">6° right</option><option value="7">7° right</option><option value="8">8° right</option><option value="9">9° right</option><option value="10">10° right</option></select></div></div></div>
</section>
<section data-panel="radar" hidden>
<div class="card"><h2>Range</h2><div class="two"><div><label for="range">Radar edge</label><select id="range"><option>5</option><option>10</option><option>25</option><option>50</option><option>100</option></select></div><div><label for="units">Unit</label><select id="units"><option value="0">Miles</option><option value="1">Nautical miles</option><option value="2">Kilometres</option></select></div></div></div>
<div class="card"><h2>Aircraft</h2><label for="tags">Labels on the radar</label><select id="tags"><option value="1">Callsign and altitude</option><option value="2">Callsign only</option><option value="3">Altitude only</option><option value="0">None</option></select><label for="maxAlt">Show aircraft up to</label><select id="maxAlt"><option value="0">Any height</option><option value="5000">5,000 feet</option><option value="10000">10,000 feet</option><option value="20000">20,000 feet</option></select><label class="sw"><span><b>Color by altitude</b></span><input type="checkbox" id="altColours"></label><label class="sw"><span><b>Rotating sweep</b></span><input type="checkbox" id="sweep"></label><label class="sw"><span><b>Show aircraft on the ground</b></span><input type="checkbox" id="ground"></label></div>
<div class="card"><h2>Follow one aircraft</h2><label for="follow">Callsign or registration</label><input id="follow" maxlength="9" autocapitalize="characters" placeholder="Leave empty for the nearest"><p>While it is in range, the card and Look Up stay on it. Emergency squawks still come first.</p></div>
</section>
<section data-panel="wifi" hidden>
<div class="card "><h2>Wi-Fi</h2><p id="wifiNow"></p><button type="button" class="wide quiet" id="scan">Scan for networks</button><div id="networks"></div><form id="wifiForm"><label for="ssid">Network name</label><input id="ssid" maxlength="32" required autocomplete="off"><label for="password">Wi-Fi password</label><input id="password" type="password" maxlength="63" autocomplete="new-password"><label class="sw"><span><b>Show password</b></span><input type="checkbox" id="showPw"></label><button class="wide">Save and connect</button></form><div class="msg" id="wifiMsg" role="status">Only 2.4 GHz networks work.</div></div>
<div class="card "><h2>Page password</h2><p>Optional. Keeps others on your Wi-Fi from changing the clock. You sign in with the name <b>pilot</b>. Forgotten it? Hold the BOOT button on the board for five seconds.</p><label for="pagePw">New password</label><input id="pagePw" type="password" maxlength="32" autocomplete="new-password"><button type="button" class="wide" id="setPw">Save password</button><button type="button" class="wide quiet" id="clearPw" hidden>Remove password</button><div class="msg" id="pwMsg" role="status"></div></div>
<div class="card"><h2>Update over Wi-Fi</h2><p>Set a page password first. Then choose a new <b>firmware.bin</b> file. Your settings are kept.</p><input type="file" id="bin" accept=".bin"><button type="button" class="wide quiet" id="update">Install update</button><div class="msg" id="upMsg" role="status"></div></div>
</section>
</main>
<footer>Ground School <span id="version"></span> · ADSB.lol · adsb.fi · adsbdb · aviationweather.gov · Open-Meteo · © OpenStreetMap contributors<br>For interest only. Never use it for flying or air traffic decisions.</footer>
<div id="savebar" hidden><div class="wrap"><div class="msg" id="saveMsg" role="status"></div><button type="button" id="save">Save</button></div></div>
<script>
'use strict';
const $=id=>document.getElementById(id);
let state=null,dirty=false;
const PLAIN=['siteName','lat','lon','follow','station','rightScreen','leftScreen','rotateSeconds','theme','units','range','tags','maxAlt','nightAction','nightStart','nightEnd','tiltLeft','tiltRight','clock24'];
const NUMBERS=[1,2,3,4,5,6,7,8,9];
const PICKS=NUMBERS.flatMap(i=>['r'+i,'l'+i]);
const CHECKS=['altColours','sweep','ground','swap','nightOn'];
function say(id,text,bad){$(id).textContent=text;$(id).classList.toggle('bad',!!bad)}
async function api(url,body){
  const o={cache:'no-store'};
  if(body){o.method='POST';o.headers={'Content-Type':'application/x-www-form-urlencoded','X-School':'1'};o.body=new URLSearchParams(body)}
  const r=await fetch(url,o);
  const d=await r.json().catch(()=>({error:r.status===401?'Reload the page to sign in':'The clock did not answer properly'}));
  if(!r.ok||d.error)throw Error(d.error||'Error '+r.status);
  return d;
}
// Your phone or computer looks the address up itself, which is quicker than asking the clock.
// The clock does it only if that fails.
async function findPlaces(q){
  const stop=new AbortController(),timer=setTimeout(()=>stop.abort(),8000);
  try{
    const r=await fetch('https://nominatim.openstreetmap.org/search?format=jsonv2&addressdetails=1&limit=5&q='+encodeURIComponent(q),{signal:stop.signal});
    if(r.ok)return await r.json();
  }catch(e){}
  finally{clearTimeout(timer)}
  return api('/api/search?q='+encodeURIComponent(q));
}
function tab(name){
  document.querySelectorAll('[data-panel]').forEach(p=>p.hidden=p.dataset.panel!==name);
  document.querySelectorAll('[data-tab]').forEach(b=>b.setAttribute('aria-selected',b.dataset.tab===name));
  $('savebar').hidden=name==='home'||name==='wifi';
}
const THEMES=['Classic green radar scope.','A modern controller scope with data blocks and flight strips.','Airliner instruments: navigation display, tapes and gauges.','Big, dim and red only.','Brass bezels, typed cards and an amber wartime scope.'];
function showParts(){$('themeNote').textContent=THEMES[$('theme').value];$('rWrap').hidden=$('rightScreen').value!=='0';$('lWrap').hidden=$('leftScreen').value!=='0';$('nightWrap').hidden=!$('nightOn').checked}
function fill(d){
  for(const k of PLAIN)$(k).value=d[k];
  $('clock24').value=d.clock24?'1':'0';
  for(const k of CHECKS)$(k).checked=!!d[k];
  for(const i of NUMBERS){$('r'+i).checked=!!(d.rightMask&(1<<i));$('l'+i).checked=!!(d.leftMask&(1<<i))}
  showParts();
}
function show(d){
  $('status').textContent=d.connected?'Connected':'Setup mode';$('status').classList.toggle('on',d.connected);
  $('site').textContent=d.siteName;
  if(d.closest){$('lastLabel').textContent='Closest aircraft';$('big').textContent=d.closest;$('small').textContent=d.closestMiles+' miles away · '+d.nearby+' in range'}
  else{$('lastLabel').textContent=d.feed==='Live'?'No aircraft in range':'Waiting for aircraft data';$('big').textContent='—';$('small').textContent=''}
  $('feed').textContent=d.feed;$('today').textContent=d.today;$('weather').textContent=d.weather||'—';
  $('address').textContent=d.connected?d.ip+'  ·  groundschool.local':'192.168.4.1';
  $('wifiNow').textContent=d.connected?'Connected to '+d.network+'.':'Choose your home network and enter its password.';
  $('clearPw').hidden=!d.locked;$('version').textContent=d.version;
}
async function load(first){
  try{const d=await api('/api/state');state=d;show(d);if(first||!dirty)fill(d);
    if(first){tab(d.connected?'home':'wifi')}
  }catch(e){$('status').textContent='No answer';$('status').classList.remove('on');if(first){tab('home');setTimeout(()=>load(true),5000)}}
}
async function save(){
  const body={};
  for(const k of PLAIN)body[k]=$(k).value;
  for(const k of CHECKS)body[k]=$(k).checked?'1':'0';
  let right=0,left=0;for(const i of NUMBERS){if($('r'+i).checked)right|=1<<i;if($('l'+i).checked)left|=1<<i}
  body.rightMask=right;body.leftMask=left;
  $('save').disabled=true;
  try{const d=await api('/api/settings',body);dirty=false;say('saveMsg',d.message);setTimeout(()=>load(false),700);setTimeout(()=>load(false),6000)}
  catch(e){say('saveMsg',e.message,true)}
  finally{$('save').disabled=false}
}
document.querySelectorAll('[data-tab]').forEach(b=>b.addEventListener('click',()=>tab(b.dataset.tab)));
for(const id of PLAIN.concat(CHECKS,PICKS))$(id).addEventListener('change',()=>{dirty=true;say('saveMsg','Changes not saved yet');showParts()});
$('save').addEventListener('click',save);
$('searchBtn').addEventListener('click',async()=>{
  const q=$('search').value.trim(),box=$('results');box.replaceChildren();
  if(q.length<3){box.textContent='Type at least three letters.';return}
  $('searchBtn').disabled=true;box.textContent='Searching…';
  try{
    const list=await findPlaces(q);box.replaceChildren();
    if(!list.length)box.textContent='Nothing found. Try a nearby town.';
    list.forEach(p=>{const b=document.createElement('button');b.type='button';b.className='result';b.textContent=p.display_name;
      b.addEventListener('click',()=>{const a=p.address||{},town=a.city||a.town||a.village||a.hamlet||a.suburb||a.county;$('siteName').value=(town?[town,a.state||a.country].filter(Boolean).join(', '):p.display_name.split(',').slice(0,2).join(',')).slice(0,64);$('lat').value=Number(p.lat).toFixed(5);$('lon').value=Number(p.lon).toFixed(5);dirty=true;say('saveMsg','Press Save to use this place');box.replaceChildren()});
      box.appendChild(b)});
  }catch(e){box.textContent=e.message}
  finally{$('searchBtn').disabled=false}
});
$('search').addEventListener('keydown',e=>{if(e.key==='Enter'){e.preventDefault();$('searchBtn').click()}});
$('scan').addEventListener('click',async()=>{
  const box=$('networks');box.textContent='Scanning…';$('scan').disabled=true;
  try{
    const d=await api('/api/wifi/scan');box.replaceChildren();
    d.networks.sort((a,b)=>b.rssi-a.rssi).forEach(n=>{const b=document.createElement('button');b.type='button';b.className='result';b.textContent=n.ssid+(n.rssi>-60?' · strong':n.rssi>-72?' · good':' · weak');
      b.addEventListener('click',()=>{$('ssid').value=n.ssid;$('password').value='';$('password').focus()});box.appendChild(b)});
    if(!d.networks.length)box.textContent='No networks found. Type the name below.';
  }catch(e){box.textContent=e.message}
  finally{$('scan').disabled=false}
});
$('showPw').addEventListener('change',()=>$('password').type=$('showPw').checked?'text':'password');
$('wifiForm').addEventListener('submit',async e=>{e.preventDefault();
  try{const d=await api('/api/wifi',{ssid:$('ssid').value,password:$('password').value});say('wifiMsg',d.message)}catch(err){say('wifiMsg',err.message,true)}});
async function password(value){
  try{const d=await api('/api/password',{password:value});$('pagePw').value='';say('pwMsg',d.message);setTimeout(()=>load(false),800)}catch(e){say('pwMsg',e.message,true)}
}
$('setPw').addEventListener('click',()=>{if($('pagePw').value.length<6){say('pwMsg','Use at least 6 characters',true);return}password($('pagePw').value)});
$('clearPw').addEventListener('click',()=>password(''));
$('update').addEventListener('click',async()=>{
  const file=$('bin').files[0];if(!file){say('upMsg','Choose the firmware.bin file first',true);return}
  $('update').disabled=true;say('upMsg','Sending. Keep the clock powered.');
  try{const body=new FormData();body.append('firmware',file);
    const r=await fetch('/api/update',{method:'POST',headers:{'X-School':'1'},body});
    const d=await r.json().catch(()=>({error:'Set a page password, reload this page and try again'}));
    say('upMsg',d.error||d.message,!!d.error)}
  catch(e){say('upMsg','The clock did not answer. Wait a minute, then reload.',true)}
  finally{$('update').disabled=false}
});
load(true);
setInterval(()=>load(false),30000);
</script></body></html>
)SCHOOL";
