#pragma once
#include <string>

namespace tiny {

class World;
class Agent;
class Rng;

// What an action / a brain sees on each tick.
struct Context {
    World &world;
    Agent &self;
    double dt;

    [[nodiscard]] Rng &rng() const;
    [[nodiscard]] double time() const;
};

enum class ActionStatus { Running, Success, Failure, Interrupted };

const char *toString(ActionStatus s);

// An action = something an agent does over time (move, eat, attack...).
// Lifecycle: canStart -> start -> tick (until != Running) -> stop.
class Action {
public:
    explicit Action(std::string name) : name_(std::move(name)) {}
    virtual ~Action() = default;

    [[nodiscard]] const std::string &name() const { return name_; }
    [[nodiscard]] double elapsed() const { return elapsed_; }

    // Precondition: if false, the action is not started (the brain will decide again).
    virtual bool canStart(Context &) { return true; }
    virtual void start(Context &) {}
    virtual ActionStatus tick(Context &ctx) = 0;
    // Called exactly once at the end, with the final status (Success/Failure/Interrupted).
    virtual void stop(Context &, ActionStatus) {}

    // Called by the agent: updates elapsed() then calls tick().
    ActionStatus update(Context &ctx);

private:
    std::string name_;
    double elapsed_ = 0.0;
};

} // namespace tiny
