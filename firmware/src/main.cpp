#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <FS.h>
#include <arduino_homekit_server.h>
#ifdef OG_UNIFIED
#include "crash_diagnostics.h"
#endif


extern "C" {
extern homekit_server_config_t config;
extern homekit_characteristic_t current, target, obstruction;
}


static bool started;
#if defined(OG_UNIFIED) || defined(OG_SENSOR_PAGE)
static bool stationWebStarted;
static bool pairingRecordError;
#endif
#if !defined(OG_SEC2_MONITOR) && !defined(OG_SENSOR_PAGE)
static bool moving;
static uint32_t movementStarted;
#endif

static void setState(homekit_characteristic_t &ch, uint8_t state) {
    homekit_value_t value{};
    value.format = ch.format;
    if (ch.format == homekit_format_bool) value.bool_value = state;
    else value.uint8_value = state;
    if (homekit_value_equal(&ch.value, &value)) return;
    ch.value = value;
    if (started) homekit_characteristic_notify(&ch, value);
}

#if defined(OG_SENSOR_PAGE) || defined(OG_SEC2_CONTROL)
#define OG_WIFI_SETUP
#include "button_audio.h"
constexpr uint8_t buttonPin = 0;
static recoveryButton::Hold button;
static recoveryButton::Action readButton(uint32_t now, unsigned markerLevels) {
    static uint8_t lastStage;
    const auto action = button.sample(digitalRead(buttonPin)==LOW,now);
    const auto stage = button.stage();
    if (stage > lastStage && stage <= markerLevels) buttonAudio::marker(stage,now);
    lastStage = stage;
    buttonAudio::tick(now);
    return action;
}
#endif

#if defined(OG_SEC2_QUERY)
#include "sec2_query.h"
#ifdef OG_UNIFIED
#include "sensor_page.h"
#endif
#elif defined(OG_SENSOR_PAGE)
#include "sensor_page.h"
// Keep the garage service schema while refusing actuator writes on this bench.
extern "C" int og_bench_target(double) { return HAPStatus_ReadOnly; }
#elif defined(OG_SEC2_MONITOR)
#include "sec2_monitor.h"
#else
static void requestTarget(homekit_value_t value) {
    if (value.format != homekit_format_uint8 || value.uint8_value > 1 ||
        value.uint8_value == target.value.uint8_value) return;
    setState(target, value.uint8_value);
    setState(current, value.uint8_value == 0 ? 2 : 3);
    moving = true;
    movementStarted = millis();
}

#endif

#ifdef OG_WIFI_SETUP
#if defined(OG_SEC2_CONTROL) && !defined(OG_UNIFIED)
#include "sec2_page.h"
#endif
#include "network_setup.h"
#ifdef OG_UNIFIED
#include "board_runtime.h"
#endif
extern "C" const char *og_mdns_hostname(const char *accessoryName) {
    return sensorPage::settings.hostname[0] ? sensorPage::settings.hostname : accessoryName;
}
#else
static bool joinBenchNetwork() {
    // The Phase 0 board is already provisioned by stock. Never format it or overwrite stock settings.
    SPIFFSConfig fsConfig;
    fsConfig.setAutoFormat(false);
    SPIFFS.setConfig(fsConfig);
    if (!SPIFFS.begin()) return false;
    File file = SPIFFS.open("/config.dat", "r");
    String ssid, password;
    while (file && file.available()) {
        String line = file.readStringUntil('\n');
        if (line.endsWith("\r")) line.remove(line.length() - 1);
        if (line.startsWith("ssid:")) ssid = line.substring(5);
        if (line.startsWith("pass:")) password = line.substring(5);
    }
    file.close();
    SPIFFS.end();
    if (ssid.isEmpty()) return false;
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid.c_str(), password.c_str());
    return true;
}

#endif

void setup() {
    Serial.begin(115200);
#if defined(OG_SENSOR_PAGE) || defined(OG_SEC2_CONTROL)
    pinMode(buttonPin,INPUT_PULLUP);
#endif
#ifdef OG_SENSOR_PAGE
    current.value.is_null = target.value.is_null = true;

#endif
#ifdef OG_SEC2_MONITOR
    current.value.is_null = target.value.is_null = obstruction.value.is_null = true;
#ifndef OG_SEC2_CONTROL
    target.permissions = static_cast<homekit_permissions_t>(target.permissions & ~homekit_permissions_paired_write);
    monitorBegin();
#endif
#endif
#ifdef OG_WIFI_SETUP
    networkSetup::begin();
#ifdef OG_UNIFIED
    if (networkSetup::mounted) og_crash::begin();
    if (!networkSetup::setupMode) beginBoard();
#elif defined(OG_SEC2_CONTROL)
    if (!networkSetup::setupMode) monitorBegin();
#else
    if (!networkSetup::setupMode) {
        configure_parking_service(sensorPage::parkingEnabled());
        sensorPage::beginSensing();
    }
#endif
#else
    if (!joinBenchNetwork()) Serial.println("Missing bench Wi-Fi settings");
#endif
#if !defined(OG_SEC2_MONITOR) && !defined(OG_SENSOR_PAGE)
    target.setter = requestTarget;
#endif
}

