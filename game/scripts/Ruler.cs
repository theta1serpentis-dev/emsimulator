using Godot;

namespace EMSimulator;

/// <summary>
/// A ruler along the bottom front edge of the box: one tick per wavelength, labelled with the
/// distance from the dipole (which sits above the middle tick) in the current preset's units.
/// </summary>
public partial class Ruler : Node3D
{
    private static readonly Color LineColor = new(0.55f, 0.6f, 0.7f);
    private readonly ImmediateMesh _mesh = new();
    private Node3D _labels;

    public override void _Ready()
    {
        AddChild(new MeshInstance3D { Mesh = _mesh });
    }

    /// <param name="half">half the box size, world units</param>
    /// <param name="tickSpacing">world units between ticks (one wavelength)</param>
    /// <param name="metersPerTick">real length of one tick</param>
    public void Build(float half, float tickSpacing, double metersPerTick)
    {
        float y = -half - 0.08f, z = half + 0.08f, tick = 0.08f;
        int ticksPerSide = Mathf.RoundToInt(half / tickSpacing);

        _mesh.ClearSurfaces();
        _mesh.SurfaceBegin(Mesh.PrimitiveType.Lines, new StandardMaterial3D
        {
            ShadingMode = BaseMaterial3D.ShadingModeEnum.Unshaded,
            AlbedoColor = LineColor,
        });
        _mesh.SurfaceAddVertex(new Vector3(-half, y, z));
        _mesh.SurfaceAddVertex(new Vector3(half, y, z));
        for (int i = -ticksPerSide; i <= ticksPerSide; i++)
        {
            float x = i * tickSpacing;
            _mesh.SurfaceAddVertex(new Vector3(x, y, z));
            _mesh.SurfaceAddVertex(new Vector3(x, y - tick, z));
        }
        _mesh.SurfaceEnd();

        _labels?.QueueFree();
        _labels = new Node3D();
        AddChild(_labels);
        for (int i = -ticksPerSide; i <= ticksPerSide; i++)
        {
            string text = i == 0 ? "0" : Units.Length(Mathf.Abs(i) * metersPerTick);
            _labels.AddChild(MakeLabel(text, new Vector3(i * tickSpacing, y - tick - 0.04f, z)));
        }
        _labels.AddChild(MakeLabel("distance from the dipole  (1 tick = 1 wavelength)", new Vector3(0, y - tick - 0.2f, z)));
    }

    private static Label3D MakeLabel(string text, Vector3 position) => new()
    {
        Text = text,
        Position = position,
        Billboard = BaseMaterial3D.BillboardModeEnum.Enabled,  // always faces the camera
        FixedSize = true,                                      // same size on screen at any distance
        PixelSize = 0.0006f,
        FontSize = 26,
        Modulate = LineColor,
        VerticalAlignment = VerticalAlignment.Top,
        NoDepthTest = true,
    };
}
