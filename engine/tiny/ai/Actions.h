#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "Action.h"
#include "Brain.h"
#include "../core/Events.h"
#include "../core/Vec2.h"

// Library of generic actions reusable by every scenario.
namespace tiny::act {

// ----------------------------------------------------------------- Custom action
// Built from lambdas, without writing a class:
//   act::Custom("eat").state("eat").when(hasFood).duration(2).onSuccess(eat).build()
class CustomAction : public Action {
public:
    using Fn = std::function<void(Context &)>;
    using TickFn = std::function<ActionStatus(Context &)>;
    using EndFn = std::function<void(Context &, ActionStatus)>;

    explicit CustomAction(std::string name) : Action(std::move(name)) {}

    bool canStart(Context &ctx) override { return !when || when(ctx); }
    void start(Context &ctx) override;
    ActionStatus tick(Context &ctx) override;
    void stop(Context &ctx, ActionStatus status) override;

    std::string state;
    Condition when;
    Fn onStart, onSuccess, onFailure;
    TickFn onTick;
    EndFn onEnd;
    double duration = 0.0;
    double timeout = 0.0;
    double reward = 0.0;
    std::string rewardReason;
};

class Custom {
public:
    explicit Custom(std::string name) : a_(std::make_unique<CustomAction>(std::move(name))) {}

    Custom &state(std::string s) { a_->state = std::move(s); return *this; }       // displayed/animated state
    Custom &when(Condition c) { a_->when = std::move(c); return *this; }            // precondition
    Custom &onStart(CustomAction::Fn f) { a_->onStart = std::move(f); return *this; }
    Custom &onTick(CustomAction::TickFn f) { a_->onTick = std::move(f); return *this; }
    Custom &onSuccess(CustomAction::Fn f) { a_->onSuccess = std::move(f); return *this; }
    Custom &onFailure(CustomAction::Fn f) { a_->onFailure = std::move(f); return *this; }
    Custom &onEnd(CustomAction::EndFn f) { a_->onEnd = std::move(f); return *this; }
    // Without onTick: succeeds after `seconds`. Without onTick or duration: instant.
    Custom &duration(double seconds) { a_->duration = seconds; return *this; }
    // Fails if the action lasts longer than `seconds`.
    Custom &timeout(double seconds) { a_->timeout = seconds; return *this; }
    // Reward given to the agent on success.
    Custom &reward(double r, std::string reason = "") {
        a_->reward = r;
        a_->rewardReason = std::move(reason);
        return *this;
    }

    std::unique_ptr<Action> build() { return std::move(a_); }

private:
    std::unique_ptr<CustomAction> a_;
};

// ----------------------------------------------------------------- Ready-made actions
// Move to a point (speed = agent.speed).
std::unique_ptr<Action> moveTo(Vec2 target, std::string state = "move", float arriveDistance = 2.0f);
// Move to a random point of the world.
std::unique_ptr<Action> wander(Context &ctx, std::string state = "move", float maxDistance = 0.0f);
// Reach another agent (fails if it disappears, or after `timeout` seconds if > 0).
std::unique_ptr<Action> follow(AgentId target, float reach, std::string state = "move", double timeout = 0.0);
// Wait.
std::unique_ptr<Action> wait(double seconds, std::string state = "idle");

// Chain several actions; fails as soon as one step fails.
std::unique_ptr<Action> sequence(std::string name, std::vector<std::unique_ptr<Action>> steps);

template <class... A>
std::unique_ptr<Action> sequence(std::string name, std::unique_ptr<A>... steps) {
    std::vector<std::unique_ptr<Action>> v;
    (v.push_back(std::move(steps)), ...);
    return sequence(std::move(name), std::move(v));
}

} // namespace tiny::act
