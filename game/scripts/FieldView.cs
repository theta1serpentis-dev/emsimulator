using Godot;

namespace EMSimulator;

/// <summary>
/// View A: constant-size points on the sampling lattice, one arrow per point showing the field,
/// a faint outline of the simulation box and the dipole rod at the centre.
///
/// Axes: the simulation's z axis (dipole direction) is drawn as Godot's up axis Y.
/// Simulation (x, y, z) maps to world (x, z, -y), which keeps the axes right-handed.
/// </summary>
public partial class FieldView : Node3D
{
    public const float CellSize = 0.05f;  // world units per simulation cell
    // |field| that gets a full-length arrow; weaker fields get shorter arrows (square-root scale).
    public float FieldReference = 2e-3f;

    private int _count;   // lattice points per axis
    private float _spacing;
    private float _half;  // half box size in world units
    private MultiMesh _arrows;
    private float[] _buffer;

    public void Build(int interiorCells, int stride, int latticeCount)
    {
        _count = latticeCount;
        _spacing = stride * CellSize;
        _half = interiorCells * CellSize / 2f;

        AddChild(BuildPoints());
        AddChild(BuildOutline());
        AddChild(BuildDipoleRod());
        AddChild(BuildArrows());
    }

    private Vector3 LatticePosition(int sx, int sy, int sz) =>
        new Vector3(sx * _spacing - _half, sz * _spacing - _half, -(sy * _spacing - _half));

    private static StandardMaterial3D Unshaded(Color color) => new StandardMaterial3D
    {
        ShadingMode = BaseMaterial3D.ShadingModeEnum.Unshaded,
        AlbedoColor = color,
    };

    private MeshInstance3D BuildPoints()
    {
        var positions = new Vector3[_count * _count * _count];
        int n = 0;
        for (int sx = 0; sx < _count; sx++)
            for (int sy = 0; sy < _count; sy++)
                for (int sz = 0; sz < _count; sz++)
                    positions[n++] = LatticePosition(sx, sy, sz);

        var arrays = new Godot.Collections.Array();
        arrays.Resize((int)Mesh.ArrayType.Max);
        arrays[(int)Mesh.ArrayType.Vertex] = positions;
        var mesh = new ArrayMesh();
        mesh.AddSurfaceFromArrays(Mesh.PrimitiveType.Points, arrays);

        var material = Unshaded(new Color(0.32f, 0.35f, 0.42f));
        // Points drawn with a fixed pixel size: they look the same at any distance.
        material.UsePointSize = true;
        material.PointSize = 2.5f;
        mesh.SurfaceSetMaterial(0, material);
        return new MeshInstance3D { Mesh = mesh };
    }

    private MeshInstance3D BuildOutline()
    {
        var mesh = new ImmediateMesh();
        mesh.SurfaceBegin(Mesh.PrimitiveType.Lines, Unshaded(new Color(0.25f, 0.27f, 0.33f)));
        float h = _half;
        Vector3[] c =
        {
            new(-h, -h, -h), new(h, -h, -h), new(h, -h, h), new(-h, -h, h),
            new(-h, h, -h), new(h, h, -h), new(h, h, h), new(-h, h, h),
        };
        int[] edges = { 0, 1, 1, 2, 2, 3, 3, 0, 4, 5, 5, 6, 6, 7, 7, 4, 0, 4, 1, 5, 2, 6, 3, 7 };
        foreach (int e in edges) mesh.SurfaceAddVertex(c[e]);
        mesh.SurfaceEnd();
        return new MeshInstance3D { Mesh = mesh };
    }

    private static MeshInstance3D BuildDipoleRod()
    {
        var mesh = new CylinderMesh { TopRadius = 0.012f, BottomRadius = 0.012f, Height = 3 * CellSize };
        mesh.Material = Unshaded(new Color(1.0f, 0.55f, 0.15f));
        return new MeshInstance3D { Mesh = mesh };
    }

    private MultiMeshInstance3D BuildArrows()
    {
        // A cone of height 1 along +Y; each instance's transform stretches and turns it.
        var cone = new CylinderMesh { TopRadius = 0f, BottomRadius = 0.5f, Height = 1f, RadialSegments = 6, Rings = 1 };
        var material = Unshaded(Colors.White);
        material.VertexColorUseAsAlbedo = true;  // per-instance colour from the MultiMesh
        cone.Material = material;

        _arrows = new MultiMesh
        {
            TransformFormat = MultiMesh.TransformFormatEnum.Transform3D,
            UseColors = true,
            Mesh = cone,
            InstanceCount = _count * _count * _count,
        };
        _buffer = new float[_arrows.InstanceCount * 16];
        return new MultiMeshInstance3D { Multimesh = _arrows };
    }

    /// <summary>Updates the arrows from a SampleLattice result; component 0 = E, 3 = B.</summary>
    public void UpdateArrows(float[] lattice, int component)
    {
        float maxLength = 0.9f * _spacing;
        int n = 0;
        for (int sx = 0; sx < _count; sx++)
            for (int sy = 0; sy < _count; sy++)
                for (int sz = 0; sz < _count; sz++, n++)
                {
                    int f = n * 6 + component;
                    var field = new Vector3(lattice[f], lattice[f + 2], -lattice[f + 1]);
                    float magnitude = field.Length();
                    float t = Mathf.Sqrt(Mathf.Min(magnitude / FieldReference, 1f));
                    float length = t * maxLength;

                    Vector3 dir = magnitude > 0 ? field / magnitude : Vector3.Up;
                    Vector3 helper = Mathf.Abs(dir.Y) < 0.9f ? Vector3.Up : Vector3.Right;
                    Vector3 side = dir.Cross(helper).Normalized();
                    Vector3 other = side.Cross(dir);
                    float width = 0.35f * length;
                    Vector3 x = side * width, y = dir * length, z = other * width;
                    Vector3 origin = LatticePosition(sx, sy, sz) + dir * (length / 2f);  // tail at the point
                    Color color = ColorFor(t);

                    // MultiMesh buffer layout: 3x4 transform row by row, then RGBA.
                    int b = n * 16;
                    _buffer[b + 0] = x.X; _buffer[b + 1] = y.X; _buffer[b + 2] = z.X; _buffer[b + 3] = origin.X;
                    _buffer[b + 4] = x.Y; _buffer[b + 5] = y.Y; _buffer[b + 6] = z.Y; _buffer[b + 7] = origin.Y;
                    _buffer[b + 8] = x.Z; _buffer[b + 9] = y.Z; _buffer[b + 10] = z.Z; _buffer[b + 11] = origin.Z;
                    _buffer[b + 12] = color.R; _buffer[b + 13] = color.G; _buffer[b + 14] = color.B; _buffer[b + 15] = 1f;
                }
        _arrows.Buffer = _buffer;
    }

    private static readonly Color Weak = new(0.15f, 0.25f, 0.75f);
    private static readonly Color Mid = new(0.1f, 0.85f, 0.9f);
    private static readonly Color Strong = new(1.0f, 0.9f, 0.3f);

    private static Color ColorFor(float t) =>
        t < 0.5f ? Weak.Lerp(Mid, t * 2f) : Mid.Lerp(Strong, (t - 0.5f) * 2f);
}
