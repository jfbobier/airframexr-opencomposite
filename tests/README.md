# OpenVR compatibility checks

## Timing, haptic scheduling and overlay geometry

Run from the repository root with the OpenXR SDK submodule populated.
The tests use deterministic clock values and require no headset.

```sh
c++ -std=c++20 -pthread -Wall -Wextra -Ilibs/openxr-sdk/include tests/compatibility.cpp -o /tmp/oc-compatibility
/tmp/oc-compatibility
```

The display property prefers [xrGetDisplayRefreshRateFB](https://registry.khronos.org/OpenXR/specs/1.1/man/html/xrGetDisplayRefreshRateFB.html)
when the runtime offers it. A 100 Hz display can give the application one
frame every 20 ms. The test checks that the property remains at 100 Hz in
that case. Without a usable query the bridge estimates the rate from
[predictedDisplayPeriod](https://registry.khronos.org/OpenXR/specs/1.1/man/html/XrFrameState.html).
Before it has either measurement, the fallback is 90 Hz.

Frame time remaining estimates the next application deadline from the most
recent wait. Cumulative presents count successful application projection
submissions. OpenXR provides no equivalent measurement for physical scanout,
SteamVR motion smoothing or reprojection counts. Those queries return
unavailable, false or zero. Prediction IDs cover only poses requested in
the last 16 waits, up to 100 ms old.

## Windows x64 simulator smoke test

Use a fresh, non-elevated x64 Visual Studio developer PowerShell in the
checkout. Build the bridge first. Use a trusted OpenVR loader and the stock
OpenXR Simulator with a Touch-compatible profile. Set the three placeholder
paths to your local files. Run in a separate shell so the environment stays
local to this test.

```powershell
$bridge = 'C:\path\to\vrclient_x64.dll'
$loader = 'C:\path\to\openvr_api.dll'
$env:XR_RUNTIME_JSON = 'C:\path\to\openxr_simulator.json'
$run = New-Item -ItemType Directory -Path (Join-Path $env:TEMP ([guid]::NewGuid().ToString()))
$env:VR_OVERRIDE = $run.FullName
$env:VR_CONFIG_PATH = Join-Path $run.FullName 'config'
$env:VR_LOG_PATH = Join-Path $run.FullName 'logs'
$env:SIMXR_DATA_DIR = Join-Path $run.FullName 'sim'
$bin = Join-Path $run.FullName 'bin'
New-Item -ItemType Directory -Path $bin,$env:VR_CONFIG_PATH,$env:VR_LOG_PATH,$env:SIMXR_DATA_DIR | Out-Null
Copy-Item -LiteralPath $bridge -Destination $bin
'initUsingVulkan=false' | Set-Content -Encoding ascii (Join-Path $bin 'opencomposite.ini')
$exe = Join-Path $run.FullName 'openvr_smoke.exe'
$obj = Join-Path $run.FullName 'openvr_smoke.obj'
cl.exe /nologo /EHsc /O2 /std:c++17 /IOpenVRHeaders tests\openvr_smoke.cpp "/Fe:$exe" "/Fo:$obj"
if ($LASTEXITCODE) { throw 'Build failed' }
& $exe $loader (Resolve-Path tests\actions.json).Path
if ($LASTEXITCODE) { throw 'Smoke test failed' }
```

The test requests a pose before submitting textures, checks the cached
pose, exercises a synthetic skeleton and two output bindings, checks
older binding record sizes, and rejects overlay pulses without a target.
It expects the simulator to expose both bound hands. It makes vibration
requests, including one at full amplitude after clamping. Use the simulator
for this test. API success alone cannot establish controller behavior.

## Controller checks on a streamer

* With a headset connected, compare the reported display frequency with
  the current runtime display rate. Also sample under half-rate rendering.
* Compare left and right output independently. Verify that a delayed pulse
  starts on the first input or frame update after its deadline. Changing
  sessions or reloading bindings clears queued pulses.
* Positive frequencies pass through in Hz. Zero frequency asks OpenXR to
  choose a controller frequency. A positive amplitude with zero duration
  requests the shortest pulse. Zero amplitude stops that output. The
  bridge clamps amplitudes above one and rejects negative or nonfinite
  inputs. See [Valve's haptic events](https://github.com/ValveSoftware/openvr/blob/master/docs/Driver_API_Documentation.md#haptic-events)
  and [OpenXR vibration units](https://registry.khronos.org/OpenXR/specs/1.1/man/html/XrHapticVibration.html).
* Verify silence with `haptics=false`. For a visible flat absolute overlay,
  verify pointer feedback with one controller aimed at it. An ambiguous
  pointer without a known owner should produce no vibration.

## D3D11 side-by-side regression check

Use the stock OpenXR Simulator with D3D11 and 896 x 960 per eye. Compare two fresh sessions,
first with the default configuration, then with `cropSideBySide=false` in `opencomposite.ini`.

- Submit a single 1792 x 960 BGRA8 texture with distinct content in each half. Use normalized
  horizontal bounds [0, 0.5] for the left eye and [0.5, 1] for the right, with full vertical bounds.
- With the default configuration, expect two 896 x 960 swapchains and both view rectangles at
  origin (0, 0). With cropping disabled, expect two 1792 x 960 swapchains and x offsets of 0 and
  896. Check that the two eyes show the same content in both sessions.
- Submit two separate 896 x 960 eye textures with full bounds. Both configurations should retain
  their 896 x 960 dimensions. Check that partial bounds other than exact halves retain their
  original subrectangles.

The simulator logs swapchain dimensions. To inspect the submitted rectangles, place an empty
JSON object in a file named `projection_log_dump_request` under `SIMXR_DATA_DIR` during rendering.
Read `left_rect` and `right_rect` in the resulting `projection_log.json`.
