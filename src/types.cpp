#include "leap/tracker.h"

#include <stdexcept>

namespace leap {

static Mat4 pose(Vec3 p, Quat q) {
    const float x = q.x, y = q.y, z = q.z, w = q.w;
    return {{1 - 2*(y*y + z*z), 2*(x*y + z*w), 2*(x*z - y*w), 0,
             2*(x*y - z*w), 1 - 2*(x*x + z*z), 2*(y*z + x*w), 0,
             2*(x*z + y*w), 2*(y*z - x*w), 1 - 2*(x*x + y*y), 0,
             p.x, p.y, p.z, 1}};
}

float Mat4::get(int64_t row, int64_t column) const {
    if (row < 0 || column < 0 || row >= 4 || column >= 4)
        throw std::out_of_range("matrix index");
    return columns[column * 4 + row];
}

Mat4 Bone::get_pose() const { return pose(prev_joint, orientation); }
Mat4 Hand::get_palm_pose() const { return pose(position, orientation); }

Bone Hand::get_bone(int64_t digit, int64_t segment) const {
    return bones.at(digit).at(segment);
}

bool Hand::is_extended(int64_t digit) const {
    return extended.at(digit);
}

Hand FrameBuffer::get_hand(int64_t index) const {
    if (!valid || index < 0 || index >= hand_count)
        throw std::out_of_range("hand index");
    return hands.at(index);
}

const char *Status::state_name() const {
    switch (state) {
    case STOPPED: return "stopped";
    case CONNECTING: return "connecting";
    case SERVICE_CONNECTED: return "service_connected";
    case DEVICE_READY: return "device_ready";
    case RECONNECTING: return "reconnecting";
    case ERROR_STATE: return "error";
    }
    return "unknown";
}

} // namespace leap
