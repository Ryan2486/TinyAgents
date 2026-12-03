#include "Headless.h"

#include <algorithm>
#include <chrono>
#include <cstdio>

#include "Simulation.h"

namespace tiny {

int runHeadless(Simulation &sim, const double until, const std::string &outputDir) {
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    std::printf("TinyAgents - %s (headless), seed %llu, until t = %.0f s\n", sim.scenario().name().c_str(),
                static_cast<unsigned long long>(sim.seed()), until);

    int lastPct = -1;
    while (!sim.finished() && sim.world().time() + sim.dt() * 0.5 < until) {
        sim.step();
        for (const auto &req : sim.takeUiRequests())
            if (req.kind != UiRequest::Kind::ShowGraphs && !req.text.empty())
                std::printf("  [t=%.0fs] %s\n", sim.world().time(), req.text.c_str());
        const int pct = static_cast<int>(sim.world().time() / until * 100.0);
        if (pct / 10 != lastPct / 10) {
            lastPct = pct;
            std::printf("  %3d%%  t=%.0fs  agents=%zu\n", std::min(pct, 100), sim.world().time(), sim.world().count());
        }
    }
    sim.metrics().sample(sim.world());

    const double real = std::chrono::duration<double>(Clock::now() - start).count();
    std::printf("\nDone: %.0f simulated s in %.2f real s (x%.0f), %llu ticks%s%s\n", sim.world().time(), real,
                real > 0 ? sim.world().time() / real : 0.0, static_cast<unsigned long long>(sim.world().tick()),
                sim.finished() ? " - " : "", sim.finishReason().c_str());

    std::printf("\nObjectives:\n");
    for (const auto &o : sim.objectives().all()) {
        const char *status = o->status() == ObjectiveStatus::Completed ? "DONE"
                             : o->status() == ObjectiveStatus::Failed  ? "FAILED"
                                                                       : "active";
        std::printf("  [%-8s] %s  (%.3g / %.3g)\n", status, o->label().c_str(), o->value(), o->target());
    }
    std::printf("\nFinal metrics:\n");
    for (const auto &s : sim.metrics().series()) std::printf("  %-28s %.4g\n", s.name.c_str(), s.last());

    std::string name = sim.scenario().name();
    std::ranges::replace(name, ' ', '_');
    const std::string base = outputDir + "/" + name + "_seed" + std::to_string(sim.seed());
    if (sim.metrics().exportCsv(base + "_metrics.csv")) std::printf("\nCSV: %s_metrics.csv\n", base.c_str());
    else std::printf("\nCould not write %s_metrics.csv\n", base.c_str());
    if (!sim.metrics().snapshots().empty() && sim.metrics().exportSnapshotsCsv(base + "_snapshots.csv"))
        std::printf("CSV: %s_snapshots.csv\n", base.c_str());

    return sim.objectives().allRequiredCompleted() ? 0 : 1;
}

} // namespace tiny
