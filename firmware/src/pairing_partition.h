#pragma once

// Stock's manual uploader can stage immediately after its running application.
// 0x1fe000 is beyond two 0xff000 application slots. The core's top-down
// uploader stages above 0x200000 for supported images on the 4M/1M layout.
extern "C" uint32_t _EEPROM_start;
namespace pairingPartition {
constexpr uint32_t previous = 0xef000;
constexpr size_t sectorSize = 4096;
static bool prepare() {
    if (SPIFFS.exists("/hk-hap-moved")) return true;
    const uint32_t destination = uintptr_t(&_EEPROM_start) - 0x40200000;
    if (ESP.getFlashChipRealSize()!=4*1024*1024 || destination==previous) return false;
    uint32_t magic;
    if (!ESP.flashRead(previous,&magic,sizeof(magic))) return false;
    const bool migrate = SPIFFS.exists(pairingSetup::path) && !memcmp(&magic,"HAP",4);
    // The destination is assigned to this firmware. Retry from the original
    // sector on power loss until the entire copy is verified and marked.
    if (!ESP.flashEraseSector(destination/sectorSize)) return false;
    uint32_t data[32], check[32];
    for (size_t offset=0;offset<sectorSize;offset+=sizeof(data)) {
        if (migrate) {
            if (!ESP.flashRead(previous+offset,data,sizeof(data)) ||
                !ESP.flashWrite(destination+offset,data,sizeof(data))) return false;
        } else memset(data,0xff,sizeof(data));
        if (!ESP.flashRead(destination+offset,check,sizeof(check)) ||
            memcmp(check,data,sizeof(data))) return false;
    }
    File marker=SPIFFS.open("/hk-hap-moved","w");
    if (!marker) return false;
    marker.close();
    return SPIFFS.exists("/hk-hap-moved");
}
}