void loop() {
#ifdef OG_WIFI_SETUP
#ifdef OG_UNIFIED
    if (!networkSetup::setupMode) {
        og_crash::loop_start(micros64()/1000000);
        benchHealth::sample();
        manualUpdate::tick();
        sensorPage::sampleDoor();
        og_crash::mark(og_crash::STAGE_SECPLUS);
        monitorBus();
        if (runningMode!=OpenerMode::Relay) auxiliary::service();
    }
    og_crash::mark(og_crash::STAGE_STATION);
    networkSetup::loop(!networkSetup::setupMode && (boardBusy() || maintenanceBusy() || stationWeb::restartPending));
#elif defined(OG_SEC2_CONTROL)
    if (!networkSetup::setupMode) monitorBus();
    networkSetup::loop(!networkSetup::setupMode && (phase != ControlPhase::Idle || opener.command_pending()));
#else
    networkSetup::loop();
#endif
    if (networkSetup::setupMode) { delay(1); return; }
#ifdef OG_SENSOR_PAGE
    sensorPage::sampleDoor();
#endif
#elif defined(OG_SEC2_MONITOR)
    monitorBus();
#endif
#if defined(OG_UNIFIED) || defined(OG_SENSOR_PAGE)
    if (!stationWebStarted && WiFi.status() == WL_CONNECTED) {
        sensorPage::beginWeb();
        stationWebStarted = true;
#ifdef OG_UNIFIED
        if (!boardBusy() && !maintenanceBusy())
#endif
            buttonAudio::play(og_audio::Tune::STATION);
    }
#endif
    if (!started && WiFi.status() == WL_CONNECTED
#if defined(OG_UNIFIED) || defined(OG_SENSOR_PAGE)
        && !buttonAudio::melody.active()
#endif
    ) {
#ifdef OG_WIFI_SETUP
        static uint32_t lastTry = uint32_t(0) - 1000;
        const uint32_t now = millis();
        if (now - lastTry >= 1000) {
            lastTry = now;
            started = pairingSetup::load();
#if defined(OG_UNIFIED) || defined(OG_SENSOR_PAGE)
            pairingRecordError = !started;
#endif
        }
#else
        started = true;
#endif
        if (started) {
            Serial.printf("Bench accessory IP %s\n", WiFi.localIP().toString().c_str());
            arduino_homekit_setup(&config);
#if defined(OG_SEC2_CONTROL) && !defined(OG_UNIFIED)
            sec2Page::beginWeb();
#endif
            Serial.printf("HomeKit started: heap %u, largest block %u\n",
                          ESP.getFreeHeap(), ESP.getMaxFreeBlockSize());
        }
    }
#ifdef OG_SEC2_CONTROL
#ifdef OG_UNIFIED
    og_crash::mark(og_crash::STAGE_MDNS);
#endif
    // A blocking HomeKit handshake must not delay a queued button release.
    if (started && !opener.command_pending()) arduino_homekit_loop();
#else
    if (started) arduino_homekit_loop();
#endif
#if !defined(OG_SEC2_MONITOR) && !defined(OG_SENSOR_PAGE)
    if (moving && millis() - movementStarted >= 2000) {
        moving = false;
        setState(current, target.value.uint8_value);
    }
#endif
#ifdef OG_UNIFIED
    og_crash::mark(og_crash::STAGE_UI);
    // The relay has already released during confirmation. Keep status and
    // history readable while the distance sensor waits for the new position.
    const bool waitingForDistance = runningMode==OpenerMode::Relay &&
        phase==ControlPhase::Confirm && !opener.command_pending();
    if (stationWebStarted && (waitingForDistance || !boardBusy())) stationWeb::web.handleClient();
    og_crash::mark(og_crash::STAGE_BETWEEN_LOOPS);
#elif defined(OG_SENSOR_PAGE)
    if (stationWebStarted) sensorPage::web.handleClient();
#elif defined(OG_SEC2_CONTROL)
    if (started && phase == ControlPhase::Idle && !opener.command_pending()) stationWeb::web.handleClient();
#endif
    delay(1);
}
