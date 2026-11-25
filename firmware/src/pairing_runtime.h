#pragma once
#include "qrcodegen.h"
#include <storage.h>

namespace pairingSetup {
struct Credentials {
    char code[11], id[5];
    uint32_t checksum;
};
static Credentials credentials;
static bool loaded;
static const char path[] = "/hk-pair";
static const char temp[] = "/hk-pair.tmp";
static bool read(const char *name, Credentials &c) {
    File f = SPIFFS.open(name,"r");
    return f && f.size()==sizeof(c) && f.read(reinterpret_cast<uint8_t*>(&c),sizeof(c))==sizeof(c) &&
        c.checksum==crc32(&c,offsetof(Credentials,checksum)) && c.code[10]==0 && c.id[4]==0;
}
static bool load() {
    if (loaded) return true;
    if (!read(path,credentials)) {
        if (SPIFFS.exists(path)) return false;
        if (!read(temp,credentials)) {
            uint32_t n;
            do { n=RANDOM_REG32 % 100000000; }
            while (n%11111111==0 || n==12345678 || n==87654321);
            snprintf(credentials.code,sizeof(credentials.code),"%03u-%02u-%03u",n/100000,n/1000%100,n%1000);
            const char alphabet[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
            for (unsigned i=0;i<4;++i) credentials.id[i]=alphabet[RANDOM_REG32%36];
            credentials.checksum=crc32(&credentials,offsetof(Credentials,checksum));
            File f=SPIFFS.open(temp,"w");
            if (!f || f.write(reinterpret_cast<const uint8_t*>(&credentials),sizeof(credentials))!=sizeof(credentials)) return false;
            f.close();
            if (!read(temp,credentials)) return false;
        }
        if (!SPIFFS.rename(temp,path)) return false;
    }
    config.password=credentials.code;
    config.setupId=credentials.id;
    loaded=true;
    return true;
}
// Generate the replacement setup code before erasing the old HomeKit identity.
static bool reset() {
    loaded = false;
    if (SPIFFS.exists(temp) && !SPIFFS.remove(temp)) return false;
    if (SPIFFS.exists(path) && !SPIFFS.remove(path)) return false;
    return load() && homekit_storage_reset() == 1;
}

static void show(ESP8266WebServer &web) {
    web.sendHeader(F("Cache-Control"),F("no-store"));
    if (homekit_is_paired()) { web.send(409); return; }
    if (!load()) { web.send(503); return; }
    char uri[21];
    constexpr unsigned bytes=qrcodegen_BUFFER_LEN_FOR_VERSION(1);
    uint8_t qr[bytes], scratch[bytes];
    if (homekit_get_setup_uri(&config,uri,sizeof(uri)) ||
        !qrcodegen_encodeText(uri,scratch,qr,qrcodegen_Ecc_MEDIUM,1,1,qrcodegen_Mask_AUTO,false)) {
        web.send(503); return;
    }
    String json;
    if (!json.reserve(495)) { web.send(503); return; }
    json=F("{\"code\":\""); json+=credentials.code; json+=F("\",\"pixels\":\"");
    for (int y=0;y<21;++y)
        for (int x=0;x<21;++x) json+=qrcodegen_getModule(qr,x,y)?'1':'0';
    json+=F("\"}");
    web.send(200,F("application/json"),json);
}
}
