#pragma once
#include <secplus.h>
static int8_t encodeBenchQuery(uint32_t, uint64_t, uint32_t, uint8_t*);
// Adapt only garagelib's encoder call in this translation unit. The C codec
// declaration above and its implementation retain their original name.
#define encode_wireline encodeBenchQuery
#include <garagelib.cpp>
#undef encode_wireline

// The stock opener identity file and the Apple Home pairing sector are independent.
static constexpr uint32_t counterSector = 0xf0000;
static constexpr uint32_t counterMagic = 0x314b484f;
static constexpr uint32_t leaseSize = 128;
static constexpr uint32_t headerBytes = 16;
static uint32_t openerId, nextSlot, nextCode, codeLimit;
static bool counterHealthy;
#ifdef OG_UNIFIED
#include "opener_mode.h"
#include "sensor_settings.h"
#include <Ticker.h>
static SecPlus2::Garage sec2(0,5,15);
static SecPlus1::Garage sec1(5,15);
static bool dryReadingValid();
static bool dryOpen();
static Ticker relayRelease;
static uint32_t lastPulse;
static bool pulsed;
static void pulseRelay() {
    relayRelease.once_ms(1000, [] { digitalWrite(15,LOW); });
    digitalWrite(15,HIGH);
    pulsed=true; lastPulse=millis();
}
using DoorStatus = SecPlusCommon::DoorStatus;
static bool isSec2() { return runningMode == OpenerMode::Security2; }
static bool isSec1() { return runningMode == OpenerMode::Security1; }
// Expose one observed-state interface to the existing guarded command sequence.
struct GarageAdapter {
    bool status_valid() { return isSec2() ? sec2.status_valid() : isSec1() ? sec1.door_valid() : dryReadingValid(); }
    DoorStatus get_door_state() { return isSec2() ? sec2.get_door_state() : isSec1() ? sec1.get_door_state() :
        dryOpen() ? DoorStatus::OPEN : DoorStatus::CLOSED; }
    bool obstructionKnown() { return isSec2() ? sec2.status_valid() : isSec1() && sec1.obstruction_valid(); }
    bool get_obstruction_state() { return isSec2() ? sec2.get_obstruction_state() : isSec1() && sec1.get_obstruction_state(); }
    bool controls_faulted() { return isSec2() && sec2.controls_faulted(); }
    bool command_pending() { return isSec2() ? sec2.command_pending() : isSec1() ? sec1.command_pending() : digitalRead(15); }
    void request_status() { if (isSec2()) sec2.request_status(); }
    uint32_t get_expired_commands() { return isSec2() ? sec2.get_expired_commands() : isSec1() ? sec1.get_expired_commands() : 0; }
    int toggle_door() { if (isSec2()) return sec2.toggle_door(); if (isSec1()) return sec1.toggle_door(); pulseRelay(); return 0; }
    int open_door() { return isSec2() ? sec2.open_door() : toggle_door(); }
    int close_door() { return isSec2() ? sec2.close_door() : toggle_door(); }
    void loop() { if (isSec2()) sec2.loop(); else if (isSec1()) sec1.loop(); }
} opener;
#else
static SecPlus2::Garage opener(0, 5, 15);
#endif

#ifdef OG_SEC2_CONTROL
#include "opener_identity.h"
static bool identityStorageOK;
#endif
static bool reserveCodes() {
#ifdef OG_SEC2_CONTROL
    if (openerIdentity::active >= 0) return openerIdentity::reserve(nextCode,codeLimit);
#endif
    for (; nextSlot < (4096 - headerBytes) / 4; ++nextSlot) {
        uint32_t address = counterSector + headerBytes + 4 * nextSlot;
        uint32_t word;
        if (!ESP.flashRead(address, &word, 4)) return false;
        if (word != UINT32_MAX) continue;  // Includes interrupted reservations.
        word = 0;
        if (!ESP.flashWrite(address, &word, 4) ||
            !ESP.flashRead(address, &word, 4) || word != 0) return false;
        nextCode = nextSlot++ * leaseSize;
        codeLimit = nextCode + leaseSize;
        Serial.printf("Query counter lease %u\n", unsigned(nextSlot));
        return true;
    }
#ifdef OG_SEC2_CONTROL
    // Only an exhausted legacy journal may continue in filesystem storage.
    if (openerIdentity::persist(openerId, nextSlot * leaseSize))
        return openerIdentity::reserve(nextCode,codeLimit);
#endif
    return false;
}

// garagelib 0.1.5 owns its counter internally. Override it only at this
// bench target's encoder boundary. Only the two read-only queries may pass.
static int8_t encodeBenchQuery(uint32_t, uint64_t fixed, uint32_t data, uint8_t* packet) {
    const auto cmd = static_cast<SecPlus2::Command>(((fixed >> 24) & 0xf00) | (data & 0xff));
    bool permitted = cmd == SecPlus2::Command::GET_OPENINGS || cmd == SecPlus2::Command::GET_STATUS;
#ifdef OG_SEC2_CONTROL
    if (cmd == SecPlus2::Command::DOOR_ACTION && ((data >> 8) & 15) <= 2) permitted = true;
#endif
#ifdef OG_UNIFIED
    if ((cmd==SecPlus2::Command::LIGHT || cmd==SecPlus2::Command::LOCK) && ((data>>8)&15)<=1) permitted=true;
#endif
    if (!counterHealthy || uint32_t(fixed) != openerId ||
        !permitted) return -1;
    if (nextCode == codeLimit && !reserveCodes()) {
        counterHealthy = false;
        return -1;
    }
    return encode_wireline(nextCode++, fixed, data, packet);
}

