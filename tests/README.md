Flight-control and quicksave regression tests
============================================

Initialize the repository submodules, then run with any supported native C11
toolchain and CMake 3.23 or newer:

```sh
cmake -S tests -B build/input-tests
cmake --build build/input-tests
ctest --test-dir build/input-tests --output-on-failure
```

This standalone target needs no SDL installation, GPU, game assets, or physical
controller. Assertions stay enabled in Release builds. The test executable
compiles the production adapters, keyboard mapping, action dispatch, mouse
flight adapter, FEINPUT, axis scaling, and V6 replay codec. A synthetic host
provides focus, scene, keyboard, mouse, pause, and physical throttle samples.
Unrelated rendering and storage fixtures abort if entered.

Coverage includes:

- The production UI capture state machine accepts punctuation, ISO and
  international scan codes with all 16 modifier combinations, even alongside
  composed Hungarian text. Tests also cover release arming, modifier-only
  binding, repeat rejection, Escape, lost focus, overflow and timeout. These
  headless checks do not exercise the Windows keyboard driver/backend.

- Classic W/S/Q/E commands and Modern suppression of press/repeat events.
- Ctrl alternatives, Shift communications, and Alt+E eject.
- Configurable held-action sources and reserved default movement keys.
- Throttle integration across 28/16/8/4/1/0.1 ms intervals, plus fractional
  increments at 1 microsecond, physical-device polling, saturation, release,
  opposite-key cancellation, and resynchronization after a preset changes.
- Independent keyboard roll merged with mouse axes in FEINPUT, cancellation
  with both keys held, physical roll fallback, and ship-rate scaling.
- Mouse virtual-stick activation through the actual raw-input path without a
  detected joystick, with simultaneous keyboard roll and invert-Y handling.
- Pause, lost focus, maps, frontend, replay playback, visible engine cursor,
  keyboard blocking, and settings boundaries; returning requires a fresh press.
- Pointer release does not restore conflicting legacy movement-key commands.
- V6 18-byte replay frame round trips for yaw, pitch, roll, fire, and throttle.

Quicksave tests compile the production save service, file envelope, mission
codec and timing-checkpoint implementation against a headless storage/host
fixture. They cover:

- Save/load of object position, throttle, hull damage, AI order, mission score,
  mission clock, RNG and timing state, including reconstruction of native aliases.
- A separate process reading the slot written by the first process and resuming
  through the concourse, mission preparation and pending-restore hooks.
- Mission restart with a stale history alias and a new allocation, using the
  production Landru memory-handle allocator. A canary verifies that quickload
  never writes the stale buffer. Saving also works before the first radio
  message initializes the global alias. Missing/undersized history handles
  reject loading before engine-state mutation.
- Restoring in flight or through pending startup resume preserves the model
  asset generation, so already uploaded scene meshes are not invalidated and
  rebuilt from released CPU upload data. The headless fixture checks this
  lifecycle signal; it does not render the PIP view.
- Rejection of corruption at every byte, all truncated file lengths, appended
  data and incompatible layouts/settings.
- Retaining the previous slot after a failed atomic-write request, rejected
  timing restores, and pause, map, hyperspace, replay-view and non-flight
  restrictions.

These fixtures do not run the real mission loader, task stack, graphics or audio.
An in-game save, quit, restart and resume remains a manual acceptance check.

Validation performed on Windows
-------------------------------

The native executable built and passed through CTest using Zig's Clang 21.1.0
compiler. Changed application files `user.c`, `app_config.c`, `settings.c`, and
`mouse_options.c` also compiled to native Windows objects with
`-std=c11 -Wall -Wextra -Werror`. Changed C files pass clang-format, and
`git diff --check` passes.

The full Windows Release application subsequently built and linked successfully
through `packaging/windows/Dockerfile` using Docker Desktop's WSL 2 Linux
backend. All 599 application/resource build steps completed and the artifact
exported as `build/artifacts/opentie-0.0.0-dev-windows-x86_64-release.zip`.
Windows checkouts require LF dependency patches; `.gitattributes` now preserves
that format. The source changes in those patches remain identical.

The extracted `OpenTIE.exe` launched successfully on Windows with both the
Steam `collectors_cd` (TIE95) and `remastered` (TIE98) installation folders.
The native window responded and displayed the opening cinematic. Startup logs
confirmed game data loading, audio initialization, and active GPU/HDR output.

Headless checks verify command generation, merging, and replay serialization.
They do not replace flight testing with original game data, physical joystick
and gamepad testing, settings UI interaction, or a complete recorded mission
played back in-game. Ship physics, auto-bank handling, AI, missions, rendering,
weapon behavior, and replay version/layout were not changed.

The persistent-quicksave Windows Release build also compiled and linked all 601
steps through the same Docker workflow. All four CTest cases passed, including
the separate-process resume fixture. The package is
`build/artifacts/opentie-0.0.0-quicksave-windows-x86_64-release.zip`.

The keyboard-menu update adds a fifth passing CTest case. A native SDL check on
the Hungarian Windows layout also confirmed the expected accent and punctuation
labels and accepted the raw-keyboard hint. This does not simulate physical key
presses: capture with the user's keyboard remains a manual acceptance check.

The quickload history-lifetime fix passes six CTest cases, including the
dedicated `quicksave_mission_restart` case. The runtime fixture now uses the
production memory-handle allocator instead of a permanently valid history
array. These headless tests do not certify live GPU mission stability.
