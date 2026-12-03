#include "World.h"

#include <algorithm>

namespace tiny {

World::World(const uint64_t seed) : rng_(seed), events_(*this) {}

Agent *World::find(const AgentId id) const {
    const auto it = index_.find(id);
    return it == index_.end() ? nullptr : it->second;
}

std::vector<Agent *> World::query(const std::string &type) const {
    std::vector<Agent *> out;
    for (const auto &a : agents_)
        if (a->alive() && (type.empty() || a->type() == type)) out.push_back(a.get());
    return out;
}

size_t World::count(const std::string &type) const {
    size_t n = 0;
    for (const auto &a : agents_)
        if (a->alive() && (type.empty() || a->type() == type)) ++n;
    return n;
}

std::vector<Agent *> World::within(const Vec2 center, const float radius, const std::string &type) const {
    std::vector<Agent *> out;
    const float r2 = radius * radius;
    for (const auto &a : agents_)
        if (a->alive() && (type.empty() || a->type() == type) && Vec2::distanceSq(center, a->position) <= r2)
            out.push_back(a.get());
    return out;
}

Agent *World::nearest(const Vec2 from, const std::string &type, const float maxDistance,
                      const std::function<bool(const Agent &)> &filter) const {
    Agent *best = nullptr;
    float bestD2 = maxDistance == std::numeric_limits<float>::infinity() ? maxDistance : maxDistance * maxDistance;
    for (const auto &a : agents_) {
        if (!a->alive() || (!type.empty() && a->type() != type)) continue;
        const float d2 = Vec2::distanceSq(from, a->position);
        if (d2 > bestD2 || (filter && !filter(*a))) continue;
        if (d2 < bestD2 || !best) {
            bestD2 = d2;
            best = a.get();
        }
    }
    return best;
}

void World::beginTick(const double dt) {
    dt_ = dt;
    time_ += dt;
    ++tick_;
}

void World::updateAgents(const double dt) {
    updating_ = true;
    // By index: an agent may spawn others (they go into pending_).
    for (size_t i = 0; i < agents_.size(); ++i) {
        Agent &a = *agents_[i];
        if (!a.alive()) continue;
        a.update(*this, dt);
        a.position = bounds_.clamp(a.position);
    }
    updating_ = false;
}

void World::flush() {
    if (!pending_.empty()) {
        // Move first: "agent.spawned" subscribers may spawn agents themselves.
        auto fresh = std::move(pending_);
        pending_.clear();
        for (auto &a : fresh) {
            Agent *raw = a.get();
            agents_.push_back(std::move(a));
            events_.emit("agent.spawned", raw->id());
        }
    }
    const bool anyDead = std::ranges::any_of(agents_, [](const auto &a) { return !a->alive(); });
    if (!anyDead) return;
    for (const auto &a : agents_)
        if (!a->alive()) events_.emit("agent.removed", a->id());
    std::erase_if(agents_, [this](const std::unique_ptr<Agent> &a) {
        if (a->alive()) return false;
        index_.erase(a->id());
        return true;
    });
}

} // namespace tiny
