# OpenTIE fork: working instructions and progress

Last updated: 2026-10-18 (Europe/Budapest).

## Repository and publishing status

- Remote: https://github.com/AdamBerczi/TieFighter.git
- Implementation branch: `codex/modern-flight-quicksave`, based on `8b24fb9`
  (`origin/main` at publication preparation).
- Publication target: `origin/codex/modern-flight-quicksave`. Check the branch,
  commit, working-tree status and remote before reporting what is published;
  future local edits are not automatically on GitHub. `main` is kept unchanged.
- Preserve the existing work. Do not reset the checkout or discard changes.
- Use a `codex/` branch for a future implementation/publication branch unless
  the user requests another name. Do not infer a request to publish from a
  question about whether the work is already on GitHub.
- Keep this file current after meaningful fixes, validation or publication.

## Scope and implementation rules

The user requested modern keyboard/mouse flight controls, persistent mid-mission
quicksave/quickload, and support for Hungarian/punctuation key bindings.

- Preserve original flight physics, ship-specific turning rates, AI, missions,
  weapons, engine mechanics and replay formats.
- Feed existing input axes and absolute throttle commands; do not modify ship
  orientation directly or synthesize repeated legacy throttle key presses.
- Keep Classic controls functional. Modern flight controls are gated to focused,
  captured, unpaused live flight, excluding menus, maps and replay viewing.
- Changes should remain focused. Do not hide asset errors or remove renderer
  validation to make a bad restore appear successful.
- Preserve user settings, pilots, original game data and saves. Back up a save
  before using it for investigation; keep such evidence under ignored `build/`.
- Do not commit licensed game assets, crash dumps, local config copies,
  toolchains, generated packages or incident evidence.

## Implemented progress

### Modern KB+M flight profile

- Selectable in Settings → Mouse; Classic remains the default.
- Mouse X/Y use the existing yaw/pitch adapter, capture, sensitivity, inversion,
  and Classic/Virtual Stick mouse modes.
- Hold W/S for smooth throttle increase/decrease; release retains throttle.
  Default rate is 25 percent/second, configurable from 1–100.
- Hold Q/E for analog roll, merged with mouse pitch/yaw. Opposite keys cancel.
- Left mouse fires the selected weapon through the existing button pathway.
- Displaced W/S/Q/E actions have Ctrl alternatives when those chords are free.
  Useful Shift combinations and Alt+E remain available.
- Config: `input.flight_profile`, `input.throttle_rate`, and configurable
  `flight_throttle_up/down`, `flight_roll_left/right` action lists.
- Main code: `src/tie_runtime/input/keyboard_flight.*`, `keyboard_mapping.*`,
  `actions.*`, `input.c`, `mouse_flight.*`, `src/tie/feinput.c`, `src/tie/user.c`,
  and application config/settings files.

### Persistent quicksave and quickload

- Defaults: Ctrl+F5 saves; Ctrl+F9 loads. Bindings are configurable in both
  profiles; plain F5/F9 retain their original actions.
- Resume after quitting with Ctrl+F9 at the concourse or Settings → Game →
  Resume Quicksave. Loading a different mission/pilot requires the concourse.
- One atomic `quicksave.otq` slot in the user-data folder beside pilot files.
- Reuses the replay checkpoint region table and existing timing checkpoint;
  persists extra mission context, RNG, history and related state. Native
  object/player pointers are cleared in the file and rebound after restore.
- Validates checksums, lengths, layout/profile identity and original mission
  content. The save is build/layout-specific, not a portable universal format.
- Loading stops the existing replay recording. C starts a fresh recording.
  The replay format is unchanged. Music/voice playback is not serialized.
- Main code: `src/tie_runtime/runtime/quicksave.*`,
  `src/tie_runtime/storage/quicksave_file.*`, runtime/task integration,
  `src/tie/shell.c`, `src/tie/tie.c`, and application hotkeys/settings.

### Keyboard menu

