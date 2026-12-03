#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "Config.h"
#include "Objectives.h"
#include "Scenario.h"
#include "World.h"
#include "../metrics/Metrics.h"

namespace tiny {

// Requests sent to the UI (ignored in headless mode).
struct UiRequest {
    enum class Kind { ShowGraphs, Pause, Message };
    Kind kind;
    bool pause = false;
    std::string text;
};

// Runs a simulation: a scenario + a world + objectives + metrics.
// Usable without a window (tests, batches of runs) or driven by tiny::App.
class Simulation {
public:
    Simulation(std::unique_ptr<Scenario> scenario, Config config);

    // Rebuilds everything from scratch (same seed by default -> same simulation).
    void reset();
    void reset(uint64_t seed);

    // One tick of fixed length dt().
    void step();
    // Advances to this simulated time (or the end). Returns the number of ticks run.
    uint64_t runUntil(double time);

    [[nodiscard]] bool finished() const { return finished_; }
    [[nodiscard]] const std::string &finishReason() const { return finishReason_; }
    // Ends the simulation (the scenario may call it: victory, extinction...).
    void finish(const std::string &reason);

    World &world() { return *world_; }
    [[nodiscard]] const World &world() const { return *world_; }
    Metrics &metrics() { return metrics_; }
    Objectives &objectives() { return objectives_; }
    Config &config() { return config_; }
    [[nodiscard]] const Config &config() const { return config_; }
    Scenario &scenario() { return *scenario_; }
    [[nodiscard]] double dt() const { return dt_; }
    [[nodiscard]] uint64_t seed() const { return seed_; }

    // --- Graphs: open automatically at a given time / at a regular interval
    void showGraphsAt(double time, bool pause = true);
    void showGraphsEvery(double interval, bool pause = false);
    void requestPause(const std::string &message = "");
    void notify(const std::string &message);
    std::vector<UiRequest> takeUiRequests();

    // Automatic stop when every required objective is completed / one fails.
    bool stopWhenObjectivesDone = false;
    bool stopWhenObjectiveFailed = false;

private:
    void applyGenericConfig();

    std::unique_ptr<Scenario> scenario_;
    Config config_;
    std::unique_ptr<World> world_;
    Metrics metrics_;
    Objectives objectives_;
    std::vector<UiRequest> uiRequests_;
    double dt_;
    uint64_t seed_;
    bool finished_ = false;
    std::string finishReason_;
};

} // namespace tiny
