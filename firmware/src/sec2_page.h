#pragma once
#include "station_web.h"
#include "sensor_settings.h"
#include "door_history.h"

namespace sec2Page {
using stationWeb::web;
static void beginWeb() {
    web.collectHeaders("X-Device-Key");
    web.on("/readings",HTTP_GET,[] {
        static const char *const states[] = {"Open","Closed","Opening","Closing","Stopped"};
        const auto state = current.value.uint8_value;
        const bool valid = counterHealthy && opener.status_valid() && !current.value.is_null && state < 5;
        char body[96];
        snprintf(body,sizeof(body),"{\"valid\":%s,\"door\":\"%s\",\"paired\":%s}",
                 valid ? "true" : "false",valid ? states[state] : "Unknown",homekit_is_paired() ? "true" : "false");
        web.sendHeader(F("Cache-Control"),F("no-store"));
        web.send(200,F("application/json"),body);
    });
    web.on("/",HTTP_GET,[] {
        web.send_P(200,PSTR("text/html; charset=utf-8"),PSTR(R"HTML(<!doctype html>
<html lang="en"><meta name="viewport" content="width=device-width, initial-scale=1"><title>OpenGarage</title>
<style>body{font:1rem system-ui;max-width:32rem;margin:2rem auto;padding:0 1rem}input,button{font:inherit;padding:.4rem}#error{color:#a00}</style>
<h1>OpenGarage</h1><p>Door: <strong id="door">Checking…</strong></p><p id="status"></p>
<form id="pair" hidden><label>Device key <input id="key" type="password" autocomplete="current-password"></label>
<button>Add to Apple Home</button></form><p role="alert" id="error"></p><div id="qr"></div>
<script src="/pairing.js"></script><script>
const el=id=>document.getElementById(id);
async function refresh(){try{const r=await fetch('/readings',{cache:'no-store'});if(!r.ok)throw Error();
const s=await r.json();el('door').textContent=s.door;el('status').textContent=s.paired?'Paired with Apple Home':'Ready to pair';
el('pair').hidden=s.paired;if(s.paired){el('qr').replaceChildren();el('key').value='';el('error').textContent=''}}
catch{el('door').textContent='Unavailable'}finally{setTimeout(refresh,3000)}}refresh();
el('pair').onsubmit=async e=>{e.preventDefault();el('error').textContent='';try{await revealPairing(el('key').value,el('qr'))}
catch(err){el('error').textContent=err.message}};
</script></html>)HTML"));
    });
    web.begin(sensorPage::settings.httpPort);
}
}
