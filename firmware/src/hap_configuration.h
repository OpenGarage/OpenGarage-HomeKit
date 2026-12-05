#pragma once
#include <FS.h>

// The ESP8266 image builder embeds this checksum in flash.
extern "C" uint32_t __crc_val;

namespace hapConfiguration {
struct Record {
    uint32_t image;
    uint16_t number;
    uint8_t services;
    uint8_t format;
};

static uint16_t number(bool parking, bool bus) {
    constexpr char path[] = "/hk-config-num";
    const uint8_t services = uint8_t(parking) | (uint8_t(bus) << 1);
    Record old{};
    File file = SPIFFS.open(path, "r");
    const bool valid = file && file.size() == sizeof(old) &&
        file.read(reinterpret_cast<uint8_t*>(&old), sizeof(old)) == sizeof(old) &&
        old.format == 1 && old.number != 0 && old.services <= 3;
    file.close();
    if (valid && old.image == __crc_val && old.services == services) return old.number;

    // Start beyond the configuration numbers used by the early bench images.
    const uint16_t next = !valid ? 34 : old.number == UINT16_MAX ? 1 : old.number + 1;
    const Record record{__crc_val, next, services, 1};
    file = SPIFFS.open(path, "w");
    if (!file || file.write(reinterpret_cast<const uint8_t*>(&record), sizeof(record)) != sizeof(record)) {
        Serial.println(F("Could not save HomeKit configuration number"));
    }
    file.close();
    return next;
}
}
