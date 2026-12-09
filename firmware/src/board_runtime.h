#pragma once
static bool boardBusy();
#include "manual_update.h"
#include "bench_health.h"
#include "hap_configuration.h"
extern "C" void configure_services(bool parking,bool bus,const char *serial, uint16_t number);
static bool boardBusy() {
    return phase!=ControlPhase::Idle || opener.command_pending() || accessoryCommandBusy();
}
static bool maintenanceBusy() { return manualUpdate::active(); }
static bool dryReadingValid() { return sensorPage::hasDoorSample && millis()-sensorPage::lastDoorSample<1500; }
static bool dryOpen() { return (sensorPage::doorCm<=sensorPage::settings.doorLimit)!=bool(sensorPage::settings.side); }
static void handleWebControl() {
    auto &web = stationWeb::web;
    if (!networkSetup::authorizedPairing()) { web.send(403); return; }
    const String stamp = web.arg("stamp");
    if (web.args() != 2 || stamp.length() != 8 ||
        strspn(stamp.c_str(), "0123456789abcdef") != 8) {
        web.send(400);
        return;
    }
    const uint32_t observed = strtoul(stamp.c_str(), nullptr, 16);
    const uint32_t now = sensorPage::controlStamp();
    if (now - observed >= 3000U) { web.send(408); return; }

    const String action = web.arg("action");
    // A browser can replay a POST on a dropped keep-alive connection.
    // Remember the accepted action throughout its stamp's validity window.
    static uint32_t lastAccepted;
    static char lastAction[10];
    if (lastAction[0] && now - lastAccepted < 3000U && now - observed >= now - lastAccepted) {
        web.send(lastAccepted == observed && action == lastAction ? 202 : 409);
        return;
    }
    int result;
    if (action == "open" || action == "close") {
        result = og_bench_target(action == "close");
    } else if (action == "toggle") {
        result = requestWebToggle();
    } else if (action == "light-on" || action == "light-off") {
        result = og_aux_write(false, action == "light-on");
    } else if (action == "lock-on" || action == "lock-off") {
        result = og_aux_write(true, action == "lock-on");
    } else {
        web.send(400);
        return;
    }
    if (result == HAPStatus_Success) {
        lastAccepted = observed;
        action.toCharArray(lastAction, sizeof(lastAction));
        web.send(202);
    }
    else if (result == HAPStatus_NoAccessoryConnection) web.send(503);
    else if (action == "close" && (isSec1() || isSec2()) && opener.get_obstruction_state())
        web.send(409, F("text/plain"), F("Close refused. Obstruction detected."));
    else if (action == "close" && isSec1() && !opener.obstructionKnown())
        web.send(409, F("text/plain"), F("Close refused. Obstruction status is unknown."));
    else web.send(409, F("text/plain"), F("Controller busy or action unavailable in the current state."));
}
static void detectBoardMode() {
    uint32_t h[4];
    const bool legacyBus=ESP.flashRead(counterSector,h,sizeof(h)) && h[0]==counterMagic && h[2]==~h[1] && h[3]==ESP.getChipId();
    const uint16_t mode=sensorPage::settings.openerMode;
    runningMode=mode<=2 ? OpenerMode(mode) : legacyBus ? OpenerMode::Security2 : OpenerMode::Relay;
    pinMode(10, INPUT_PULLUP);
    hasBusReceiver = digitalRead(10) == LOW;
    if (!hasBusReceiver) runningMode = OpenerMode::Relay;
}
static void beginBoard() {
    detectBoardMode();
    if (sensorPage::settings.openerMode>2) {
        auto migrated=sensorPage::settings;
        migrated.openerMode=unsigned(runningMode);
        if (!sensorPage::saveSettings(migrated)) return;
    }
    if (isSec2()) monitorBegin();
    else if (isSec1()) {
        sec1.begin(); sec1.set_panel_emulation_disabled(sensorPage::settings.disablePanel);
        counterHealthy=true;
    } else {
        digitalWrite(15,LOW); pinMode(15,OUTPUT); counterHealthy=true;
    }
    static char uniqueName[24];
    snprintf(uniqueName,sizeof(uniqueName),"OpenGarage-%06X",ESP.getChipId());
    const char *name=networkDefaultHostname();
    const char *serial=!strcmp(name,"OG-Bench") ? "OG-SIM-01" : !strcmp(name,"OG-Bus-Bench") ? "OG-MON-02" : uniqueName;
    const bool parking = sensorPage::parkingEnabled();
    const bool bus = runningMode != OpenerMode::Relay;
    configure_services(parking, bus, serial, hapConfiguration::number(parking, bus));
    sensorPage::beginSensing();
    manualUpdate::routes();
    auto &web=stationWeb::web;
    web.on("/control", HTTP_POST, handleWebControl);
    web.on("/diagnostics",HTTP_GET,benchHealth::serve);
    web.on("/crash",HTTP_POST,[] {
        auto &w=stationWeb::web;
        if (!networkSetup::authorizedPairing()) { w.send(403); return; }
        DebugJson json;
        json += F("{\"uptime_s\":"); json += (unsigned long)(micros64()/1000000);
        og_crash::append_json(json,0); json += '}';
        if (!json.good()) { json.discard(); w.send(503); return; }
        w.sendHeader(F("Cache-Control"),F("no-store")); w.send(200,F("application/json"),json);
    });
    web.on("/opener/identity",HTTP_POST,[]{
        auto &web=stationWeb::web;
        if (!networkSetup::authorizedPairing()) { web.send(403); return; }
        if (!isSec2() || !identityStorageOK || boardBusy() || maintenanceBusy() || stationWeb::restartPending ||
            web.arg("confirm")!="regenerate" || web.arg("previous")!=String(openerId,HEX)) { web.send(409); return; }
        counterHealthy=false;
        bool ok=openerIdentity::generate();
        web.send(ok ? 204 : 500);
        web.client().flush(250); ESP.restart();
    });
}