static void monitorBegin() {
    uint32_t hdr[4];
    if (!ESP.flashRead(counterSector, hdr, sizeof(hdr))) return;
    const bool legacy = hdr[0] == counterMagic && hdr[1] && hdr[2] == ~hdr[1] && hdr[3] == ESP.getChipId();
#ifdef OG_SEC2_CONTROL
    if (hdr[0] == counterMagic && !legacy) return;
#ifdef OG_UNIFIED
    const uint32_t retiredMagic = counterMagic & ~0x01000000U;
    const bool retired = hdr[0]==retiredMagic && hdr[1] && hdr[2]==~hdr[1] && hdr[3]==ESP.getChipId();
    openerIdentity::legacyId = (legacy || retired) ? hdr[1] : 0;
#else
    openerIdentity::legacyId = legacy ? hdr[1] : 0;
#endif
    if (!openerIdentity::load()) return;
#ifdef OG_UNIFIED
    if (retired && openerIdentity::active < 0) return;
    if (legacy && openerIdentity::active < 0) {
        // Move only forward. A partially programmed legacy lease is consumed.
        uint32_t floor=0, words[32];
        for (size_t pos=headerBytes;pos<4096;pos+=sizeof(words)) {
            const size_t bytes=std::min(sizeof(words),size_t(4096-pos));
            if (!ESP.flashRead(counterSector+pos,words,bytes)) return;
            for (size_t i=0;i<bytes/4;++i)
                if (words[i]!=UINT32_MAX) floor=((pos-headerBytes)/4+i+1)*leaseSize;
        }
        if (!openerIdentity::persist(hdr[1],floor)) return;
    }
    // No older raw-journal reader may issue a code after the handoff.
    if (legacy) {
        uint32_t seal=retiredMagic, verified=0;
        if (!ESP.flashWrite(counterSector,&seal,sizeof(seal)) ||
            !ESP.flashRead(counterSector,&verified,sizeof(verified)) || verified!=seal) return;
    }
#endif
    if (!legacy && openerIdentity::active < 0 && !openerIdentity::generate()) return;
    identityStorageOK = true;
    openerId = openerIdentity::active >= 0 ? openerIdentity::saved.id : hdr[1];
#else
    if (!legacy) return;
    openerId = hdr[1];
#endif
#ifdef OG_UNIFIED
    auto &transport = sec2;
#else
    auto &transport = opener;
#endif
    if (!reserveCodes() || !transport.set_client_id(openerId)) return;
    counterHealthy = true;
    transport.begin();
    transport.reset_state();
}

static void markUnknown(homekit_characteristic_t &ch) {
    if (ch.value.is_null) return;
    ch.value.is_null = true;
    if (started) homekit_characteristic_notify(&ch, ch.value);
}

#ifdef OG_SEC2_CONTROL
#ifdef OG_UNIFIED
#include "station_web.h"
static bool boardBusy();
static bool maintenanceBusy();
static bool accessoryCommandBusy();
#endif
#include "door_control.h"
#ifdef OG_UNIFIED
#include "auxiliary.h"
#endif
#endif

// In relay mode the accessory has no obstruction input. HomeKit requires
// a Boolean for this characteristic. A false report is never a command guard.
static void reportUnavailableObstruction() {
#ifdef OG_UNIFIED
    if (runningMode == OpenerMode::Relay) {
        setState(obstruction, false);
        return;
    }
#endif
    markUnknown(obstruction);
}

static void monitorBus() {
#ifdef OG_SEC2_SOAK
    static uint32_t previousService = micros(), maxGapUs;
    const uint32_t service = micros();
    maxGapUs = std::max(maxGapUs, uint32_t(service - previousService));
    previousService = service;
#endif
    opener.loop();
#ifdef OG_SEC2_CONTROL
    serviceControl();
#endif
    if (!counterHealthy || !opener.status_valid()) {
        markUnknown(current);
        markUnknown(target);
        reportUnavailableObstruction();
    } else {
        const auto state = static_cast<uint8_t>(opener.get_door_state());
        static constexpr uint8_t hapState[] = {0, 0, 1, 4, 2, 3};
        if (state >= 1 && state <= 5) {
            setState(current, hapState[state]);
            bool followObserved = true;
#ifdef OG_SEC2_CONTROL
            followObserved = phase == ControlPhase::Idle;
#endif
            if (followObserved && state != 3) setState(target, state == 2 || state == 5);
#ifdef OG_UNIFIED
            if (!opener.obstructionKnown()) reportUnavailableObstruction();
            else
#endif
            setState(obstruction, opener.get_obstruction_state());
        }
    }
#ifndef OG_UNIFIED
    static uint32_t last;
    if (millis() - last >= 3000) {
        Serial.printf("QUERY lease=%u encoded=%u age=%u failures=%u door=%u heap=%u\n",
                      nextSlot, nextCode, opener.get_status_age(), opener.get_query_failures(),
                      unsigned(opener.get_door_state()), ESP.getFreeHeap());
#ifdef OG_SEC2_SOAK
        Serial.printf("SOAK uptime=%u clients=%d heap=%u block=%u stack=%u gap_us=%u failures=%u writes_failed=%u expired=%u age=%u door=%u\n",
                      millis(), started ? arduino_homekit_connected_clients_count() : 0,
                      ESP.getFreeHeap(), ESP.getMaxFreeBlockSize(), ESP.getFreeContStack(), maxGapUs,
                      opener.get_query_failures(), opener.get_write_failures(), opener.get_expired_commands(),
                      opener.get_status_age(), unsigned(opener.get_door_state()));
        maxGapUs = 0;
#endif
        last = millis();
    }
#endif
}
