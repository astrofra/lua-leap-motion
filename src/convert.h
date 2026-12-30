#pragma once

#include "leap/tracker.h"
#include <LeapC.h>

namespace leap {

// Called only by the polling thread, before the next LeapPollConnection.
FrameBuffer copy_tracking(const LEAP_TRACKING_EVENT &event, const FrameBuffer &previous);

} // namespace leap
