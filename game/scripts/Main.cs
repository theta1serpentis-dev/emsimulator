using System.Diagnostics;
using Godot;

namespace EMSimulator;

/// <summary>
/// Builds the scene in code and drives the simulation. Each frame the sim gets a fixed time
/// budget, so rendering and the camera stay smooth even when physics is slow.
/// </summary>
public partial class Main : Node3D
{
    private const int Stride = 4;              // draw every 4th cell
    private const double StepBudgetMs = 6.0;   // simulation time per rendered frame

    private Simulation _sim;
    private FieldView _view;
    private Label _hud;
    private double _avgStepMs = 5.0;
    private double _stepsPerSecond;
    private ArrowMode _arrowMode = ArrowMode.E;
    private double _sampleMs, _arrowsMs;

    public override void _Ready()
    {
        _sim = new Simulation();

        AddChild(new WorldEnvironment
        {
            Environment = new Godot.Environment
            {
                BackgroundMode = Godot.Environment.BGMode.Color,
                BackgroundColor = new Color(0.04f, 0.045f, 0.06f),
            },
        });

        var camera = new FlyCamera { Position = new Vector3(0, 1.5f, 8f), Fov = 60f };
        AddChild(camera);
        camera.LookAt(Vector3.Zero);

        _view = new FieldView();
        AddChild(_view);
        _view.Build(_sim.InteriorCells, Stride, _sim.LatticeCount(Stride));

        var hudLayer = new CanvasLayer();
        _hud = new Label { Position = new Vector2(16, 12) };
        _hud.AddThemeColorOverride("font_color", new Color(0.8f, 0.83f, 0.9f));
        hudLayer.AddChild(_hud);
        AddChild(hudLayer);

        foreach (string arg in OS.GetCmdlineUserArgs())
        {
            if (arg.StartsWith("--arrows=")) _arrowMode = System.Enum.Parse<ArrowMode>(arg.Substring("--arrows=".Length), true);
            if (arg.StartsWith("--camera="))
            {
                string[] p = arg.Substring("--camera=".Length).Split(',');
                var culture = System.Globalization.CultureInfo.InvariantCulture;
                camera.Position = new Vector3(float.Parse(p[0], culture), float.Parse(p[1], culture), float.Parse(p[2], culture));
                camera.LookAt(Vector3.Zero);
            }
        }
    }

    public override void _UnhandledInput(InputEvent @event)
    {
        if (@event is InputEventKey { Pressed: true, Echo: false, Keycode: Key.Tab })
            _arrowMode = (ArrowMode)(((int)_arrowMode + 1) % 3);  // E -> B -> both -> E
    }

    public override void _Process(double delta)
    {
        int steps = Mathf.Clamp((int)(StepBudgetMs / _avgStepMs), 1, 200);
        var timer = Stopwatch.StartNew();
        _sim.Step(steps);
        double ms = timer.Elapsed.TotalMilliseconds;
        _avgStepMs = 0.9 * _avgStepMs + 0.1 * (ms / steps);
        _stepsPerSecond = 0.95 * _stepsPerSecond + 0.05 * (steps / delta);

        timer.Restart();
        float[] lattice = _sim.SampleLattice(Stride);
        _sampleMs = 0.9 * _sampleMs + 0.1 * timer.Elapsed.TotalMilliseconds;
        timer.Restart();
        _view.UpdateArrows(lattice, _arrowMode);
        _arrowsMs = 0.9 * _arrowsMs + 0.1 * timer.Elapsed.TotalMilliseconds;

        UpdateHud();
        CaptureIfRequested();
    }

    // Verification aid: `godot --path game -- --screenshot=out.png --frames=300 [--arrows=both]`
    // saves the rendered frame after N frames and quits.
    private int _frame;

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

    private void UpdateHud()
    {
        _hud.Text = $"step {_sim.StepCount}   t = {_sim.Time:F1} cells/c\n" +
                    $"sim {_stepsPerSecond:F0} steps/s ({_avgStepMs:F1} ms/step)   {Engine.GetFramesPerSecond():F0} fps\n" +
                    $"arrows: {ArrowLabel()}   (sample {_sampleMs:F1} ms, arrows {_arrowsMs:F1} ms)\n" +
                    "RMB look · WASD fly · E/Q up/down · Shift fast · RMB+wheel speed · Tab arrows";
    }

    private string ArrowLabel() => _arrowMode switch
    {
        ArrowMode.E => "E (blue)",
        ArrowMode.B => "B (orange)",
        _ => "E (blue) + B (orange)",
    };
}
