#include "leap/tracker.h"

#include <chrono>
#include <cstdio>
#include <thread>

int main() {
    using namespace std::chrono_literals;
    leap::Tracker tracker;
    leap::FrameBuffer frame;
    if (!tracker.start()) {
        std::fprintf(stderr, "%s\n", tracker.get_status().error_message());
        return 1;
    }

    int last_count = -1;
    auto last_state = leap::STOPPED;
    const auto end = std::chrono::steady_clock::now() + 10s;
    int good = 0, max_hands = 0;
    while (std::chrono::steady_clock::now() < end) {
        const auto status = tracker.get_status();
        if (status.state != last_state) {
            std::printf("%s device=%u %s\n", status.state_name(), status.device_id, status.error_message());
            last_state = status.state;
        }
        if (tracker.read_latest(frame) && frame.valid) {
            ++good;
            if (frame.hand_count != last_count) {
                last_count = frame.hand_count;
                if (max_hands < last_count)
                    max_hands = last_count;
                std::printf("hands=%d age=%.1f ms\n", last_count, frame.age_ms);
            }
        }
        std::this_thread::sleep_for(2ms);
    }
    const auto before = std::chrono::steady_clock::now();
    tracker.stop();
    const std::chrono::duration<double, std::milli> elapsed = std::chrono::steady_clock::now() - before;
    const auto status = tracker.get_status();
    std::printf("received=%lld rejected=%lld fresh=%d max_hands=%d stop=%.1f ms\n",
                static_cast<long long>(status.received), static_cast<long long>(status.rejected),
                good, max_hands, elapsed.count());
    return good ? 0 : 1;
}
