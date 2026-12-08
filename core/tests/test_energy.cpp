// Energy conservation: a lossless closed PEC box with an initial field and no source.
// The Yee scheme conserves W = 1/2 sum(E^n . E^n) + 1/2 sum(H^(n-1/2) . H^(n+1/2)) exactly
// (in exact arithmetic); its drift over 10,000 steps must stay below 0.5 %.

#include <algorithm>
#include <vector>

#include "fdtd.h"
#include "test_runner.h"
#include "test_util.h"

namespace {

double energy(fdtd::Simulation& sim, const std::vector<float> (&h_prev)[3]) {
    double e2 = 0.0, h2 = 0.0;
    for (int c = 0; c < 3; ++c) {
        const auto& e = sim.field(fdtd::Component(fdtd::Ex + c));
        const auto& h = sim.field(fdtd::Component(fdtd::Hx + c));
        for (size_t id = 0; id < e.size(); ++id) {
            e2 += double(e[id]) * e[id];
            h2 += double(h_prev[c][id]) * h[id];
        }
    }
    return 0.5 * (e2 + h2);
}

TestResult energy_conservation() {
    const int n = 30;
    fdtd::Config cfg;
    for (int& c : cfg.cells) c = n;
    for (auto& b : cfg.boundary) b = fdtd::Boundary::Pec;
    fdtd::Simulation sim(cfg);

    // Two divergence-free Gaussian beams: Ez varying only in x and y, Ex only in y and z.
    auto gauss = [&](double a, double b) { return std::exp(-((a - n / 2) * (a - n / 2) + (b - n / 2) * (b - n / 2)) / 18.0); };
    auto fill = [&](fdtd::Component c, auto value) {
        auto& f = sim.field(c);
        const fdtd::Span I = sim.span(c, 0), J = sim.span(c, 1), K = sim.span(c, 2);
        for (int i = I.lo; i < I.hi; ++i)
            for (int j = J.lo; j < J.hi; ++j)
                for (int k = K.lo; k < K.hi; ++k) f[sim.index(i, j, k)] = float(value(i, j, k));
    };
    fill(fdtd::Ez, [&](int i, int j, int) { return gauss(i, j); });
    fill(fdtd::Ex, [&](int, int j, int k) { return 0.5 * gauss(j, k); });

    std::vector<float> h_prev[3];
    double w0 = 0.0, max_drift = 0.0;
    for (int s = 0; s <= 10000; ++s) {
        const bool measure = s % 500 == 0;
        if (measure)
            for (int c = 0; c < 3; ++c) h_prev[c] = sim.field(fdtd::Component(fdtd::Hx + c));
        sim.update_h();
        if (measure) {
            const double w = energy(sim, h_prev);
            if (s == 0) w0 = w;
            max_drift = std::max(max_drift, std::abs(w - w0) / w0);
        }
        sim.update_e();
        sim.advance_time();
    }
    return {max_drift < 0.005, format("max relative energy drift %.2e (< 5e-3) over 10000 steps", max_drift)};
}

REGISTER_TEST(energy_conservation);

}  // namespace
