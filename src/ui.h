#pragma once
const char UI[] PROGMEM=R"PAGE(<!doctype html>
<html lang="cs"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>DAPNET • ESP32</title>
<style>
*{box-sizing:border-box}body{margin:auto;max-width:980px;padding:20px;background:#0b1521;color:#e5f1fc;font:15px system-ui}header,nav,.bar{display:flex;align-items:center;gap:10px;flex-wrap:wrap}header{justify-content:space-between}h1{font-size:23px;margin:6px 0}small,label,th{color:#a7bed2;font-weight:500}nav{margin:22px 0}button,input{font:inherit;color:inherit;background:#20374c;border:1px solid #33516d;border-radius:9px;padding:10px;max-width:100%}button{cursor:pointer}button:disabled{opacity:.5;cursor:default}.on,button:hover:enabled{color:#08241c;background:#58e4bd}article{padding:18px;border:1px solid #294054;background:#122335;border-radius:15px;margin-bottom:14px;overflow:auto}.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:12px}.grid b{display:block;font:600 19px monospace;margin:7px 0}#slots{display:grid;grid-template-columns:repeat(16,1fr);gap:4px;margin:14px 0}i{text-align:center;background:#24394e;font:16px monospace;padding:10px 0;border-radius:5px}.now{outline:2px solid #ffbc54}table{width:100%;border-collapse:collapse;text-align:left}td,th{padding:9px 5px;border-bottom:1px solid #304557}td:last-child{overflow-wrap:anywhere;max-width:300px}input:not([type=checkbox]){display:block;width:100%;margin-top:5px}form .grid{grid-template-columns:repeat(auto-fit,minmax(220px,1fr));margin-bottom:20px}#msg{color:#ffc973;position:sticky;top:0;background:#0b1521;z-index:2}pre{line-height:1.6}#state{color:#58e4bd}button{font-weight:550}@media(max-width:600px){body{padding:10px}#slots{grid-template-columns:repeat(8,1fr)}article{padding:12px}nav{gap:4px}button{font-size:13px;padding:9px}}
#filters label{display:block;margin:16px 0 6px}textarea{width:100%;padding:10px;background:#0b1521;color:inherit;border:1px solid #33516d;border-radius:8px;resize:vertical;font:15px monospace}#filters small{display:block;margin:6px 0 12px;line-height:1.55}#example{font-size:13px;margin-top:8px}
#slotBox{margin:18px 0;padding:16px 0;border-block:1px solid #33516d}#slotKeys{display:grid;grid-template-columns:repeat(8,1fr);gap:5px;margin:12px 0}#slotKeys button{padding:10px 0}#slotKeys button:disabled{opacity:.75}.excluded{background:#465369;text-decoration:line-through}#selectionInfo{display:block;margin:10px 0}#slotBox label{display:block;margin:12px 0}
.bars{display:flex;align-items:end;gap:6px;overflow:auto;padding-top:16px}.bars>div{flex:1;min-width:30px;text-align:center;font:12px monospace}.bars small{display:block;border-top:1px solid #78a1bb;padding:6px 0}#feeds{grid-template-columns:repeat(auto-fit,minmax(230px,1fr));overflow-wrap:anywhere}#svc hr{margin:22px 0;border:1px solid #294054}
</style>
<header><div><small>ESP32　/　POCSAG 1200　/　v0.4.0</small><h1 id="title">DAPNET</h1></div><b id="state">…</b><button id="lang"></button></header>
<nav></nav><p id="msg" role="status"></p>
<section><article><div id="metrics" class="grid"></div></article>
<article><b id="slotTitle"></b><div id="slots"></div><small id="legend"></small></article>
<article><div id="system" class="grid"></div></article></section>
<section hidden><article><div class="bar"><button id="prev">←</button><span id="page"></span><button id="next">→</button><label><input id="text" type="checkbox"><span id="show"></span></label></div><table><thead id="head"></thead><tbody id="rows"></tbody></table></article></section>
<section hidden><article><form id="settings"><div class="grid" id="fields"></div><div id="slotBox"><b id="slotHeading"></b><label><input type="checkbox" id="autoSlots"> <span id="autoLabel"></span></label>
<div id="slotKeys"></div><small id="selectionInfo"></small><input type="hidden" name="slotSelection" id="slotSelection"></div><button class="on" id="save"></button> <button type="button" id="wifiOnly"></button></form></article>
<article><form id="filters"><b id="ft"></b>
<label for="rics" id="rl"></label><input id="rics" name="rics" maxlength="512" autocomplete="off">
<button id="example" type="button"></button>
<label for="block" id="bl"></label><textarea rows="3" name="block" id="block" maxlength="512" placeholder="^NAGIOS.*$"></textarea>
<small id="bh"></small>
<label for="allow" id="al"></label><textarea rows="3" name="allow" id="allow" maxlength="512" placeholder="^(G|M|2).+$"></textarea>
<small id="ah"></small><small id="fh"></small><button class="on" id="fs" disabled></button></form></article></section>
<section hidden><article class="bar"><button id="wake">OLED</button><button id="test"></button><button id="restart"></button></article>
<article><b id="otaLabel"></b><input type="file" id="file" accept=".bin"><p><button id="ota">OTA</button></p></article>
<article><b id="logTitle"></b><pre id="log"></pre></article></section>
<section hidden>
<article><b id="period"></b><p id="statHint"></p><div class="grid" id="totals"></div></article>
<article><b id="airTitle"></b><div class="bars" id="air"></div><small id="airLabel"></small></article>
<article><b id="hourTitle"></b><div class="bars" id="hourly"></div></article>
<article><b id="ricTitle"></b><table><thead><tr><th>RIC</th><th>RX</th><th>TX</th></tr></thead><tbody id="ricBody"></tbody></table></article></section>
<section hidden>
<article><div id="feeds" class="grid"></div></article>
<article><form id="message"><b id="own"></b><p><input name="text" maxlength="120" pattern="[ -~]+" required placeholder="ASCII"></p><button id="submitPage"></button></form></article>
<article><form id="svc">
<label><input name="home" type="checkbox" value="1"> Home Assistant / REST</label>
<p id="keyNote"></p><input id="apiKey" type="password" readonly autocomplete="off"><button type="button" id="showKey"></button>
<label><input name="rotate" type="checkbox" value="1"><span id="rotateLabel"></span></label>
<hr><label><input name="aprs" type="checkbox" value="1"> APRS-IS · /]</label><p id="privacy"></p>
<div class="grid">
<label>APRS CALL-SSID<input name="id" maxlength="9"></label>
<label>APRS-IS passcode<input type="password" autocomplete="new-password" name="passcode" maxlength="5"></label>
<label>Latitude °<input name="lat" inputmode="decimal"></label>
<label>Longitude °<input name="lon" inputmode="decimal"></label>
<label>Interval (min)<input type="number" min="10" max="120" name="minutes"></label></div>
<button class="on" id="saveSvc"></button></form></article></section>
<script>
const $=id=>document.getElementById(id),en=localStorage.lang==='en',L=(a,b)=>en?b:a;
document.documentElement.lang=en?'en':'cs';
let cfg,tab=0,start=0,busy=false,polling=false;
const tabs=[L('Přehled','Overview'),L('Historie','History'),L('Nastavení','Settings'),L('Servis','Service'),L('Statistiky','Statistics'),L('Služby','Integrations')];
function select(i){tab=i;nextStats=0;document.querySelectorAll('section').forEach((s,j)=>s.hidden=i!==j);document.querySelectorAll('nav button').forEach((b,j)=>b.className=i===j?'on':'');poll()}
tabs.forEach((v,i)=>{let b=document.createElement('button');b.textContent=v;b.onclick=()=>select(i);document.querySelector('nav').append(b)});
$('lang').textContent=en?'CZ':'EN';$('lang').onclick=()=>{localStorage.lang=en?'cs':'en';location.reload()};
$('legend').textContent=L('Zelená = vybráno pro TX • přeškrtnuté = vynecháno • oranžová = aktuální slot','Green = selected for TX • crossed out = excluded • orange = current slot');
$('show').textContent=L('Ukázat obsah','Show text');
$('logTitle').textContent=L('Události • sekundy od startu','Events • seconds since boot');
$('otaLabel').textContent=L('Firmware • pouze v režimu MON','Firmware • MON mode only');
$('test').textContent=L('Test na vlastní RIC','Test own RIC');
$('wake').textContent=L('Probudit OLED','Wake OLED');
$('restart').textContent='Restart';$('save').textContent=L('Uložit a restartovat','Save and restart');
const clock=t=>t?new Date(t*1000).toISOString().slice(11,19):'—';
async function get(path,opt){let r=await fetch('/'+path,opt);if(!r.ok){let v=await r.json().catch(()=>null);throw Error(typeof v==='string'?v:String(r.status))};return r.json()}
function grid(id,data){$(id).replaceChildren();for(let [name,v] of data){let d=document.createElement('div'),b=document.createElement('b'),s=document.createElement('small');s.textContent=name;b.textContent=v;d.append(s,b);$(id).append(d)}}
let grant=0,choice=0;
const digits='0123456789ABCDEF';
const listSlots=m=>[...digits].filter((_,i)=>m&(1<<i)).join('');
function previewSlots(){
 const auto=$('autoSlots').checked;
 const active=auto?grant:grant&choice;
 $('slotSelection').value=auto?'AUTO':listSlots(choice);
 [...$('slotKeys').children].forEach((b,i)=>{
   b.disabled=auto;
   const selected=!!((auto?grant:choice)&(1<<i));
   b.className=selected?'on':'';
   b.setAttribute('aria-pressed',String(selected))
 });
 $('save').disabled=!auto&&!choice;
 $('selectionInfo').textContent='DAPNET: '+(listSlots(grant)||'—')+' · TX: '+(listSlots(active)||'—')+
 (!auto&&!choice?L(' · Vyber alespoň jeden slot.',' · Select at least one slot.'):
 !grant?L(' · Čekám na přidělení.',' · Waiting for assignment.'):
 !active?L(' · Žádná shoda, vysílání bude blokováno.',' · No overlap, TX will be blocked.'):
 !auto&&(choice&~grant)?L(' · Nepřidělené sloty se nepoužijí.',' · Unassigned slots will be ignored.'):'');
}
function render(s){
grant=s.mask;previewSlots();
$('state').textContent=cfg.ap?'SETUP AP':s.active?'● TX':s.mask?'● ONLINE':s.tcp?'LOGIN':'OFFLINE';
grid('metrics',[['UTC',clock(s.ntp?s.utc:0)],['NTP',s.ntp?'OK':'WAIT'],['SX1278',s.radio?'OK':'ERR'],[L('Fronta','Queue'),s.q+' / 48'],['RX',s.rx],['TX',s.tx],[L('Filtrováno','Filtered'),s.filtered],[L('Zahozeno','Dropped'),s.drop],[L('Chyby RF','RF errors'),s.err]]);
$('slots').replaceChildren();let mask='';
for(let i=0;i<16;i++){let e=document.createElement('i');e.textContent=i.toString(16).toUpperCase();if(s.txMask&(1<<i)){e.className='on';mask+=e.textContent}else if(s.mask&(1<<i))e.className='excluded';if(s.ntp&&s.slot===i)e.classList.add('now');$('slots').append(e)}
$('slotTitle').textContent='DAPNET '+(listSlots(s.mask)||'—')+' • TX '+(mask||'—')+(s.mask&&!s.txMask?L(' • bez shody',' • no overlap'):'');
grid('system',[['IP',s.ip],['Wi-Fi',cfg.ap?'AP':s.rssi+' dBm'],[L('Kmitočet (MHz)','Frequency (MHz)'),cfg.frequency],[L('S korekcí (MHz)','Adjusted (MHz)'),((cfg.channelHz+cfg.offset)/1e6).toFixed(6)],[L('Výkon','Power'),cfg.power+' dBm'],['Uptime',Math.floor(s.up/86400)+'d '+clock(s.up%86400||86400)],['RAM',Math.floor(s.heap/1024)+' KiB']]);
$('log').textContent=s.log.map(([t,v])=>t+' s   '+v).join('\n');
$('test').disabled=!(cfg.ric&&cfg.tx&&s.txMask&&s.radio&&s.ntp&&!s.active&&s.q<48);
}
async function historyView(){
let page=start,show=$('text').checked;
let rows=await get('history?start='+page+'&text='+Number(show));
if(show!==$('text').checked||page!==start)return;
$('page').textContent=(page/10+1)+' / 10';$('prev').disabled=!page;$('next').disabled=page===90||rows.length<10;
$('rows').replaceChildren();$('head').replaceChildren();
function row(id,values,tag){let tr=document.createElement('tr');for(let v of values){let cell=document.createElement(tag);cell.textContent=v;tr.append(cell)}$(id).append(tr)}
row('head',['UTC','RIC','Fn',L('Typ','Type'),L('Délka','Length'),L('Stav','State'),...(show?[L('Zpráva','Message')]:[])],'th');
for(let r of rows){r[0]=clock(r[0]);r.splice(3,0,types[r.splice(5,1)[0]]);row('rows',r,'td')}
}
$('prev').onclick=()=>{start=Math.max(0,start-10);poll()};$('next').onclick=()=>{start=Math.min(90,start+10);poll()};$('text').onchange=()=>{$('rows').replaceChildren();poll()};
const types=en?['Other','Time','ID','DX Cluster','Personal','Local','Weather','Alert']:['Ostatní','Čas','ID','DX Cluster','Osobní','Lokální','Počasí','Alarm'];
function bars(id,values,labels){
 const max=Math.max(1,...values);$(id).replaceChildren();
 values.forEach((v,i)=>{const box=document.createElement('div'),col=document.createElement('div'),txt=document.createElement('small');
 col.style.height=(100*v/max)+'px';col.style.background='#58e4bd';box.title=labels[i]+' · '+v;txt.textContent=labels[i];
 box.append(String(v),col,txt);$(id).append(box)})
}
let nextStats=0;
async function trafficView(){
 if(Date.now()<nextStats)return;
 const t=await get('traffic');nextStats=Date.now()+5000;
 $('period').textContent=L('Posledních 24 hodin','Last 24 hours');
 $('statHint').textContent=t.available?L('Od startu • 96 intervalů po 15 minutách','Since boot • 96 intervals of 15 minutes'):L('Nedostatek RAM','Insufficient RAM');
 grid('totals',[['RX',t.rx],['TX',t.tx],[types[5],t.local],[L('Filtrováno','Filtered'),t.filtered],[L('Ztráty','Losses'),t.lost]]);
 $('airTitle').textContent=L('Vysílací čas podle slotu (s)','Airtime by slot (s)');
 $('airLabel').textContent=L('Odhad podle délky úspěšně odvysílaných rámců','Estimated from successful frame lengths');
 bars('air',t.duration.map(v=>Number((v/1000).toFixed(1))),digits);
 $('hourTitle').textContent=L('Počet TX za hodinu • nejnovější vpravo','Hourly TX count • latest on right');
 bars('hourly',t.hours,t.hours.map((_,i)=>String(i-23)+'h'));
 $('ricTitle').textContent=L('Provoz podle RIC','Traffic by RIC');
 $('ricBody').replaceChildren();
 for(const r of t.rics.sort((a,b)=>b[1]-a[1])){const tr=document.createElement('tr');for(const v of r){let td=document.createElement('td');td.textContent=v===-1?types[0]:v;tr.append(td)}$('ricBody').append(tr)}
 const age=(v,a)=>v?v+' · '+Math.floor(a/60)+' min':'—';
 grid('feeds',[[L('Skupiny DAPNET','DAPNET groups'),age(t.groups,t.groupAge)],[types[6],age(t.weather,t.weatherAge)],[types[7],age(t.alert,t.alertAge)],['APRS-IS',t.aprs===1?age(L('Odesláno','Sent'),t.last):t.aprs<0?'ERR':$('svc').elements.aprs.checked?'WAIT':'OFF']]);
}
async function initServices(){
 const o=await get('services'),f=$('svc').elements;
 for(const k of ['id','lat','lon','minutes']) f[k].value=o[k];
 for(const k of ['home','aprs']) f[k].checked=!!o[k];
 $('apiKey').value=o.key;
 $('keyNote').textContent=L('Po zapnutí a uložení se zpřístupní klíč X-Pager-Key pro místní síť.','Enable and save to get a LAN X-Pager-Key.');
 $('showKey').textContent=L('Zobrazit / skrýt klíč','Show / hide key');
 $('showKey').onclick=()=>{$('apiKey').type=$('apiKey').type==='password'?'text':'password'};
 $('rotateLabel').textContent=L(' Vyměnit klíč',' Rotate key');
 $('privacy').textContent=L('Zveřejní polohu a kmitočet na APRS-IS. Použij vlastní volné SSID a APRS passcode. Prázdný kód ponechá uložený.','Publishes coordinates and frequency on APRS-IS. Use an unused SSID and APRS passcode. Blank keeps existing code.');
 $('own').textContent=L('Zpráva na vlastní RIC ','Local message to RIC ')+(cfg.ric||'—');
 $('submitPage').textContent=L('Zařadit do fronty','Queue page');
 $('message').onsubmit=e=>{e.preventDefault();if(confirm('TX → '+cfg.ric+'?'))post('local',new URLSearchParams(new FormData(e.target)))};
 $('saveSvc').textContent=$('save').textContent;
 $('svc').onsubmit=e=>{e.preventDefault();if(confirm((f.aprs.checked?$('privacy').textContent+' ':'')+$('save').textContent+'?'))post('services',new URLSearchParams(new FormData(e.target)),true)};
}
async function poll(){if(!cfg||busy||polling)return;polling=true;try{render(await get('status'));if(tab===1)await historyView();if(tab>=4)await trafficView()}catch{$('state').textContent=L('Bez spojení','Disconnected')}finally{polling=false}}
async function post(path,body,reset=false){
if(busy)return;busy=true;$('msg').textContent='…';
try{await get(path,{method:'POST',headers:{'X-Dapnet':cfg.token},body});$('msg').textContent=reset?L('Restartuji. Ověř IP na OLED.','Restarting. Check IP on OLED.'):path==='test'?L('Test ve frontě','Test queued'):'OK';if(reset){setTimeout(()=>location.reload(),9000);return}}
catch(e){$('msg').textContent=path==='filters'?L('Filtry nebyly uloženy. Zkontroluj vzory, RIC nebo aktivní TX. ','Filters not saved. Check patterns, RIC or active TX. ')+e.message:path==='test'?L('Test odmítnut • ','Test rejected • ')+e.message:L('Akce selhala. Zkontroluj nastavení a stav TX. ','Action failed. Check settings and TX. ')+e}busy=false
}
async function init(){
cfg=await get('config');$('title').textContent=(cfg.call||'DAPNET')+' / '+(cfg.ap?'AP':cfg.tx?'TX':'MON');
$('ft').textContent=L('Filtry vysílání (TX)','Transmit filters (TX)');
$('rl').textContent=L('Blokované RIC oddělené čárkami','Blocked RICs separated by commas');
$('example').textContent=L('Vložit 7 ukázkových RIC','Insert 7 sample RICs');
$('example').onclick=()=>{if(!$('rics').value||confirm(L('Nahradit seznam RIC?','Replace RIC list?')))$('rics').value='0000008,0000200,0000208,0000216,0000224,0002504,0004512'};
$('bl').textContent=L('Blokované zprávy (vzory)','Blocked messages (patterns)');
$('bh').textContent=L('Stačí shoda s jedním vzorem. Blokace má přednost.','Any match blocks TX. Blocks take priority.');
$('al').textContent=L('Povolené zprávy (vzory)','Allowed messages (patterns)');
$('ah').textContent=L('Zpráva musí vyhovět všem zadaným vzorům. Pro alternativy použij (A|B).','All supplied patterns must match. Use (A|B) for alternatives.');
$('fh').textContent=L('Jeden regulární výraz na řádek pro celou zprávu. Rozlišují se malá a velká písmena. Řádky od # jsou komentáře. Prázdné pole nefiltruje. Limit 512 B na pole. Filtry ukládej zvlášť.','One case-sensitive expression per line, matching the entire message. # starts a comment line. Empty fields disable filtering. 512 B per field. Save filters separately.');
$('fs').textContent=L('Uložit jen filtry a restartovat','Save filters only and restart');
const rules=await get('filters');
for(const k of ['rics','block','allow'])$(k).value=rules[k];
if(!rules.valid)$('msg').textContent=L('Chyba filtrů. TX blokován do nového uložení.','Filter error. TX blocked until saved.');
$('fs').disabled=false;
$('filters').onsubmit=e=>{e.preventDefault();if(confirm($('fs').textContent+'?'))post('filters',new URLSearchParams(new FormData(e.target)),true)};
cfg.frequency=(cfg.channelHz/1e6).toFixed(6).replace(/0{1,2}$/,'');
let keep=L(' • prázdné ponechá původní',' • blank keeps existing');
for(let [k,label,type='text',min,max] of [['ssid','Wi-Fi SSID'],['pass',L('Heslo Wi-Fi','Wi-Fi password')+keep,'password'],['openWifi',L('Otevřená síť bez hesla','Open network without password'),'checkbox'],['server','DAPNET server'],['call','Callsign'],['key','AuthKey'+keep,'password'],['ric',L('Vlastní RIC (0 vypne test)','Own RIC (0 disables test)'),'number',0,2097151],['power',L('Výkon (dBm)','Power (dBm)'),'number',2,17],['frequency',L('Kmitočet POCSAG (MHz)','POCSAG frequency (MHz)')],['offset',L('Korekce (Hz)','Offset (Hz)'),'number',-3000,3000],['invert',L('Inverze bitů','Invert bits'),'checkbox'],['tx',L('Povolit vysílání','Enable TX'),'checkbox']]){
let l=document.createElement('label'),i=document.createElement('input');l.textContent=label+' ';i.name=k;i.type=type;if(type==='checkbox'){i.checked=!!cfg[k];i.value=1}else if(type==='password')i.autocomplete='new-password';else{i.value=cfg[k];i.required=true}if(type==='number'){i.min=min;i.max=max}l.append(i);$('fields').append(l)}
const fields=$('settings').elements;
$('slotHeading').textContent=L('Časové sloty pro vysílání','TX time slots');
$('autoLabel').textContent=L('Automaticky použít všechny sloty přidělené DAPNETem','Automatically use all slots assigned by DAPNET');
choice=cfg.slotSelection;
$('autoSlots').checked=!choice;
$('autoSlots').onchange=()=>{if(!choice)choice=grant;previewSlots()};
[...digits].forEach((d,i)=>{const b=document.createElement('button');b.type='button';b.textContent=d;b.onclick=()=>{choice^=1<<i;previewSlots()};$('slotKeys').append(b)});
previewSlots();
const freq=fields.frequency;
freq.inputMode='decimal';freq.maxLength=10;
const hint=document.createElement('small');freq.after(hint);
function checkFreq(){
 const hz=Math.round(Number(freq.value.replace(',','.'))*1e6)+Number(fields.offset.value);
 const ok=/^43[0-9]([.,][0-9]{1,6})?$/.test(freq.value)&&hz>=430000000&&hz<440000000;
 const err=L('Včetně korekce musí platit 430 ≤ MHz < 440. Nejvýše 6 desetinných míst.','Use 430 ≤ MHz < 440 including offset. Up to 6 decimals.');
 freq.setCustomValidity(ok?'':err);
 hint.textContent=ok?L('S korekcí ','Adjusted ')+(hz/1e6).toFixed(6)+' MHz':err;
}
freq.oninput=fields.offset.oninput=checkFreq;checkFreq();
fields.openWifi.onchange=()=>{fields.pass.disabled=fields.openWifi.checked};
function wifiValid(){
 if(!fields.openWifi.checked&&fields.ssid.value!==cfg.ssid&&!fields.pass.value){
 alert(L('Pro novou síť zadej heslo nebo vyber otevřenou síť.','Enter the new network password or select open network.'));return false}
 return true
}
$('wifiOnly').textContent=L('Uložit jen Wi-Fi a restartovat','Save Wi-Fi only and restart');
$('wifiOnly').onclick=()=>{
 const f=$('settings').elements;
 if(!wifiValid()||!f.ssid.reportValidity()||!confirm($('wifiOnly').textContent+'?'))return;
 post('wifi',new URLSearchParams({ssid:f.ssid.value,pass:f.pass.value,openWifi:Number(f.openWifi.checked)}),true)
};
$('settings').onsubmit=e=>{e.preventDefault();if(wifiValid()&&confirm($('save').textContent+'?'))post('save',new URLSearchParams(new FormData(e.target)),true)};
for(let k of ['wake','restart','test'])$(k).onclick=()=>{if(k==='wake'||confirm($(k).textContent+'?'))post(k,null,k==='restart')};
$('ota').disabled=!!cfg.tx;$('ota').onclick=()=>{let file=$('file').files[0];if(file&&confirm('OTA '+file.name+'?')){let f=new FormData();f.append('firmware',file);post('ota',f,true)}};
await initServices();select(cfg.ap?2:0);setInterval(poll,1200)
}
init().catch(()=>{$('msg').textContent=L('Obnov stránku','Reload page')})
</script></html>)PAGE";
