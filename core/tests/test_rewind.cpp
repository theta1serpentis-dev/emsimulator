// Step back: rewinding through the checkpoint history must reproduce the original run exactly
// (bit-identical fields), and stepping back past the oldest checkpoint must be refused.

#include <cstring>

#include "fdtd.h"
#include "test_runner.h"
#include "test_util.h"

namespace {

TestResult rewind_determinism() {
    fdtd::Config cfg;
    for (int& c : cfg.cells) c = 30;
    cfg.pml_cells = 8;
    fdtd::Simulation sim(cfg);
    auto& d = sim.dipole();
    d.enabled = true;
    for (int a = 0; a < 3; ++a) d.node[a] = sim.offset(a) + 15;
    d.omega = 2.0 * PI / 20.0;
    d.ramp_time = 40.0;

    fdtd::History history(8, 4);  // keeps checkpoints at the last 4 multiples of 8
    history.record(sim);
    fdtd::State at44, at50;
    for (int s = 0; s < 60; ++s) {
        sim.step();
        history.record(sim);
        if (sim.step_count() == 44) at44 = sim.save_state();
        if (sim.step_count() == 50) at50 = sim.save_state();
    }

    for (int s = 0; s < 10; ++s)
        if (!history.step_back(sim)) return {false, format("step back refused at step %lld", sim.step_count())};

    bool identical = sim.step_count() == 50;
    for (int c = 0; c < 6 && identical; ++c) {
        const auto& f = sim.field(fdtd::Component(c));
        identical = std::memcmp(f.data(), at50.fields[c].data(), f.size() * sizeof(float)) == 0;
    }

    // Replay spread over frames, as the app does it: rewind to 45 (loads 40), replay 2 steps,
    // then retarget to 44 mid-replay: no reload, replay continues from 42.
    bool split = history.rewind_to(sim, 45) && sim.step_count() == 40;
    sim.step();
    sim.step();
    split = split && history.rewind_to(sim, 44) && sim.step_count() == 42;
    while (sim.step_count() < 44) sim.step();
    for (int c = 0; c < 6 && split; ++c) {
        const auto& f = sim.field(fdtd::Component(c));
        split = std::memcmp(f.data(), at44.fields[c].data(), f.size() * sizeof(float)) == 0;
    }

    // History holds steps 32, 40, 48, 56: step 32 is reachable, 31 is not.
    while (sim.step_count() > 32) history.step_back(sim);
    const bool refused = !history.step_back(sim) && sim.step_count() == 32;

    return {identical && split && refused,
            format("60 -> 50 bit-identical: %s; split replay to 44 bit-identical: %s; "
                   "refused past oldest checkpoint (32): %s",
                   identical ? "yes" : "NO", split ? "yes" : "NO", refused ? "yes" : "NO")};
}

REGISTER_TEST(rewind_determinism);

}  // namespace
