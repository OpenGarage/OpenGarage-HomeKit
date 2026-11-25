#pragma once
#include <time.h>

namespace doorHistory {
constexpr unsigned capacity = 100;
static const char path[] = "/hk-door-log";
struct Event {
    uint32_t sequence, utc, uptime;
    uint16_t cm, open;
    uint32_t checksum;
};
static uint32_t sequence;
static unsigned nextSlot;
static int previous = -1;
static bool writeFailed;
static bool valid(const Event &e) {
    return e.open <= 1 && e.checksum == crc32(&e, offsetof(Event, checksum));
}
static bool readAt(File &file, unsigned slot, Event &e) {
    return file.seek(slot * sizeof(e)) &&
        file.read(reinterpret_cast<uint8_t*>(&e), sizeof(e)) == sizeof(e) && valid(e);
}
static void begin() {
    File file = SPIFFS.open(path, "r");
    if (!file) return;
    bool found = false;
    for (unsigned i = 0; i < capacity && i < file.size()/sizeof(Event); ++i) {
        Event e;
        if (readAt(file, i, e) && (!found || int32_t(e.sequence - sequence) > 0)) {
            sequence = e.sequence;
            nextSlot = (i + 1) % capacity;
            found = true;
        }
    }
}
// Append while growing, including when an older 64-slot file has wrapped.
static unsigned writeSlot(File &file) {
    const unsigned slots = file.size()/sizeof(Event);
    if (slots < capacity) return slots;
    for (unsigned n = 0; n < capacity; ++n) {
        const unsigned i = (nextSlot + n) % capacity;
        Event e;
        if (!readAt(file, i, e) || sequence - e.sequence >= capacity - 1) return i;
    }
    return nextSlot;
}
static void observe(bool open, unsigned cm) {
    const int last = previous;
    previous = open;
    if (last < 0 || last == previous) return;
    const time_t now = time(nullptr);
    Event e{sequence + 1, now >= 1577836800 ? uint32_t(now) : 0,
            uint32_t(micros64()/1000000), uint16_t(cm), uint16_t(open), 0};
    e.checksum = crc32(&e, offsetof(Event, checksum));
    File file = SPIFFS.open(path, SPIFFS.exists(path) ? "r+" : "w+");
    const unsigned slot = file ? writeSlot(file) : 0;
    writeFailed = !file || !file.seek(slot * sizeof(e)) ||
        file.write(reinterpret_cast<const uint8_t*>(&e), sizeof(e)) != sizeof(e);
    if (!writeFailed) {
        sequence = e.sequence;
        nextSlot = (slot + 1) % capacity;
    }
}
static bool clear() {
    if (SPIFFS.exists(path) && !SPIFFS.remove(path)) return false;
    sequence = 0;
    nextSlot = 0;
    writeFailed = false;
    // Keep the last observed door state so the next transition is recorded.
    return true;
}
static void send(ESP8266WebServer &web) {
    File file = SPIFFS.open(path, "r");
    if (!file && SPIFFS.exists(path)) { web.send(503); return; }
    web.sendHeader(F("Cache-Control"), F("no-store"));
    web.setContentLength(CONTENT_LENGTH_UNKNOWN);
    web.send(200, "application/json", "");
    web.sendContent(writeFailed ? "{\"writeFailed\":true,\"events\":[" : "{\"writeFailed\":false,\"events\":[");
    bool first = true;
    unsigned slots = file ? file.size()/sizeof(Event) : 0;
    char row[72];
    // Sequence numbers keep events ordered across boots, clock corrections and
    // changes to capacity. Zero marks a missing slot in this one-based index.
    uint8_t slotByAge[capacity]{};
    Event e;
    for (unsigned i = 0; i < slots && i < capacity; ++i) {
        if (!readAt(file, i, e)) continue;
        const uint32_t age = sequence - e.sequence;
        if (age < capacity) slotByAge[age] = i + 1;
    }
    for (auto slot : slotByAge) {
        if (!slot || !readAt(file, slot - 1, e)) continue;
        snprintf(row,sizeof(row),"%s[%lu,%lu,%u,%u]", first ? "" : ",",
                 (unsigned long)e.utc,(unsigned long)e.uptime,e.open,e.cm);
        web.sendContent(row);
        first = false;
    }
    web.sendContent("]}");
    web.sendContent("");
}
}
