#pragma once
#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "Properties.h"

namespace tiny {

class World;

using AgentId = uint64_t;
constexpr AgentId kNoAgent = 0;

// Free-form event: a name + who caused it + on whom + arbitrary data.
// Examples: "sheep_killed", "item_crafted", "objective.completed", "reward".
struct Event {
    Event() = default;
    explicit Event(std::string name, const AgentId source = kNoAgent, const AgentId target = kNoAgent)
        : name(std::move(name)), source(source), target(target) {}

    std::string name;
    AgentId source = kNoAgent;
    AgentId target = kNoAgent;
    Properties data;
    double time = 0.0; // filled in by the bus
};

// Event bus: decouples rules (rewards, metrics, objectives) from the actions
// that trigger them. An evolving scenario simply adds more subscribers.
class EventBus {
public:
    using Handler = std::function<void(const Event &, World &)>;
    using HandlerId = uint64_t;

    explicit EventBus(World &world) : world_(world) {}

    // name = "*" to receive every event.
    HandlerId on(const std::string &name, Handler handler);
    void off(HandlerId id);

    // Immediate dispatch to all subscribers.
    void emit(Event event);
    void emit(const std::string &name, AgentId source = kNoAgent, AgentId target = kNoAgent) {
        emit(Event(name, source, target));
    }

    // Total number of times an event was emitted since the simulation started.
    [[nodiscard]] uint64_t count(const std::string &name) const;
    [[nodiscard]] const std::deque<Event> &recent() const { return recent_; }
    size_t recentCapacity = 64;

private:
    World &world_;
    HandlerId nextId_ = 1;
    std::unordered_map<std::string, std::vector<std::pair<HandlerId, Handler>>> handlers_;
    std::unordered_map<std::string, uint64_t> counts_;
    std::deque<Event> recent_;
};

} // namespace tiny
