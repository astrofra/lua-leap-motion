# Changelog

## v0.9.0 — 2026-12-31

The first release of **lua-leap-motion** brings Leap Motion hand tracking to Lua 5.4. Use `require("leap")` in your own application or explore the data in an editable HARFANG 3D tutorial.

### Hand tracking

- Read the latest frame from a background worker with `tracker:read_latest(frame)`. Each frame contains up to two hands, with IDs, handedness, palm poses, wrist and finger joints, bone rotations, pinch strength and grab strength.
- Keep hand and bone values across frames. Lua owns the returned data, so it remains usable after the next read or tracker shutdown.
- Distinguish an empty view from lost tracking. A valid frame with zero hands means the sensor sees no hands. Disconnected or stale data clears `frame.valid`. The default timeout is 100 ms.
- Inspect device state, frame age and reconnect counts. Stop the tracker explicitly or let Lua 5.4 close it at scope exit with `<close>`.

### HARFANG 3D tutorial

The [Lua tutorial](https://github.com/astrofra/harfang3d/blob/1d0cc1b0721445014d05c2b396bf337bbf24db87/tutorials/input_leap_motion.lua) draws joints as spheres and bones as cylinders under a spotlight. Each hand has its own palette and changes colour when it returns to view. The overlay shows frame age, hand IDs, pinch and grab strength.

Both ZIPs include Lua 5.4.4, HARFANG 4.0.0, the Lua module, LeapC 6.2.0 and precompiled assets. Install the [Ultraleap Hyperion tracking service](https://www.ultraleap.com/downloads/leap-controller/) separately.

| Platform | Launch |
| --- | --- |
| macOS 14+ on Apple Silicon | Open the signed and notarized app for the original demo. Use `sh run.sh` to run your edits to `input_leap_motion.lua`. |
| Windows x64 | Extract the whole folder and double-click `run.cmd` to run `input_leap_motion.lua`. |

### Examples and tests

- Added a [Lua console example](https://github.com/astrofra/lua-leap-motion/blob/v0.9.0/examples/hands.lua), a native connection probe and automated tests for module loading, frame replay and live tracking.
- Verified the Lua module with an original Leap Motion Controller on macOS and Windows. The packaged tutorial was tested with the sensor on macOS. Windows package checks under Wine covered the launcher, DLL loading and resource access. Live rendering on a Windows PC remains unverified.

See the [hardware test results](https://github.com/astrofra/lua-leap-motion/blob/v0.9.0/VALIDATION.md) for measurements and limitations.
