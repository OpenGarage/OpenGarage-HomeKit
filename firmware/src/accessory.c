#include <stdio.h>
#include <homekit/homekit.h>
#include <homekit/characteristics.h>
#ifdef OG_SEC2_MONITOR
#ifdef OG_SEC2_CONTROL
#define BENCH_SETUP_CODE NULL
#else
#include "bench_monitor_pairing.h"
#endif
#define BENCH_MODEL "Security+ 2.0 Monitor"
#define BENCH_NAME "OG-Bus-Bench"
#define BENCH_SERIAL "OG-MON-02"
#define BENCH_ID "OG02"
#else
#ifdef OG_SENSOR_PAGE
#define BENCH_SETUP_CODE NULL
#else
#include "bench_pairing.h"
#endif
#define BENCH_MODEL "Simulated Door"
#define BENCH_NAME "OG-Bench"
#define BENCH_SERIAL "OG-SIM-01"
#define BENCH_ID "OG01"
#endif

homekit_characteristic_t current = HOMEKIT_CHARACTERISTIC_(CURRENT_DOOR_STATE, 1);
homekit_characteristic_t target = HOMEKIT_CHARACTERISTIC_(TARGET_DOOR_STATE, 1);
homekit_characteristic_t obstruction = HOMEKIT_CHARACTERISTIC_(OBSTRUCTION_DETECTED, false);
#if defined(OG_SENSOR_PAGE) || defined(OG_UNIFIED)
homekit_characteristic_t occupancy = HOMEKIT_CHARACTERISTIC_(OCCUPANCY_DETECTED, 0);
#endif
#ifdef OG_UNIFIED
homekit_characteristic_t lamp = HOMEKIT_CHARACTERISTIC_(ON,false);
homekit_characteristic_t remoteLock = HOMEKIT_CHARACTERISTIC_(ON,false);
#endif
static void identify(homekit_value_t value) { (void)value; }

static homekit_accessory_t *accessories[] = {
    HOMEKIT_ACCESSORY(.id=1, .category=homekit_accessory_category_garage,
        .services=(homekit_service_t*[]){
            HOMEKIT_SERVICE(ACCESSORY_INFORMATION, .characteristics=(homekit_characteristic_t*[]){
                HOMEKIT_CHARACTERISTIC(NAME, BENCH_NAME),
                HOMEKIT_CHARACTERISTIC(MANUFACTURER, "OpenGarage"),
                HOMEKIT_CHARACTERISTIC(SERIAL_NUMBER, BENCH_SERIAL),
                HOMEKIT_CHARACTERISTIC(MODEL, BENCH_MODEL),
                HOMEKIT_CHARACTERISTIC(FIRMWARE_REVISION, "0.1"),
                HOMEKIT_CHARACTERISTIC(IDENTIFY, identify), NULL}),
            HOMEKIT_SERVICE(GARAGE_DOOR_OPENER, .primary=true, .characteristics=(homekit_characteristic_t*[]){
                &current, &target, &obstruction, NULL}),
#if defined(OG_SENSOR_PAGE) || defined(OG_UNIFIED)
            HOMEKIT_SERVICE(OCCUPANCY_SENSOR, .characteristics=(homekit_characteristic_t*[]){
                HOMEKIT_CHARACTERISTIC(NAME, "Parking Space"), &occupancy, NULL}),
#endif
#ifdef OG_UNIFIED
            HOMEKIT_SERVICE(LIGHTBULB, .characteristics=(homekit_characteristic_t*[]){
                HOMEKIT_CHARACTERISTIC(NAME,"Opener Light"), &lamp, NULL}),
            HOMEKIT_SERVICE(SWITCH, .characteristics=(homekit_characteristic_t*[]){
                HOMEKIT_CHARACTERISTIC(NAME,"Remote Lock"), &remoteLock,
                HOMEKIT_CHARACTERISTIC(CONFIGURED_NAME,"Remote Lock"), NULL}),
#endif
            NULL}),
    NULL
};
homekit_server_config_t config = {.accessories=accessories, .password=BENCH_SETUP_CODE, .setupId=BENCH_ID};

#if defined(OG_SENSOR_PAGE) || defined(OG_SEC2_CONTROL)
#ifdef OG_UNIFIED
static char firmwareName[24];
void set_accessory_name(const char *name) {
    snprintf(firmwareName,sizeof(firmwareName),"%s",name);
}
const char *networkDefaultHostname(void) { return firmwareName; }
void configure_services(bool parking,bool bus,const char *serial) {
    homekit_service_t **list=accessories[0]->services;
    list[0]->characteristics[0]->value.string_value=firmwareName;
    list[0]->characteristics[2]->value.string_value=(char*)serial;
    list[0]->characteristics[3]->value.string_value="OpenGarage";
    unsigned next=2;
    homekit_service_t *occ=list[2], *light=list[3], *lock=list[4];
    // IDs must stay stable when a user hides occupancy or changes protocol.
    occ->id=12; light->id=15; lock->id=22; // 18–21 belonged to the former Lock Mechanism service.
    if (parking) list[next++]=occ;
    if (bus) { list[next++]=light; list[next++]=lock; }
    list[next]=NULL;
    config.config_number=10+(parking?1:0)+(bus?6:0);
    occupancy.value.is_null=lamp.value.is_null=remoteLock.value.is_null=true;
}
#else
const char *networkDefaultHostname(void) { return BENCH_NAME; }
#endif
#endif
#ifdef OG_SENSOR_PAGE
// Configured once before the HAP server starts. Earlier service IDs stay stable.
void configure_parking_service(bool enabled) {
    if (!enabled) accessories[0]->services[2] = NULL;
    occupancy.value.is_null = true;
    config.config_number = enabled ? 3 : 4;
}
#endif
