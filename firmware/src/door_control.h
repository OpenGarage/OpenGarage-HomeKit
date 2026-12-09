#pragma once
#include "warning_audio.h"

static og_audio::Warning<buttonAudio::Buzzer> warning(buttonAudio::buzzer);

enum class ControlPhase { Idle, Warning, Ready, Queued, Confirm, ToggleWarning, LocalReady, LocalQueued };
static ControlPhase phase = ControlPhase::Idle;
static uint8_t requested;
static SecPlusCommon::DoorStatus localOrigin, requestedOrigin;
static uint32_t acceptedAt, dueAt, expiredBefore;
static bool needsCodes() {
#ifdef OG_UNIFIED
    if (!isSec2()) return false;
#endif
    return codeLimit - nextCode < 2;
}
static bool freshForAction() {
    return counterHealthy && opener.status_valid() && !opener.controls_faulted();
}
static bool atOrigin() {
#ifdef OG_UNIFIED
    if (requested && isSec1() && !opener.obstructionKnown()) return false;
#endif
    using State = SecPlusCommon::DoorStatus;
    if (!freshForAction() || opener.get_door_state() != requestedOrigin) return false;
    if (requested && opener.get_obstruction_state()) return false;
    return requestedOrigin == (requested ? State::OPEN : State::CLOSED)
#ifdef OG_UNIFIED
        || (isSec2() && requestedOrigin == State::STOPPED)
#endif
        ;
}
#ifdef OG_UNIFIED
static bool webToggle;
static bool toggleAvailable() {
    if (phase!=ControlPhase::Idle && !(phase==ControlPhase::Confirm && runningMode==OpenerMode::Relay)) return false;
    if (stationWeb::restartPending || maintenanceBusy() || accessoryCommandBusy() || opener.command_pending() ||
        (pulsed && millis()-lastPulse<1000) || !counterHealthy) return false;
    if (runningMode==OpenerMode::Relay) return true;
    return freshForAction() && opener.get_door_state()!=SecPlusCommon::DoorStatus::UNKNOWN &&
           (opener.get_door_state()==SecPlusCommon::DoorStatus::CLOSED ||
            (opener.obstructionKnown() && !opener.get_obstruction_state()));
}
static int requestWebToggle() {
    using State=SecPlusCommon::DoorStatus;
    if (!toggleAvailable()) return HAPStatus_ResourceBusy;
    localOrigin=opener.get_door_state();
    const bool moving=runningMode!=OpenerMode::Relay && (localOrigin==State::OPENING || localOrigin==State::CLOSING);
    webToggle=true;
    acceptedAt=millis(); dueAt=acceptedAt+(moving ? 0 : 5000);
    if (!moving) { buttonAudio::cancel(); warning.start(acceptedAt,5000); }
    phase=moving ? ControlPhase::LocalReady : ControlPhase::ToggleWarning;
    return HAPStatus_Success;
}
#endif
static bool localOriginValid() {
    using State = SecPlusCommon::DoorStatus;
#ifdef OG_UNIFIED
    if (webToggle) {
        if (WiFi.status()!=WL_CONNECTED) return false;
        if (runningMode==OpenerMode::Relay) return counterHealthy;
        if (localOrigin!=State::CLOSED && !opener.obstructionKnown()) return false;
    }
#endif
    return freshForAction() && localOrigin != State::UNKNOWN && opener.get_door_state() == localOrigin &&
           (localOrigin == State::CLOSED || !opener.get_obstruction_state());
}
static void localToggle() {
    if (phase != ControlPhase::Idle || opener.command_pending()) return;
    localOrigin = opener.get_door_state();
    if (!localOriginValid()) return;
    acceptedAt = dueAt = millis();
    phase = ControlPhase::LocalReady;
}
static void finishRequest(const char *reason) {
#ifdef OG_UNIFIED
    webToggle=false;
#endif
    warning.cancel();
    Serial.printf("CONTROL %s age=%u\n", reason, millis() - acceptedAt);
    phase = ControlPhase::Idle;
}
extern "C" bool og_bench_allows_press(uint32_t now) {
    const bool allowed=uint32_t(now-dueAt)<2000 &&
        ((phase==ControlPhase::LocalQueued && localOriginValid()) || (phase==ControlPhase::Queued && atOrigin()));
#ifdef OG_UNIFIED
    if (allowed) { lastPulse=now; pulsed=true; }
#endif
    return allowed;
}
extern "C" int og_bench_target(double value) {
    using State = SecPlusCommon::DoorStatus;
#ifdef OG_UNIFIED
    if (stationWeb::restartPending || maintenanceBusy() || accessoryCommandBusy()) return HAPStatus_ResourceBusy;
#endif
    if (value != 0 && value != 1) return HAPStatus_InvalidValue;
    if (!freshForAction()) return HAPStatus_NoAccessoryConnection;
    if (phase == ControlPhase::ToggleWarning || phase == ControlPhase::LocalReady || phase == ControlPhase::LocalQueued) return HAPStatus_ResourceBusy;
    if (phase != ControlPhase::Idle) return requested == value ? HAPStatus_Success : HAPStatus_ResourceBusy;
    const State state = opener.get_door_state();
    if (value == 0 && (state == State::OPEN || state == State::OPENING)) return HAPStatus_Success;
    if (value == 1 && (state == State::CLOSED || state == State::CLOSING)) return HAPStatus_Success;
#ifdef OG_UNIFIED
    if (runningMode==OpenerMode::Relay && pulsed && millis()-lastPulse<30000) return HAPStatus_ResourceBusy;
#endif
    requested = uint8_t(value);
    requestedOrigin = state;
    if (!atOrigin() || opener.command_pending()) return HAPStatus_ResourceBusy;
    acceptedAt = millis();
    dueAt = acceptedAt + (requested ? 5000 : 0);
    if (requested) { buttonAudio::cancel(); warning.start(acceptedAt, 5000); }
    phase = requested ? ControlPhase::Warning : ControlPhase::Ready;
    setState(target, requested);
    Serial.printf("CONTROL accepted target=%u\n", unsigned(requested));
    return HAPStatus_Success;
}
static void serviceControl() {
    if (phase == ControlPhase::Idle) return;
    const uint32_t now = millis();
    if (phase == ControlPhase::ToggleWarning) {
        if (!localOriginValid() || int32_t(now-dueAt)>=2000) { finishRequest("toggle cancelled"); return; }
        if (!warning.tick(now)) return;
        phase=ControlPhase::LocalReady;
    }
    if (phase == ControlPhase::LocalQueued) {
        if (!opener.command_pending()) {
            opener.request_status();
            finishRequest(opener.get_expired_commands()==expiredBefore && !opener.controls_faulted() ?
                          "local toggle sent" : "local toggle failed");
        }
        return;
    }
    if (phase == ControlPhase::LocalReady) {
        if (!localOriginValid() || uint32_t(now - dueAt) >= 2000) { finishRequest("local toggle expired"); return; }
        if (needsCodes() && !reserveCodes()) {
            counterHealthy = false; finishRequest("counter unavailable"); return;
        }
        expiredBefore = opener.get_expired_commands();
        if (opener.toggle_door() == 0) phase = ControlPhase::LocalQueued;
        return;
    }
    if (phase == ControlPhase::Queued) {
        if (opener.command_pending()) return;
        if (opener.get_expired_commands() != expiredBefore || opener.controls_faulted()) {
            finishRequest("unsent or failed"); return;
        }
        phase = ControlPhase::Confirm;
        opener.request_status();
    }
    if (phase == ControlPhase::Confirm) {
        using State = SecPlusCommon::DoorStatus;
        const auto door = opener.get_door_state();
        if (freshForAction() && (requested ? (door == State::CLOSING || door == State::CLOSED)
                                           : (door == State::OPENING || door == State::OPEN))) {
            finishRequest("observed"); return;
        }
        #ifdef OG_UNIFIED
        const uint32_t confirmationMs = runningMode==OpenerMode::Relay ? 30000 : 5000;
#else
        const uint32_t confirmationMs = 5000;
#endif
        if (uint32_t(now - dueAt) >= confirmationMs) finishRequest("unconfirmed");
        return;
    }
    if (!atOrigin()) { finishRequest("state changed"); return; }
    if (int32_t(now - dueAt) >= 2000) { finishRequest("expired"); return; }
    if (phase == ControlPhase::Warning) {
        if (!warning.tick(now)) return;
        phase = ControlPhase::Ready;
    }
    // Reserve both codes before building the press/release pair.
    if (needsCodes() && !reserveCodes()) {
        counterHealthy = false;
        finishRequest("counter unavailable"); return;
    }
    expiredBefore = opener.get_expired_commands();
    if ((requested ? opener.close_door() : opener.open_door()) == 0) {
        phase = ControlPhase::Queued;
        Serial.printf("CONTROL queued age=%u\n", now - acceptedAt);
    }
}
