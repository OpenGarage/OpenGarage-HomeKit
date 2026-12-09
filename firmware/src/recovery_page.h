#pragma once
static const char recoveryHtml[] PROGMEM = R"OG(<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Firmware recovery</title><style>[hidden]{display:none!important}body{margin:24px auto;padding:0 16px;max-width:440px;font:16px/1.45 system-ui;color:#182b3b}label,button,input{display:block;margin:10px 0;font:inherit}button,input{padding:8px}progress{display:block;width:100%;height:1rem}.error{color:#ae2025}</style>
<a href="/">Back to Wi-Fi setup</a><h1>Firmware recovery</h1>
<p>Choose an OpenGarage firmware .bin. Keep the controller powered during installation.</p>
<form><input id="image" type="file" accept=".bin" aria-label="Firmware image" required>
<label hidden id="keyLabel">Existing device key<input type="password" id="key" autocomplete="current-password"></label>
<button type="button" hidden id="request">Request button approval</button>
<button disabled id="install">Install firmware</button></form>
<progress hidden id="progress" aria-label="Firmware upload"></progress><p role="status" id="status"></p>
<script>
const el=id=>document.getElementById(id);
let existing=false, approval='';
function show(text,error=false){el('status').textContent=text;el('status').className=error?'error':'';}
async function post(url,body,headers){
 const r=await fetch(url,{method:'POST',body,headers,signal:AbortSignal.timeout(20000)});
 if(!r.ok)throw Error(r.status===403?(existing?'Check the existing device key.':'Double-click the onboard button. If approval expired, request it again.'):
 r.status===409?'Controller busy. Wait a minute and try again.':r.status===400?'Firmware image was refused. Check the file and try again.':'Upload failed ('+r.status+').');
 return r;
}
async function init(){
 try{
  const r=await fetch('/state',{cache:'no-store'});if(!r.ok)throw Error();
  existing=(await r.json()).existing;
  el('keyLabel').hidden=!existing;el('key').required=existing;
  el('request').hidden=existing;el('install').disabled=!existing;
 }catch{show('Reconnect to the OG-HomeKit setup network and reload this page.',true);}
}
el('request').onclick=async()=>{
 el('request').disabled=true;show('Requesting button approval…');
 try{
  approval=await (await post('/recovery/request',null,{'X-OG-Setup':'1'})).text();
  el('install').disabled=false;show('Double-click the onboard button, then click Install firmware within one minute.');
 }catch(e){show(e.message,true);}finally{el('request').disabled=false;}
};
document.querySelector('form').onsubmit=async event=>{
 event.preventDefault();
 const file=el('image').files[0];
 if(!file || !/\.bin$/i.test(file.name) || file.size<8192 || file.size>0xef000){show('Choose an application .bin up to 956 KiB.',true);return;}
 if(!confirm('Install '+file.name+' and restart OpenGarage?'))return;
 const headers=existing?{'X-Device-Key':el('key').value}:{'X-OG-Setup':approval};
 el('request').disabled=el('install').disabled=true;
 const progress=el('progress');
 progress.removeAttribute('value');progress.hidden=false;
 show('Starting firmware upload…');
 let finalizing=false;
 try{
  const data=new Uint8Array(await file.arrayBuffer());
  const ticket=await (await post('/firmware/start',new URLSearchParams({size:file.size}),headers)).text();
  progress.max=data.length;progress.value=0;show('Uploading 0%');
  for(let n=0;n<data.length;n+=4096){
   const block=data.subarray(n,n+4096);
   await post('/firmware/block?ticket='+ticket+'&offset='+n,block,headers);
   progress.value=n+block.length;
   show('Uploading '+Math.floor(100*progress.value/data.length)+'%');
  }
  finalizing=true;show('Upload complete. Verifying firmware…');
  await post('/firmware/finish',new URLSearchParams({ticket}),headers);
  show('Firmware installed. OpenGarage is restarting.');
 }catch(e){
  progress.hidden=true;
  show(finalizing && (e instanceof TypeError || e.name==='TimeoutError')?'Restart could not be confirmed. Check which firmware is running before retrying.':e.message,true);
  el('request').disabled=el('install').disabled=false;
 }
};
init();
</script></html>)OG";
