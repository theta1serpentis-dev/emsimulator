using System;
using Godot;

namespace EMSimulator;

/// <summary>
/// Dark panels drawn over the 3D view: an info panel (top left), a help line, and a bar of
/// buttons (bottom left). A CanvasLayer draws on top of the 3D view, independent of the camera.
/// </summary>
public partial class Hud : CanvasLayer
{
    private static readonly Color TextColor = new(0.85f, 0.88f, 0.94f);
    private static readonly Color DimColor = new(0.55f, 0.6f, 0.68f);
    private static readonly Color AccentColor = new(1.0f, 0.78f, 0.35f);

    private readonly Label _title = new();
    private readonly Label _info = new();
    private readonly Label _status = new();
    private readonly Label _help = new();
    private readonly PanelContainer _bar = new();
    private readonly HBoxContainer _buttons = new();

    public string Title { set => _title.Text = value; }
    public string Info { set => _info.Text = value; }
    public string Status { set => _status.Text = value; }

    public override void _Ready()
    {
        var info = new PanelContainer { Position = new Vector2(12, 12) };
        info.AddThemeStyleboxOverride("panel", PanelStyle());
        var column = new VBoxContainer();
        info.AddChild(column);
        Style(_title, TextColor, 20);
        Style(_info, TextColor, 15);
        Style(_status, AccentColor, 15);
        Style(_help, DimColor, 13);
        column.AddChild(_title);
        column.AddChild(_info);
        column.AddChild(_status);
        column.AddChild(_help);
        _help.Text = "RMB look · WASD fly · E/Q up/down · Shift fast · RMB+wheel fly speed\n" +
                     "LMB drag orbit · Alt+LMB / MMB pan · wheel zoom · F recentre · H hide HUD · Esc quit";
        AddChild(info);

        _bar.AddThemeStyleboxOverride("panel", PanelStyle());
        _buttons.AddThemeConstantOverride("separation", 6);
        _bar.AddChild(_buttons);
        AddChild(_bar);
    }

    private static StyleBoxFlat PanelStyle() => new()
    {
        BgColor = new Color(0.06f, 0.07f, 0.09f, 0.85f),
        CornerRadiusTopLeft = 6, CornerRadiusTopRight = 6, CornerRadiusBottomLeft = 6, CornerRadiusBottomRight = 6,
        ContentMarginLeft = 12, ContentMarginRight = 12, ContentMarginTop = 8, ContentMarginBottom = 8,
    };

    private static void Style(Label label, Color color, int size)
    {
        label.AddThemeColorOverride("font_color", color);
        label.AddThemeFontSizeOverride("font_size", size);
    }

    public void AddButton(string text, Action onPressed)
    {
        // FocusMode None: otherwise a clicked button keeps keyboard focus and Space would press it again.
        var button = new Button { Text = text, FocusMode = Control.FocusModeEnum.None };
        button.Pressed += onPressed;
        _buttons.AddChild(button);
    }

    public void AddSeparator() => _buttons.AddChild(new VSeparator());

    public override void _Process(double delta)
    {
        Vector2 size = GetViewport().GetVisibleRect().Size;
        _bar.Position = new Vector2(12, size.Y - _bar.Size.Y - 12);
    }
}
