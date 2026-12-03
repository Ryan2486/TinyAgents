#pragma once
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "Agent.h"
#include "Events.h"
#include "Properties.h"
#include "Rng.h"
#include "Scheduler.h"
#include "Vec2.h"

namespace tiny {

struct Bounds {
    Vec2 min{0, 0};
    Vec2 max{1280, 640};

    [[nodiscard]] Vec2 size() const { return max - min; }
    [[nodiscard]] Vec2 center() const { return (min + max) * 0.5f; }
    [[nodiscard]] bool contains(const Vec2 p) const { return p.x >= min.x && p.x <= max.x && p.y >= min.y && p.y <= max.y; }
    [[nodiscard]] Vec2 clamp(const Vec2 p) const {
        return {p.x < min.x ? min.x : (p.x > max.x ? max.x : p.x), p.y < min.y ? min.y : (p.y > max.y ? max.y : p.y)};
    }
};

// The world: agents + time + randomness + events + scheduler + global variables.
// It knows no game rules: scenarios add them.
//
// IMPORTANT: keep AgentIds rather than Agent* between ticks
// (a killed agent is destroyed at the end of the tick). Use world.find(id) to get it back.
class World {
public:
    explicit World(uint64_t seed = 42);

    // --- Time (simulated)
    [[nodiscard]] double time() const { return time_; }
    [[nodiscard]] uint64_t tick() const { return tick_; }
    [[nodiscard]] double dt() const { return dt_; }

    // --- Services
    Rng &rng() { return rng_; }
    EventBus &events() { return events_; }
    Scheduler &scheduler() { return scheduler_; }
    Properties &globals() { return globals_; }
    [[nodiscard]] const Properties &globals() const { return globals_; }
    Bounds &bounds() { return bounds_; }
    [[nodiscard]] const Bounds &bounds() const { return bounds_; }

    // --- Agents
    // T must inherit from Agent and have a constructor (AgentId, std::string type, Vec2 pos, args...).
    // The agent becomes active on the next tick (or immediately outside a tick).
    template <class T = Agent, class... Args>
    T &spawn(std::string type, Vec2 position, Args &&...args) {
        auto agent = std::make_unique<T>(nextId_++, std::move(type), position, std::forward<Args>(args)...);
        T &ref = *agent;
        index_[ref.id()] = &ref;
        pending_.push_back(std::move(agent));
        if (!updating_) flush();
        return ref;
    }

    [[nodiscard]] Agent *find(AgentId id) const;
    [[nodiscard]] const std::vector<std::unique_ptr<Agent>> &agents() const { return agents_; }

    // Living agents (empty type = all).
    [[nodiscard]] std::vector<Agent *> query(const std::string &type = "") const;
    [[nodiscard]] size_t count(const std::string &type = "") const;
    [[nodiscard]] std::vector<Agent *> within(Vec2 center, float radius, const std::string &type = "") const;
    [[nodiscard]] Agent *nearest(Vec2 from, const std::string &type = "",
                                 float maxDistance = std::numeric_limits<float>::infinity(),
                                 const std::function<bool(const Agent &)> &filter = {}) const;

    template <class F>
    void forEach(const std::string &type, F &&fn) const {
        for (const auto &a : agents_)
            if (a->alive() && (type.empty() || a->type() == type)) fn(*a);
    }

    // --- Used by Simulation (no need to call these from a scenario)
    void beginTick(double dt);
    void updateAgents(double dt);
    void flush(); // activates spawned agents, destroys dead ones

private:
    double time_ = 0.0;
    double dt_ = 0.0;
    uint64_t tick_ = 0;
    AgentId nextId_ = 1;
    bool updating_ = false;

    Rng rng_;
    EventBus events_;
    Scheduler scheduler_;
    Properties globals_;
    Bounds bounds_;

    std::vector<std::unique_ptr<Agent>> agents_;
    std::vector<std::unique_ptr<Agent>> pending_;
    std::unordered_map<AgentId, Agent *> index_;
};

} // namespace tiny
