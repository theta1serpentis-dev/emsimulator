using System;
using Godot;

namespace EMSimulator;

/// <summary>
/// On-screen text (top left) and a row of buttons (bottom left) for the simulation actions.
/// A CanvasLayer draws on top of the 3D view, independent of the camera.
/// </summary>
public partial class Hud : CanvasLayer
{
    private readonly Label _label = new() { Position = new Vector2(16, 12) };
    private readonly HBoxContainer _buttons = new();

    public string Text
    {
        set => _label.Text = value;
    }

    public override void _Ready()
    {
        _label.AddThemeColorOverride("font_color", new Color(0.8f, 0.83f, 0.9f));
        AddChild(_label);
        _buttons.AddThemeConstantOverride("separation", 6);
        AddChild(_buttons);
    }

    public void AddButton(string text, Action onPressed)
    {
        // FocusMode None: otherwise a clicked button keeps keyboard focus and Space would press it again.
        var button = new Button { Text = text, FocusMode = Control.FocusModeEnum.None };
        button.Pressed += onPressed;
        _buttons.AddChild(button);
    }

    public override void _Process(double delta)
    {
        Vector2 size = GetViewport().GetVisibleRect().Size;
        _buttons.Position = new Vector2(16, size.Y - _buttons.Size.Y - 16);
    }
}
