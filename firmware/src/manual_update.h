#pragma once
#include <Updater.h>

namespace manualUpdate {
// Leave one byte unwritten until explicit finalization. end(false) can then
// discard even a fully received image without installing it.
constexpr size_t maxBytes=0xef000;
static size_t size, received;
static uint32_t firmwareCRC, touched;
static uint8_t fields[8];
static char ticket[33];
static bool active() { return size!=0; }
static void cancel() {
    if (size) Update.end(false);
    size=received=0;
    ticket[0]=0;
}
static void tick() {
    if (active() && millis()-touched>30000) cancel();
}
static bool firstUseAP() {
    return networkSetup::setupMode && networkSetup::ready && networkSetup::active<0 && networkSetup::onAP();
}
static bool canStart() {
    if (!firstUseAP()) return networkSetup::authorizedPairing();
    return networkSetup::recoveryPending() && networkSetup::recoveryApproved &&
           stationWeb::web.header("X-OG-Setup")==networkSetup::recoveryTicket;
}
static bool session() {
    return active() && (firstUseAP() || networkSetup::authorizedPairing()) && stationWeb::web.hasArg("ticket") &&
           stationWeb::web.arg("ticket")==ticket;
}
static bool validHeader(const uint8_t *p,size_t len) {
    if (len<16 || p[0]!=0xe9 || !p[1] || p[1]>16) return false;
    uint32_t entry;
    memcpy(&entry,p+4,4);
    return entry>=0x40000000UL && entry<0x40300000UL && !(p[12]==13 && p[13]==0);
}
static void routes() {
    auto &web=stationWeb::web;
    web.on("/firmware/start",HTTP_POST,[]{
        auto &w=stationWeb::web;
        if (!canStart()) { w.send(403); return; }
        if (active() || stationWeb::restartPending || boardBusy()) { w.send(409); return; }
        if (networkSetup::setupMode && (networkSetup::recoveryBusy() ||
            millis()-networkSetup::opened >= networkSetup::windowMs-60000)) { w.send(409); return; }
        String n=w.arg("size");
        const unsigned bytes=n.toInt();
        if (String(bytes)!=n || bytes<8192 || bytes>maxBytes || ESP.getFlashChipRealSize()!=4194304UL ||
            FS_PHYS_ADDR < 0xf1000UL + ((bytes+4096UL)&~4095UL)) { w.send(400); return; }
        if (!Update.begin(bytes+1,U_FLASH)) { w.send(503); return; }
        networkSetup::recoveryTicket[0]=0;
        size=bytes; received=0; firmwareCRC=UINT32_MAX; memset(fields,0,sizeof(fields)); touched=millis();
        for (unsigned i=0;i<4;++i) snprintf(ticket+8*i,9,"%08lx",(unsigned long)RANDOM_REG32);
        w.sendHeader(F("Cache-Control"),F("no-store")); w.send(200,F("text/plain"),ticket);
    });
    web.on("/firmware/block",HTTP_POST,[]{
        auto &w=stationWeb::web;
        if (!session()) { w.send(403); return; }
        if (w.arg("offset")!=String(received)) { w.send(409); return; }
        const String &data=w.arg("plain");
        const size_t len=data.length(); auto *p=(const uint8_t*)data.c_str();
        if (!len || len>4096 || len>size-received || (!received && !validHeader(p,len))) {
            cancel(); w.send(400); return;
        }
        if (Update.write(const_cast<uint8_t*>(p),len)!=len) { cancel(); w.send(500); return; }
        // Arduino ESP8266 eboot images carry their own length and CRC, computed
        // with these two fields zeroed. Check the file itself before activation.
        constexpr size_t at=4096+16;
        size_t from=0;
        if (received<at) {
            const size_t count=std::min(len,at-received);
            firmwareCRC=crc32(p,count,firmwareCRC); from=count;
        }
        if (from<len && received+from<at+sizeof(fields)) {
            const size_t pos=received+from-at;
            const size_t n=std::min(len-from,sizeof(fields)-pos);
            memcpy(fields+pos,p+from,n);
            const uint8_t zeros[8]={};
            firmwareCRC=crc32(zeros,n,firmwareCRC); from+=n;
        }
        if (from<len) firmwareCRC=crc32(p+from,len-from,firmwareCRC);
        received+=len; touched=millis(); w.send(204);
    });
    web.on("/firmware/finish",HTTP_POST,[]{
        auto &w=stationWeb::web;
        if (!session()) { w.send(403); return; }
        uint32_t embeddedSize, expected;
        memcpy(&embeddedSize,fields,4); memcpy(&expected,fields+4,4);
        if (received!=size || size!=embeddedSize || firmwareCRC!=expected) { cancel(); w.send(400); return; }
        if (!Update.end(true)) { cancel(); w.send(500); return; }
        w.send(204); w.client().flush(250); ESP.restart();
    });
}
}
