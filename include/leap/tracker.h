#pragma once

#include <array>
#include <cstdint>
#include <memory>

namespace leap {

// Sensor coordinates, metres, seconds, radians. Timestamps are microseconds.
struct Vec3 {
    float x = 0, y = 0, z = 0;
};

struct Quat {
    float x = 0, y = 0, z = 0, w = 1;
};

struct Mat4 {
    std::array<float, 16> columns{};
    float get(int64_t row, int64_t column) const;
};

enum Digit { THUMB, INDEX, MIDDLE, RING, PINKY };
enum Segment { METACARPAL, PROXIMAL, INTERMEDIATE, DISTAL };

struct Bone {
    bool valid = false;
    float width = 0, length = 0;
    Vec3 prev_joint, next_joint;
    Quat orientation;

    Vec3 get_prev_joint() const { return prev_joint; }
    Vec3 get_next_joint() const { return next_joint; }
    Quat get_orientation() const { return orientation; }
    Mat4 get_pose() const;
};

struct Hand {
    bool valid = false, is_left = false;
    uint32_t id = 0;
    int64_t visible_time_us = 0;
    float pinch_strength = 0, pinch_distance = 0, grab_strength = 0, grab_angle = 0;
    float palm_width = 0;
    Vec3 position, velocity, normal, direction;
    Quat orientation;
    Bone arm;
    std::array<std::array<Bone, 4>, 5> bones{};
    std::array<bool, 5> extended{};

    Vec3 get_palm_position() const { return position; }
    Vec3 get_palm_velocity() const { return velocity; }
    Vec3 get_palm_normal() const { return normal; }
    Vec3 get_palm_direction() const { return direction; }
    Quat get_palm_orientation() const { return orientation; }
    Mat4 get_palm_pose() const;
    Bone get_arm() const { return arm; }
    Bone get_bone(int64_t digit, int64_t segment) const;
    bool is_extended(int64_t digit) const;
};

enum State { STOPPED, CONNECTING, SERVICE_CONNECTED, DEVICE_READY, RECONNECTING, ERROR_STATE };

struct Status {
    State state = STOPPED;
    uint32_t device_id = 0, last_error = 0;
    int64_t epoch = 0, received = 0, published = 0, overflows = 0, reconnects = 0, rejected = 0;
    std::array<char, 128> message{};
    const char *state_name() const;
    const char *error_message() const { return message.data(); }
};

struct FrameBuffer {
    bool valid = false, truncated = false;
    State state = STOPPED;
    uint32_t device_id = 0;
    int64_t sequence = 0, epoch = 0, frame_id = 0, timestamp_us = 0;
    double age_ms = 0;
    int hand_count = 0;
    std::array<Hand, 2> hands{};

    Hand get_hand(int64_t index) const;

private:
    friend class Tracker;
    int64_t owner = 0;
};

// Start, stop and read from one application thread. The worker exclusively owns LeapC.
class Tracker {
public:
    Tracker();
    ~Tracker();
    Tracker(const Tracker &) = delete;
    Tracker &operator=(const Tracker &) = delete;

    bool start();
    void stop();
    bool read_latest(FrameBuffer &destination) const;
    Status get_status() const;
    void set_stale_timeout_ms(int64_t milliseconds);

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace leap
