#pragma once
#include <memory>
#include <set>
#include <string>

#include "Events.h"
#include "Inventory.h"
#include "Properties.h"
#include "Vec2.h"
#include "../ai/Action.h"
#include "../ai/Brain.h"

namespace tiny {

class World;

// Generic agent. What makes it unique:
//   - its type ("sheep", "pawn", "tree"...) -> rendering, queries, metrics
//   - its free-form properties (props) and its inventory
//   - its brain (Brain): its way of reasoning, swappable
// An agent without a brain is a passive object (resource, building, obstacle...).
// You can also inherit from Agent and override update() for a very specific case.
class Agent {
public:
    Agent(AgentId id, std::string type, Vec2 position);
    virtual ~Agent();
    Agent(const Agent &) = delete;
    Agent &operator=(const Agent &) = delete;

    [[nodiscard]] AgentId id() const { return id_; }
    [[nodiscard]] const std::string &type() const { return type_; }

    // --- Public data, free for scenarios to use
    Vec2 position;
    Vec2 facing{1.0f, 0.0f};
    float radius = 16.0f;
    float speed = 100.0f;
    std::string state = "idle"; // current state (used by rendering: animation, color...)
    Properties props;
    Inventory inventory;
    std::set<std::string> tags;
    double age = 0.0;

    [[nodiscard]] bool hasTag(const std::string &t) const { return tags.contains(t); }

    // --- Lifecycle
    [[nodiscard]] bool alive() const { return alive_; }
    void kill() { alive_ = false; } // removed from the world at the end of the tick

    // --- Rewards (accumulated, and broadcast on the bus as a "reward" event)
    void addReward(World &world, double amount, const std::string &reason = "");
    [[nodiscard]] double totalReward() const { return totalReward_; }

    // --- Reasoning
    void setBrain(std::unique_ptr<Brain> brain);
    [[nodiscard]] Brain *brain() const { return brain_.get(); }
    [[nodiscard]] Action *currentAction() const { return action_.get(); }
    [[nodiscard]] const std::string &currentChoice() const { return choice_; }
    // Stops the current action; the brain decides again on the next tick.
    void interrupt(World &world);

    // Moves toward target; returns true once arrived (within arriveDistance).
    bool moveTowards(Vec2 target, double dt, float arriveDistance = 1.0f);

    // One agent tick: perceive -> decide -> act.
    virtual void update(World &world, double dt);

private:
    void finishAction(Context &ctx, ActionStatus status);

    AgentId id_;
    std::string type_;
    bool alive_ = true;
    double totalReward_ = 0.0;
    std::unique_ptr<Brain> brain_;
    std::unique_ptr<Action> action_;
    std::string choice_;
    double rethinkTimer_ = 0.0;
};

} // namespace tiny
