using System.Diagnostics;
using Godot;

namespace EMSimulator;

/// <summary>
/// Builds the scene in code, drives the simulation and handles the simulation controls.
/// Each frame the sim gets a fixed time budget, so rendering and the camera stay smooth
/// even when physics is slow.
/// </summary>
public partial class Main : Node3D
{
    private const int Stride = 4;              // draw every 4th cell
    private const double StepBudgetMs = 6.0;   // simulation time per rendered frame
    // Target sim speeds in steps per second; 0 = as fast as the frame budget allows.
    private static readonly int[] Speeds = { 1, 2, 5, 10, 20, 30, 60, 120, 0 };

    private Simulation _sim;
    private FieldView _view;
    private CameraController _camera;
    private Hud _hud;
    private Ruler _ruler;
    private float _boxSize;
    private ScalePreset _preset = Units.Presets[0];
    private bool _arrivalHandled;              // auto-pause at the wall only once per run

    private bool _paused;
    private int _speedIndex = Speeds.Length - 1;
    private double _stepCarry;                 // fractional steps owed at slow speeds
    private double _avgStepMs = 5.0;
    private double _stepsPerSecond;
    private ArrowMode _arrowMode = ArrowMode.E;
    private double _sampleMs, _arrowsMs;
    private string _message = "";
    private double _messageTime;

    public override void _Ready()
    {
        _sim = new Simulation();
        _boxSize = _sim.InteriorCells * FieldView.CellSize;

        AddChild(new WorldEnvironment
        {
            Environment = new Godot.Environment
            {
                BackgroundMode = Godot.Environment.BGMode.Color,
                BackgroundColor = new Color(0.04f, 0.045f, 0.06f),
            },
        });

        _camera = new CameraController { Fov = 60f };
        AddChild(_camera);
        _camera.Frame(Vector3.Zero, _boxSize);

        _view = new FieldView();
        AddChild(_view);
        _view.Build(_sim.InteriorCells, Stride, _sim.LatticeCount(Stride));

        _hud = new Hud();
        AddChild(_hud);
        _hud.AddButton("Play / Pause  [Space]", TogglePause);
        _hud.AddButton("Step back  [,]", StepBack);
        _hud.AddButton("Step  [.]", StepForward);
        _hud.AddButton("Slower  [-]", () => ChangeSpeed(-1));
        _hud.AddButton("Faster  [+]", () => ChangeSpeed(+1));
        _hud.AddButton("Restart  [R]", Restart);
        _hud.AddButton("Arrows  [Tab]", CycleArrows);
        _hud.AddButton("Recentre  [F]", () => _camera.Frame(Vector3.Zero, _boxSize));
        _hud.AddSeparator();
        for (int i = 0; i < Units.Presets.Length; i++)
        {
            int index = i;  // captured by the lambda
            _hud.AddButton($"{Units.Presets[i].Name}  [{i + 1}]", () => ApplyPreset(index));
        }

        _ruler = new Ruler();
        AddChild(_ruler);

        int startPreset = 0;
        foreach (string arg in OS.GetCmdlineUserArgs())
        {
            if (arg.StartsWith("--arrows=")) _arrowMode = System.Enum.Parse<ArrowMode>(arg.Substring("--arrows=".Length), true);
            if (arg.StartsWith("--preset=")) startPreset = int.Parse(arg.Substring("--preset=".Length)) - 1;
        }
        ApplyPreset(startPreset);
    }

    // ---- Real units ----
    // The sim runs in cells and cells/c; a preset fixes the real wavelength, which sets the cell size.

    private double CellMeters => _preset.WavelengthMeters / _sim.WavelengthCells;
    private double CellsToMeters(double cells) => cells * CellMeters;
    private double SimTimeToSeconds(double cellsOverC) => cellsOverC * CellMeters / Units.SpeedOfLight;

    private void ApplyPreset(int index)
    {
        _preset = Units.Presets[index];
        float tickSpacing = (float)(_sim.WavelengthCells * FieldView.CellSize);
        _ruler.Build(_boxSize / 2, tickSpacing, _preset.WavelengthMeters);
    }

    // Clock style: fixed two decimals, e.g. "10.17 ns".
    private string FormatTime(double cellsOverC)
    {
        var (unit, seconds) = Units.TimeUnit(SimTimeToSeconds(_sim.WallDistanceCells));
        return $"{(SimTimeToSeconds(cellsOverC) / seconds).ToString("F2", System.Globalization.CultureInfo.InvariantCulture)} {unit}";
    }

