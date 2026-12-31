#include "convert.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <stdexcept>
#include <system_error>
#include <thread>

namespace leap {
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

struct Tracker::Impl {
    std::mutex mutex;
    std::condition_variable wake;
    std::atomic<bool> stopping{false};
    std::thread worker;
    Status status;
    FrameBuffer latest;
    Clock::time_point received_at{};
    int64_t stale_ms = 100;
    const int64_t owner;

    Impl() : owner(next_owner()) {}
    static int64_t next_owner() {
        static std::atomic<int64_t> counter{0};
        return ++counter;
    }

    void reset(State state, uint32_t device = 0, uint32_t error = 0, const char *reason = "") {
        std::lock_guard lock(mutex);
        ++status.epoch;
        if (state == RECONNECTING)
            ++status.reconnects;
        status.state = state;
        status.device_id = device;
        status.last_error = error;
        std::snprintf(status.message.data(), status.message.size(), "%s", reason);
        latest = {};
    }

    void publish(const LEAP_TRACKING_EVENT &event, FrameBuffer &previous) {
        const auto now = Clock::now();
        const auto sdk_now = LeapGetNow();
        auto frame = copy_tracking(event, previous);
        previous = frame;
        // Never mix the SDK clock and steady_clock epochs.
        frame.age_ms = std::max(0.0, (double(sdk_now) - double(frame.timestamp_us)) / 1000.0);
        std::lock_guard lock(mutex);
        ++status.received;
        if (!frame.valid) {
            ++status.rejected;
            latest = {};
            return;
        }
        if (frame.truncated)
            ++status.overflows;
        frame.owner = owner;
        frame.sequence = ++status.published;
        frame.epoch = status.epoch;
        frame.device_id = status.device_id;
        frame.state = status.state;
        received_at = now;
        latest = frame;
    }

    void poll(LEAP_CONNECTION connection) {
        FrameBuffer previous;
        uint32_t device = 0;
        bool connected = false;
        const auto deadline = Clock::now() + 3s;
        while (!stopping) {
            LEAP_CONNECTION_MESSAGE message{};
            const auto rs = LeapPollConnection(connection, 20, &message);
            if (rs == eLeapRS_Timeout) {
                if (!connected && Clock::now() >= deadline) {
                    reset(RECONNECTING, 0, static_cast<uint32_t>(eLeapRS_NotConnected), "Ultraleap service did not respond");
                    return;
                }
                continue;
            }
            if (rs != eLeapRS_Success) {
                reset(RECONNECTING, 0, rs, "LeapPollConnection failed");
                return;
            }
            switch (message.type) {
            case eLeapEventType_Connection:
                connected = true;
                reset(SERVICE_CONNECTED);
                break;
            case eLeapEventType_ConnectionLost:
                reset(RECONNECTING, 0, static_cast<uint32_t>(eLeapRS_NotConnected), "Ultraleap service disconnected");
                return;
            case eLeapEventType_Device:
                device = message.device_event->device.id;
                previous = {};
                reset(DEVICE_READY, device);
                break;
            case eLeapEventType_DeviceLost:
                previous = {};
                device = 0;
                reset(SERVICE_CONNECTED, 0, static_cast<uint32_t>(eLeapRS_NotStreaming), "Device disconnected");
                break;
            case eLeapEventType_DeviceFailure:
                reset(RECONNECTING, 0, message.device_failure_event->status, "Device failure");
                return;
            case eLeapEventType_DeviceStatusChange: {
                const auto flags = message.device_status_change_event->status;
                if (flags >= static_cast<uint32_t>(eLeapDeviceStatus_UnknownFailure)) {
                    reset(RECONNECTING, 0, flags, "Device status error");
                    return;
                }
                if (!(flags & eLeapDeviceStatus_Streaming)) {
                    previous = {};
                    reset(SERVICE_CONNECTED, device, static_cast<uint32_t>(eLeapRS_NotStreaming), "Device is not streaming");
                } else if (status.state != DEVICE_READY) {
                    reset(DEVICE_READY, device);
                }
                break;
            }
            case eLeapEventType_Tracking:
                if (status.state == DEVICE_READY && (!message.device_id || message.device_id == device))
                    publish(*message.tracking_event, previous);
                break;
            default:
                break;
            }
        }
    }

    void run() {
        auto delay = 100ms;
        while (!stopping) {
            LEAP_CONNECTION connection = nullptr;
            auto rs = LeapCreateConnection(nullptr, &connection);
            if (rs == eLeapRS_Success) {
                rs = LeapOpenConnection(connection);
                if (rs == eLeapRS_Success) {
                    const auto before = status.received;
                    poll(connection);
                    if (status.received != before)
                        delay = 100ms;
                    LeapCloseConnection(connection);
                } else {
                    reset(RECONNECTING, 0, rs, "LeapOpenConnection failed");
                }
                LeapDestroyConnection(connection);
            } else {
                reset(RECONNECTING, 0, rs, "LeapCreateConnection failed");
            }
            std::unique_lock lock(mutex);
            wake.wait_for(lock, delay, [&] { return stopping.load(); });
            delay = std::min(delay * 2, 2000ms);
        }
    }
};

Tracker::Tracker() : impl(std::make_unique<Impl>()) {}
Tracker::~Tracker() { stop(); }

bool Tracker::start() {
    if (impl->worker.joinable())
        return true;
    impl->stopping = false;
    impl->reset(CONNECTING);
    try {
        impl->worker = std::thread(&Impl::run, impl.get());
    } catch (const std::system_error &error) {
        impl->reset(ERROR_STATE, 0, error.code().value(), "Cannot start tracking thread");
        return false;
    }
    return true;
}

void Tracker::stop() {
    if (impl->worker.joinable()) {
        {
            std::lock_guard lock(impl->mutex);
            impl->stopping = true;
        }
        impl->wake.notify_one();
        impl->worker.join();
    }
    if (impl->status.state != STOPPED)
        impl->reset(STOPPED);
}

Status Tracker::get_status() const {
    std::lock_guard lock(impl->mutex);
    return impl->status;
}

void Tracker::set_stale_timeout_ms(int64_t milliseconds) {
    if (milliseconds <= 0)
        throw std::invalid_argument("timeout must be positive");
    std::lock_guard lock(impl->mutex);
    impl->stale_ms = milliseconds;
}

bool Tracker::read_latest(FrameBuffer &out) const {
    std::lock_guard lock(impl->mutex);
    const auto &source = impl->latest;
    const bool newer = source.valid && (out.owner != source.owner || out.epoch != source.epoch ||
                                        out.sequence != source.sequence);
    out = source;
    out.state = impl->status.state;
    out.device_id = impl->status.device_id;
    out.epoch = impl->status.epoch;
    if (source.valid) {
        const std::chrono::duration<double, std::milli> elapsed = Clock::now() - impl->received_at;
        out.age_ms += elapsed.count();
        if (out.age_ms >= impl->stale_ms) {
            out.valid = false;
            out.hand_count = 0;
            out.hands = {};
        }
    }
    return newer;
}

} // namespace leap
