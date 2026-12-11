#pragma once
#include <DNSServer.h>
#include <flash_hal.h>
#include "setup_page.h"
#include "pairing_runtime.h"
#include "pairing_ui.h"
#include <stddef.h>
#include "station_network.h"
#include "status_led.h"
#ifdef OG_SENSOR_PAGE
#include <Ticker.h>
#endif

#ifdef OG_UNIFIED
#include "pairing_partition.h"
#include "recovery_page.h"
namespace manualUpdate { static void routes(); static void cancel(); }
extern "C" void set_accessory_name(const char *name);
static void chooseAccessoryName(bool mounted) {
    char name[24];
    snprintf(name,sizeof(name),"OpenGarage-%06X",ESP.getChipId());
    if (mounted) {
        const char *path="/hk-name";
        if (SPIFFS.exists(path)) {
            File f=SPIFFS.open(path,"r");
            String saved=f ? f.readStringUntil('\n') : String();
            if (saved=="OG-Bench" || saved=="OG-Bus-Bench") saved.toCharArray(name,sizeof(name));
        } else {
            // Only migrate names for boards paired before this firmware.
            if (SPIFFS.exists(pairingSetup::path) && homekit_is_paired()) {
                uint32_t h[4];
                const bool bus=ESP.flashRead(counterSector,h,sizeof(h)) && h[0]==counterMagic && h[2]==~h[1] && h[3]==ESP.getChipId();
                snprintf(name,sizeof(name),"%s",bus ? "OG-Bus-Bench":"OG-Bench");
            }
            File f=SPIFFS.open(path,"w");
            if (f) f.print(name);
        }
    }
    set_accessory_name(name);
}
#endif
#ifdef OG_UNIFIED
static void detectBoardMode();
#endif
namespace networkSetup {
constexpr uint32_t windowMs = 30UL * 60 * 1000;
constexpr uint32_t connectMs = 45000;
#ifdef OG_SENSOR_PAGE
constexpr uint8_t relayPin = 15;
static Ticker relayRelease;
#endif
static const char *const slots[] = {"/hk-net-a", "/hk-net-b"};
static const char *const setupFlag = "/hk-wifi-setup";
struct Network {
    uint32_t generation;
    char ssid[33], pass[65], key[65];
    uint8_t reserved;
    uint32_t checksum;
};
static_assert(offsetof(Network, checksum) == 168, "network record layout");
static Network saved{}, pending{};
static int active = -1;
static bool mounted, setupMode, expired, ready, testing, restartSoon;
static uint32_t opened, attempted, completed;
static bool awaitingFinish;
static uint32_t verifiedIP;
static const char *result = "idle";
static DNSServer dns;
// Station and setup modes are separated by a restart. Share their listener.
static ESP8266WebServer &portal = stationWeb::web;

// Keep the request across restarts until both the HAP sector and the local
// files have been cleared. Keep the completion marker for older HomeKit
// builds that otherwise import stock credentials after a factory reset.
static const char resetRequest[] = "/hk-resetting";
static const char skipStockImport[] = "/hk-no-import";

static bool markFactoryReset() {
    if (SPIFFS.exists(resetRequest)) return true;
    File file = SPIFFS.open(resetRequest,"w");
    if (!file) return false;
    file.close();
    return SPIFFS.exists(resetRequest);
}

static bool finishFactoryReset() {
    const char *const ownedFiles[] = {
        slots[0], slots[1], sensorPage::slots[0], sensorPage::slots[1],
#ifdef OG_UNIFIED
        "/hk-crashes", "/hk-config-num",
#endif
        doorHistory::path, pairingSetup::path, pairingSetup::temp, setupFlag
    };
    for (const char *path : ownedFiles) {
        if (SPIFFS.exists(path) && !SPIFFS.remove(path)) return false;
    }
    if (homekit_storage_reset() != 1) return false;
    if (SPIFFS.exists(skipStockImport)) return SPIFFS.remove(resetRequest);
    return SPIFFS.rename(resetRequest,skipStockImport);
}

static bool readRecord(int slot, Network &n) {
    File f = SPIFFS.open(slots[slot], "r");
    return f && f.size() == sizeof(n) && f.read(reinterpret_cast<uint8_t*>(&n), sizeof(n)) == sizeof(n) &&
        n.checksum == crc32(&n, offsetof(Network, checksum)) && n.ssid[0] && n.key[0] &&
        !n.ssid[32] && !n.pass[64] && !n.key[64];
}
static bool store(Network n) {
    n.generation = saved.generation + 1;
    n.checksum = crc32(&n, offsetof(Network, checksum));
    const int slot = active == 0 ? 1 : 0;
    File f = SPIFFS.open(slots[slot], "w");
    if (!f || f.write(reinterpret_cast<const uint8_t*>(&n), sizeof(n)) != sizeof(n)) return false;
    f.close();
    Network check;
    if (!readRecord(slot, check) || memcmp(&check, &n, sizeof(n))) return false;
    active = slot;
    saved = n;
    return true;
}
static bool blankFilesystem() {
    const uint32_t start = FS_PHYS_ADDR;
    const uint32_t end = start + FS_PHYS_SIZE;
    uint32_t words[64];
    for (uint32_t pos = start; pos < end; pos += sizeof(words)) {
        if (!ESP.flashRead(pos, words, sizeof(words))) return false;
        for (auto word : words) if (word != 0xffffffffU) return false;
        yield();
    }
    return true;
}
static bool onAP() {
    return !expired && millis()-opened < windowMs && portal.client().localIP() == WiFi.softAPIP();
}
#ifdef OG_UNIFIED
// Bind a first-use button press to the browser that requested it.
static char recoveryTicket[33];
static uint32_t recoveryRequested;
static bool recoveryApproved, waitingSecondTap, setupRelay;
static uint32_t firstTapAt;
constexpr uint32_t doubleTapMs = 450;
static bool recoveryPending() {
    return recoveryTicket[0] && millis()-recoveryRequested < 60000;
}
static bool recoveryBusy() {
    return testing || awaitingFinish || restartSoon || maintenanceBusy();
}
static void requestRecovery() {
    if (!onAP() || active>=0 || !ready || portal.header("X-OG-Setup")!="1") { portal.send(403); return; }
    if (recoveryBusy() || recoveryPending() || millis()-opened >= windowMs-60000) { portal.send(409); return; }
    for (unsigned i=0;i<4;++i) snprintf(recoveryTicket+8*i,9,"%08lx",(unsigned long)RANDOM_REG32);
    recoveryRequested=millis(); recoveryApproved=false; waitingSecondTap=false;
    portal.sendHeader(F("Cache-Control"),F("no-store"));
    portal.send(200,F("text/plain"),recoveryTicket);
}
#endif
static void sendState() {
    if (!onAP()) { portal.send(403); return; }
    char body[224];
    const auto &settings = sensorPage::settings;
    const char *host = settings.hostname[0] ? settings.hostname : networkDefaultHostname();
    snprintf(body,sizeof(body),
             "{\"existing\":%s,\"staticIP\":%s,\"remaining\":%lu,\"status\":\"%s\","
             "\"ip\":\"%s\",\"hostname\":\"%s\",\"port\":%u}",
             active >= 0 ? "true" : "false",settings.ipv4.ip ? "true" : "false",
             (windowMs-(millis()-opened))/1000,result,
             awaitingFinish ? IPAddress(verifiedIP).toString().c_str() : "",awaitingFinish ? host : "",unsigned(settings.httpPort));
    portal.sendHeader(F("Cache-Control"),F("no-store"));
    portal.send(200,F("application/json"),body);
}
static bool validKey(const String &key) {
    if (key.length()<10 || key.length()>64 || key[0]==' ' || key[key.length()-1]==' ') return false;
    for (char c : key) if (c < 32 || c > 126) return false;
    return true;
}
static void changeKey() {
    if (active < 0 || !stationWeb::web.hasHeader("X-Device-Key") ||
        stationWeb::web.header("X-Device-Key") != saved.key) {
        portal.send(403); return;
    }
#ifdef OG_UNIFIED
    if (maintenanceBusy() || boardBusy()) { portal.send(409); return; }
#endif
    const String replacement = portal.arg("newKey");
    if (!validKey(replacement)) { portal.send(400); return; }
    if (replacement != saved.key) {
        Network next = saved;
        replacement.toCharArray(next.key, sizeof(next.key));
        if (!store(next)) { portal.send(500); return; }
        sensorPage::deviceKey = saved.key;
    }
    portal.send(204);
}
static bool configureAddress() {
    const auto &v = sensorPage::settings.ipv4;
    if (!v.ip) return WiFi.config(0U,0U,0U);
    return WiFi.config(IPAddress(v.ip),IPAddress(v.dns),IPAddress(v.gateway),IPAddress(v.mask));
}
static void connectRequest() {
    if (!onAP() || portal.header("X-OG-Setup")!="1") { portal.send(403); return; }
    const String key = portal.arg("key");
    if (active >= 0 && key != saved.key) { portal.send(403); return; }
    if (!ready) { portal.send(503); return; }
#ifdef OG_UNIFIED
    if (maintenanceBusy()) { portal.send(409); return; }
    recoveryTicket[0]=0;
#endif
    if (testing || awaitingFinish || restartSoon || millis()-opened >= windowMs-60000) { portal.send(409); return; }
    if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) { portal.send(429); return; }  // wait for the network scan
    const String ssid = portal.arg("ssid"), pass = portal.arg("pass");
    if (!ssid.length() || ssid.length()>32 || pass.length()>64 || (active<0 && !validKey(key))) {
        portal.send(400); return;
    }
    pending = {};
    ssid.toCharArray(pending.ssid,sizeof(pending.ssid));
    pass.toCharArray(pending.pass,sizeof(pending.pass));
    key.toCharArray(pending.key,sizeof(pending.key));
    WiFi.disconnect(false);
    if (!configureAddress()) { pending={}; portal.send(400); return; }
    WiFi.begin(pending.ssid,pending.pass);
    attempted = millis(); testing = true; result = "connecting";
    portal.send(202);
}
static void applyPhyMode() {
    WiFi.setPhyMode(sensorPage::settings.wifi11g ? WIFI_PHY_MODE_11G : WIFI_PHY_MODE_11N);
}
static void openWindow() {
#ifdef OG_UNIFIED
    recoveryTicket[0]=0;
    waitingSecondTap=false;
    detectBoardMode();
    setupRelay=ready && runningMode==OpenerMode::Relay;
    if (setupRelay) { digitalWrite(15,LOW); pinMode(15,OUTPUT); }
#endif
    setupMode = true; expired = false; testing = restartSoon = false;
    result = ready ? "idle" : "storage";
    WiFi.mode(WIFI_AP_STA);
    applyPhyMode();
    WiFi.disconnect(false);
    WiFi.setAutoReconnect(false);
    char name[24];
    snprintf(name,sizeof(name),"OG-HomeKit-%06X",ESP.getChipId());
    if (!WiFi.softAP(name)) { expired=true; WiFi.mode(WIFI_OFF); return; }
    opened = millis();
    dns.start(53,"*",WiFi.softAPIP());
    WiFi.scanNetworks(true);
    portal.begin();
    buttonAudio::play(og_audio::Tune::AP);
}
static bool authorizedPairing() {
    return active>=0 && (!setupMode || onAP()) && portal.hasHeader("X-Device-Key") &&
        portal.header("X-Device-Key")==saved.key;
}
static bool requestWifiSetup() {
    if (!mounted) return false;
    File flag = SPIFFS.open(setupFlag, "w");
    if (!flag) return false;
    flag.close();
    return SPIFFS.exists(setupFlag);
}
#ifdef OG_UNIFIED
static void restartController(bool wifiSetup) {
    if (!authorizedPairing()) { portal.send(403); return; }
    if (portal.arg("confirm") != (wifiSetup ? "wifi" : "reboot")) { portal.send(400); return; }
    if (stationWeb::restartPending || boardBusy() || maintenanceBusy()) { portal.send(409); return; }
    if (wifiSetup && !requestWifiSetup()) { portal.send(500); return; }
    portal.send(204);
    portal.client().flush(250);
    ESP.restart();
}
#endif
static void pairingRoutes() {
    portal.on("/pairing.js",HTTP_GET,[]{portal.send_P(200,PSTR("application/javascript"),pairingJs);});
    portal.on("/pairing",HTTP_POST,[]{
        if (!authorizedPairing()) { portal.send(403); return; }
        pairingSetup::show(portal);
    });
}
static void routes() {
#ifdef OG_UNIFIED
    manualUpdate::routes();
    portal.on("/recovery",HTTP_GET,[]{
        if (!onAP()) { portal.send(403); return; }
        portal.send_P(200,PSTR("text/html; charset=utf-8"),recoveryHtml);
    });
    portal.on("/recovery/request",HTTP_POST,requestRecovery);
#endif
    portal.on("/dhcp",HTTP_POST,[]{
        if (!authorizedPairing()) { portal.send(403); return; }
        if (testing || restartSoon || awaitingFinish || millis()-opened >= windowMs-60000) { portal.send(409); return; }
#ifdef OG_UNIFIED
        if (maintenanceBusy()) { portal.send(409); return; }
#endif
        auto next = sensorPage::settings;
        next.ipv4 = {};
        portal.send(sensorPage::saveSettings(next) ? 204 : 500);
    });
    portal.on("/finish",HTTP_POST,[]{
        if (!onAP()) { portal.send(403); return; }
        if (!awaitingFinish) { portal.send(409); return; }
        if (!portal.hasHeader("X-Device-Key") || portal.header("X-Device-Key") != pending.key) {
            portal.send(403); return;
        }
        if (WiFi.status()!=WL_CONNECTED || WiFi.SSID()!=pending.ssid || WiFi.localIP()!=IPAddress(verifiedIP)) {
            awaitingFinish=false; pending={}; result="failed"; portal.send(409); return;
        }
        if (!store(pending) || (SPIFFS.exists(setupFlag) && !SPIFFS.remove(setupFlag))) {
            portal.send(500); return;
        }
        pending = {};
        awaitingFinish=false; result="saved"; restartSoon=true; completed=millis();
        buttonAudio::play(og_audio::Tune::SETUP_SUCCESS);
        portal.send(204);
    });
    portal.collectHeaders("X-OG-Setup","X-Device-Key");
    portal.on("/",HTTP_GET,[] {
        if (!onAP()) { portal.send(403); return; }
        portal.send_P(200,PSTR("text/html; charset=utf-8"),setupHtml);
    });
    portal.on("/state",HTTP_GET,sendState);
    // One "SSID<TAB>RSSI" line per network. ?rescan=1 starts a new scan; 202 while it runs.
    portal.on("/networks",HTTP_GET,[] {
        if (!onAP()) { portal.send(403); return; }
        int n=WiFi.scanComplete();
        if (portal.hasArg("rescan") && n != WIFI_SCAN_RUNNING) {
            // A scan disconnects a station that is still joining: never overlap a connection attempt.
            if (testing || awaitingFinish || restartSoon) { portal.send(409); return; }
            n = WiFi.scanNetworks(true);
        }
        if (n == WIFI_SCAN_RUNNING) { portal.send(202); return; }
        if (n < 0) { portal.send(503); return; }  // scan failed: keep the page's current list
        String body;
        for(int i=0;i<n;i++) {
            const String ssid=WiFi.SSID(i);
            if (ssid.length() && ssid.indexOf('\n')<0 && ssid.indexOf('\r')<0 && ssid.indexOf('\t')<0)
                body += ssid+"\t"+String(WiFi.RSSI(i))+"\n";
        }
        portal.sendHeader(F("Cache-Control"),F("no-store"));
        portal.send(200,F("text/plain"),body);
    });
    portal.on("/connect",HTTP_POST,connectRequest);
    portal.onNotFound([]{
        if (!onAP()) {portal.send(403);return;}
        portal.sendHeader("Location","http://192.168.4.1/"); portal.send(302);
    });
}
static void begin() {
#ifdef OG_SENSOR_PAGE
    digitalWrite(relayPin,LOW);
    pinMode(relayPin,OUTPUT);
#endif
    statusLed::begin();
    WiFi.persistent(false);
    SPIFFSConfig cfg; cfg.setAutoFormat(false); SPIFFS.setConfig(cfg);
    mounted=SPIFFS.begin();
    if (!mounted && blankFilesystem() && SPIFFS.format()) mounted=SPIFFS.begin();
#ifdef OG_UNIFIED
    if (mounted && !pairingPartition::prepare()) { routes(); openWindow(); return; }
    chooseAccessoryName(mounted);
#endif
    if (mounted && SPIFFS.exists(resetRequest) && !finishFactoryReset()) {
        // Leave the request pending. Show the setup storage error and keep
        // the station and HomeKit services stopped until recovery succeeds.
        routes();
        openWindow();
        return;
    }
    if (mounted) {
        for(int i=0;i<2;i++){
            Network n;
            if(readRecord(i,n) && (active<0 || int32_t(n.generation-saved.generation)>0)){saved=n;active=i;}
        }
        ready=active>=0 || (!SPIFFS.exists(slots[0]) && !SPIFFS.exists(slots[1]));
        sensorPage::loadSettings();
    }
    if (active < 0 || SPIFFS.exists(setupFlag)) {
        routes();
        openWindow();
        return;
    }
    if (sensorPage::settings.hostname[0]) WiFi.hostname(sensorPage::settings.hostname);
    WiFi.mode(WIFI_STA);
    applyPhyMode();
    if (!configureAddress()) { routes(); openWindow(); return; }
    pairingRoutes();
    portal.on("/device-key", HTTP_POST, changeKey);
#ifdef OG_UNIFIED
    portal.on("/reboot", HTTP_POST, [] { restartController(false); });
    portal.on("/wifi/reset", HTTP_POST, [] { restartController(true); });
#endif
    portal.on("/pairing/reset", HTTP_POST, [] {
        if (!authorizedPairing()) { portal.send(403); return; }
#ifdef OG_UNIFIED
        if (maintenanceBusy() || boardBusy()) { portal.send(409); return; }
#endif
        if (portal.arg("confirm") != "reset") { portal.send(400); return; }
        bool resetAllowed = homekit_is_paired();
#if defined(OG_UNIFIED) || defined(OG_SENSOR_PAGE)
        resetAllowed |= pairingRecordError;
#endif
        if (stationWeb::restartPending || !resetAllowed) { portal.send(409); return; }
        if (!pairingSetup::reset()) { portal.send(500); return; }
        portal.send(204);
        portal.client().flush(250);
        ESP.restart();
    });
    sensorPage::deviceKey=saved.key;
    stationNetwork::begin();
}
static void loop(bool controlling = false) {
    const uint32_t now=millis();
    const auto gesture = readButton(now, restartSoon || stationWeb::restartPending || controlling ? 0 : 3);
    // Stock's cues: held past the Wi-Fi reset mark, steady on; past the factory reset mark, off.
    // Setup: fast blink, slow while joining a network, 2 s once the window expires.
    // Station: slow until connected, then off.
    const uint8_t held = button.stage();
    if (held >= 2) statusLed::show(now, 0, held == 2);
    else if (setupMode) statusLed::show(now, expired ? statusLed::expiredMs :
        testing || awaitingFinish || restartSoon ? statusLed::slowMs : statusLed::fastMs);
    else statusLed::show(now, WiFi.status()==WL_CONNECTED && WiFi.localIP().isSet() ? 0 : statusLed::slowMs);
#ifdef OG_UNIFIED
    if (setupMode && !restartSoon && !stationWeb::restartPending && !maintenanceBusy()) {
        if (gesture==recoveryButton::Action::Tap) {
            if (!expired && recoveryPending()) {
                // During an explicit upload request, an incomplete double-click
                // must never pulse the relay.
                if (waitingSecondTap && now-firstTapAt<=doubleTapMs) {
                    waitingSecondTap=false;
                    recoveryApproved=true;
                } else {
                    firstTapAt=now;
                    waitingSecondTap=true;
                }
            } else if (setupRelay && !digitalRead(15)) pulseRelay();
        }
    } else waitingSecondTap=false;
    if (gesture==recoveryButton::Action::Tap && !setupMode && runningMode==OpenerMode::Relay &&
        !maintenanceBusy() && !stationWeb::restartPending) {
        if (phase!=ControlPhase::Idle) finishRequest("local override");
        if (!digitalRead(15)) pulseRelay();
        return;
    }
#endif
    if (controlling) return;
#ifdef OG_SENSOR_PAGE
    if (gesture == recoveryButton::Action::Tap && !setupMode && !stationWeb::restartPending && !digitalRead(relayPin)) {
        // Release in SDK timer context even during a blocking HAP request.
        relayRelease.once_ms(1000, [] { digitalWrite(relayPin,LOW); });
        digitalWrite(relayPin,HIGH);
    }
#else
    if (gesture == recoveryButton::Action::Tap && !setupMode) localToggle();
#endif
    if (gesture == recoveryButton::Action::IP && !restartSoon && !stationWeb::restartPending) {
        if (setupMode && !expired) buttonAudio::report(WiFi.softAPIP(),now);
        else if (WiFi.status()==WL_CONNECTED) buttonAudio::report(WiFi.localIP(),now);
    }
    if (gesture == recoveryButton::Action::Factory && mounted) {
#ifdef OG_UNIFIED
        if (maintenanceBusy()) return;
#endif
        if (markFactoryReset()) ESP.restart();
        return;
    }
    if (gesture == recoveryButton::Action::Wifi) {
        if (setupMode && expired) { openWindow(); return; }
        if (!setupMode && requestWifiSetup()) ESP.restart();
    }
    if (!setupMode) {
        stationNetwork::service(saved.ssid, saved.pass, sensorPage::settings.automaticAP,
                                stationWeb::restartPending, [] {
            WiFi.mode(WIFI_OFF);
            WiFi.mode(WIFI_STA);
            applyPhyMode();
            if (sensorPage::settings.hostname[0]) WiFi.hostname(sensorPage::settings.hostname);
            WiFi.setAutoReconnect(false);
            configureAddress();
        });
        return;
    }
    if (expired) return;
    if (restartSoon && (now-completed>=2000 || now-opened>=windowMs)) ESP.restart();
    if (now-opened>=windowMs) {
#ifdef OG_UNIFIED
        manualUpdate::cancel();
#endif
        awaitingFinish=false; testing=false; pending={}; expired=true; portal.stop(); dns.stop(); WiFi.mode(WIFI_OFF); return;
    }
    dns.processNextRequest(); portal.handleClient();
    if (restartSoon) return;
    if (!testing) return;
    if (millis()-opened < windowMs && WiFi.status()==WL_CONNECTED && WiFi.SSID()==pending.ssid && WiFi.localIP()!=IPAddress()) {
        testing=false;
        verifiedIP = WiFi.localIP();
        awaitingFinish = true;
        result = "verified";
    } else if (millis()-attempted >=connectMs) {
        testing=false; pending={}; WiFi.disconnect(false); result="failed";
    }
}
}