    // Short durations, three significant digits, e.g. "0.0104 ns".
    private string FormatDuration(double cellsOverC)
    {
        var (unit, seconds) = Units.TimeUnit(SimTimeToSeconds(_sim.WallDistanceCells));
        return $"{Units.Sig3(SimTimeToSeconds(cellsOverC) / seconds)} {unit}";
    }

    public override void _UnhandledInput(InputEvent @event)
    {
        if (@event is not InputEventKey { Pressed: true } key) return;
        switch (key.Keycode)
        {
            case Key.Space when !key.Echo: TogglePause(); break;
            case Key.Period: StepForward(); break;      // held key repeats
            case Key.Comma: StepBack(); break;
            case Key.Equal or Key.KpAdd when !key.Echo: ChangeSpeed(+1); break;
            case Key.Minus or Key.KpSubtract when !key.Echo: ChangeSpeed(-1); break;
            case Key.R when !key.Echo: Restart(); break;
            case Key.Tab when !key.Echo: CycleArrows(); break;
            case Key.F when !key.Echo: _camera.Frame(Vector3.Zero, _boxSize); break;
            case Key.H when !key.Echo: _hud.Visible = !_hud.Visible; break;
            case Key.Key1 or Key.Kp1 when !key.Echo: ApplyPreset(0); break;
            case Key.Key2 or Key.Kp2 when !key.Echo: ApplyPreset(1); break;
            case Key.Key3 or Key.Kp3 when !key.Echo: ApplyPreset(2); break;
            case Key.Escape: GetTree().Quit(); break;
        }
    }

    private void TogglePause() => _paused = !_paused;

    private void StepForward()
    {
        if (!_paused) { ShowMessage("Pause first (Space) to step"); return; }
        if (_sim.Rewinding) return;
        _sim.Step(1);
    }

    private void StepBack()
    {
        if (!_paused) { ShowMessage("Pause first (Space) to step back"); return; }
        if (!_sim.StepBack()) ShowMessage($"History starts at step {_sim.OldestStep}");
    }

    private void ChangeSpeed(int direction)
    {
        _speedIndex = Mathf.Clamp(_speedIndex + direction, 0, Speeds.Length - 1);
        _stepCarry = 0;
    }

    private void Restart()
    {
        _sim.Reset();
        _stepCarry = 0;
        _arrivalHandled = false;
    }

    // Wavefront timing aid: pause when the wave first reaches the wall. Re-armed whenever the
    // arrival is undone (restart, or a step back to before it).
    private void CheckWallArrival()
    {
        if (_sim.WallArrivalTime < 0) { _arrivalHandled = false; return; }
        if (_arrivalHandled) return;
        _arrivalHandled = true;
        _paused = true;
        ShowMessage("Paused: the wave just reached the wall. Space to continue.", 6.0);
    }

    private void CycleArrows() => _arrowMode = (ArrowMode)(((int)_arrowMode + 1) % 3);  // E -> B -> both -> E

    private void ShowMessage(string text, double seconds = 2.5)
    {
        _message = text;
        _messageTime = seconds;
    }

    public override void _Process(double delta)
    {
        RunActionsForTesting();
        AdvanceSimulation(delta);
        CheckWallArrival();

        if (!_sim.Rewinding)  // mid-replay the fields are from an earlier step: keep the last picture
        {
            var timer = Stopwatch.StartNew();
            float[] lattice = _sim.SampleLattice(Stride);
            _sampleMs = 0.9 * _sampleMs + 0.1 * timer.Elapsed.TotalMilliseconds;
            timer.Restart();
            _view.UpdateArrows(lattice, _arrowMode);
            _arrowsMs = 0.9 * _arrowsMs + 0.1 * timer.Elapsed.TotalMilliseconds;
        }

        _messageTime -= delta;
        UpdateHud();
        CaptureIfRequested();
    }

