#pragma once
#include <garagelib.cpp>

// GPIO5 is the stock bus input. Never configure the adapter's transmit pin.
static SoftwareSerial monitorRx;
static SecPlus2::SecPlusReader monitorReader;
static uint32_t frames, statuses, overflows, longestGap;
static uint32_t previousService, lastReport;
static uint8_t observedDoor;

static void monitorBegin() {
    monitorRx.begin(9600, SWSERIAL_8N1, 5, -1, true);
    previousService = micros();
}

static void monitorBus() {
    const uint32_t now = micros();
    longestGap = std::max(longestGap, uint32_t(now - previousService));
    previousService = now;
    if (monitorRx.overflow()) ++overflows;
    for (int n = 0; n < 64 && monitorRx.available(); ++n) {
        const int byte = monitorRx.read();
        if (byte < 0 || !monitorReader.read_byte(byte)) continue;
        uint32_t rolling, data;
        uint64_t fixed;
        if (decode_wireline(monitorReader.get_packet(), &rolling, &fixed, &data) < 0) continue;
        ++frames;
        const auto command = ((fixed >> 24) & 0xf00) | (data & 0xff);
        const auto state = (data >> 8) & 15;
        if (command == uint16_t(SecPlus2::Command::STATUS) && state >= 1 && state <= 5) {
            ++statuses;
            observedDoor = state;
            // Protocol states 1..5: open, closed, stopped, opening, closing.
            static constexpr uint8_t hapState[] = {0, 0, 1, 4, 2, 3};
            setState(current, hapState[state]);
            if (state != 3) setState(target, state == 2 || state == 5);
            setState(obstruction, !(data & (1UL << 22)));
        }
    }
    if (millis() - lastReport >= 5000) {
        Serial.printf("MON frames=%u status=%u lastDoor=%u overflow=%u gap_us=%u heap=%u block=%u stack=%u\n",
                      frames, statuses, observedDoor, overflows, longestGap,
                      ESP.getFreeHeap(), ESP.getMaxFreeBlockSize(), ESP.getFreeContStack());
        longestGap = 0;
        lastReport = millis();
    }
}
