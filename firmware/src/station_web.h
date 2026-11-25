#pragma once
// Both the HomeKit library and the core provide a base64.h.
#include <../esp8266/base64.h>
#ifdef OG_UNIFIED
#include <private_web/ESP8266WebServer.h>
#else
#include <ESP8266WebServer.h>
#endif
extern "C" const char *networkDefaultHostname(void);
namespace stationWeb {
static ESP8266WebServer web(80);
static bool restartPending;
}
