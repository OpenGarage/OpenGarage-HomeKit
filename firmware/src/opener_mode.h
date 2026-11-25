#pragma once
enum class OpenerMode : uint8_t { Relay=0, Security1=1, Security2=2 };
// GPIO10 is strapped low on boards with a Security+ receive circuit.
static bool hasBusReceiver;
static OpenerMode runningMode = OpenerMode::Relay;
static const char *modeName(OpenerMode mode) {
    return mode == OpenerMode::Security2 ? "s2" : mode == OpenerMode::Security1 ? "s1" : "none";
}
