#pragma once
#include <coredecls.h>

namespace sensorPage {
// Two independent bench records. Only the inactive file is rewritten.
struct StaticIPv4 {
    uint32_t ip, mask, gateway, dns;
};
struct SensorSettings {
    uint32_t generation;
    uint16_t doorLimit, vehicleLimit, side, showVehicle;
    uint16_t consensus, margin;
    char ntp[64];
    uint32_t wifi11g;
    char hostname[32];
    uint32_t httpPort;
    StaticIPv4 ipv4;
    uint32_t automaticAP;
    uint16_t openerMode, disablePanel;
    uint32_t checksum;
};
static SensorSettings settings{0, 50, 150, 0, 1, 1, 10, {}, 0, {}, 80, {}, 1, 3, 0, 0};
static const char *const slots[] = {"/hk-sensor-a", "/hk-sensor-b"};
static int activeSlot = -1;
static String deviceKey;

// TCP 5556 belongs to the pinned HomeKit server.
static bool validHttpPort(uint32_t port) {
    return port > 0 && port <= 65535 && port != 5556;
}

static bool readSlot(int slot, SensorSettings &value) {
    File f = SPIFFS.open(slots[slot], "r");
    if (!f) return false;
    // Each prior format is a prefix of this one, followed by its CRC.
    if (f.size() < sizeof(uint32_t)) return false;
    const size_t dataBytes = f.size() - sizeof(uint32_t);
    if (dataBytes != offsetof(SensorSettings, consensus) &&
        dataBytes != offsetof(SensorSettings, ntp) &&
        dataBytes != offsetof(SensorSettings, wifi11g) &&
        dataBytes != offsetof(SensorSettings, hostname) &&
        dataBytes != offsetof(SensorSettings, httpPort) &&
        dataBytes != offsetof(SensorSettings, ipv4) &&
        dataBytes != offsetof(SensorSettings, automaticAP) &&
        dataBytes != offsetof(SensorSettings, openerMode) &&
        dataBytes != offsetof(SensorSettings, checksum)) return false;
    value = {};
    value.consensus = 1;
    value.openerMode = 3; // pre-protocol settings
    value.margin = 10;
    value.httpPort = 80;
    value.automaticAP = 1;
    uint32_t storedCrc;
    if (f.read(reinterpret_cast<uint8_t*>(&value), dataBytes) != dataBytes ||
        f.read(reinterpret_cast<uint8_t*>(&storedCrc), sizeof(storedCrc)) != sizeof(storedCrc) ||
        storedCrc != crc32(&value, dataBytes) || value.ntp[sizeof(value.ntp)-1] || value.hostname[sizeof(value.hostname)-1]) return false;
    value.checksum = storedCrc;
    return value.openerMode <= 3 && value.disablePanel <= 1 && value.automaticAP <= 1 && validHttpPort(value.httpPort) && value.wifi11g <= 1 && value.consensus <= 1 && value.margin <= 100 &&
        value.doorLimit >= 1 && value.doorLimit <= 500 &&
        value.vehicleLimit >= 1 && value.vehicleLimit <= 500 &&
        value.side <= 1 && value.showVehicle <= 1;
}

static void loadSettings() {
    for (int slot = 0; slot < 2; ++slot) {
        SensorSettings candidate;
        if (readSlot(slot, candidate) && (activeSlot < 0 ||
            int32_t(candidate.generation - settings.generation) > 0)) {
            activeSlot = slot;
            settings = candidate;
        }
    }
}

static bool saveSettings(SensorSettings next) {
    if (next.openerMode == settings.openerMode && next.disablePanel == settings.disablePanel && next.automaticAP == settings.automaticAP &&
        !memcmp(&next.ipv4,&settings.ipv4,sizeof(next.ipv4)) && next.httpPort == settings.httpPort && strcmp(next.hostname, settings.hostname) == 0 && next.wifi11g == settings.wifi11g && next.doorLimit == settings.doorLimit && next.vehicleLimit == settings.vehicleLimit &&
        next.consensus == settings.consensus && next.margin == settings.margin &&
        strcmp(next.ntp, settings.ntp) == 0 && next.side == settings.side && next.showVehicle == settings.showVehicle) return true;
    const int slot = activeSlot == 0 ? 1 : 0;
    next.generation = settings.generation + 1;
    next.checksum = crc32(&next, offsetof(SensorSettings, checksum));
    File f = SPIFFS.open(slots[slot], "w");
    if (!f || f.write(reinterpret_cast<const uint8_t*>(&next), sizeof(next)) != sizeof(next)) return false;
    f.close();
    SensorSettings verified;
    if (!readSlot(slot, verified) || memcmp(&next, &verified, sizeof(next))) return false;
    settings = verified;
    activeSlot = slot;
    return true;
}
}
