# OpenTIE

[![GitHub Release](https://img.shields.io/github/v/release/elyosh/OpenTIE)](https://github.com/elyosh/OpenTIE/releases/latest)
[![Visit our Discord server](https://img.shields.io/discord/1533001488391995442)](https://discord.gg/WBvYzczWfG)

![Screenshot of OpenTIE](assets/opentie-001.jpg)

OpenTIE is an open-source reimplementation of *Star Wars: TIE Fighter* for
Windows, macOS, and Linux. It runs the original game data natively on current
systems and supports both the 1995 Collector's CD-ROM and the 1998 Windows
release.

With both editions installed, OpenTIE can combine the 1995 menus, cutscenes,
and adaptive iMUSE soundtrack with the 1998 flight simulation and 3D assets.

> [!IMPORTANT]
> OpenTIE does not include any content from the original game. A complete
> installation of at least one supported edition is required. Install both
> editions to use the recommended combination.
>
> *Star Wars: TIE Fighter Special Edition* is available from
> [GOG](https://www.gog.com/en/game/star_wars_tie_fighter_special_edition) and
> [Steam](https://store.steampowered.com/app/355250/STAR_WARS_TIE_Fighter_Special_Edition/).

## The best of both editions

The 1995 and 1998 releases each have their own presentation, flight simulation,
and soundtrack. OpenTIE lets the menus and cutscenes, flight simulation, and
music be selected independently.

The recommended configuration combines:

- the 1995 menus and cutscenes
- the 1998 flight simulation and 3D assets
- the adaptive 1995 iMUSE soundtrack

This retains the 1998 flight presentation without giving up the interactive
music of the Collector's CD-ROM. Either supported edition can also be played
on its own.

## Adaptive music

OpenTIE reimplements the adaptive iMUSE soundtrack from the 1995 Collector's
CD-ROM. The music responds to mission events and moves seamlessly between
themes during flight.

OpenTIE can emulate Roland SC-55 Sound Canvas, the hardware for which the game’s
music was originally composed. This requires compatible SC-55 ROMs supplied by
the user.

Built-in Sound Blaster-compatible OPL3 emulation is available for the classic
FM-synth sound, while FluidSynth can play the soundtrack with a user-selected
SoundFont.

The original prerecorded TIE98 music remains available when the complete 1998
experience is preferred.

## Graphics

OpenTIE offers classic and modern graphics modes. Classic mode preserves the
original presentation, while modern mode combines the original models and
cockpit artwork with high-resolution rendering and substantially more advanced
lighting.

Modern graphics include:

- shadows, ambient occlusion, and bloom
- motion blur
- MSAA and AMD FidelityFX FSR 3.1.4 anti-aliasing and upscaling
- HDR output

Press `TAB` while the game is running to switch between classic and modern
graphics.

## Smoother flight

Flight simulation can update at up to 240 Hz to match modern high-refresh-rate
displays, providing smoother motion and more responsive controls. The original
TIE95 and TIE98 timing modes remain available when their exact behavior is
preferred.

Flight can be played with a mouse and keyboard, gamepad, or joystick. Mouse
flight offers both classic controls and a virtual stick, with adjustable
sensitivity and Y-axis inversion.

### Keyboard bindings and international layouts

On the **Keyboard** page, choose an action and **Add Binding**, release any held
keys, then press the desired key or combination. Bindings use physical key
positions, including punctuation, ISO and international keys. The menu shows
the active layout's label followed by the physical name when they differ.
The ASCII menu font uses accent names (for example, `E acute (;)` for É and
`U double acute (\)` for Ű). Other non-ASCII labels use Unicode code points.
Configuration files retain the
physical names so existing bindings remain stable across layout changes.
Windows uses SDL's raw keyboard backend; text entry still follows your layout.

### Modern keyboard and mouse flight

In **OpenTIE Settings → Mouse**, select **Flight Control Preset → Modern KB+M**.
The default **Classic** preset keeps the original bindings. Mouse steering still
uses the existing Classic or Virtual Stick mode, sensitivity, invert-Y setting,
and relative capture; select either mouse mode to taste. Enable Mouse Flight
Control to capture the pointer. No joystick or gamepad is required.

| Input | Modern KB+M action |
|---|---|
| Mouse X / Y | Yaw / pitch |
| Hold W / S | Smoothly increase / decrease throttle |
| Hold Q / E | Roll left / right independently of mouse steering |
| Left mouse button | Fire selected weapon |
| Ctrl+W | Cycle weapon group |
| Ctrl+S | Cycle shield direction |
| Ctrl+Q | End mission |
| Ctrl+E | Target my attacker |

Throttle stays at its current setting on release. Opposite keys cancel each
other. **Throttle Rate (%/second)** defaults to 25, giving four seconds from
zero to full throttle. It uses simulation time, so render FPS does not affect
the rate. Throttle presets, speed matching, SLAM, and controller throttle remain
available. A physical throttle movement or a discrete keyboard command takes
priority on its input sample; subsequent W/S samples start at the current engine
throttle setting.

The Modern bindings apply only to captured, focused, unpaused live flight.
Menus, information rooms, maps, and replay playback keep their existing input
behavior. Release and press held keys again after returning to flight.
Shift+W/S/E communications and Alt+E eject are preserved. Ctrl alternatives are
installed only when those chords have no existing binding. Existing bindings
for other keys and controller inputs remain available.

To customize held controls, bind the **Modern: Hold to…** actions on the
**Keyboard** page. Each empty action list uses its W/S/Q/E default; a nonempty
list replaces that action's default. Plain W/S/Q/E are reserved during Modern
flight, even when their movement actions are rebound. Explicit Modern bindings
take priority over defaults. The overlay does not overwrite your stored Classic
bindings; these return when selecting Classic or leaving live flight.

The corresponding YAML settings are `input.flight_profile: modern_kbm` (or
`classic`) and `input.throttle_rate: 25` (integer 1–100). Optional held action
lists under `input.keyboard` are `flight_throttle_up`, `flight_throttle_down`,
`flight_roll_left`, and `flight_roll_right`, using the existing key/modifier
syntax. Mouse options remain independent. Modern inputs use the existing ship
axis scaling and absolute throttle pathway, including the existing V6 replay
fields; the replay format is unchanged.

Headless flight-input regression tests can be built without SDL, a GPU, or game
data (initialize the repository submodules first):

```sh
cmake -S tests -B build/input-tests
cmake --build build/input-tests
ctest --test-dir build/input-tests --output-on-failure
```

## Mid-mission quicksave and resume

Press **Ctrl+F5** during live flight to save to one persistent quicksave slot.
Press **Ctrl+F9** to restore it during the same mission. These bindings work with
both Classic and Modern KB+M and can be changed on the **Keyboard** settings page.
Plain F5 and F9 retain their original targeting and weapon-energy controls.

After quitting and restarting OpenTIE, press **Ctrl+F9** at the concourse, or
choose **OpenTIE Settings → Game → Resume Quicksave**. OpenTIE loads the saved
pilot and mission resources, then restores the saved flight state. To load a
save from a different mission or pilot, return to the concourse first.

The slot is `quicksave.otq` in OpenTIE's user-data folder alongside pilot files.
Saving replaces the slot atomically; a failed save keeps the previous one.
The save contains the mission's checkpoint regions, craft and weapon state,
AI/flight-group state, objectives, timers, RNG, message history, camera and
high-rate simulation timing. Native object/player pointers are rebuilt on load.

Quicksave is unavailable in hyperspace, menus, replay playback, after mission
end, or while paused. Saves require the same build/layout, frontend, flight
engine, model source, renderer, update-rate setting and original mission data.
Incompatible or damaged saves are rejected. Keep the associated pilot installed.
Loading stops the current flight recording; press C to start a fresh recording
from the restored state. The replay format is unchanged. Music/voice playback
is not part of the mission checkpoint.

## Getting started

1. Download the latest package for your platform from
   [GitHub Releases](https://github.com/elyosh/OpenTIE/releases/latest).
2. Extract or install the package and launch OpenTIE.
3. Select the complete TIE95 and/or TIE98 installation folders when prompted.
4. If both editions are available, select the recommended configuration to
   combine the 1995 presentation and music with the 1998 flight experience.

OpenTIE validates the selected installations, remembers them for future
launches, and imports compatible existing pilot files during initial setup.

To access OpenTIE settings from the concourse, press `ESC` and select
**OpenTIE Settings**. During flight, press `ESC` to open them directly.

Useful shortcuts:

| Key | Action |
|---|---|
| `TAB` | Switch between classic and modern graphics |

## Supported platforms

| Platform | Target | Graphics backend |
|---|---|---|
| Windows | x86-64 | Direct3D 12 or Vulkan |
| macOS | macOS 13 or later; arm64 or x86-64 | Metal |
| Linux | x86-64; glibc 2.35 or later | Vulkan |

## Current state

OpenTIE remains under active development. Bugs and differences from the
original releases are still possible.

## OpenXWA

Fans of Totally Games’ space simulators may also be interested in
[OpenXWA](https://github.com/elyosh/OpenXWA), an open-source reimplementation
of *Star Wars: X-Wing Alliance* for Windows, macOS, and Linux.

## Community

Join the [TotallyOpen Discord server](https://discord.gg/WBvYzczWfG) to discuss
OpenTIE, OpenXWA, development, and the Totally Games flight simulators.

## System requirements

- a 64-bit system with a modern GPU
- a complete installation of the 1995 Collector's CD-ROM or the 1998 Windows
  release

Release packages include the required runtime libraries. Keep the executable,
libraries, resources, and shader directories together when moving an
installation.

## Building from source

The build requires CMake 3.23 or later, a C/C++ toolchain, SDL3 3.4, zstd,
FFmpeg, and SDL_shadercross. Release packaging pins its dependencies, including
SDL3 3.4.14, and provides the reference for reproducible builds.

Platform-specific instructions are available for
[Windows](packaging/windows/README.md),
[macOS](packaging/macos/README.md), and
[Linux](packaging/linux/README.md).
