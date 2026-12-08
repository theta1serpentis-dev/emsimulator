#pragma once

#include <cstddef>
#include <vector>

// 3D FDTD on a Yee grid in normalized units: c = 1, cell size dx = 1, eps0 = mu0 = 1,
// so H and B are the same field. Time step dt = courant * dx / c.
//
// Node index i on an axis is the integer position i (in cells). Staggering:
//   Ex (i+1/2, j, k)   Ey (i, j+1/2, k)   Ez (i, j, k+1/2)
//   Hx (i, j+1/2, k+1/2)   Hy (i+1/2, j, k+1/2)   Hz (i+1/2, j+1/2, k)
// E lives at integer time steps n, H at n+1/2.
namespace fdtd {

enum class Boundary { Pml, Pec, Periodic };  // Periodic is supported on x and y only

enum Component { Ex, Ey, Ez, Hx, Hy, Hz };

struct Config {
    int cells[3] = {120, 120, 120};  // interior cells per axis (period length when periodic)
    Boundary boundary[3] = {Boundary::Pml, Boundary::Pml, Boundary::Pml};
    int pml_cells = 10;
    double courant = 0.5;
};

struct Dipole {
    bool enabled = false;
    int node[3] = {0, 0, 0};  // drives Ez at (i, j, k+1/2)
    double omega = 0.0;
    double amplitude = 1.0;
    double ramp_time = 0.0;  // smooth turn-on, avoids a broadband start-up transient
};

struct Span {
    int lo, hi;  // [lo, hi)
};

class Simulation {
public:
    explicit Simulation(const Config& config);

    void step();  // update_h, update_e, dipole source, advance_time
    void update_h();
    void update_e();
    void advance_time() { ++step_count_; }
    void reset();

    Dipole& dipole() { return dipole_; }
    double dipole_current(double t) const;

    std::vector<float>& field(Component c) { return fields_[c]; }
    const std::vector<float>& field(Component c) const { return fields_[c]; }
    size_t index(int i, int j, int k) const { return (size_t(i) * nodes_[1] + j) * nodes_[2] + k; }
    int nodes(int axis) const { return nodes_[axis]; }
    int offset(int axis) const { return offset_[axis]; }  // first interior node
    Span span(Component c, int axis) const;  // node range a component is updated on

    double dt() const { return dt_; }
    long long step_count() const { return step_count_; }
    double time() const { return step_count_ * dt_; }

    // Fields interpolated to interior nodes offset + s * stride, s = 0..lattice_count-1 per axis.
    // Output order: x outer, z inner; 6 floats per point: Ex Ey Ez Bx By Bz.
    int lattice_count(int axis, int stride) const;
    void sample_lattice(int stride, float* out) const;

    // E and B at node (i, j, k), averaged from the staggered neighbours: Ex Ey Ez Bx By Bz.
    void fields_at_node(int i, int j, int k, float* out) const;

private:
    struct PmlAxis {
        std::vector<int> positions;  // node indices inside the PML on this axis
        std::vector<float> b_int, c_int, b_half, c_half;  // per position: integer / half-integer coords
        std::vector<float> psi[4];  // E-comp 1, E-comp 2, H-comp 1, H-comp 2
    };

    void build_pml(int axis);
    void apply_pml(int axis, Component target, Component source, std::vector<float>& psi, bool is_e, float sign);

    Config config_;
    int nodes_[3];
    int offset_[3];
    double dt_;
    long long step_count_ = 0;
    bool parallel_ = true;
    std::vector<float> fields_[6];
    PmlAxis pml_[3];
    Dipole dipole_;
};

}  // namespace fdtd