- Windows startup enables SDL's raw keyboard backend. Its physical-key behavior
  still needs wider hardware/layout testing; do not describe it as a confirmed
  cause or fix for the separate GPU incident below.
- Binding labels use the active layout and retain physical names in config.
- The stock menu font is ASCII-only. Hungarian labels use readable accent names
  such as `E acute (;)` and `U double acute (\)`. Other non-ASCII labels use
  Unicode code points instead of indistinguishable missing-glyph characters.
- Code: `src/tie_app/main.c`, `src/tie_app/settings/keyboard_page.c`.

## Quickload bugs fixed: preserve these invariants

1. **Stale message-history pointer / heap corruption.** After ending a mission,
   `messagehistory` may refer to freed storage until a radio/event refreshes it.
   Capture/restore must resolve the current `messageloghandle`, validate its
   capacity, and use that allocation. Never serialize or restore through the
   cached global alias without resolving the live handle. Missing/undersized
   history must reject restore before engine-state mutation.
2. **Empty PIP mesh after restart/resume.** Restoring flight state does not reload
   model/species storage. Do not call
   `TieRecoveredData_AdvanceMissionLoadGeneration()` from quickload. The real
   mission loader already advances the generation. A false increment destroys
   uploaded scene meshes and tries to rebuild them from CPU model upload data
   that was released, leading to `prepared PIP scene mesh has no triangles`.
   Fix the lifecycle signal; keep the renderer's error check.

## Validation status and limitations

- Six native CTest cases currently pass: `flight_controls`, `keyboard_capture`,
  `quicksave_file`, `quicksave_write`, `quicksave_restart_resume`, and
  `quicksave_mission_restart`.
- Coverage includes input timing and scene boundaries, replay-frame encoding,
  corruption/truncation checks, separate-process save/resume, the real Landru
  handle allocator, stale-buffer canaries, missing/undersized history, and
  preserving the model asset generation across both load paths.
- The new asset-invalidation regression failed before its fix and passed after.
- Full Windows Release builds through Docker succeed; formatting and
  `git diff --check` pass.
- The user confirmed the initial flight controls worked and later reported the
  latest build was "pretty good so far." This is informal feedback, not a full
  acceptance test of every control, mission or replay scenario.
- Headless tests and executable startup checks do not certify live GPU mission
  stability. Full replay playback, physical controllers, varied mission types
  and extended restart/resume sessions still need manual acceptance testing.

## GPU incident: avoid unsafe reproduction

On 2026-10-18 the user reported corruption about five seconds into a mission,
including desktop flashing, slowdown and a crash. Read-only investigation found
539 NVIDIA errors from 18:35:54–18:42:43, including illegal GPU instructions and
TDR resets. GPU: RTX 3060 Ti, 8 GiB; driver reported 617.42.

Packaged shaders and DLLs matched the original working build byte-for-byte.
The shared user config enabled FSR Performance and an 8192 shadow atlas, versus
defaults of FSR off and 4096. These are investigation variables, not proven
causes. Root cause remains unresolved; do not claim hardware damage, damaged
Windows files, or a proven driver/rendering fix. The user said restarting
Windows resolved the system-wide symptoms.

- Do not automatically launch GPU missions, stress-test the GPU, or repeatedly
  reproduce a system-wide reset. Coordinate any live reproduction with the user.
- Prefer source inspection, crash records and headless regressions first.
- Do not install drivers or edit registry/TDR settings as an investigation shortcut.
- Older executables share the same user configuration; they do not isolate it.
- Evidence: `build/graphics-incident-2026-10-18/investigation.md` and adjacent
  event/config/hash files. Quickload heap-corruption evidence is separate.

## Current local build and save compatibility

Newest extracted executable:

`build/play/startup-resume-fix/opentie-0.0.0-keybindings-windows-x86_64-release/OpenTIE.exe`

Package:

`build/artifacts/startup-resume-fix/opentie-0.0.0-keybindings-windows-x86_64-release.zip`

