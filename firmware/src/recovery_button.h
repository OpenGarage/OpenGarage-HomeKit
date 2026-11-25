#pragma once
#include <stdint.h>

namespace recoveryButton {
enum class Action { None, Tap, IP, Wifi, Factory };

class Hold {
    bool armed = false, pressed = false, interrupted = false;
    uint32_t start = 0, lastLow = 0;
public:
    uint8_t stage() const {
        if (!pressed || interrupted) return 0;
        const uint32_t held = lastLow - start;
        return held > 9500 ? 3 : held > 4500 ? 2 : held > 800 ? 1 : 0;
    }
    Action sample(bool low, uint32_t now) {
        // Ignore the tail of a hold that began before boot.
        if (!armed) { armed = !low; return Action::None; }
        if (!pressed) {
            if (low) {
                pressed = true;
                interrupted = false;
                start = lastLow = now;
            }
            return Action::None;
        }
        // A blocking pairing or network call can hide a release. Never infer a
        // destructive gesture from the time spent inside such a call.
        if (now - lastLow > 1000) interrupted = true;
        if (low) {
            lastLow = now;
            return Action::None;
        }
        pressed = false;
        if (interrupted) return Action::None;
        if (lastLow - start > 9500) return Action::Factory;
        const uint32_t elapsed = now - start;
        if (elapsed > 4500 && elapsed <= 9500) return Action::Wifi;
        if (elapsed > 800 && elapsed <= 4500) return Action::IP;
        if (elapsed <= 800 && lastLow - start > 50) return Action::Tap;
        return Action::None;
    }
};
}
