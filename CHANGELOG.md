# Changelog

## [Unreleased]

### Added
- Project scaffold: repository layout, headless test runner skeleton, CI on Windows.
- FDTD core: Yee grid in vacuum, CPML absorbing boundaries, ramped Hertzian dipole source.
- Headless test: plane-wave phase velocity vs c and vs Yee numerical dispersion.
- Headless tests: convergence (cavity mode), div B, energy conservation, PML reflection, dipole far-field pattern and 1/r fall-off.

### Changed
- Faster solver: about 35 % less time per step on the default grid, and much faster on small grids (denormal flushing, fewer thread synchronisations).
- Real units: Radio, Wi-Fi and Visible light scale presets (keys 1/2/3), HUD in metres and seconds, a ruler of wavelengths along the box.
- Wavefront timing aid: the sim pauses once when the wave reaches the wall and shows its arrival time next to light's.
- Dark HUD panels.
- Controls: pause, step forward and back (checkpoint history of ~256 steps), sim speed, restart, orbit, pan, zoom toward the cursor, recentre, hide HUD; buttons for the sim actions.
- FdtdSim GDExtension and a Godot scene (View A): fly around a radiating dipole shown as lattice points with field arrows; Tab cycles E, B, and E and B together.
