#include "fdtd.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace fdtd {

namespace {

constexpr double PI = 3.14159265358979323846;

// CPML grading (Roden & Gedney), kappa = 1. Polynomial order 3; sigma_max is the usual
// 0.8 (m + 1) / (eta dx) optimum with eta = 1, dx = 1 in normalized units.
constexpr double PML_ORDER = 3.0;
constexpr double PML_SIGMA_MAX = 0.8 * (PML_ORDER + 1.0);
constexpr double PML_ALPHA_MAX = 0.03;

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

    {
        const Span I = span(Hx, 0), J = span(Hx, 1), K = span(Hx, 2);
#pragma omp parallel for schedule(static)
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
#pragma omp parallel for schedule(static)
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
#pragma omp parallel for schedule(static)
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

void Simulation::update_e() {
    const float c = float(dt_);
    const int ny = nodes_[1], nx = nodes_[0];
    float* ex = fields_[Ex].data();
    float* ey = fields_[Ey].data();
    float* ez = fields_[Ez].data();
    const float* hx = fields_[Hx].data();
    const float* hy = fields_[Hy].data();
    const float* hz = fields_[Hz].data();

    {
        const Span I = span(Ex, 0), J = span(Ex, 1), K = span(Ex, 2);
#pragma omp parallel for schedule(static)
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
#pragma omp parallel for schedule(static)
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
#pragma omp parallel for schedule(static)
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

// Adds the CPML convolution term for the derivative along `axis` of `source` to `target`.
// E updates use a backward difference at integer positions, H updates a forward one at half positions.
void Simulation::apply_pml(int axis, Component target, Component source, std::vector<float>& psi, bool is_e,
                           float sign) {
    const PmlAxis& pml = pml_[axis];
    std::vector<int> lists[3], slab;
    for (int a = 0; a < 3; ++a) {
        const Span s = span(target, a);
        if (a == axis) {
            for (int p = 0; p < int(pml.positions.size()); ++p) {
                const int pos = pml.positions[p];
                if (pos >= s.lo && pos < s.hi) {
                    lists[a].push_back(pos);
                    slab.push_back(p);
                }
            }
        } else {
            for (int v = s.lo; v < s.hi; ++v) lists[a].push_back(v);
        }
    }
    const size_t stride = axis == 0 ? size_t(nodes_[1]) * nodes_[2] : axis == 1 ? size_t(nodes_[2]) : 1;
    int dims[3] = {nodes_[0], nodes_[1], nodes_[2]};
    dims[axis] = int(pml.positions.size());
    const float* b_arr = is_e ? pml.b_int.data() : pml.b_half.data();
    const float* c_arr = is_e ? pml.c_int.data() : pml.c_half.data();
    const float k = sign * float(dt_);
    float* t = fields_[target].data();
    const float* src = fields_[source].data();
    const int n0 = int(lists[0].size()), n1 = int(lists[1].size()), n2 = int(lists[2].size());

#pragma omp parallel for schedule(static)
    for (int a0 = 0; a0 < n0; ++a0)
        for (int a1 = 0; a1 < n1; ++a1)
            for (int a2 = 0; a2 < n2; ++a2) {
                const int q[3] = {lists[0][a0], lists[1][a1], lists[2][a2]};
                const size_t id = index(q[0], q[1], q[2]);
                const float d = is_e ? src[id] - src[id - stride] : src[id + stride] - src[id];
                const int s = slab[axis == 0 ? a0 : axis == 1 ? a1 : a2];
                int r[3] = {q[0], q[1], q[2]};
                r[axis] = s;
                float& ps = psi[(size_t(r[0]) * dims[1] + r[1]) * dims[2] + r[2]];
                ps = b_arr[s] * ps + c_arr[s] * d;
                t[id] += k * ps;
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

int Simulation::lattice_count(int axis, int stride) const { return config_.cells[axis] / stride + 1; }

void Simulation::sample_lattice(int stride, float* out) const {
    const int cx = lattice_count(0, stride), cy = lattice_count(1, stride), cz = lattice_count(2, stride);
    const float* ex = fields_[Ex].data();
    const float* ey = fields_[Ey].data();
    const float* ez = fields_[Ez].data();
    const float* hx = fields_[Hx].data();
    const float* hy = fields_[Hy].data();
    const float* hz = fields_[Hz].data();

#pragma omp parallel for schedule(static)
    for (int sx = 0; sx < cx; ++sx)
        for (int sy = 0; sy < cy; ++sy)
            for (int sz = 0; sz < cz; ++sz) {
                const int i = offset_[0] + sx * stride, j = offset_[1] + sy * stride, k = offset_[2] + sz * stride;
                const int im = std::max(i - 1, 0), jm = std::max(j - 1, 0), km = std::max(k - 1, 0);
                float* o = out + ((size_t(sx) * cy + sy) * cz + sz) * 6;
                o[0] = 0.5f * (ex[index(im, j, k)] + ex[index(i, j, k)]);
                o[1] = 0.5f * (ey[index(i, jm, k)] + ey[index(i, j, k)]);
                o[2] = 0.5f * (ez[index(i, j, km)] + ez[index(i, j, k)]);
                o[3] = 0.25f * (hx[index(i, jm, km)] + hx[index(i, j, km)] + hx[index(i, jm, k)] + hx[index(i, j, k)]);
                o[4] = 0.25f * (hy[index(im, j, km)] + hy[index(i, j, km)] + hy[index(im, j, k)] + hy[index(i, j, k)]);
                o[5] = 0.25f * (hz[index(im, jm, k)] + hz[index(i, jm, k)] + hz[index(im, j, k)] + hz[index(i, j, k)]);
            }
}

}  // namespace fdtd
