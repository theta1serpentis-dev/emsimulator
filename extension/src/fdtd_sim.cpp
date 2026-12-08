#include "fdtd_sim.h"

#include <godot_cpp/core/class_db.hpp>

using namespace godot;

namespace {
constexpr int INTERIOR_CELLS = 120;
constexpr int PML_CELLS = 10;
constexpr double WAVELENGTH_CELLS = 20.0;
constexpr double PI = 3.14159265358979323846;
// A checkpoint of the default grid is ~90 MB; 8 of them give ~256 steps of step-back history.
constexpr int CHECKPOINT_INTERVAL = 32;
constexpr int CHECKPOINT_COUNT = 8;
}  // namespace

FdtdSim::FdtdSim() : history_(CHECKPOINT_INTERVAL, CHECKPOINT_COUNT) {
    fdtd::Config cfg;
    for (int a = 0; a < 3; ++a) cfg.cells[a] = INTERIOR_CELLS;
    cfg.pml_cells = PML_CELLS;
    sim_ = std::make_unique<fdtd::Simulation>(cfg);

    fdtd::Dipole& d = sim_->dipole();
    d.enabled = true;
    for (int a = 0; a < 3; ++a) d.node[a] = sim_->offset(a) + INTERIOR_CELLS / 2;
    d.omega = 2.0 * PI / WAVELENGTH_CELLS;
    d.ramp_time = WAVELENGTH_CELLS;  // one period (c = 1): smooth start, still a sharp enough front
    history_.record(*sim_);

    // Wall probe: on the +x wall in the dipole's equatorial plane; arrival = 1 % of the far field there.
    const int c = d.node[0];
    const double distance = INTERIOR_CELLS / 2;
    wall_probe_ = fdtd::ArrivalProbe(c + INTERIOR_CELLS / 2, c, c, 0.01 * fdtd::dipole_far_field(d, distance));
}

void FdtdSim::reset() {
    sim_->reset();
    history_.clear();
    history_.record(*sim_);
    wall_probe_.reset();
}

void FdtdSim::step(int64_t count) {
    for (int64_t n = 0; n < count; ++n) {
        sim_->step();
        history_.record(*sim_);
        wall_probe_.update(*sim_);
    }
}

bool FdtdSim::step_back() {
    const bool ok = history_.step_back(*sim_);
    wall_probe_.rewind_to(sim_->time());
    return ok;
}

int64_t FdtdSim::get_oldest_step() const { return history_.oldest_step(); }
double FdtdSim::get_wall_arrival_time() const { return wall_probe_.arrival_time(); }
double FdtdSim::get_wall_distance_cells() const { return INTERIOR_CELLS / 2; }

int64_t FdtdSim::get_step_count() const { return sim_->step_count(); }
double FdtdSim::get_time() const { return sim_->time(); }
double FdtdSim::get_dt() const { return sim_->dt(); }
int64_t FdtdSim::get_interior_cells() const { return INTERIOR_CELLS; }
double FdtdSim::get_wavelength_cells() const { return WAVELENGTH_CELLS; }
int64_t FdtdSim::lattice_count(int64_t stride) const { return sim_->lattice_count(0, int(stride)); }

PackedFloat32Array FdtdSim::sample_lattice(int64_t stride) const {
    const int64_t n = lattice_count(stride);
    PackedFloat32Array out;
    out.resize(n * n * n * 6);
    sim_->sample_lattice(int(stride), out.ptrw());
    return out;
}

void FdtdSim::_bind_methods() {
    ClassDB::bind_method(D_METHOD("reset"), &FdtdSim::reset);
    ClassDB::bind_method(D_METHOD("step", "count"), &FdtdSim::step);
    ClassDB::bind_method(D_METHOD("step_back"), &FdtdSim::step_back);
    ClassDB::bind_method(D_METHOD("get_oldest_step"), &FdtdSim::get_oldest_step);
    ClassDB::bind_method(D_METHOD("get_wall_arrival_time"), &FdtdSim::get_wall_arrival_time);
    ClassDB::bind_method(D_METHOD("get_wall_distance_cells"), &FdtdSim::get_wall_distance_cells);
    ClassDB::bind_method(D_METHOD("get_step_count"), &FdtdSim::get_step_count);
    ClassDB::bind_method(D_METHOD("get_time"), &FdtdSim::get_time);
    ClassDB::bind_method(D_METHOD("get_dt"), &FdtdSim::get_dt);
    ClassDB::bind_method(D_METHOD("get_interior_cells"), &FdtdSim::get_interior_cells);
    ClassDB::bind_method(D_METHOD("get_wavelength_cells"), &FdtdSim::get_wavelength_cells);
    ClassDB::bind_method(D_METHOD("lattice_count", "stride"), &FdtdSim::lattice_count);
    ClassDB::bind_method(D_METHOD("sample_lattice", "stride"), &FdtdSim::sample_lattice);
}