    private void AdvanceSimulation(double delta)
    {
        int steps = 0;
        int budgetSteps = Mathf.Clamp((int)(StepBudgetMs / _avgStepMs), 1, 200);
        if (_sim.Rewinding)
        {
            var rewindTimer = Stopwatch.StartNew();
            int done = _sim.AdvanceRewind(budgetSteps);
            if (done > 0) _avgStepMs = 0.9 * _avgStepMs + 0.1 * (rewindTimer.Elapsed.TotalMilliseconds / done);
        }
        else if (!_paused)
        {
            int speed = Speeds[_speedIndex];
            if (speed == 0)
                steps = budgetSteps;
            else
            {
                _stepCarry = Mathf.Min(_stepCarry + speed * delta, speed);  // never owe more than 1 s
                steps = Mathf.Min((int)_stepCarry, budgetSteps);
                _stepCarry -= steps;
            }
        }
        if (steps > 0)
        {
            var timer = Stopwatch.StartNew();
            _sim.Step(steps);
            _avgStepMs = 0.9 * _avgStepMs + 0.1 * (timer.Elapsed.TotalMilliseconds / steps);
        }
        _stepsPerSecond = 0.95 * _stepsPerSecond + 0.05 * (steps / delta);
    }

    private void UpdateHud()
    {
        if (!_hud.Visible) return;
        double lambda = _preset.WavelengthMeters;
        int speed = Speeds[_speedIndex];
        string state = _sim.Rewinding ? "rewinding" : _paused ? "PAUSED" : "running";
        string target = speed == 0 ? "max" : $"{speed}/s";

        _hud.Title = $"{_preset.Name}:  wavelength {Units.Length(lambda)}   frequency {Units.Frequency(Units.SpeedOfLight / lambda)}";

        double wallCells = _sim.WallDistanceCells;
        double arrival = _sim.WallArrivalTime;
        string wall = $"Wall {Units.Length(CellsToMeters(wallCells))} from the dipole: light needs {FormatTime(wallCells)}, " +
                      (arrival >= 0 ? $"the wave arrived at {FormatTime(arrival)}" : "the wave has not arrived yet");

        _hud.Info = $"time {FormatTime(_sim.Time)}   ({state}, step {_sim.StepCount}, can step back to {_sim.OldestStep})\n" +
                    $"box {Units.Length(CellsToMeters(_sim.InteriorCells))}   cell {Units.Length(CellMeters)}   " +
                    $"one step = {FormatDuration(_sim.Dt)}\n" +
                    $"{wall}\n" +
                    $"sim speed {target}: {_stepsPerSecond:F0} steps/s ({_avgStepMs:F1} ms/step)   {Engine.GetFramesPerSecond():F0} fps\n" +
                    $"arrows: {ArrowLabel()}";
        _hud.Status = _messageTime > 0 ? _message : "";
    }

    private string ArrowLabel() => _arrowMode switch
    {
        ArrowMode.E => "E (blue)",
        ArrowMode.B => "B (orange)",
        _ => "E (blue) + B (orange)",
    };

    // ---- Verification aids (command line, after `--`) ----
    // --screenshot=out.png --frames=N   save the frame after N frames and quit
    // --arrows=e|b|both                 start with these arrows
    // --actions=F:name,F:name           call an action at frame F: pause, step, back, faster,
    //                                   slower, restart, recentre, orbit (rotates the camera 0.6 rad)
    private int _frame;

    private void RunActionsForTesting()
    {
        foreach (string arg in OS.GetCmdlineUserArgs())
        {
            if (!arg.StartsWith("--actions=")) continue;
            foreach (string item in arg.Substring("--actions=".Length).Split(','))
            {
                string[] parts = item.Split(':');
                if (int.Parse(parts[0]) != _frame) continue;
                switch (parts[1])
                {
                    case "pause": TogglePause(); break;
                    case "step": StepForward(); break;
                    case "back": StepBack(); break;
                    case "faster": ChangeSpeed(+1); break;
                    case "slower": ChangeSpeed(-1); break;
                    case "restart": Restart(); break;
                    case "recentre": _camera.Frame(Vector3.Zero, _boxSize); break;
                    case "orbit": _camera.OrbitBy(0.6f, -0.3f); break;
                }
                GD.Print($"frame {_frame}: {parts[1]} -> step {_sim.StepCount}, paused {_paused}");
            }
        }
    }

    private void CaptureIfRequested()
    {
        _frame++;
        string path = null;
        int frames = 300;
        foreach (string arg in OS.GetCmdlineUserArgs())
        {
            if (arg.StartsWith("--screenshot=")) path = arg.Substring("--screenshot=".Length);
            if (arg.StartsWith("--frames=")) frames = int.Parse(arg.Substring("--frames=".Length));
        }
        if (path == null || _frame < frames) return;
        GetViewport().GetTexture().GetImage().SavePng(path);
        GetTree().Quit();
    }
}
