# EMSimulator

A game-like 3D electromagnetics simulator. Classical Maxwell's equations are solved with FDTD on a Yee grid (C++ core, GDExtension), and you fly through the fields in a Godot 4 (.NET) app.

## Layout

- `core/` — C++ FDTD library (no Godot dependencies) and its headless tests in `core/tests/`
- `extension/` — GDExtension wrapper; `extension/godot-cpp` is a submodule pinned to `10.0.0-stable`
- `game/` — Godot 4.7 .NET project (C#)
- `docs/` — spec, backlog, workflow

## Build and test

Requirements: MSVC Build Tools 2022, Python with SCons (`pip install scons`), Godot 4.7 .NET, .NET SDK 8.

```
git clone --recurse-submodules https://github.com/theta1serpentis-dev/emsimulator.git
python -m SCons tests
build/core_tests.exe
```

The test runner prints PASS/FAIL per test and exits non-zero if any test fails.

## Run the app

```
cd extension
python -m SCons          # builds game/bin/fdtd.windows.template_debug.x86_64.dll (first build compiles godot-cpp, a few minutes)
cd ../game
dotnet build
```

Then open `game/project.godot` in Godot 4.7 .NET and press Play, or run `godot --path game`.

Controls:

| Input | Action |
|---|---|
| Hold RMB + mouse | look around |
| WASD, E / Q | fly, up / down (Shift 3x) |
| RMB + wheel | fly speed |
| Wheel | zoom toward the cursor |
| LMB drag | orbit |
| Alt + LMB drag, MMB drag | pan |
| F | recentre on the box |
| Space | pause / play |
| `.` / `,` | step forward / back (while paused) |
| + / - | sim speed |
| R | restart |
| Tab | arrows: E, B, E and B |
| 1 / 2 / 3 | scale: Radio (1 m), Wi-Fi (12.5 cm), Visible light (500 nm) |
| H | hide HUD |
| Esc | quit |

The sim actions also have buttons at the bottom of the screen. The HUD shows real units for the chosen scale, and the sim pauses once when the wave reaches the wall (on Radio: 3 m, light needs 10 ns).
