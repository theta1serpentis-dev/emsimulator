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
