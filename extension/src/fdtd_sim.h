#pragma once

#include <memory>

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>

#include "fdtd.h"

// Godot-facing wrapper around fdtd::Simulation: default grid (120^3 interior, 10-cell PML),
// one dipole at the centre, wavelength 20 cells. All values are in normalized units
// (cell = 1, c = 1); the game converts them to real units.
class FdtdSim : public godot::RefCounted {
    GDCLASS(FdtdSim, godot::RefCounted)

public:
    FdtdSim();

    void reset();
    void step(int64_t count);
    // One step back; false when beyond the history. Only aims the rewind: advance_rewind replays
    // the steps from the checkpoint, so the app can spread that work over frames.
    bool step_back();
    int64_t advance_rewind(int64_t max_steps);  // replays up to max_steps toward the target; returns steps done
    bool is_rewinding() const { return rewind_target_ >= 0; }
    int64_t get_oldest_step() const;       // earliest step that step_back can reach
    double get_wall_arrival_time() const;  // when the wave reached the +x wall on the equator; -1 = not yet
    double get_wall_distance_cells() const;
    int64_t get_step_count() const;
    double get_time() const;
    double get_dt() const;
    int64_t get_interior_cells() const;
    double get_wavelength_cells() const;
    int64_t lattice_count(int64_t stride) const;
    godot::PackedFloat32Array sample_lattice(int64_t stride) const;

protected:
    static void _bind_methods();

private:
    std::unique_ptr<fdtd::Simulation> sim_;
    fdtd::History history_;
    fdtd::ArrivalProbe wall_probe_{0, 0, 0, 0.0};
    int64_t rewind_target_ = -1;  // step being rewound to; -1 when not rewinding
};
