local leap = require("leap")
assert(_VERSION == "Lua 5.4" and math.maxinteger > 2 ^ 53)
assert(leap.THUMB == 0 and leap.PINKY == 4 and leap.DISTAL == 3)
local f = leap.FrameBuffer()
local t = leap.Tracker()
assert(not t:read_latest(f) and not f.valid and f.hand_count == 0)
assert(t:get_status().state == leap.STOPPED and t:get_status():state_name() == "stopped")
assert(not pcall(f.get_hand, f, 0))
assert(not pcall(t.read_latest, t, t))
assert(not pcall(t.stop, f))
assert(not pcall(t.set_stale_timeout_ms, t, 0))
assert(not pcall(leap.sleep_ms, -1))
assert(not pcall(leap.sleep_ms, 65536))
f.valid = true
assert(not f.valid)

local function close_with_error()
	local scoped <close> = t
	assert(scoped:start())
	error("scope exit")
end
local ok, err = pcall(close_with_error)
assert(not ok and err:find("scope exit"))
assert(t:get_status().state == leap.STOPPED)

for i = 1, 5 do
	assert(t:start() and t:start())
	leap.sleep_ms(5)
	t:stop()
	t:stop()
	assert(not t:read_latest(f) and not f.valid and f.state == leap.STOPPED)
end

local garbage = leap.Tracker()
assert(garbage:start())
garbage = nil
collectgarbage()
-- Force the VM to finalize a running tracker before unloading the module.
assert(t:start())
leap.sleep_ms(30)
