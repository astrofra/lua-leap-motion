#include <LeapC.h>

extern "C" {
#include <lauxlib.h>
#include <lualib.h>
int luaopen_leap(lua_State *);
}

#include <atomic>
#include <chrono>
#include <cstdio>
#include <limits>
#include <thread>

// Script a single active connection from Lua. No callbacks enter the VM from
// the polling thread. Deliberately reuse and erase the event memory on each poll.
enum Event { Idle, Device, Two, Empty, Overflow, Old, BadPalm, BadBone, Lost, Disconnect, Pause, Resume };
static std::atomic<int> pending{Idle};
static constexpr int64_t timestamp = 9007199254740993LL;

struct _LEAP_CONNECTION {
    bool connecting = true;
    LEAP_DEVICE_EVENT device{};
    LEAP_DEVICE_STATUS_CHANGE_EVENT change{};
    LEAP_TRACKING_EVENT tracking{};
    LEAP_HAND hands[3]{};
};

int64_t LEAP_CALL LeapGetNow() { return timestamp + 2000; }

eLeapRS LEAP_CALL LeapCreateConnection(const LEAP_CONNECTION_CONFIG *, LEAP_CONNECTION *connection) {
    *connection = new _LEAP_CONNECTION;
    return eLeapRS_Success;
}

eLeapRS LEAP_CALL LeapOpenConnection(LEAP_CONNECTION) { return eLeapRS_Success; }
void LEAP_CALL LeapCloseConnection(LEAP_CONNECTION) {}
void LEAP_CALL LeapDestroyConnection(LEAP_CONNECTION connection) { delete connection; }

static LEAP_HAND make_hand(uint32_t id) {
    LEAP_HAND hand{};
    hand.id = id;
    hand.type = id == 10 ? eLeapHandType_Left : eLeapHandType_Right;
    hand.visible_time = timestamp;
    hand.pinch_strength = 0.875f;
    hand.pinch_distance = 15;
    hand.grab_strength = 0.625f;
    hand.palm.position = {100, 200, 300};
    hand.palm.velocity = {-2000, 0, 0};
    hand.palm.normal = {1, 0, 0};
    hand.palm.direction = {0, 0, -1};
    hand.palm.orientation = {0, 0, 2, 2}; // non-unit quaternion, +90 degrees about Z
    for (int d = 0; d < 5; ++d) {
        hand.digits[d].is_extended = d == 1;
        for (int b = 0; b < 4; ++b) {
            auto &bone = hand.digits[d].bones[b];
            bone.rotation.w = 1;
            bone.prev_joint = {100, 150, 200};
            bone.next_joint = {100, 150 + float(d * 10 + b), 200};
            bone.width = 20;
        }
    }
    hand.arm = hand.digits[4].bones[0];
    return hand;
}

eLeapRS LEAP_CALL LeapPollConnection(LEAP_CONNECTION c, uint32_t, LEAP_CONNECTION_MESSAGE *out) {
    using namespace std::chrono_literals;
    *out = {};
    for (auto &hand : c->hands)
        hand = {};
    if (c->connecting) {
        c->connecting = false;
        out->type = eLeapEventType_Connection;
        return eLeapRS_Success;
    }
    const int event = pending.exchange(Idle);
    switch (event) {
    case Idle:
        std::this_thread::sleep_for(1ms);
        return eLeapRS_Timeout;
    case Device:
    case Lost:
        c->device.device.id = 42;
        out->type = event == Device ? eLeapEventType_Device : eLeapEventType_DeviceLost;
        out->device_event = &c->device;
        break;
    case Pause:
    case Resume:
        out->type = eLeapEventType_DeviceStatusChange;
        c->change.device.id = 42;
        c->change.status = event == Pause ? eLeapDeviceStatus_Paused : eLeapDeviceStatus_Streaming;
        out->device_status_change_event = &c->change;
        break;
    case Disconnect:
        out->type = eLeapEventType_ConnectionLost;
        break;
    default:
        c->hands[0] = make_hand(20);
        c->hands[1] = make_hand(10);
        c->hands[2] = make_hand(1);
        if (event == BadPalm)
            c->hands[1].palm.position.z = std::numeric_limits<float>::quiet_NaN();
        if (event == BadBone)
            c->hands[1].arm.rotation = {};
        c->tracking.tracking_frame_id = timestamp + 2;
        c->tracking.info.timestamp = timestamp - (event == Old ? 5000000 : 0);
        c->tracking.nHands = event == Empty ? 0 : event == Overflow ? 3 : 2;
        c->tracking.pHands = event == Empty ? nullptr : c->hands;
        out->type = eLeapEventType_Tracking;
        out->tracking_event = &c->tracking;
        out->device_id = 42;
    }
    return eLeapRS_Success;
}

static int emit(lua_State *L) {
    static const char *names[] = {"device", "two", "empty", "overflow", "old", "bad_palm",
                                  "bad_bone", "lost", "disconnect", "pause", "resume", nullptr};
    const int event = 1 + luaL_checkoption(L, 1, nullptr, names);
    int expected = Idle;
    if (!pending.compare_exchange_strong(expected, event))
        return luaL_error(L, "previous event still pending");
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    auto *L = luaL_newstate();
    luaL_openlibs(L);
    luaL_requiref(L, "leap", luaopen_leap, 0);
    lua_pop(L, 1);
    lua_register(L, "emit", emit);
    const int result = luaL_dofile(L, argv[1]);
    if (result)
        std::fprintf(stderr, "%s\n", lua_tostring(L, -1));
    lua_close(L);
    return result ? 1 : 0;
}