Build log: `build/windows-startup-resume-fix-build.log`.

The two quickload fixes intentionally retain `TIE_VERSION=0.0.0-keybindings`:
the save layout includes a version-string hash, so an arbitrary version change
rejects existing slots even when the layout is unchanged. Do not casually change
this identifier while debugging the user's current save. Structural/profile
changes may require a deliberate save-format compatibility change.

Save backups are under `build/quickload-crash/` and `build/startup-resume-crash/`.
The user's original save is left intact.

## Local development and commands

Windows workspace: `D:\Code\TIEFighter`, PowerShell. `git` and `rg` may not be on
PATH. Git is at `C:\Program Files\Git\cmd\git.exe`; if rg is unavailable, use
PowerShell search. Sandbox submodule metadata restrictions can make normal Git
status/diff fail; use `-c diff.ignoreSubmodules=all` and `--ignore-submodules=all`.
This does not replace checking submodule changes before a future publication.

Workspace-local tools already exist under ignored `build/`:

- `toolchain/ziglang/zig.exe` (use `cc` as the compiler argument)
- `toolchain/cmake/data/bin/{cmake,ctest}.exe`
- `toolchain/bin/ninja.exe`
- `format-tool/clang_format/data/bin/clang-format.exe`

Run the configured native tests from the repository root:

```powershell
$env:ZIG_GLOBAL_CACHE_DIR = "$PWD\build\zig-global"
$env:ZIG_LOCAL_CACHE_DIR = "$PWD\build\zig-quicksave"
& build/toolchain/cmake/data/bin/cmake.exe --build build/input-tests
if ($LASTEXITCODE -ne 0) { throw 'Test build failed' }
& build/toolchain/cmake/data/bin/ctest.exe --test-dir build/input-tests --output-on-failure
```

See `tests/README.md` for standalone CMake setup and coverage. The existing
cache uses Ninja, Zig as C compiler and `CMAKE_C_COMPILER_ARG1=cc`.

Docker Desktop uses WSL 2 and may need starting after a reboot. Locate it under
`$env:LOCALAPPDATA\Programs\DockerDesktop`; start background helpers hidden.
Build without running the game:

```powershell
$dockerBinPath = Join-Path $env:LOCALAPPDATA 'Programs\DockerDesktop\resources\bin'
$env:PATH = "$dockerBinPath;C:\Program Files\Git\cmd;$env:PATH"
& "$dockerBinPath\docker.exe" buildx build `
  --file packaging/windows/Dockerfile `
  --build-arg TIE_BUILD_TYPE=Release `
  --build-arg TIE_VERSION=0.0.0-keybindings `
  --target artifact `
  --output type=local,dest=build/artifacts/startup-resume-fix `
  --progress=plain .
```

- `.dockerignore` excludes build artifacts, toolchains and Git metadata.
- Dependency patches must use LF; `.gitattributes` enforces `*.patch text eol=lf`.
  Windows line endings previously broke Linux `git apply`. Patch files may show
  dirty from line-ending normalization; review actual content before committing.
- Native compiler/cache and Docker operations may require sandbox escalation.
- User game installation (read-only assets):
  `C:\Games\Steam\steamapps\common\STAR WARS Tie Fighter`, with `collectors_cd`
  (TIE95) and `remastered` (TIE98).
- User config/pilots/save: `%APPDATA%\TotallyOpen\OpenTIE`. Avoid overwriting
  this folder; all extracted builds use it.

## Next work

1. Continue manual acceptance from the newest startup-resume-fix build and
   investigate any new reports without presenting headless checks as GPU proof.
2. Before subsequent publication, review the complete accumulated diff, verify submodule
   state and LF-only patch changes, rerun relevant tests, and exclude ignored
   local evidence/toolchains/assets. Record the resulting branch/commit/PR here.
3. Keep `README.md`, `tests/README.md` and this progress record consistent.
