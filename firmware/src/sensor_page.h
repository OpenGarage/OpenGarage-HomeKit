#pragma once
// HomeKit also exports a base64.h. Select the Arduino core API for the web server.
#include "station_web.h"
#include "settings_page.h"
#include "sensor_settings.h"
#include "distance_consensus.h"
#include <algorithm>
#include <lwip/apps/sntp.h>
#include <user_interface.h>
#include "door_history.h"

namespace stationNetwork { uint32_t scans(); uint32_t roams(); }

extern "C" {
extern homekit_characteristic_t occupancy;
const char *networkDefaultHostname(void);
void configure_parking_service(bool enabled);
}

namespace sensorPage {
using stationWeb::web;
constexpr uint8_t trig = 12, echo = 14;
static volatile uint32_t rise, duration;
static volatile bool armed, sawRise;
static uint32_t lastTrigger, lastDoorSample, lastAccepted;
static unsigned cm, doorCm;
static uint32_t echoes[7], echoAt[7];
static unsigned nextEcho, onTimeRun;
static bool hasSample, hasDoorSample;

// How long the display, history and parking sensor keep a distance after the
// newest echo that supported it. Consensus is the strict filter, Median the
// lenient one. A disconnected sensor still becomes unavailable.
static uint32_t distanceHoldMs() { return settings.consensus ? 10000 : 60000; }

static void recordEcho(uint32_t elapsed, uint32_t now) {
    // The interrupt timed this echo against micros() within ~30 ms of its
    // trigger, so reading it late does not change it. A late pass only breaks
    // the run of on-time echoes that relay door control requires.
    const bool onTime = now - lastTrigger <= 500;
    const bool valid = elapsed >= 58 && elapsed <= 29000;
    const uint32_t hold = distanceHoldMs();
    // An echo older than the hold can no longer support a distance, even
    // after a long pause in sampling.
    for (unsigned i = 0; i < 7; ++i)
        if (echoes[i] && now - echoAt[i] >= hold) echoes[i] = 0;
    echoes[nextEcho] = valid ? elapsed : 0;
    echoAt[nextEcho] = lastTrigger;  // acquisition time of this echo
    nextEcho = (nextEcho + 1) % 7;
    onTimeRun = valid && onTime ? std::min(onTimeRun + 1, 7U) : 0;

    uint32_t filtered, low = 0, high = 0;
    const unsigned count = og_filter::filter_window(echoes, settings.consensus,
        std::max(60U, settings.margin * 58U), filtered, &low, &high);
    if (count) {
        // Age the distance from the newest echo that contributed to it. A
        // missed echo must not make an older measurement look fresh.
        bool found = false;
        uint32_t newest = 0;
        for (unsigned i = 0; i < 7; ++i) {
            if (!echoes[i] || echoes[i] < low || echoes[i] > high) continue;
            if (!found || int32_t(echoAt[i] - newest) > 0) newest = echoAt[i];
            found = true;
        }
        cm = (filtered + 29) / 58;
        lastAccepted = newest;
        hasSample = true;
    }
    // Once expired, stay expired until new evidence arrives (also across a
    // 32-bit millis() wrap).
    if (hasSample && now - lastAccepted >= hold) hasSample = false;

    // Only seven consecutive valid, on-time echoes can establish or refresh
    // relay door position. That evidence still expires after 1.5 s.
    if (count == 7 && onTimeRun == 7) {
        doorCm = cm;
        lastDoorSample = lastTrigger;
        hasDoorSample = true;
    }
    if (now - lastDoorSample >= 1500) hasDoorSample = false;
}
static int vehicle = -1;
using stationWeb::restartPending;
static uint32_t savedAt;

static bool parkingEnabled() {
    return settings.showVehicle && !settings.side;
}

static void publishDoor() {
#ifdef OG_UNIFIED
    if (runningMode != OpenerMode::Relay) {
        if (!current.value.is_null) {
            const uint8_t door=current.value.uint8_value;
            if (door <= 1) doorHistory::observe(door==0,hasSample ? cm : 0);
        }
        if (parkingEnabled() && hasSample) setState(occupancy, cm <= settings.vehicleLimit);
        else markUnknown(occupancy);
        return;
    }
#endif
    if (hasDoorSample) {
        const bool open = (doorCm <= settings.doorLimit) != bool(settings.side);
        doorHistory::observe(open, hasSample ? cm : 0);
        const uint8_t endpoint = open ? 0 : 1;
        if (!open && parkingEnabled()) vehicle = hasSample ? int(cm <= settings.vehicleLimit) : -1;
        if (parkingEnabled() && !restartPending) {
            if (vehicle >= 0) setState(occupancy, vehicle);
            else if (!occupancy.value.is_null) {
                occupancy.value.is_null = true;
                if (started) homekit_characteristic_notify(&occupancy, occupancy.value);
            }
        }
        setState(current, endpoint);
#ifdef OG_UNIFIED
        if (phase==ControlPhase::Idle)
#endif
        setState(target, endpoint);
    } else {
        doorHistory::previous = -1;
        for (auto *ch : {&current, &target, &occupancy}) {
            if (ch->value.is_null) continue;
            ch->value.is_null = true;
            if (started) homekit_characteristic_notify(ch, ch->value);
        }
    }
}

static void IRAM_ATTR echoEdge() {
    if (!armed) return;
    const uint32_t now = micros();
    if (digitalRead(echo)) {
        rise = now;
        sawRise = true;
    } else if (sawRise) {
        duration = now - rise;
        armed = false;
    }
}

static bool validTimeServer(const String &name) {
    if (name.length() >= sizeof(settings.ntp)) return false;
    if (name.isEmpty()) return true;
    bool start = true;
    char last = 0;
    for (char c : name) {
        if (c == '.') {
            if (start || last == '-') return false;
            start = true;
        } else {
            if (!isalnum(static_cast<unsigned char>(c)) && (c != '-' || start)) return false;
            start = false;
        }
        last = c;
    }
    return !start && last != '-';
}

static void startClock() {
    sntp_stop();
    sntp_servermode_dhcp(0);
    for (unsigned i = 0; i < SNTP_MAX_SERVERS; ++i) {
        sntp_setservername(i, nullptr);
        sntp_setserver(i, IP_ADDR_ANY);
    }
    // lwIP retains the hostname pointer. settings.ntp lives for the whole boot.
    if (settings.ntp[0]) configTime(0, 0, settings.ntp);
    else configTime(0, 0, "time.google.com", "time.cloudflare.com", "time.windows.com");
}

static void sendSettings() {
    char body[544];
#ifdef OG_UNIFIED
    const char *mode = modeName(runningMode);
    const uint32_t id=openerId;
    const char *selectable=hasBusReceiver ? "true" : "false";
    const char *manualUpload="true";
#else
    const char *mode = "none";
    const uint32_t id=0;
    const char *selectable="false";
    const char *manualUpload="false";
#endif
    const auto &ip = settings.ipv4;
    snprintf_P(body, sizeof(body), PSTR("{\"mode\":\"%s\",\"selectable\":%s,\"manualUpload\":%s,\"openerID\":\"%lx\",\"disablePanel\":%s,\"mount\":\"%s\",\"doorLimit\":%u,\"vehicleLimit\":%u,\"showVehicle\":%s,\"filter\":\"%s\",\"margin\":%u,\"ntp\":\"%s\",\"staticIP\":%s,\"ip\":\"%s\",\"mask\":\"%s\",\"gateway\":\"%s\",\"dns\":\"%s\",\"hostname\":\"%s\",\"httpPort\":%u,\"wifi11g\":%s,\"apSelection\":\"%s\",\"generation\":%lu}"),
        mode,selectable,manualUpload,(unsigned long)id,settings.disablePanel ? "true" : "false",settings.side ? "side" : "ceiling", settings.doorLimit, settings.vehicleLimit,
        settings.showVehicle ? "true" : "false", settings.consensus ? "consensus" : "median", settings.margin, settings.ntp,
        ip.ip ? "true" : "false", (ip.ip ? IPAddress(ip.ip) : WiFi.localIP()).toString().c_str(),
        (ip.ip ? IPAddress(ip.mask) : WiFi.subnetMask()).toString().c_str(),
        (ip.ip ? IPAddress(ip.gateway) : WiFi.gatewayIP()).toString().c_str(),
        (ip.ip ? IPAddress(ip.dns) : WiFi.dnsIP()).toString().c_str(), settings.hostname, unsigned(settings.httpPort), settings.wifi11g ? "true" : "false",
        settings.automaticAP ? "automatic" : "off", settings.generation);
    web.sendHeader(F("Cache-Control"), F("no-store"));
    web.send(200, F("application/json"), body);
}

static unsigned threshold(const String &text) {
    if (text.isEmpty() || text.length() > 3) return 0;
    unsigned value = 0;
    for (char digit : text) {
        if (digit < '0' || digit > '9') return 0;
        value = value * 10 + digit - '0';
    }
    return value <= 500 ? value : 0;
}

static bool readIPv4(const char *field, uint32_t &value) {
    IPAddress ip;
    const String text = web.arg(field);
    if (!ip.fromString(text) || !ip.isV4() || text != ip.toString()) return false;
    value = ip.v4();
    return true;
}
static bool unicast(uint32_t ip) {
    const unsigned first = IPAddress(ip)[0];
    return first > 0 && first != 127 && first < 224;
}
static bool readStaticIPv4(StaticIPv4 &v) {
    if (!readIPv4("ip",v.ip) || !readIPv4("mask",v.mask) ||
        !readIPv4("gateway",v.gateway) || !readIPv4("dns",v.dns)) return false;
    const uint32_t hosts = ~ntohl(v.mask);
    const uint32_t network = v.ip & v.mask;
    const uint32_t broadcast = network | ~v.mask;
    return v.mask && hosts && !(hosts & (hosts + 1)) &&
        unicast(v.ip) && unicast(v.gateway) && unicast(v.dns) &&
        v.ip != v.gateway && network == (v.gateway & v.mask) &&
        (hosts == 1 || (v.ip != network && v.ip != broadcast &&
                        v.gateway != network && v.gateway != broadcast));
}

static bool hasDeviceKey() {
    return !deviceKey.isEmpty() && web.hasHeader("X-Device-Key") && web.header("X-Device-Key") == deviceKey;
}
static void applySettings() {
    if (!hasDeviceKey()) { web.send(403); return; }
    if (web.arg("generation") != String(settings.generation)) { web.send(409); return; }
#ifdef OG_UNIFIED
    if (maintenanceBusy() || boardBusy() || restartPending) { web.send(409); return; }
#endif
    SensorSettings next = settings;
#ifdef OG_UNIFIED
    const String mode=web.arg("mode");
    if (mode!="none" && mode!="s1" && mode!="s2") { web.send(400); return; }
    if (mode!="none" && !hasBusReceiver) { web.send(400); return; }
    next.openerMode = mode=="s2" ? 2 : mode=="s1" ? 1 : 0;
    if (web.hasArg("disablePanel")) {
        const String disabled=web.arg("disablePanel");
        if (disabled!="true" && disabled!="false") { web.send(400); return; }
        next.disablePanel=disabled=="true";
    }
    const bool protocolChanged = next.openerMode!=unsigned(runningMode) || next.disablePanel!=settings.disablePanel;
#else
    const bool protocolChanged = false;
#endif
    next.doorLimit = threshold(web.arg("doorLimit"));
    next.vehicleLimit = threshold(web.arg("vehicleLimit"));
    const String mount = web.arg("mount"), show = web.arg("showVehicle");
    if (!next.doorLimit || !next.vehicleLimit || (mount != "ceiling" && mount != "side") ||
        (show != "true" && show != "false")) { web.send(400); return; }
    if (web.hasArg("filter")) {
        const String method = web.arg("filter");
        if (method != "consensus" && method != "median") { web.send(400); return; }
        next.consensus = method == "consensus";
    }
    if (web.hasArg("margin")) {
        const String margin = web.arg("margin");
        const unsigned parsed = threshold(margin);
        if ((!parsed && margin != "0") || parsed > 100) { web.send(400); return; }
        next.margin = parsed;
    }
    next.side = mount == "side";
    next.showVehicle = show == "true";
    const bool wasEnabled = parkingEnabled();
    if (web.hasArg("ntp")) {
        const String host = web.arg("ntp");
        if (!validTimeServer(host)) { web.send(400); return; }
        host.toCharArray(next.ntp, sizeof(next.ntp));
    }
    if (web.hasArg("apSelection")) {
        const String mode = web.arg("apSelection");
        if (mode != "automatic" && mode != "off") { web.send(400); return; }
        next.automaticAP = mode == "automatic";
    }
    if (web.hasArg("wifi11g")) {
        const String mode = web.arg("wifi11g");
        if (mode != "true" && mode != "false") { web.send(400); return; }
        next.wifi11g = mode == "true";
    }
    if (web.hasArg("hostname")) {
        const String name = web.arg("hostname");
        if (name.length() >= sizeof(next.hostname) || name.indexOf('.') >= 0 || !validTimeServer(name)) {
            web.send(400); return;
        }
        name.toCharArray(next.hostname, sizeof(next.hostname));
    }
    if (web.hasArg("httpPort")) {
        const String text = web.arg("httpPort");
        if (text.isEmpty() || text.length() > 5) { web.send(400); return; }
        unsigned port = 0;
        for (char c : text) {
            if (c < '0' || c > '9') { web.send(400); return; }
            port = port * 10 + (c - '0');
        }
        if (!validHttpPort(port)) { web.send(400); return; }
        next.httpPort = port;
    }
    if (web.hasArg("staticIP")) {
        const String mode = web.arg("staticIP");
        if (mode == "false") next.ipv4 = {};
        else if (mode != "true" || !readStaticIPv4(next.ipv4)) {
            web.send(400, F("text/plain"), F("Check the static IP, subnet mask, gateway and DNS server.")); return;
        }
    }
    const bool addressChanged = memcmp(&next.ipv4, &settings.ipv4, sizeof(next.ipv4)) != 0;
    const bool portChanged = next.httpPort != settings.httpPort;
    const bool hostnameChanged = strcmp(next.hostname, settings.hostname) != 0;
    const bool radioChanged = next.wifi11g != settings.wifi11g || next.automaticAP != settings.automaticAP;
    const bool clockChanged = strcmp(next.ntp, settings.ntp) != 0;
    const bool sensorChanged = next.doorLimit != settings.doorLimit || next.vehicleLimit != settings.vehicleLimit ||
        next.side != settings.side || next.showVehicle != settings.showVehicle ||
        next.consensus != settings.consensus || next.margin != settings.margin;
    if (!saveSettings(next)) { web.send(500); return; }
    if (clockChanged) startClock();
    if (sensorChanged) {
        doorHistory::previous = -1;
        vehicle = -1;
        if (!occupancy.value.is_null) {
            occupancy.value.is_null = true;
            homekit_characteristic_notify(&occupancy, occupancy.value);
        }
    }
    if (protocolChanged || addressChanged || portChanged || hostnameChanged || radioChanged || wasEnabled != parkingEnabled()) {
        restartPending = true;
        savedAt = millis();
    }
    publishDoor();
    if (addressChanged && !settings.ipv4.ip) web.sendHeader(F("X-Controller-Host"), networkDefaultHostname());
    if (hostnameChanged || portChanged) web.sendHeader(F("X-Controller-IP"),WiFi.localIP().toString());
    sendSettings();
}

static unsigned subscriberCount(const homekit_characteristic_t &ch) {
    unsigned count = 0;
    for (auto *callback = ch.callback; callback; callback = callback->next) ++count;
    return count;
}

static void beginSensing() {
    doorHistory::begin();
    pinMode(trig, OUTPUT);
    digitalWrite(trig, LOW);
    pinMode(echo, INPUT);
    attachInterrupt(digitalPinToInterrupt(echo), echoEdge, CHANGE);
}

#ifdef OG_UNIFIED
// Bind a browser action to a recent reading. The request may wait in TCP
// while the main loop is servicing another controller's command.
static uint32_t controlStamp() {
    static const uint32_t bootOffset = RANDOM_REG32;
    return bootOffset + millis();
}
#endif

static void beginWeb() {
    startClock();
    web.on("/history", HTTP_GET, [] { doorHistory::send(web); });
    web.on("/history/clear", HTTP_POST, [] {
        if (!hasDeviceKey()) { web.send(403); return; }
        web.send(doorHistory::clear() ? 204 : 500);
    });
    web.collectHeaders("X-Device-Key");
    web.on("/subscriptions", HTTP_GET, [] {
        char body[96];
        snprintf_P(body, sizeof(body), PSTR("{\"connections\":%d,\"door\":%u,\"parking\":%u}"),
                   arduino_homekit_connected_clients_count(), subscriberCount(current), subscriberCount(occupancy));
        web.sendHeader(F("Cache-Control"), F("no-store"));
        web.send(200, F("application/json"), body);
    });
    web.on("/settings", HTTP_GET, sendSettings);
    web.on("/settings", HTTP_POST, applySettings);
    web.on("/", HTTP_GET, [] {
        web.sendHeader(F("Content-Encoding"), F("gzip"));
        web.send_P(200, PSTR("text/html; charset=utf-8"),
                   reinterpret_cast<PGM_P>(settingsPage), sizeof(settingsPage));
    });
    web.on("/readings", HTTP_GET, [] {
        char body[440];
        static const char *const names[]={"\"Open\"","\"Closed\"","\"Opening\"","\"Closing\"","\"Stopped\""};
        const bool known=!current.value.is_null && current.value.uint8_value<5;
        bool valid=hasDoorSample;
        uint32_t age=millis()-lastDoorSample;
#ifdef OG_UNIFIED
        if (isSec1() || isSec2()) {
            valid=known && opener.status_valid();
            age=isSec1() ? sec1.get_door_age() : sec2.get_status_age();
        }
#endif
        auto *server = arduino_homekit_get_running_server();
        const int used = snprintf_P(body, sizeof(body), PSTR("{\"door\":%s,\"vehicle\":%d,\"distance_cm\":%u,\"valid\":%s,\"age_ms\":%lu,\"paired\":%s,\"pairingError\":%s,\"utc\":%lu,\"wifiPhy\":%u,\"dhcp\":%s,\"apScans\":%lu,\"apRoams\":%lu,\"distanceValid\":%s,\"distanceAge_ms\":%lu}"),
                   known ? names[current.value.uint8_value] : "null",
                   occupancy.value.is_null ? -1 : int(occupancy.value.uint8_value), cm, valid ? "true" : "false", age,
                   server && server->paired ? "true" : "false", pairingRecordError ? "true" : "false",
                   (unsigned long)(time(nullptr) >= 1577836800 ? time(nullptr) : 0), unsigned(WiFi.getPhyMode()),
                   wifi_station_dhcpc_status() == DHCP_STARTED ? "true" : "false",
                   stationNetwork::scans(), stationNetwork::roams(),hasSample ? "true" : "false",
                   (unsigned long)(hasSample ? millis() - lastAccepted : 0));
        if (used <= 0 || size_t(used) >= sizeof(body)) { web.send(503); return; }
#ifdef OG_UNIFIED
        // Append to the existing response buffer to keep stack usage bounded.
        const size_t tail = used - 1;
        const bool auxKnown = auxiliary::known();
        const char *panel = isSec1() ? sec1.get_panel_description() : nullptr;
        const int extra = snprintf_P(body + tail, sizeof(body) - tail,
            PSTR(",\"stamp\":\"%08lx\",\"busy\":%s,\"toggleReady\":%s,\"light\":%s,\"lock\":%s%s%s%s}"),
            (unsigned long)controlStamp(), boardBusy() ? "true" : "false", toggleAvailable() ? "true" : "false",
            auxKnown ? (auxiliary::value(false) ? "true" : "false") : "null",
            auxKnown ? (auxiliary::value(true) ? "true" : "false") : "null",
            panel ? ",\"panelStatus\":\"" : "", panel ? panel : "", panel ? "\"" : "");
        if (extra < 0 || size_t(extra) >= sizeof(body) - tail) { web.send(503); return; }
#endif
        web.sendHeader(F("Cache-Control"), F("no-store"));
        web.send(200, F("application/json"), body);
    });
    web.begin(settings.httpPort);
}

static void sampleDoor() {
    const uint32_t now = millis();
    if (restartPending && now - savedAt >= 750) ESP.restart();
    if (now - lastTrigger >= 250) {
        noInterrupts();
        const uint32_t elapsed = duration;
        armed = false;
        duration = 0;
        sawRise = false;
        interrupts();
        recordEcho(elapsed, now);
        publishDoor();
        lastTrigger = now;
        armed = true;
        digitalWrite(trig, HIGH);
        delayMicroseconds(20);
        digitalWrite(trig, LOW);
    }
}
}
