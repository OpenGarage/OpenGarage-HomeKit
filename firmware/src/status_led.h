#pragma once
#include <Arduino.h>

// Stock OpenGarage's status LED cues on GPIO2, without the per-reading blink.
namespace statusLed {
constexpr uint8_t pin = 2;
constexpr uint16_t fastMs = 100, slowMs = 500, expiredMs = 2000;
static bool reverse, lit;
static uint32_t toggled;

static void set(bool on) { lit = on; digitalWrite(pin, on != reverse); }

static void begin() {
    // As in stock: a pin that reads HIGH has no external LED, so drive the
    // module's active-low LED instead.
    pinMode(pin, INPUT);
    uint8_t high = 0;
    for (uint8_t i = 0; i < 7; ++i) { high += digitalRead(pin) == HIGH; delay(5); }
    reverse = high > 3;
    set(false);
    pinMode(pin, OUTPUT);
}

// Blink with the given half-period, or hold the LED steady when it is 0.
static void show(uint32_t now, uint16_t periodMs, bool steady = false) {
    if (!periodMs) { if (lit != steady) set(steady); return; }
    if (now - toggled >= periodMs) { toggled = now; set(!lit); }
}
}
