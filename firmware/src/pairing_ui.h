static const char pairingJs[] PROGMEM = R"JS(async function revealPairing(key,container,showHint=true) {
 const r=await fetch('/pairing',{method:'POST',headers:{'X-Device-Key':key},cache:'no-store'});
 if(!r.ok)throw Error(r.status===403?'Incorrect device key.':r.status===409?'Already paired with Apple Home.':'Pairing code unavailable.');
 const {code,pixels}=await r.json();
 const canvas=document.createElement('canvas');
 canvas.width=canvas.height=232;
 canvas.setAttribute('aria-label','Apple Home pairing QR code');
 const ctx=canvas.getContext('2d');
 ctx.fillStyle='white';ctx.fillRect(0,0,232,232);ctx.fillStyle='black';
 for(let i=0;i<pixels.length;i++)if(pixels[i]==='1')ctx.fillRect((i%21+4)*8,(Math.floor(i/21)+4)*8,8,8);
 const manual=document.createElement('p');manual.textContent=code;
 const hint=document.createElement('p');hint.textContent='On your home Wi-Fi, open Home → Add Accessory. Scan the code or choose More options and enter it manually.';
 container.replaceChildren(canvas,manual);
 if(showHint)container.append(hint);
 if(navigator.clipboard?.writeText){
  const copy=document.createElement('button');copy.type='button';copy.textContent='Copy code';
  copy.onclick=async()=>{try{await navigator.clipboard.writeText(code);copy.textContent='Copied';}catch{copy.textContent='Select the code above to copy';}};
  container.append(copy);
 }
}
)JS";