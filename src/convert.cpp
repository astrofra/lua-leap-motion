#include "convert.h"

#include <cmath>
#include <limits>

namespace leap {
namespace {

constexpr float mm = 0.001f;

Vec3 vector(const LEAP_VECTOR &v, float scale = 1) {
    return {v.x * scale, v.y * scale, v.z * scale};
}

bool finite(Vec3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

bool normalize(const LEAP_QUATERNION &q, Quat &out) {
    const float norm2 = q.x*q.x + q.y*q.y + q.z*q.z + q.w*q.w;
    if (!std::isfinite(norm2) || norm2 < 1e-12f)
        return false;
    const float k = 1 / std::sqrt(norm2);
    out = {q.x*k, q.y*k, q.z*k, q.w*k};
    return true;
}

Bone bone(const LEAP_BONE &source) {
    Bone b;
    b.prev_joint = vector(source.prev_joint, mm);
    b.next_joint = vector(source.next_joint, mm);
    b.width = source.width * mm;
    b.length = std::hypot(b.next_joint.x - b.prev_joint.x, b.next_joint.y - b.prev_joint.y,
                          b.next_joint.z - b.prev_joint.z);
    // The thumb metacarpal has coincident endpoints. Never derive its rotation from them.
    b.valid = finite(b.prev_joint) && finite(b.next_joint) && std::isfinite(b.width) &&
              std::isfinite(b.length) && normalize(source.rotation, b.orientation);
    return b.valid ? b : Bone{};
}

Hand hand(const LEAP_HAND &source) {
    Hand h;
    h.id = source.id;
    h.is_left = source.type == eLeapHandType_Left;
    h.visible_time_us = static_cast<int64_t>(source.visible_time);
    h.pinch_strength = source.pinch_strength;
    h.pinch_distance = source.pinch_distance * mm;
    h.grab_strength = source.grab_strength;
    h.grab_angle = source.grab_angle;
    h.palm_width = source.palm.width * mm;
    h.position = vector(source.palm.position, mm);
    h.velocity = vector(source.palm.velocity, mm);
    h.normal = vector(source.palm.normal);
    h.direction = vector(source.palm.direction);
    if (!finite(h.position) || !finite(h.velocity) || !finite(h.normal) || !finite(h.direction) ||
        !std::isfinite(h.palm_width) || !std::isfinite(h.pinch_strength) ||
        !std::isfinite(h.pinch_distance) || !std::isfinite(h.grab_strength) ||
        !std::isfinite(h.grab_angle) || !normalize(source.palm.orientation, h.orientation))
        return {};

    h.arm = bone(source.arm);
    for (int d = 0; d < 5; ++d) {
        h.extended[d] = source.digits[d].is_extended != 0;
        for (int b = 0; b < 4; ++b)
            h.bones[d][b] = bone(source.digits[d].bones[b]);
    }
    h.valid = true;
    return h;
}

} // namespace

FrameBuffer copy_tracking(const LEAP_TRACKING_EVENT &event, const FrameBuffer &previous) {
    FrameBuffer frame;
    frame.frame_id = event.tracking_frame_id;
    frame.timestamp_us = event.info.timestamp;
    if (event.nHands && !event.pHands)
        return frame;

    frame.truncated = event.nHands > frame.hands.size();
    frame.hand_count = frame.truncated ? 2 : static_cast<int>(event.nHands);
    // Prefer continuing identities when capacity is exceeded. Break ties by ID.
    auto rank = [&](uint32_t id) -> int64_t {
        for (int i = 0; i < previous.hand_count; ++i)
            if (previous.hands[i].id == id)
                return i - 2;
        return id;
    };
    for (int slot = 0; slot < frame.hand_count; ++slot) {
        const LEAP_HAND *selected = nullptr;
        int64_t best = std::numeric_limits<int64_t>::max();
        for (uint32_t i = 0; i < event.nHands; ++i) {
            const auto &candidate = event.pHands[i];
            if (slot && candidate.id == frame.hands[0].id)
                continue;
            const auto priority = rank(candidate.id);
            if (priority < best) {
                best = priority;
                selected = &candidate;
            }
        }
        if (!selected)
            return {};
        frame.hands[slot] = hand(*selected);
        if (!frame.hands[slot].valid)
            return {};
    }
    frame.valid = true;
    return frame;
}

} // namespace leap
