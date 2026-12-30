# Windows validation

Tested on 30 December 2026 on Windows 11 Enterprise x64, Intel Core i7-10700, MSVC 19.51, Python 3.12.5, pyPEG2 2.15.2 and [FABGen bbfd559](https://github.com/astrofra/FABGen/tree/bbfd5594a238b399068c6344d306e0ffca79116a). The host used Lua 5.4.4 with 64-bit integers. The original Leap Motion Controller was connected over USB. Hyperion 6.2.0 supplied LeapC and the tracking service, both reporting 6.2.0.0-c98d293a.

## Live tracking

The native probe received 280 frames in a ten-second run with no hands. The first Lua console run lasted 180 seconds and included a deliberate one-hand, two-hand, pinch, fist and removal sequence. The service delivered 5,152 tracking events, about 28.6 per second. Lua consumed 5,149 distinct valid snapshots. Latest-frame reads can skip events.

| Hands per frame | Valid frames read by Lua |
| --- | ---: |
| Zero | 4,058 |
| One | 968 |
| Two | 123 |

Both handedness values appeared. Pinch and grab each reached 1.00. The stream returned to zero hands after removal. The tracker rejected zero malformed frames, made zero reconnection attempts and stopped in 16.1 ms. During the first two seconds, six reads crossed the 100 ms age threshold between arrivals. The example cleared active poses and recovered on the next fresh sample.

The two-hand run preceded a change to the Lua registry keys for `Tracker` and `FrameBuffer`. Live empty frames and scripted two-hand data were checked again after that change. A separate coexistence check loaded Harfang 4.0.0 and `leap` in both orders, constructed an engine vector and read current frames through the Lua module. The module imports Lua, LeapC and runtime/system DLLs. Its entry point is `luaopen_leap`.

## Automated coverage

Run `ctest --test-dir build/win -C Release --output-on-failure` after building.

| Test | Scope |
| --- | --- |
| `loader` | Load the real shared module. Exercise error handling, repeated start/stop, Lua scope cleanup, garbage collection and VM shutdown with a running tracker. |
| `replay` | Run the same generated binding against a scripted implementation of the six LeapC calls. Check IDs and timestamps above 2^53, units, a 90 degree rotation, every finger segment, truncation, invalid poses, stale frames, pause, simulated USB loss, service reconnection and retained values. |
| `live` | With `-DLEAP_TEST_LIVE=ON`, require a current frame within five seconds. An empty field of view is sufficient. |

The replay executable links no LeapC client library. It uses the SDK headers at build time and has no access to the live camera. The tests use no engine libraries.

A separate source checkout with a fresh FABGen clone passed all three tests in Release. The installed demo also ran from a directory containing spaces and accented characters with only Windows directories on the initial PATH. A deliberately missing SDK path produced a setup diagnostic and a nonzero exit.

## Timing

The benchmark discards 100 warm-up reads, then measures 5,000 calls using the host monotonic clock. Times below are microseconds. The two-hand run traverses 40 finger bones and both arms, reads joints, builds pose matrices and samples scalar components. It uses a fixed synthetic frame in a tight loop. The live run sleeps between reads with an empty field of view. The runs have different scheduling and allocation patterns.

| Work | Median | p95 | p99 | Maximum |
| --- | ---: | ---: | ---: | ---: |
| Live read, no hands | 8.2 | 12.7 | 20.4 | 271.0 |
| Synthetic read | 0.4 | 0.7 | 1.0 | 44.9 |
| Synthetic read and two skeletons | 59.5 | 200.5 | 441.4 | 37,291.4 |

The longest skeleton iteration took 37.3 ms. These measurements include Lua and host scheduling effects. They give no bound on worst-case execution time or end-to-end tracking latency.

To repeat the measurements in PowerShell, use the same Lua folder as in the [build instructions](README.md).

```powershell
$env:PATH = "$lua;$env:PATH"
.\build\win\Release\replay.exe tests/benchmark.lua
Push-Location build/win/Release
lua.exe -E ../../../tests/benchmark.lua
Pop-Location
```

Physical USB replugging, restarting the Windows service during acquisition, a 30-minute soak and macOS hardware remain untested. This release covers Lua 5.4 on Windows x64.
