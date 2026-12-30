-- Use replay for two known hands, or run this file with the real Lua module.
local leap = require("leap")
local tracker <close> = leap.Tracker()
local frame = leap.FrameBuffer()
assert(tracker:start())

local function wait_for(condition)
	local deadline = leap.now_ms() + 5000
	while not condition() do
		assert(leap.now_ms() < deadline, "tracking timeout")
		leap.sleep_ms(1)
	end
end

if emit then
	tracker:set_stale_timeout_ms(60000)
	wait_for(function()
		return tracker:get_status().state == leap.SERVICE_CONNECTED
	end)
	emit("device")
	wait_for(function()
		return tracker:get_status().state == leap.DEVICE_READY
	end)
	emit("two")
end
wait_for(function()
	tracker:read_latest(frame)
	return frame.valid
end)

local function consume(bone)
	local p, q = bone:get_prev_joint(), bone:get_next_joint()
	local pose = bone:get_pose()
	return p.x + q.y + pose:get(2, 3) + bone.width
end

local function skeleton()
	local sum = 0
	for i = 0, 1 do
		local hand = frame:get_hand(i)
		local pose = hand:get_palm_pose()
		sum = sum + pose:get(1, 3) + consume(hand:get_arm()) + hand.pinch_strength
		for d = 0, 4 do
			for b = 0, 3 do
				sum = sum + consume(hand:get_bone(d, b))
			end
		end
	end
	return sum
end

local function report(label, values)
	local n = #values
	if n == 0 then
		return
	end
	table.sort(values)
	print(string.format("%-22s n=%d  median %.2f  p95 %.2f  p99 %.2f  max %.2f us",
		label, n, values[math.ceil(n * 0.50)], values[math.ceil(n * 0.95)], values[math.ceil(n * 0.99)], values[n]))
end

local reads, hands = {}, {}
local checksum = 0
for i = 1, 5100 do
	local start = leap.now_ms()
	tracker:read_latest(frame)
	local elapsed = leap.now_ms() - start
	if frame.valid and frame.hand_count == 2 then
		checksum = checksum + skeleton()
		if i > 100 then
			hands[#hands + 1] = (leap.now_ms() - start) * 1000
		end
	end
	if i > 100 then
		reads[#reads + 1] = elapsed * 1000
	end
	if not emit then
		leap.sleep_ms(1)
	end
end
local stop = leap.now_ms()
tracker:stop()
local stop_ms = leap.now_ms() - stop
report("read_latest", reads)
report("read + two skeletons", hands)
print(string.format("stop %.2f ms  checksum %.2f", stop_ms, checksum))
if emit then
	assert(#hands == 5000 and checksum > 0)
end
