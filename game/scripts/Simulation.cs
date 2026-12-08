using Godot;

namespace EMSimulator;

/// <summary>
/// Typed C# wrapper around the C++ FdtdSim class from the GDExtension.
/// C# cannot see GDExtension classes as C# types, so we create the object by name
/// and call its methods by name; this class hides that.
/// All values are in normalized units: 1 cell = 1, c = 1.
/// </summary>
public class Simulation
{
    private readonly GodotObject _sim;

    public Simulation()
    {
        _sim = ClassDB.Instantiate("FdtdSim").AsGodotObject();
        if (_sim == null)
            GD.PushError("FdtdSim not found: is game/bin/fdtd.*.dll built? (python -m SCons in extension/)");
    }

    public void Step(int count) => _sim.Call("step", count);
    public void Reset() => _sim.Call("reset");
    /// <summary>Aims one step further back; false when that step is older than the saved history.
    /// The replay from the checkpoint runs in AdvanceRewind.</summary>
    public bool StepBack() => _sim.Call("step_back").AsBool();
    /// <summary>Replays up to maxSteps toward the step-back target; returns the steps done.</summary>
    public int AdvanceRewind(int maxSteps) => _sim.Call("advance_rewind", maxSteps).AsInt32();
    public bool Rewinding => _sim.Call("is_rewinding").AsBool();
    public long OldestStep => _sim.Call("get_oldest_step").AsInt64();
    /// <summary>Time (cells/c) the wave reached the +x wall; negative while it has not.</summary>
    public double WallArrivalTime => _sim.Call("get_wall_arrival_time").AsDouble();
    public double WallDistanceCells => _sim.Call("get_wall_distance_cells").AsDouble();
    public long StepCount => _sim.Call("get_step_count").AsInt64();
    public double Time => _sim.Call("get_time").AsDouble();
    public double Dt => _sim.Call("get_dt").AsDouble();
    public int InteriorCells => _sim.Call("get_interior_cells").AsInt32();
    public double WavelengthCells => _sim.Call("get_wavelength_cells").AsDouble();
    public int LatticeCount(int stride) => _sim.Call("lattice_count", stride).AsInt32();

    /// <summary>6 floats per lattice point (Ex Ey Ez Bx By Bz), x outer, z inner.</summary>
    public float[] SampleLattice(int stride) => _sim.Call("sample_lattice", stride).AsFloat32Array();
}
