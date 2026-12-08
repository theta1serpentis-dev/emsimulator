# EMSimulator

A game-like 3D electromagnetics simulator: FDTD Maxwell solver in C++ (`core/`), exposed to Godot 4.7 .NET through a GDExtension (`extension/`), app in C# (`game/`). Spec: `docs/specs/2026-12-08-milestone-1.md`. Current task: `context/TASK.md` (resume with `/project-flow`).

## Working here
- Talk in English and keep replies short: the user dislikes long text.
- Physics is shown in the app only after its headless test passes.
- Workflow: `docs/WORKFLOW.md` (feature branches, conventional commits, PRs, squash merge only on the user's "merge #N").

## Commands
- Tests: `python -m SCons tests` then `build\core_tests.exe` (optional name filter, e.g. `build\core_tests.exe div_b`)
- Extension DLL: `python -m SCons` in `extension/` (close the running app first: it locks the DLL)
- C#: `dotnet build` in `game/`
- Run: Godot 4.7.2 .NET exe under `%LOCALAPPDATA%\Microsoft\WinGet\Packages\GodotEngine.GodotEngine.Mono_*\`, `--path game`. Verification flags after `--`: `--screenshot=out.png --frames=N --arrows=e|b|both --preset=1|2|3 --actions=F:pause,F:step,F:back,F:orbit`

## Work status
@context/STATUS.md
