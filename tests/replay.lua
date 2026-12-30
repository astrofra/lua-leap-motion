local leap = require("leap")
local first <close> = leap.Tracker()
local tracker = first
local frame = leap.FrameBuffer()

local function close(a, b)
	assert(math.abs(a - b) < 1e-6, tostring(a) .. " ~= " .. tostring(b))
end

local function wait_for(condition)
	local deadline = leap.now_ms() + 2000
	while not condition() do
		assert(leap.now_ms() < deadline, "timed out waiting for fixture")
		leap.sleep_ms(1)
	end
end

local function wait_state(state)
	wait_for(function()
		return tracker:get_status().state == state
	end)
end

local function next_frame(event)
	emit(event)
	wait_for(function()
		return tracker:read_latest(frame)
	end)
end

local function connect()
	tracker:set_stale_timeout_ms(2000)
	assert(tracker:start())
	wait_state(leap.SERVICE_CONNECTED)
	emit("device")
	wait_state(leap.DEVICE_READY)
end

connect()
assert(not tracker:read_latest(frame) and not frame.valid)
next_frame("two")
assert(frame.valid and frame.hand_count == 2 and frame.device_id == 42)
assert(frame.sequence == 1 and not tracker:read_latest(frame) and frame.valid)
assert(math.type(frame.timestamp_us) == "integer" and frame.timestamp_us == 9007199254740993)
assert(frame.frame_id == 9007199254740995 and frame.age_ms >= 2)
local hand = frame:get_hand(0)
local pos = hand:get_palm_position()
local pose = hand:get_palm_pose()
local tip = hand:get_bone(leap.INDEX, leap.DISTAL)
assert(hand.id == 10 and hand.is_left and not frame:get_hand(1).is_left)
assert(hand.visible_time_us == frame.timestamp_us)
assert(hand:is_extended(leap.INDEX) and not hand:is_extended(leap.THUMB))
close(pos.x, 0.1)
close(pos.y, 0.2)
close(pos.z, 0.3)
close(hand:get_palm_velocity().x, -2)
close(hand:get_palm_normal().x, 1)
close(hand:get_palm_direction().z, -1)
close(hand.pinch_distance, 0.015)
close(hand.pinch_strength, 0.875)
close(hand.grab_strength, 0.625)
close(hand:get_arm().length, 0.04)
close(hand:get_palm_orientation().w, math.sqrt(0.5))
local expected = {{0,-1,0,0.1}, {1,0,0,0.2}, {0,0,1,0.3}, {0,0,0,1}}
for r = 0, 3 do
	for c = 0, 3 do
		close(pose:get(r, c), expected[r + 1][c + 1])
	end
end
for digit = 0, 4 do
	for segment = 0, 3 do
		local bone = hand:get_bone(digit, segment)
		assert(bone.valid)
		close(bone.length, (digit * 10 + segment) * 0.001)
		close(bone.width, 0.02)
		close(bone:get_pose():get(1, 3), bone:get_prev_joint().y)
		close(bone:get_orientation().w, 1)
	end
end
assert(not pcall(frame.get_hand, frame, -1))
assert(not pcall(frame.get_hand, frame, 2))
assert(not pcall(frame.get_hand, frame, 0x100000000))
assert(not pcall(hand.get_bone, hand, 5, 0))
assert(not pcall(hand.get_bone, hand, 0, -1))
assert(not pcall(hand.is_extended, hand, -1))
assert(not pcall(pose.get, pose, 0, 4))

-- A different tracker can publish the same sequence and epoch.
first:stop()
local second <close> = leap.Tracker()
tracker = second
connect()
next_frame("two")
assert(frame.sequence == 1)
next_frame("overflow")
assert(frame.truncated and frame.hand_count == 2)
assert(frame:get_hand(0).id == 10 and frame:get_hand(1).id == 20)
assert(tracker:get_status().overflows == 1)
next_frame("empty")
assert(frame.valid and frame.hand_count == 0 and not pcall(frame.get_hand, frame, 0))
next_frame("overflow")
assert(frame:get_hand(0).id == 1 and frame:get_hand(1).id == 10)
next_frame("bad_bone")
assert(frame.valid and frame:get_hand(0).id == 10)
assert(not frame:get_hand(0):get_arm().valid and frame:get_hand(1):get_arm().valid)
emit("bad_palm")
wait_for(function()
	return tracker:get_status().rejected == 1
end)
assert(not tracker:read_latest(frame) and not frame.valid and frame.hand_count == 0)

-- A queued stale frame and a fresh frame that expires between reads.
next_frame("old")
assert(not frame.valid and frame.age_ms >= 5000 and frame.hand_count == 0)
next_frame("two")
tracker:set_stale_timeout_ms(20)
leap.sleep_ms(30)
assert(not tracker:read_latest(frame) and not frame.valid and frame.hand_count == 0)
assert(not pcall(frame.get_hand, frame, 0))
tracker:set_stale_timeout_ms(2000)

for _, loss in ipairs({"pause", "lost", "disconnect"}) do
	next_frame("two")
	local epoch = frame.epoch
	emit(loss)
	if loss == "disconnect" then
		wait_for(function()
			return tracker:get_status().reconnects == 1
		end)
	end
	wait_state(leap.SERVICE_CONNECTED)
	assert(not tracker:read_latest(frame) and not frame.valid and frame.hand_count == 0)
	assert(frame.epoch > epoch)
	emit(loss == "pause" and "resume" or "device")
	wait_state(leap.DEVICE_READY)
end

next_frame("two")
tracker:stop()
assert(not tracker:read_latest(frame) and frame.state == leap.STOPPED and not frame.valid)
connect()
next_frame("empty")
tracker:stop()
frame = nil
collectgarbage()
-- All of these came from the first connection, before any overwritten frames.
close(hand:get_palm_velocity().x, -2)
close(pos.y, 0.2)
close(pose:get(2, 3), 0.3)
close(tip:get_next_joint().y, 0.163)
