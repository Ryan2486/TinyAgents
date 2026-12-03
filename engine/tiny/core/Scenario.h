#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace tiny {

class Simulation;
class Visuals;

// A scenario = the rules of a simulation. It is the only thing to write for a new
// experiment: the engine (time, agents, brains, objectives, metrics, graphs) does not change.
class Scenario {
public:
    virtual ~Scenario() = default;

    [[nodiscard]] virtual std::string name() const = 0;
    [[nodiscard]] virtual std::string description() const { return ""; }

    // Builds the world: agents, rules (events, scheduler), objectives, metrics.
    // Called again on every reset: reinitialize ALL scenario-specific state here.
    virtual void setup(Simulation &sim) = 0;

    // Global rules applied every tick (optional).
    virtual void update(Simulation &, double /*dt*/) {}

    // Appearance (graphical mode only): sprites, background, colors. Optional:
    // without it, each agent type is drawn as a colored circle.
    virtual void setupVisuals(Visuals &) {}
};

// Catalog of available scenarios (selected with --scenario=<id>).
class ScenarioRegistry {
public:
    using Factory = std::function<std::unique_ptr<Scenario>()>;

    static ScenarioRegistry &instance() {
        static ScenarioRegistry registry;
        return registry;
    }

    void add(const std::string &id, Factory factory) { factories_[id] = std::move(factory); }

    [[nodiscard]] std::unique_ptr<Scenario> create(const std::string &id) const {
        const auto it = factories_.find(id);
        return it == factories_.end() ? nullptr : it->second();
    }

    [[nodiscard]] std::vector<std::string> ids() const {
        std::vector<std::string> out;
        for (const auto &[id, _] : factories_) out.push_back(id);
        return out;
    }

private:
    std::map<std::string, Factory> factories_;
};

} // namespace tiny
