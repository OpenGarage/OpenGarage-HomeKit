#pragma once
static const char setupHtml[] PROGMEM = R"OG(<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>OpenGarage Wi-Fi setup</title><style>[hidden]{display:none!important}*{box-sizing:border-box}body{margin:24px auto;padding:0 16px;max-width:440px;font:16px/1.45 system-ui;color:#182b3b}h1{font-size:1.6rem}label{display:block;margin-top:12px}input,button,select{font:inherit;padding:10px;border:1px solid #879ca9;border-radius:6px}#keyHint{display:block;font-style:italic}input,select{width:100%}.row{display:flex;gap:8px}.row select{flex:1}.row button{margin:0;width:48px;padding:0;font-size:22px}small{display:block;color:#4b6170}button{margin-top:18px;background:#126696;color:white}button:disabled{opacity:.55}.error{color:#ae2025}</style>
<h1>OpenGarage Wi-Fi setup</h1><p id="time"></p><form id="form"><label for="nets">Wi-Fi network</label><div class="row"><select id="nets"><option value="">Scanning for networks…</option><option value="manual">Enter manually</option></select><button type="button" id="rescan" title="Refresh" aria-label="Refresh">&#x21BB;</button></div><small id="netStatus">Detected networks: scanning…</small><label id="manualField" hidden>Network name (SSID)<input id="ssid" maxlength="32" autocomplete="off"></label><label>Wi-Fi password<input type="password" id="pass" autocomplete="off"></label><label><span id="label">Device key</span><small id="keyHint" hidden>Use 10–64 printable ASCII characters.</small><input type="password" id="key" aria-describedby="keyHint" required></label><button type="button" id="dhcp" hidden>Restore DHCP</button><button id="go" disabled>Connect</button></form>
)OG"
#ifdef OG_UNIFIED
R"OG(<p id="recoveryLink"><a href="/recovery">Firmware recovery</a></p>)OG"
#endif
R"OG(<p role="status" id="msg"></p>
<section id="handoff" hidden><h2>Wi-Fi connected</h2>
<p>Click <strong>Finish WiFi Setup</strong> below. Once OpenGarage restarts, join your home Wi-Fi and open either address:</p>
<ul><li><a id="ipLink"></a></li><li><a id="hostLink"></a></li></ul>
<p>On the homepage, check your settings and choose <strong>Advanced → Add to Apple Home</strong> to pair.</p>
<label id="finishKeyField" hidden>Device key<input type="password" id="finishKey" autocomplete="current-password"></label>
<button id="finish" type="button">Finish WiFi Setup</button></section>
<script>
const id=x=>document.getElementById(x);
let submitted=false,existing=false,finishing=false,finished=false,misses=0;
function message(text,error=false){id('msg').textContent=text;id('msg').className=error?'error':'';}
function address(link,host,port){
 const url='http://'+host+(port===80?'':':'+port)+'/';
 link.href=url;link.textContent=url;
}
async function state(){
 if(finished)return;
 if(finishing){setTimeout(state,1000);return;}
 try{
  const r=await fetch('/state',{cache:'no-store',signal:AbortSignal.timeout?.(5000)});if(!r.ok)throw Error();
  const s=await r.json();if(finishing || finished)return;existing=s.existing;
  id('label').textContent=existing?'Existing device key':'Set device key';
  id('keyHint').hidden=existing;
  if(s.status==='idle' && (misses>=3 || submitted)){message('Ready to connect.');submitted=false;}
  misses=0;
  id('key').autocomplete=existing?'current-password':'new-password';
  id('time').textContent='Setup time remaining: '+Math.floor(s.remaining/60)+'m '+s.remaining%60+'s';
  id('dhcp').hidden=!s.staticIP || !existing;id('dhcp').disabled=s.remaining<60 || s.status==='connecting';
  const verified=s.status==='verified';
  if(verified){
   address(id('ipLink'),s.ip,s.port);address(id('hostLink'),s.hostname+'.local',s.port);
   if(id('handoff').hidden){
    id('finishKeyField').hidden=Boolean(id('key').value);
   }
   if(id('finish').disabled || id('handoff').hidden)message('');
   id('finish').disabled=false;
  }
  if(s.status==='saved'){id('finish').disabled=true;message('Restart accepted. Rejoin your home Wi-Fi.');return;}
  if(id('recoveryLink'))id('recoveryLink').hidden=verified;
  id('form').hidden=verified;id('handoff').hidden=!verified;
  id('go').disabled=s.remaining<60 || ['connecting','storage'].includes(s.status);
  if(s.status==='connecting')message('Connecting to Wi-Fi…');
  if(s.status==='failed' && submitted){message('Could not join Wi-Fi. Check the network and password.',true);submitted=false;}
  if(s.status==='storage')message('Could not read or save controller settings.',true);
 }catch{if(finishing || finished)return;id('finish').disabled=true;id('go').disabled=true;if(++misses>=3)message('Waiting for the controller’s setup page. Stay connected to the OG-HomeKit Wi-Fi network.');}
 finally{if(!finished)setTimeout(state,1000);}
}
let netNames=[],scanning=false;
function chosenSsid(){const v=id('nets').value;return v==='manual'?id('ssid').value:v.startsWith('ap')?netNames[+v.slice(2)]||'':'';}
function quality(r){return r>-50?'excellent':r>-60?'good':r>-70?'fair':'poor';}
function showNetworks(text){
 const best=new Map();
 for(const line of text.split('\n')){const [name,rssi]=line.split('\t');const r=+rssi;if(name&&Number.isFinite(r)&&!(best.get(name)>=r))best.set(name,r);}
 const list=id('nets'),previous=list.value==='manual'?'manual':chosenSsid(),sorted=[...best].sort((a,b)=>b[1]-a[1]);
 netNames=sorted.map(([n])=>n);list.textContent='';
 list.add(new Option(sorted.length?'Select a network':'No networks found',''));
 sorted.forEach(([n,r],i)=>list.add(new Option(n+' ('+r+'dBm, '+quality(r)+')','ap'+i)));
 list.add(new Option('Enter manually','manual'));
 const k=previous==='manual'?'manual':previous?netNames.indexOf(previous):-1;
 list.value=k==='manual'?'manual':k>=0?'ap'+k:'';id('manualField').hidden=list.value!=='manual';
 id('netStatus').textContent='Detected networks: '+(sorted.length||'none found');
}
async function networks(rescan,tries=0){
 scanning=true;id('rescan').disabled=true;
 try{
  const r=await fetch('/networks'+(rescan?'?rescan=1':''),{cache:'no-store',signal:AbortSignal.timeout?.(5000)});
  if(r.status===202){id('netStatus').textContent='Scanning for networks…';setTimeout(()=>networks(false,tries),1000);return;}
  if(r.status===409)id('netStatus').textContent='Wi-Fi connection attempt in progress. Try refreshing again shortly.';
  else if(r.ok)showNetworks(await r.text());
  else id('netStatus').textContent='Could not load the network list. Tap ↻ to try again.';
 }catch{if(tries<5){setTimeout(()=>networks(false,tries+1),1500);return;}id('netStatus').textContent='Could not load the network list. Tap ↻ to try again.';}
 scanning=false;id('rescan').disabled=false;
}
id('rescan').onclick=()=>networks(true);
id('nets').onchange=()=>{const m=id('nets').value==='manual';id('manualField').hidden=!m;if(m)id('ssid').focus();};
id('dhcp').onclick=async()=>{
 try{const r=await fetch('/dhcp',{method:'POST',headers:{'X-Device-Key':id('key').value}});
 message(r.ok?'DHCP restored. Connect to your Wi-Fi.':r.status===403?'Incorrect device key.':'Could not restore DHCP.',!r.ok);}
 catch{message('Could not reach setup Wi-Fi.',true);}
};
id('finish').onclick=async()=>{
 if(finishing)return;finishing=true;id('finish').disabled=true;
 const key=id('finishKeyField').hidden?id('key').value:id('finishKey').value;
 try{
  const r=await fetch('/finish',{method:'POST',signal:AbortSignal.timeout?.(5000),headers:{'X-Device-Key':key}});
  if(r.status===403){
   id('finishKeyField').hidden=false;id('finishKey').focus();throw Error('Enter the device key to restart.');
  }
  if(!r.ok)throw Error(r.status===500?'Could not save Wi-Fi settings. Try again.':'Setup is no longer waiting. Check its status.');
  finished=true;id('time').hidden=true;id('finishKeyField').hidden=true;
  message('Restart accepted. Rejoin your home Wi-Fi, then open one of the addresses below.');
 }catch(err){
  finishing=false;id('finish').disabled=false;
  message((err instanceof TypeError || err.name==='TimeoutError')?'Restart could not be confirmed. Rejoin your home Wi-Fi and try the addresses below.':err.message,true);
 }
};
id('form').onsubmit=async e=>{
 e.preventDefault();
 if(!chosenSsid()){message('Select a Wi-Fi network or enter one manually.',true);return;}
 if(scanning){message('Scanning for networks. Try again in a few seconds.',true);return;}
 id('go').disabled=true;submitted=true;message('Connecting to Wi-Fi…');
 try{
 const r=await fetch('/connect',{method:'POST',signal:AbortSignal.timeout?.(8000),headers:{'X-OG-Setup':'1'},body:new URLSearchParams({ssid:chosenSsid(),pass:id('pass').value,key:id('key').value})});
 if(r.ok)return;
 submitted=false;
 message(r.status===403?'Incorrect device key.':r.status===429?'Scanning for networks. Try again in a few seconds.':r.status===409?'Setup is busy or about to expire.':r.status===400&&!existing?'Check the network and choose a 10–64 character printable ASCII key without spaces at either end.':'Check the network settings.',true);
 }catch{message('Waiting for the controller to confirm the connection. Stay on the OG-HomeKit Wi-Fi network.');}
};state();networks();
</script></html>)OG";
