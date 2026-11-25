#pragma once
extern "C" { extern homekit_characteristic_t lamp, remoteLock; }
namespace auxiliary {
enum class Step { Idle, Ready, Queued, Confirm };
static Step step;
static bool lock, desired, confirmedLamp, confirmedLock;
static uint32_t accepted, reports, initialReport;
static bool known() {
    return isSec2() ? counterHealthy && sec2.status_valid() && reports :
           isSec1() && sec1.light_lock_valid();
}
static bool value(bool forLock) {
    if (isSec1()) return forLock ? sec1.get_lock_state() : sec1.get_light_state();
    return forLock ? confirmedLock : confirmedLamp;
}
static void service() {
    if (known()) {
        setState(lamp,value(false));
        setState(remoteLock,value(true));
    } else {
        markUnknown(lamp); markUnknown(remoteLock);
    }
    if (step==Step::Idle) return;
    if (step==Step::Queued && !opener.command_pending()) {
        opener.request_status();
        step=Step::Confirm;
    }
    if (step==Step::Confirm && known() && value(lock)==desired &&
        (!isSec2() || reports!=initialReport)) { step=Step::Idle; return; }
    if (millis()-accepted >= (step==Step::Confirm ? 6000U : 2000U)) {
        if (!opener.command_pending()) step=Step::Idle;
        return;
    }
    if (step!=Step::Ready) return;
    if (!known() || value(lock)==desired || opener.command_pending()) { step=Step::Idle; return; }
    int result = isSec1() ? (lock ? sec1.toggle_lock() : sec1.toggle_light()) :
                  (lock ? sec2.set_lock(desired) : sec2.set_light(desired));
    step = result==0 ? Step::Queued : Step::Idle;
}
}
static bool accessoryCommandBusy() { return auxiliary::step != auxiliary::Step::Idle; }
extern "C" void og_observed_lamp_lock(bool lampOn,bool locked) {
    auxiliary::confirmedLamp=lampOn; auxiliary::confirmedLock=locked; ++auxiliary::reports;
}
extern "C" bool og_allow_aux(bool lock,bool desired,uint32_t now) {
    using namespace auxiliary;
    return step==Step::Queued && lock==auxiliary::lock && desired==auxiliary::desired &&
           now-accepted<2000 && known() && value(lock)!=desired;
}
extern "C" bool og_allow_s1(uint8_t press,uint32_t now) {
    if (press==0x30) return og_bench_allows_press(now);
    if (press!=0x32 && press!=0x34) return false;
    return og_allow_aux(press==0x34,auxiliary::desired,now);
}
extern "C" int og_aux_write(bool forLock,double v) {
    using namespace auxiliary;
    if (v!=0 && v!=1) return HAPStatus_InvalidValue;
    if (!known() || opener.controls_faulted()) return HAPStatus_NoAccessoryConnection;
    if (phase!=ControlPhase::Idle || stationWeb::restartPending || maintenanceBusy()) return HAPStatus_ResourceBusy;
    if (step!=Step::Idle) return lock==forLock && desired==bool(v) ? HAPStatus_Success : HAPStatus_ResourceBusy;
    if (value(forLock)==bool(v)) return HAPStatus_Success;
    if (opener.command_pending()) return HAPStatus_ResourceBusy;
    lock=forLock; desired=bool(v); accepted=millis(); initialReport=reports; step=Step::Ready;
    return HAPStatus_Success;
}
