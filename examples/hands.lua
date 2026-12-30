local leap = require("leap")
local seconds = tonumber(arg[1]) or 30
local tracker <close> = leap.Tracker()
local frame = leap.FrameBuffer()

if not tracker:start() then
	error(tracker:get_status():error_message())
end

-- Each read replaces the buffer. A zero-hand frame is a live measurement.
local start = leap.now_ms()
local next_print = start
local last_state, last_count
local counts = { [0] = 0, 0, 0 }
local max_pinch, max_grab = 0, 0
local left, right = false, false
local stale = 0

while leap.now_ms() - start < seconds * 1000 do
	local fresh = tracker:read_latest(frame)
	local now = leap.now_ms()
	if frame.state ~= last_state then
		local status = tracker:get_status()
		print(string.format("%s  device %d  %s", status:state_name(), status.device_id, status:error_message()))
		last_state = frame.state
	end

	if fresh and frame.valid then
		local count = frame.hand_count
		counts[count] = counts[count] + 1
		local display = now >= next_print or count ~= last_count
		if display then
			local label = count == 1 and "hand" or "hands"
			print(string.format("%5.1fs  %d %s  age %4.1f ms", (now - start) / 1000, count, label, frame.age_ms))
			next_print = now + (count > 0 and 250 or 2000)
			last_count = count
		end
		for i = 0, count - 1 do
			local hand = frame:get_hand(i)
			left = left or hand.is_left
			right = right or not hand.is_left
			max_pinch = math.max(max_pinch, hand.pinch_strength)
			max_grab = math.max(max_grab, hand.grab_strength)
			if display then
				local p = hand:get_palm_position()
				local tip = hand:get_bone(leap.INDEX, leap.DISTAL):get_next_joint()
				print(string.format("  %-5s #%d  palm (%+.3f, %+.3f, %+.3f) m  index y %.3f m  pinch %.2f  grab %.2f",
					hand.is_left and "left" or "right", hand.id, p.x, p.y, p.z, tip.y,
					hand.pinch_strength, hand.grab_strength))
			end
		end
	elseif not frame.valid then
		if fresh then
			stale = stale + 1
		end
		if last_count then
			print("Tracking unavailable")
			last_count = nil
		end
	end
	io.flush()
	leap.sleep_ms(5)
end

-- Stop explicitly. Lua 5.4 also calls stop on scope exit, including errors.
local before = leap.now_ms()
tracker:stop()
local elapsed = leap.now_ms() - before
local status = tracker:get_status()
print(string.format("Frames with 0/1/2 hands: %d / %d / %d  left %s  right %s  max pinch %.2f  max grab %.2f",
	counts[0], counts[1], counts[2], left, right, max_pinch, max_grab))
print(string.format("Received %d  rejected %d  stale on first read %d  reconnects %d  stop %.1f ms",
	status.received, status.rejected, stale, status.reconnects, elapsed))
if counts[0] + counts[1] + counts[2] == 0 then
	error("No current frames. Check the Ultraleap service and camera in the control panel.")
end
