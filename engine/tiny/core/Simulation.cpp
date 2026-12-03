#include "Simulation.h"

#include <cstdlib>
#include <sstream>

namespace tiny {

Simulation::Simulation(std::unique_ptr<Scenario> scenario, Config config)
    : scenario_(std::move(scenario)), config_(std::move(config)) {
    dt_ = config_.getDouble("sim.dt", 1.0 / 60.0);
    if (dt_ <= 0.0) dt_ = 1.0 / 60.0;
    seed_ = static_cast<uint64_t>(config_.getDouble("sim.seed", 42));
    reset(seed_);
}

void Simulation::reset() { reset(seed_); }

void Simulation::reset(const uint64_t seed) {
    seed_ = seed;
    // Order: clear metrics/objectives BEFORE destroying the old world
    // (their callbacks sometimes capture references to it).
    metrics_.clear();
    objectives_.clear();
    uiRequests_.clear();
    finished_ = false;
    finishReason_.clear();

    world_ = std::make_unique<World>(seed);
    world_->bounds().max = {static_cast<float>(config_.getDouble("world.width", 1280)),
                            static_cast<float>(config_.getDouble("world.height", 640))};
    metrics_.setSampleInterval(config_.getDouble("metrics.interval", 1.0));
    stopWhenObjectivesDone = config_.getBool("sim.stop_when_objectives_done", false);
    stopWhenObjectiveFailed = config_.getBool("sim.stop_when_objective_failed", false);

    scenario_->setup(*this);
    applyGenericConfig();
    world_->flush();
    objectives_.evaluate(*world_, 0.0);
    metrics_.sample(*world_);
}

// Settings valid for EVERY scenario, without a line of code:
//   [graphs]  show_at = 60, 300     -> opens the graphs at t = 60 s and t = 300 s
//             show_every = 120      -> opens the graphs every 120 s
//             pause = true          -> pauses when they open
//   [metrics] snapshot_at = 300     -> metrics snapshot (marker on the graphs, CSV export)
//             snapshot_every = 600
//   [sim]     end_at = 3600         -> ends the simulation at this time
void Simulation::applyGenericConfig() {
    const auto times = [this](const std::string &key) {
        std::vector<double> out;
        std::stringstream ss(config_.getString(key));
        std::string item;
        while (std::getline(ss, item, ',')) {
            char *end = nullptr;
            const double v = std::strtod(item.c_str(), &end);
            if (end != item.c_str() && v > 0.0) out.push_back(v);
        }
        return out;
    };
    const bool pause = config_.getBool("graphs.pause", true);
    for (const double t : times("graphs.show_at")) showGraphsAt(t, pause);
    if (const double every = config_.getDouble("graphs.show_every", 0.0); every > 0.0) showGraphsEvery(every, pause);

    for (const double t : times("metrics.snapshot_at"))
        metrics_.snapshotAt(world_->scheduler(), t, "t=" + std::to_string(static_cast<long long>(t)) + "s");
    if (const double every = config_.getDouble("metrics.snapshot_every", 0.0); every > 0.0)
        metrics_.snapshotEvery(world_->scheduler(), every);

    if (const double end = config_.getDouble("sim.end_at", 0.0); end > 0.0)
        world_->scheduler().at(end, [this](World &) { finish("maximum duration reached"); });
}

void Simulation::step() {
    if (finished_) return;
    World &w = *world_;
    w.beginTick(dt_);
    w.scheduler().run(w, w.time());
    scenario_->update(*this, dt_);
    w.updateAgents(dt_);
    w.flush();
    objectives_.evaluate(w, dt_);
    metrics_.maybeSample(w);

    if (stopWhenObjectivesDone && objectives_.allRequiredCompleted()) finish("All objectives completed");
    else if (stopWhenObjectiveFailed && objectives_.anyRequiredFailed()) finish("An objective failed");
}

uint64_t Simulation::runUntil(const double time) {
    uint64_t n = 0;
    while (!finished_ && world_->time() + dt_ * 0.5 < time) {
        step();
        ++n;
    }
    return n;
}

void Simulation::finish(const std::string &reason) {
    if (finished_) return;
    finished_ = true;
    finishReason_ = reason;
    metrics_.sample(*world_);
    world_->events().emit("simulation.finished");
    uiRequests_.push_back({UiRequest::Kind::Message, false, "End: " + reason});
}

void Simulation::showGraphsAt(const double time, const bool pause) {
    world_->scheduler().at(time, [this, pause](World &) {
        uiRequests_.push_back({UiRequest::Kind::ShowGraphs, pause, ""});
    });
}

void Simulation::showGraphsEvery(const double interval, const bool pause) {
    world_->scheduler().every(interval, [this, pause](World &) {
        uiRequests_.push_back({UiRequest::Kind::ShowGraphs, pause, ""});
    });
}

void Simulation::requestPause(const std::string &message) {
    uiRequests_.push_back({UiRequest::Kind::Pause, true, message});
}

void Simulation::notify(const std::string &message) {
    uiRequests_.push_back({UiRequest::Kind::Message, false, message});
}

std::vector<UiRequest> Simulation::takeUiRequests() {
    std::vector<UiRequest> out;
    out.swap(uiRequests_);
    return out;
}

} // namespace tiny
