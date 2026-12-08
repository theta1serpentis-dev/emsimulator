# Workflow

- `main` always builds and its tests pass.
- One feature = one branch (`feat/…`, `fix/…`, `chore/…`) = one pull request.
- Conventional commits in English: `feat:`, `fix:`, `refactor:`, `docs:`, `test:`, `chore:`.
- Before pushing: `python -m SCons tests` and `build/core_tests.exe` are green.
- CI (GitHub Actions, Windows) builds the core and runs the headless tests on every push and PR; red CI blocks merge.
- Pull requests are squash-merged, and only when the repo owner explicitly asks.
- Physics is shown in the app only after its headless test passes.
- New dependencies are discussed first.
- `CHANGELOG.md` and `docs/BACKLOG.md` are updated in the same PR as the change.
