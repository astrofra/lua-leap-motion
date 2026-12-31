# lua-leap-motion

Read Leap Motion hand tracking from Lua 5.4 with `require("leap")`. A C++17 worker polls LeapC and publishes a complete snapshot for the Lua thread. The module uses FABGen and runs without a game engine.

Tested on macOS arm64 and Windows x64 with an original Leap Motion Controller and Ultraleap Hyperion 6.2.0. See the [changelog](CHANGELOG.md) and [hardware results](VALIDATION.md).

## Run the 3D tutorial

Install [Ultraleap Hyperion](https://www.ultraleap.com/downloads/leap-controller/), connect the controller and extract the tutorial ZIP for your platform from [Releases](https://github.com/astrofra/lua-leap-motion/releases). The ZIP includes Lua, HARFANG, the Leap Motion module, LeapC and compiled assets.

| Platform | Run the tutorial | Try your edits |
| --- | --- | --- |
| macOS 14+ on Apple Silicon | Open `Harfang Leap Motion.app` | Run `sh run.sh` in the extracted folder |
| Windows x64 | Double-click `run.cmd` | Run `run.cmd` again |

Hold one or two hands above the sensor. Pinch or make a fist to see the values change. Lift a hand out of view, then bring it back to change its colour. Press **Esc** to quit.

Edit `input_leap_motion.lua` next to the launcher. The macOS app keeps its original copy inside the signed bundle. See the [tutorial source](https://github.com/astrofra/harfang3d/blob/1d0cc1b0721445014d05c2b396bf337bbf24db87/tutorials/input_leap_motion.lua) and [packaging instructions](packaging/harfang/README.md).

## Run the console example on macOS with Apple Silicon

1. Install [Ultraleap Hyperion for Apple Silicon](https://www.ultraleap.com/downloads/leap-controller/). The installer sets up the tracking service and SDK. Plug in the controller with the black face up.
2. From the installed folder, run `./demo.command 30` or double-click `demo.command`. The launcher looks for a sibling HARFANG runtime at `../lua/hg_lua/lua`, then `lua5.4` and `lua` on PATH. You can also run `lua -E examples/hands.lua 30` from the directory containing `leap.so`.
3. Hold one hand 20–30 cm above the sensor, add the other, pinch and close a fist. Look for `device_ready`, palm coordinates, index tip height, pinch and grab strength. Removing both hands should return the count to zero.

To use the module in another project, add the directory containing `leap.so` to `package.cpath` with a `/?.so` suffix. The module uses the host's Lua 5.4 runtime and loads LeapC from the SDK location selected at build time.

## Run the console example on Windows

1. Install the tracking service and SDK from the [Ultraleap controller downloads](https://www.ultraleap.com/downloads/leap-controller/). Plug in the controller and lay it flat, black face up.
2. Build and install the module using the commands below. If you already have the installed folder, use it directly.
3. Run `demo.cmd` from the installed folder. Hold one hand about 25 cm above the sensor, add the other, pinch and make a fist. The console reports the palm position, index tip height, pinch and grip for each hand. The default run is 30 seconds. Use `demo.cmd 120` for two minutes.

The launcher uses the local SDK and leaves your system PATH unchanged. For a custom installation set `LEAPSDK_INSTALL_LOCATION` to the folder containing `include` and `lib`. For a different Lua host, make `leap.dll` visible to Lua's `package.cpath` and the matching x64 `LeapC.dll` visible to Windows. Keep the same `lua54.dll` as the host.

## Read a frame

```lua
local leap = require("leap")
local tracker <close> = leap.Tracker()
local frame = leap.FrameBuffer()

if not tracker:start() then
    error(tracker:get_status():error_message())
end

local deadline = leap.now_ms() + 10000
while leap.now_ms() < deadline do
    local changed = tracker:read_latest(frame)
    if changed and frame.valid then
        for i = 0, frame.hand_count - 1 do
            local hand = frame:get_hand(i)
            local palm = hand:get_palm_position()
            local tip = hand:get_bone(leap.INDEX, leap.DISTAL):get_next_joint()
            print(hand.id, palm.x, palm.y, palm.z, tip.y, hand.pinch_strength)
        end
    end
    leap.sleep_ms(5)
end
tracker:stop()
```

In an application, call `read_latest` once per update. **Check `frame.valid` on every call**, even when `changed` is false. A frame can expire while the device is silent. The console example [hands.lua](examples/hands.lua) includes connection status and cleanup.

## Tracking API

| Call | Behaviour |
| --- | --- |
| `leap.Tracker()`, `leap.FrameBuffer()` | Allocate a tracker and a reusable destination. Use one application thread per tracker. |
| `tracker:start()` | Returns true when the worker is running. Device discovery is asynchronous. |
| `tracker:read_latest(frame)` | Returns true for a new snapshot, including a zero-hand frame. Refreshes age and validity every time. Intermediate frames can be skipped. |
| `tracker:set_stale_timeout_ms(ms)` | Sets the maximum usable age in positive integer milliseconds. Default 100. |
| `tracker:get_status()` | Returns a copy of the current status. |
| `tracker:stop()` | Joins the worker. Safe to repeat and to restart afterwards. Lua 5.4 scope exit with `<close>` and garbage collection also stop it. |
| `leap.now_ms()`, `leap.sleep_ms(ms)` | Monotonic host clock and a console sleep helper. Sleep accepts integers from 0 to 60000. |

`frame.valid` with `hand_count == 0` means the sensor sees no hands. Missing, disconnected and expired input clears both validity and count. End active interactions in either case. Key persistent state by `epoch`, `device_id` and `hand.id`. A hand can acquire a different ID after disappearing.

The module follows the service's default device. It keeps two hands, preferring previously selected IDs, then lower IDs. `truncated` indicates additional hands. Each hand, bone, vector, quaternion, pose and status returned by a getter owns its data and survives later reads, garbage collection and shutdown.

| Value | Available data |
| --- | --- |
| Frame | `valid`, `hand_count`, `truncated`, `state`, `device_id`, `epoch`, publication `sequence`, SDK tracking `frame_id`, `timestamp_us`, `age_ms`, `get_hand(i)` |
| Hand | `id`, `is_left`, `valid`, `visible_time_us`, `pinch_strength`, `pinch_distance`, `grab_strength`, `grab_angle`, `palm_width` |
| Palm | `get_palm_position()`, `get_palm_velocity()`, `get_palm_normal()`, `get_palm_direction()`, `get_palm_orientation()`, `get_palm_pose()` on the hand |
| Skeleton | `hand:get_arm()`, `hand:is_extended(digit)`, `hand:get_bone(digit, segment)` |
| Bone | `valid`, `length`, `width`, `get_prev_joint()`, `get_next_joint()`, `get_orientation()`, `get_pose()` |
| Status | `state`, `state_name()`, `last_error`, `error_message()`, `device_id`, `epoch`, cumulative `received`, `published`, `rejected`, `overflows`, `reconnects` |

Method indices start at zero. Use `leap.THUMB`, `INDEX`, `MIDDLE`, `RING`, `PINKY` and `leap.METACARPAL`, `PROXIMAL`, `INTERMEDIATE`, `DISTAL` from the module. The thumb metacarpal can have zero length. Check `bone.valid` before using its pose. Invalid indices raise a Lua error.

Positions, distances and velocities use metres and metres per second. Angles use radians. The sensor axes are right-handed. Vectors expose `x,y,z` and normalized quaternions expose `x,y,z,w`. Matrices use column vectors. Read `pose:get(row, column)` with indices 0 to 3. Column 3 holds the palm position or the bone's previous joint. Timestamps and IDs remain integers. Use `age_ms` for freshness because the SDK and host clocks have different origins.

## Build from source

Use CMake 3.22+, a C++17 compiler, the Ultraleap 6 SDK, Python 3, pyPEG2 and [FABGen](https://github.com/astrofra/FABGen/tree/bbfd5594a238b399068c6344d306e0ffca79116a). The Lua development files must match the Lua 5.4 host with 64-bit integers.

### macOS arm64

Run these commands from the repository root with Lua 5.4 installed, FABGen checked out at the revision above in `../FABGen`, and pyPEG2 2.15.2 in the active Python environment. The example uses the shared build and install directories alongside the repository.

```sh
cmake -S . -B ../build/lua-leap-motion -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$PWD/../install/lua-leap-motion" \
  -DLEAP_TEST_LIVE=ON
cmake --build ../build/lua-leap-motion --parallel
ctest --test-dir ../build/lua-leap-motion --output-on-failure
cmake --install ../build/lua-leap-motion
../install/lua-leap-motion/demo.command 30
```

For a specific Lua distribution, pass `-DLUA_INCLUDE_DIR=...`, `-DLUA_LIBRARY=...` and `-DLUA_EXECUTABLE=...` together. The SDK is detected inside `/Applications/Ultraleap Hand Tracking.app`. Set `LEAPSDK_INSTALL_LOCATION` for a custom SDK location. To check device discovery independently of Lua, run `"/Applications/Ultraleap Hand Tracking.app/Contents/bin/leapctl" devices`.

### Windows x64

This example uses a single Lua folder containing headers, `lua54.lib`, `lua54.dll` and `lua.exe`.

```powershell
python -m pip install pyPEG2==2.15.2
git clone https://github.com/astrofra/FABGen.git build/FABGen
git -C build/FABGen checkout bbfd5594a238b399068c6344d306e0ffca79116a
$lua = "C:/deps/lua54"
cmake -S . -B build/win -A x64 `
    "-DFABGEN_ROOT=$PWD/build/FABGen" "-DLUA_INCLUDE_DIR=$lua" `
    "-DLUA_LIBRARY=$lua/lua54.lib" "-DLUA_EXECUTABLE=$lua/lua.exe" `
    -DLEAP_INSTALL_LUA_RUNTIME=ON
cmake --build build/win --config Release --parallel
ctest --test-dir build/win -C Release --output-on-failure
cmake --install build/win --config Release
.\installs\demo.cmd
```

The default installation folder is `installs/`. The optional Lua runtime includes its license in `licenses/lua.h`. The SDK and tracking service stay external. Python and FABGen are only needed at build time. For a native-only build pass `-DLEAP_BUILD_LUA=OFF` and run `leap_probe.exe` from the build output.

Enable `-DLEAP_TEST_LIVE=ON` to require live hardware in CTest. The default suite exercises module loading and a scripted LeapC event stream. See [VALIDATION.md](VALIDATION.md) for profiling and test coverage.

## Troubleshooting

- If `require("leap")` fails, check `package.cpath`, x64 architecture, the Visual C++ runtime, `lua54.dll` and `LeapC.dll`.
- If status stays at `leap.CONNECTING` or `leap.RECONNECTING`, check the Ultraleap Tracking Service. For `leap.SERVICE_CONNECTED`, check USB and the camera in the Ultraleap control panel.
- If `leap.DEVICE_READY` produces expired frames, inspect `frame.age_ms` and the system load. A higher timeout lets older poses remain actionable for longer.

Project sources use the [repository license](LICENSE). Lua, FABGen and the Ultraleap SDK retain their own licenses. This repository contains no vendor binaries.
