#pragma once
#include "wifi_manager.h"
#include "wifi_selection.h"

// Selection and reconnect policy are shared with stock OpenGarage.
// This adapter runs only in configured station mode on provisioned HomeKit builds.
namespace stationNetwork {
using Scan = og_wifi::Selection::Scan;
using Action = og_wifi::Recovery::Action;
static og_wifi::Selection selection;
static og_wifi::Recovery recovery;
static Scan activeScan = Scan::NONE;
static uint32_t scanStarted;
static bool wasOnline, scanTimedOut;

inline uint32_t scans() { return selection.scans(); }
inline uint32_t roams() { return selection.roams(); }

static void begin() {
    WiFi.setAutoReconnect(false);
    WiFi.disconnect(false, false);
    recovery.start(millis());
}

static void startScan(uint32_t now, const char *ssid, Scan kind) {
    activeScan = kind;
    scanStarted = now;
    selection.begin(kind);
    const uint8_t channel = kind == Scan::CONFIRM ? selection.confirm_channel() : 0;
    WiFi.scanNetworks(true, true, channel, reinterpret_cast<uint8_t *>(const_cast<char *>(ssid)));
}

static void service(const char *ssid, const char *pass, bool enabled, bool restarting,
                    void (*restoreRadio)()) {
    if (restarting) return;
    const uint32_t now = millis();
    bool online = WiFi.status() == WL_CONNECTED && WiFi.localIP().isSet();
    if (online && !wasOnline) {
        if (selection.target.valid && !selection.target.same(WiFi.BSSID())) selection.cancel();
        selection.connected(now);
    } else if (!online && wasOnline) {
        selection.disconnected();
    }
    wasOnline = online;
    // A first Apple Home pairing can occupy the link for several seconds.
    auto *server = arduino_homekit_get_running_server();
    const bool mayRoam = server && server->paired;
    if (online && enabled && !scanTimedOut) selection.sample(now, WiFi.RSSI());

    if (activeScan != Scan::NONE) {
        const int count = WiFi.scanComplete();
        if (count == WIFI_SCAN_RUNNING && now - scanStarted < 10000) return;
        const Scan completed = activeScan;
        activeScan = Scan::NONE;
        if (count == WIFI_SCAN_RUNNING) {
            // scanDelete cannot cancel a missing SDK callback. Resume by SSID.
            restoreRadio();
            scanTimedOut = true;
            wasOnline = online = false;
            selection.disconnected();
            selection.cancel();
        } else {
            for (int i = 0; i < count; ++i) {
                if (WiFi.SSID(i) != ssid) continue;
                const auto enc = WiFi.encryptionType(i);
                if (*pass ? (enc != ENC_TYPE_CCMP && enc != ENC_TYPE_TKIP && enc != ENC_TYPE_AUTO)
                          : enc != ENC_TYPE_NONE) continue;
                og_wifi::AccessPoint ap;
                memcpy(ap.bssid, WiFi.BSSID(i), sizeof(ap.bssid));
                ap.channel = WiFi.channel(i);
                ap.rssi = WiFi.RSSI(i);
                ap.valid = true;
                selection.offer(now, ap, online ? WiFi.BSSID() : nullptr);
            }
            const bool roam = selection.finish(now, online ? WiFi.RSSI() : -127);
            if (completed != Scan::RECOVERY && (!online || !mayRoam)) {
                selection.no_candidate(now);
            } else if (roam) {
                WiFi.disconnect(false, false);
                wasOnline = online = false;
                recovery.roam(now);
            }
        }
        WiFi.scanDelete();
        if (completed == Scan::RECOVERY) recovery.scan_finished(now);
    }
    if (scanTimedOut && WiFi.scanComplete() >= 0) WiFi.scanDelete();
    const bool select = enabled && !scanTimedOut;
    switch (recovery.step(now, online, false, false, select && !selection.plain_next)) {
        case Action::SCAN:
            startScan(now, ssid, Scan::RECOVERY);
            return;
        case Action::DISCONNECT:
            selection.failed(now);
            WiFi.disconnect(false, false);
            return;
        case Action::CONNECT: {
            const auto &ap = selection.target;
            const bool targeted = select && ap.valid && !selection.plain_next;
            WiFi.disconnect(false, false);
            WiFi.begin(ssid, pass, targeted ? ap.channel : 0, targeted ? ap.bssid : nullptr);
            selection.plain_next = false;
            return;
        }
        case Action::NONE:
            break;
    }
    if (online && select) {
        const Scan due = selection.due(now, mayRoam);
        if (due != Scan::NONE) startScan(now, ssid, due);
    }
}
}
