#pragma once
namespace benchHealth {
static uint32_t previous,maxGap,minHeap=UINT32_MAX,minBlock=UINT32_MAX,minStack=UINT32_MAX,last;
static void sample() {
    const uint32_t now=millis();
    if (previous) maxGap=std::max(maxGap,now-previous);
    previous=now;
    if (now-last<1000) return;
    last=now; minHeap=std::min(minHeap,ESP.getFreeHeap());
    minBlock=std::min(minBlock,ESP.getMaxFreeBlockSize());
    minStack=std::min(minStack,ESP.getFreeContStack());
}
static void serve() {
    char text[372];
    const auto *reset=ESP.getResetInfoPtr();
    snprintf_P(text,sizeof(text),PSTR("{\"uptime_s\":%lu,\"heap\":%u,\"largest\":%u,\"sampled_min_heap\":%u,\"sampled_min_block\":%u,\"min_stack\":%u,\"max_loop_ms\":%u,\"clients\":%d,\"reset_reason\":%u,\"opener_ready\":%s,\"command_pending\":%s,\"expired\":%u}"),
        (unsigned long)(micros64()/1000000),ESP.getFreeHeap(),ESP.getMaxFreeBlockSize(),minHeap,minBlock,minStack,
        maxGap,arduino_homekit_connected_clients_count(),reset ? unsigned(reset->reason) : 0,
        counterHealthy ? "true" : "false",boardBusy() ? "true" : "false",opener.get_expired_commands());
    stationWeb::web.sendHeader(F("Cache-Control"),F("no-store"));
    stationWeb::web.send(200,F("application/json"),text);
}
}
