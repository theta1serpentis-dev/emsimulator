using Godot;

namespace EMSimulator;

/// <summary>
/// View A: constant-size points on the sampling lattice, E and/or B arrows at every point,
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
    private ArrowMode? _shownMode;
    private MultiMesh _eArrows;
    private MultiMesh _bArrows;
    private float[] _buffer;

    public void Build(int interiorCells, int stride, int latticeCount)
    {
        _count = latticeCount;
        _spacing = stride * CellSize;
        _half = interiorCells * CellSize / 2f;

        AddChild(BuildPoints());
        AddChild(BuildOutline());
        AddChild(BuildDipoleRod());
        _eArrows = BuildArrowSet();
        _bArrows = BuildArrowSet();
        _buffer = new float[_eArrows.InstanceCount * 16];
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

    /// <summary>A thin arrow of length 1 along +Y with its tail at the origin: shaft plus cone head.</summary>
    private static ArrayMesh BuildArrowMesh()
    {
        const int segments = 8;
        const float shaftRadius = 0.025f, headRadius = 0.08f, headStart = 0.72f;
        var st = new SurfaceTool();
        st.Begin(Mesh.PrimitiveType.Triangles);
        Vector3 Ring(float radius, float y, int i)
        {
            float a = Mathf.Tau * i / segments;
            return new Vector3(radius * Mathf.Cos(a), y, radius * Mathf.Sin(a));
        }
        for (int i = 0; i < segments; i++)
        {
            int n = i + 1;
            // shaft side
            Vector3 a0 = Ring(shaftRadius, 0f, i), a1 = Ring(shaftRadius, 0f, n);
            Vector3 b0 = Ring(shaftRadius, headStart, i), b1 = Ring(shaftRadius, headStart, n);
            st.AddVertex(a0); st.AddVertex(b0); st.AddVertex(b1);
            st.AddVertex(a0); st.AddVertex(b1); st.AddVertex(a1);
            // head base disc and cone
            Vector3 h0 = Ring(headRadius, headStart, i), h1 = Ring(headRadius, headStart, n);
            Vector3 baseCentre = new(0, headStart, 0), tip = new(0, 1f, 0);
            st.AddVertex(baseCentre); st.AddVertex(h1); st.AddVertex(h0);
            st.AddVertex(h0); st.AddVertex(h1); st.AddVertex(tip);
        }
        return st.Commit();
    }

    private MultiMesh BuildArrowSet()
    {
        var material = Unshaded(Colors.White);
        material.VertexColorUseAsAlbedo = true;  // per-instance colour from the MultiMesh
        material.CullMode = BaseMaterial3D.CullModeEnum.Disabled;
        var mesh = BuildArrowMesh();
        mesh.SurfaceSetMaterial(0, material);

        var multimesh = new MultiMesh
        {
            TransformFormat = MultiMesh.TransformFormatEnum.Transform3D,
            UseColors = true,
            Mesh = mesh,
            InstanceCount = _count * _count * _count,
        };
        AddChild(new MultiMeshInstance3D { Multimesh = multimesh });
        return multimesh;
    }

    /// <summary>Shows E, B or both from a SampleLattice result.</summary>
    public void UpdateArrows(float[] lattice, ArrowMode mode)
    {
        bool showE = mode != ArrowMode.B, showB = mode != ArrowMode.E;
        if (mode != _shownMode)
        {
            _eArrows.VisibleInstanceCount = showE ? -1 : 0;
            _bArrows.VisibleInstanceCount = showB ? -1 : 0;
            _shownMode = mode;
        }
        if (showE) FillArrows(_eArrows, lattice, 0, ERamp);
        if (showB) FillArrows(_bArrows, lattice, 3, BRamp);
    }

    private void FillArrows(MultiMesh arrows, float[] lattice, int component, Color[] ramp)
    {
        float maxLength = 0.9f * _spacing;
        // Each x-slice is filled on its own CPU core; slices write to separate parts of the buffer.
        System.Threading.Tasks.Parallel.For(0, _count, sx =>
        {
            for (int sy = 0; sy < _count; sy++)
                for (int sz = 0; sz < _count; sz++)
                {
                    int n = (sx * _count + sy) * _count + sz;
                    int f = n * 6 + component;
                    var field = new Vector3(lattice[f], lattice[f + 2], -lattice[f + 1]);
                    float magnitude = field.Length();
                    float t = Mathf.Sqrt(Mathf.Min(magnitude / FieldReference, 1f));
                    float length = t * maxLength;

                    Vector3 dir = magnitude > 0 ? field / magnitude : Vector3.Up;
                    Vector3 helper = Mathf.Abs(dir.Y) < 0.9f ? Vector3.Up : Vector3.Right;
                    Vector3 side = dir.Cross(helper).Normalized();
                    Vector3 other = side.Cross(dir);
                    // Uniform scale keeps the arrow's shape; the tail sits on the lattice point.
                    Vector3 x = side * length, y = dir * length, z = other * length;
                    Vector3 origin = LatticePosition(sx, sy, sz);
                    Color color = t < 0.5f ? ramp[0].Lerp(ramp[1], t * 2f) : ramp[1].Lerp(ramp[2], (t - 0.5f) * 2f);

                    // MultiMesh buffer layout: 3x4 transform row by row, then RGBA.
                    int b = n * 16;
                    _buffer[b + 0] = x.X; _buffer[b + 1] = y.X; _buffer[b + 2] = z.X; _buffer[b + 3] = origin.X;
                    _buffer[b + 4] = x.Y; _buffer[b + 5] = y.Y; _buffer[b + 6] = z.Y; _buffer[b + 7] = origin.Y;
                    _buffer[b + 8] = x.Z; _buffer[b + 9] = y.Z; _buffer[b + 10] = z.Z; _buffer[b + 11] = origin.Z;
                    _buffer[b + 12] = color.R; _buffer[b + 13] = color.G; _buffer[b + 14] = color.B; _buffer[b + 15] = 1f;
                }
        });
        arrows.Buffer = _buffer;
    }

    // Weak -> medium -> strong. E is cool (blue to white), B is warm (red to yellow).
    private static readonly Color[] ERamp = { new(0.1f, 0.2f, 0.7f), new(0.1f, 0.75f, 0.95f), new(0.85f, 0.97f, 1f) };
    private static readonly Color[] BRamp = { new(0.55f, 0.08f, 0.1f), new(1f, 0.45f, 0.1f), new(1f, 0.92f, 0.45f) };
}

public enum ArrowMode { E, B, Both }
