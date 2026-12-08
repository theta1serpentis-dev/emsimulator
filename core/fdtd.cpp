#include "fdtd.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <xmmintrin.h>

namespace fdtd {

namespace {

constexpr double PI = 3.14159265358979323846;

// CPML grading (Roden & Gedney), kappa = 1. Polynomial order 3; sigma_max is the usual
// 0.8 (m + 1) / (eta dx) optimum with eta = 1, dx = 1 in normalized units.
constexpr double PML_ORDER = 3.0;
constexpr double PML_SIGMA_MAX = 0.8 * (PML_ORDER + 1.0);
constexpr double PML_ALPHA_MAX = 0.03;

// Flushes denormal floats to zero on this thread while in scope. FDTD fills the grid ahead of a
// wavefront with ~1e-40 values that the CPU handles up to 100x slower; zeroing them changes nothing
// visible. Restored on exit, so the calling thread (e.g. Godot's) keeps its own FP mode.
struct FlushDenormals {
    unsigned int saved = _mm_getcsr();
    FlushDenormals() { _mm_setcsr(saved | 0x8040); }  // FTZ | DAZ
    ~FlushDenormals() { _mm_setcsr(saved); }
};

int wrap_next(int i, int n) { return i + 1 < n ? i + 1 : 0; }
int wrap_prev(int i, int n) { return i > 0 ? i - 1 : n - 1; }

}  // namespace

Simulation::Simulation(const Config& config) : config_(config), dt_(config.courant) {
    if (config.boundary[2] == Boundary::Periodic) throw std::invalid_argument("periodic z is not supported");
    for (int a = 0; a < 3; ++a) {
        switch (config.boundary[a]) {
            case Boundary::Pml:
                nodes_[a] = config.cells[a] + 2 * config.pml_cells + 1;
                offset_[a] = config.pml_cells;
                break;
            case Boundary::Pec:
                nodes_[a] = config.cells[a] + 1;
                offset_[a] = 0;
                break;
            case Boundary::Periodic:
                nodes_[a] = config.cells[a];
                offset_[a] = 0;
                break;
        }
    }
    const size_t total = size_t(nodes_[0]) * nodes_[1] * nodes_[2];
    parallel_ = total >= 100000;  // below this, thread start/sync costs more than it saves
    for (auto& f : fields_) f.assign(total, 0.0f);
    for (int a = 0; a < 3; ++a)
        if (config.boundary[a] == Boundary::Pml) build_pml(a);
}

void Simulation::build_pml(int axis) {
    PmlAxis& pml = pml_[axis];
    const int n = nodes_[axis];
    const double p = config_.pml_cells;
    const double last = n - 1;
    auto depth = [&](double x) { return std::max({p - x, x - (last - p), 0.0}) / p; };
    auto coeffs = [&](double d, float& b, float& c) {
        const double sigma = PML_SIGMA_MAX * std::pow(d, PML_ORDER);
        const double alpha = PML_ALPHA_MAX * (1.0 - d);
        const double bb = std::exp(-(sigma + alpha) * dt_);
        b = float(bb);
        c = sigma > 0.0 ? float(sigma / (sigma + alpha) * (bb - 1.0)) : 0.0f;
    };
    for (int i = 0; i < n; ++i) {
        const double d_int = depth(i), d_half = depth(i + 0.5);
        if (d_int <= 0.0 && d_half <= 0.0) continue;
        float b, c;
        pml.positions.push_back(i);
        coeffs(d_int, b, c);
        pml.b_int.push_back(b);
        pml.c_int.push_back(c);
        coeffs(d_half, b, c);
        pml.b_half.push_back(b);
        pml.c_half.push_back(c);
    }
    size_t size = pml.positions.size();
    for (int a = 0; a < 3; ++a)
        if (a != axis) size *= nodes_[a];
    for (auto& psi : pml.psi) psi.assign(size, 0.0f);
}

Span Simulation::span(Component c, int axis) const {
    const int n = nodes_[axis];
    if (config_.boundary[axis] == Boundary::Periodic) return {0, n};
    const bool is_e = c < 3;
    const bool along = (c % 3) == axis;
    const bool half = is_e ? along : !along;
    if (half) return {0, n - 1};
    return is_e ? Span{1, n - 1} : Span{0, n};  // tangential E on the outer faces stays 0 (PEC)
}

void Simulation::update_h() {
    const float c = float(dt_);
    const int ny = nodes_[1], nx = nodes_[0];
    float* hx = fields_[Hx].data();
    float* hy = fields_[Hy].data();
    float* hz = fields_[Hz].data();
    const float* ex = fields_[Ex].data();
    const float* ey = fields_[Ey].data();
    const float* ez = fields_[Ez].data();

#pragma omp parallel if (parallel_)
    {
    FlushDenormals ftz;
    {
        const Span I = span(Hx, 0), J = span(Hx, 1), K = span(Hx, 2);
#pragma omp for schedule(static)
        for (int i = I.lo; i < I.hi; ++i)
            for (int j = J.lo; j < J.hi; ++j) {
                const size_t row = index(i, j, 0), row_jp = index(i, wrap_next(j, ny), 0);
                for (int k = K.lo; k < K.hi; ++k) {
                    const size_t id = row + k;
                    hx[id] -= c * ((ez[row_jp + k] - ez[id]) - (ey[id + 1] - ey[id]));
                }
            }
    }
    {
        const Span I = span(Hy, 0), J = span(Hy, 1), K = span(Hy, 2);
#pragma omp for schedule(static)
        for (int i = I.lo; i < I.hi; ++i)
            for (int j = J.lo; j < J.hi; ++j) {
                const size_t row = index(i, j, 0), row_ip = index(wrap_next(i, nx), j, 0);
                for (int k = K.lo; k < K.hi; ++k) {
                    const size_t id = row + k;
                    hy[id] -= c * ((ex[id + 1] - ex[id]) - (ez[row_ip + k] - ez[id]));
                }
            }
    }
    {
        const Span I = span(Hz, 0), J = span(Hz, 1), K = span(Hz, 2);
#pragma omp for schedule(static)
        for (int i = I.lo; i < I.hi; ++i)
            for (int j = J.lo; j < J.hi; ++j) {
                const size_t row = index(i, j, 0);
                const size_t row_ip = index(wrap_next(i, nx), j, 0), row_jp = index(i, wrap_next(j, ny), 0);
                for (int k = K.lo; k < K.hi; ++k) {
                    const size_t id = row + k;
                    hz[id] -= c * ((ey[row_ip + k] - ey[id]) - (ex[row_jp + k] - ex[id]));
                }
            }
    }

    if (!pml_[0].positions.empty()) {
        apply_pml(0, Hy, Ez, pml_[0].psi[2], false, +1.0f);
        apply_pml(0, Hz, Ey, pml_[0].psi[3], false, -1.0f);
    }
    if (!pml_[1].positions.empty()) {
        apply_pml(1, Hx, Ez, pml_[1].psi[2], false, -1.0f);
        apply_pml(1, Hz, Ex, pml_[1].psi[3], false, +1.0f);
    }
    if (!pml_[2].positions.empty()) {
        apply_pml(2, Hx, Ey, pml_[2].psi[2], false, +1.0f);
        apply_pml(2, Hy, Ex, pml_[2].psi[3], false, -1.0f);
    }
    }
}

void Simulation::update_e() {
    const float c = float(dt_);
    const int ny = nodes_[1], nx = nodes_[0];
    float* ex = fields_[Ex].data();
    float* ey = fields_[Ey].data();
    float* ez = fields_[Ez].data();
    const float* hx = fields_[Hx].data();
    const float* hy = fields_[Hy].data();
    const float* hz = fields_[Hz].data();

#pragma omp parallel if (parallel_)
    {
    FlushDenormals ftz;
    {
        const Span I = span(Ex, 0), J = span(Ex, 1), K = span(Ex, 2);
#pragma omp for schedule(static)
        for (int i = I.lo; i < I.hi; ++i)
            for (int j = J.lo; j < J.hi; ++j) {
                const size_t row = index(i, j, 0), row_jm = index(i, wrap_prev(j, ny), 0);
                for (int k = K.lo; k < K.hi; ++k) {
                    const size_t id = row + k;
                    ex[id] += c * ((hz[id] - hz[row_jm + k]) - (hy[id] - hy[id - 1]));
                }
            }
    }
    {
        const Span I = span(Ey, 0), J = span(Ey, 1), K = span(Ey, 2);
#pragma omp for schedule(static)
        for (int i = I.lo; i < I.hi; ++i)
            for (int j = J.lo; j < J.hi; ++j) {
                const size_t row = index(i, j, 0), row_im = index(wrap_prev(i, nx), j, 0);
                for (int k = K.lo; k < K.hi; ++k) {
                    const size_t id = row + k;
                    ey[id] += c * ((hx[id] - hx[id - 1]) - (hz[id] - hz[row_im + k]));
                }
            }
    }
    {
        const Span I = span(Ez, 0), J = span(Ez, 1), K = span(Ez, 2);
#pragma omp for schedule(static)
        for (int i = I.lo; i < I.hi; ++i)
            for (int j = J.lo; j < J.hi; ++j) {
                const size_t row = index(i, j, 0);
                const size_t row_im = index(wrap_prev(i, nx), j, 0), row_jm = index(i, wrap_prev(j, ny), 0);
                for (int k = K.lo; k < K.hi; ++k) {
                    const size_t id = row + k;
                    ez[id] += c * ((hy[id] - hy[row_im + k]) - (hx[id] - hx[row_jm + k]));
                }
            }
    }

    if (!pml_[0].positions.empty()) {
        apply_pml(0, Ey, Hz, pml_[0].psi[0], true, -1.0f);
        apply_pml(0, Ez, Hy, pml_[0].psi[1], true, +1.0f);
    }
    if (!pml_[1].positions.empty()) {
        apply_pml(1, Ex, Hz, pml_[1].psi[0], true, +1.0f);
        apply_pml(1, Ez, Hx, pml_[1].psi[1], true, -1.0f);
    }
    if (!pml_[2].positions.empty()) {
        apply_pml(2, Ex, Hy, pml_[2].psi[0], true, -1.0f);
        apply_pml(2, Ey, Hx, pml_[2].psi[1], true, +1.0f);
    }
    }
}

// Adds the CPML convolution term for the derivative along `axis` of `source` to `target`.
// Called inside the parallel region of update_h / update_e: its loops are shared among the threads.
// E updates use a backward difference at integer positions, H updates a forward one at half positions.
void Simulation::apply_pml(int axis, Component target, Component source, std::vector<float>& psi, bool is_e,
                           float sign) {
    const PmlAxis& pml = pml_[axis];
    const Span S0 = span(target, 0), S1 = span(target, 1), S2 = span(target, 2);
    const Span along = axis == 0 ? S0 : axis == 1 ? S1 : S2;

    struct Slab {
        int pos, s;  // node index on `axis`, index into the PML coefficient / psi arrays
    };
    std::vector<Slab> slabs;
    for (int p = 0; p < int(pml.positions.size()); ++p)
        if (pml.positions[p] >= along.lo && pml.positions[p] < along.hi) slabs.push_back({pml.positions[p], p});

    const int ny = nodes_[1], nz = nodes_[2], ns = int(pml.positions.size());
    const size_t stride = axis == 0 ? size_t(ny) * nz : axis == 1 ? size_t(nz) : 1;
    const size_t fwd = is_e ? 0 : stride, back = is_e ? stride : 0;  // d = src[id + fwd] - src[id - back]
    const float* b_arr = is_e ? pml.b_int.data() : pml.b_half.data();
    const float* c_arr = is_e ? pml.c_int.data() : pml.c_half.data();
    const float kdt = sign * float(dt_);
    float* t = fields_[target].data();
    const float* src = fields_[source].data();
    float* ps = psi.data();

    auto update = [&](size_t id, size_t pid, float b, float c) {
        ps[pid] = b * ps[pid] + c * (src[id + fwd] - src[id - back]);
        t[id] += kdt * ps[pid];
    };

    // psi is laid out like the field, with the `axis` coordinate replaced by the slab index.
    if (axis == 0) {
#pragma omp for schedule(static)
        for (int j = S1.lo; j < S1.hi; ++j)
            for (const Slab& sl : slabs) {
                const size_t row = index(sl.pos, j, 0), prow = (size_t(sl.s) * ny + j) * nz;
                for (int k = S2.lo; k < S2.hi; ++k) update(row + k, prow + k, b_arr[sl.s], c_arr[sl.s]);
            }
    } else if (axis == 1) {
#pragma omp for schedule(static)
        for (int i = S0.lo; i < S0.hi; ++i)
            for (const Slab& sl : slabs) {
                const size_t row = index(i, sl.pos, 0), prow = (size_t(i) * ns + sl.s) * nz;
                for (int k = S2.lo; k < S2.hi; ++k) update(row + k, prow + k, b_arr[sl.s], c_arr[sl.s]);
            }
    } else {
#pragma omp for schedule(static)
        for (int i = S0.lo; i < S0.hi; ++i)
            for (int j = S1.lo; j < S1.hi; ++j) {
                const size_t row = index(i, j, 0), prow = (size_t(i) * ny + j) * ns;
                for (const Slab& sl : slabs) update(row + sl.pos, prow + sl.s, b_arr[sl.s], c_arr[sl.s]);
            }
    }
}

double Simulation::dipole_current(double t) const {
    const Dipole& d = dipole_;
    const double ramp = (d.ramp_time > 0.0 && t < d.ramp_time) ? 0.5 * (1.0 - std::cos(PI * t / d.ramp_time)) : 1.0;
    // cos with a ramp from 0 keeps the deposited charge oscillating around zero (no static dipole left behind)
    return d.amplitude * ramp * std::cos(d.omega * t);
}

void Simulation::step() {
    update_h();
    update_e();
    if (dipole_.enabled) {
        const double t_half = (step_count_ + 0.5) * dt_;
        fields_[Ez][index(dipole_.node[0], dipole_.node[1], dipole_.node[2])] -= float(dt_ * dipole_current(t_half));
    }
    advance_time();
}

void Simulation::reset() {
    for (auto& f : fields_) std::fill(f.begin(), f.end(), 0.0f);
    for (auto& axis : pml_)
        for (auto& psi : axis.psi) std::fill(psi.begin(), psi.end(), 0.0f);
    step_count_ = 0;
}

State Simulation::save_state() const {
    State s;
    s.step = step_count_;
    for (int c = 0; c < 6; ++c) s.fields[c] = fields_[c];
    for (int a = 0; a < 3; ++a)
        for (int p = 0; p < 4; ++p) s.psi[a][p] = pml_[a].psi[p];
    return s;
}

void Simulation::load_state(const State& s) {
    step_count_ = s.step;
    for (int c = 0; c < 6; ++c) fields_[c] = s.fields[c];
    for (int a = 0; a < 3; ++a)
        for (int p = 0; p < 4; ++p) pml_[a].psi[p] = s.psi[a][p];
}

void ArrivalProbe::update(const Simulation& sim) {
    if (arrival_ >= 0.0) return;
    float f[6];
    sim.fields_at_node(node_[0], node_[1], node_[2], f);
    if (std::sqrt(double(f[0]) * f[0] + double(f[1]) * f[1] + double(f[2]) * f[2]) > threshold_) arrival_ = sim.time();
}

double dipole_far_field(const Dipole& dipole, double r) { return dipole.amplitude * dipole.omega / (4.0 * PI * r); }

void History::record(const Simulation& sim) {
    const long long step = sim.step_count();
    if (step % interval_ != 0) return;
    auto it = states_.begin();
    while (it != states_.end() && it->step < step) ++it;
    if (it != states_.end() && it->step == step) return;  // already saved (e.g. replaying after a step back)
    states_.insert(it, sim.save_state());
    if (int(states_.size()) > capacity_) states_.pop_front();
}

bool History::rewind_to(Simulation& sim, long long target) {
    const State* base = nullptr;
    for (const State& s : states_)
        if (s.step <= target) base = &s;
    if (target < 0 || base == nullptr) return false;
    const long long now = sim.step_count();
    if (now < base->step || now > target) sim.load_state(*base);
    return true;
}

bool History::step_back(Simulation& sim) {
    const long long target = sim.step_count() - 1;
    if (!rewind_to(sim, target)) return false;
    while (sim.step_count() < target) sim.step();
    return true;
}

int Simulation::lattice_count(int axis, int stride) const { return config_.cells[axis] / stride + 1; }

void Simulation::fields_at_node(int i, int j, int k, float* o) const {
    const int im = std::max(i - 1, 0), jm = std::max(j - 1, 0), km = std::max(k - 1, 0);
    const float* ex = fields_[Ex].data();
    const float* ey = fields_[Ey].data();
    const float* ez = fields_[Ez].data();
    const float* hx = fields_[Hx].data();
    const float* hy = fields_[Hy].data();
    const float* hz = fields_[Hz].data();
    o[0] = 0.5f * (ex[index(im, j, k)] + ex[index(i, j, k)]);
    o[1] = 0.5f * (ey[index(i, jm, k)] + ey[index(i, j, k)]);
    o[2] = 0.5f * (ez[index(i, j, km)] + ez[index(i, j, k)]);
    o[3] = 0.25f * (hx[index(i, jm, km)] + hx[index(i, j, km)] + hx[index(i, jm, k)] + hx[index(i, j, k)]);
    o[4] = 0.25f * (hy[index(im, j, km)] + hy[index(i, j, km)] + hy[index(im, j, k)] + hy[index(i, j, k)]);
    o[5] = 0.25f * (hz[index(im, jm, k)] + hz[index(i, jm, k)] + hz[index(im, j, k)] + hz[index(i, j, k)]);
}

void Simulation::sample_lattice(int stride, float* out) const {
    const int cx = lattice_count(0, stride), cy = lattice_count(1, stride), cz = lattice_count(2, stride);

#pragma omp parallel for schedule(static)
    for (int sx = 0; sx < cx; ++sx)
        for (int sy = 0; sy < cy; ++sy)
            for (int sz = 0; sz < cz; ++sz)
                fields_at_node(offset_[0] + sx * stride, offset_[1] + sy * stride, offset_[2] + sz * stride,
                               out + ((size_t(sx) * cy + sy) * cz + sz) * 6);
}

}  // namespace fdtd
