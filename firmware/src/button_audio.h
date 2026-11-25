#pragma once
#include "recovery_button.h"
#include "warning_audio.h"

namespace buttonAudio {
constexpr uint8_t pin = 13;
static char address[16];
static uint8_t index, notes, beeps;
static uint32_t due;

struct Buzzer {
    void note(unsigned hz, unsigned duration) { tone(pin, hz, duration); }
    void silence() { noTone(pin); }
};
static Buzzer buzzer;
static og_audio::Melody<Buzzer> melody(buzzer);
static void play(og_audio::Tune tune) {
    if (!address[0] && !beeps) melody.start(millis(), tune);
}
static void cancel() {
    melody.cancel();
    if (address[0] || beeps) noTone(pin);
    address[0] = 0;
    beeps = 0;
}
static void report(IPAddress ip, uint32_t now) {
    cancel();
    if (!uint32_t(ip)) return;
    snprintf(address,sizeof(address),"%u.%u.%u.%u",ip[0],ip[1],ip[2],ip[3]);
    index = notes = 0;
    due = now;
}
static void marker(uint8_t count, uint32_t now) {
    if (address[0]) return;
    melody.cancel();
    beeps = count;
    due = now;
}
static void tick(uint32_t now) {
    melody.tick(now);
    if (int32_t(now - due) < 0) return;
    if (beeps) {
        tone(pin,2000,80);
        --beeps;
        due = now + 160;
        return;
    }
    if (!address[0]) return;
    const char digit = address[index];
    if (!digit) {
        tone(pin,1047,500);
        address[0] = 0;
    } else if (digit == '.') {
        tone(pin,523,500);
        ++index;
        due = now + 1500;
    } else {
        static constexpr uint16_t scale[] = {262,277,294,311,330,349,370,392,415,440};
        tone(pin,scale[notes++],450);
        const unsigned count = digit == '0' ? 10 : digit - '0';
        if (notes == count) {
            ++index;
            notes = 0;
            due = now + 1600;
        } else due = now + 500;
    }
}
}
