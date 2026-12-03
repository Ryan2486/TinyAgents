#include "Actions.h"

#include <algorithm>

#include "../core/Agent.h"
#include "../core/World.h"

namespace tiny {

// ----------------------------------------------------------------- Action / Context
Rng &Context::rng() const { return world.rng(); }
double Context::time() const { return world.time(); }

ActionStatus Action::update(Context &ctx) {
    elapsed_ += ctx.dt;
    return tick(ctx);
}

const char *toString(const ActionStatus s) {
    switch (s) {
        case ActionStatus::Running: return "running";
        case ActionStatus::Success: return "success";
        case ActionStatus::Failure: return "failure";
        case ActionStatus::Interrupted: return "interrupted";
    }
    return "?";
}

namespace act {

// ----------------------------------------------------------------- Custom
void CustomAction::start(Context &ctx) {
    if (!state.empty()) ctx.self.state = state;
    if (onStart) onStart(ctx);
}

ActionStatus CustomAction::tick(Context &ctx) {
    if (timeout > 0.0 && elapsed() >= timeout) return ActionStatus::Failure;
    if (onTick) return onTick(ctx);
    if (duration > 0.0) return elapsed() >= duration ? ActionStatus::Success : ActionStatus::Running;
    return ActionStatus::Success;
}

void CustomAction::stop(Context &ctx, const ActionStatus status) {
    if (status == ActionStatus::Success) {
        if (onSuccess) onSuccess(ctx);
        if (reward != 0.0) ctx.self.addReward(ctx.world, reward, rewardReason.empty() ? name() : rewardReason);
    } else if (status == ActionStatus::Failure && onFailure) {
        onFailure(ctx);
    }
    if (onEnd) onEnd(ctx, status);
}

// ----------------------------------------------------------------- MoveTo
namespace {

class MoveTo final : public Action {
public:
    MoveTo(const Vec2 target, std::string state, const float arrive)
        : Action("move to"), target_(target), state_(std::move(state)), arrive_(arrive) {}

    void start(Context &ctx) override { ctx.self.state = state_; }
    ActionStatus tick(Context &ctx) override {
        return ctx.self.moveTowards(target_, ctx.dt, arrive_) ? ActionStatus::Success : ActionStatus::Running;
    }

private:
    Vec2 target_;
    std::string state_;
    float arrive_;
};

class Follow final : public Action {
public:
    Follow(const AgentId target, const float reach, std::string state, const double timeout)
        : Action("follow"), target_(target), reach_(reach), state_(std::move(state)), timeout_(timeout) {}

    void start(Context &ctx) override { ctx.self.state = state_; }
    ActionStatus tick(Context &ctx) override {
        const Agent *t = ctx.world.find(target_);
        if (!t || !t->alive()) return ActionStatus::Failure;
        if (timeout_ > 0.0 && elapsed() > timeout_) return ActionStatus::Failure;
        return ctx.self.moveTowards(t->position, ctx.dt, reach_) ? ActionStatus::Success : ActionStatus::Running;
    }

private:
    AgentId target_;
    float reach_;
    std::string state_;
    double timeout_;
};

class Sequence final : public Action {
public:
    Sequence(std::string name, std::vector<std::unique_ptr<Action>> steps)
        : Action(std::move(name)), steps_(std::move(steps)) {}

    bool canStart(Context &ctx) override { return steps_.empty() || steps_.front()->canStart(ctx); }
    void start(Context &ctx) override {
        index_ = 0;
        if (!steps_.empty()) {
            steps_[0]->start(ctx);
            running_ = true;
        }
    }
    ActionStatus tick(Context &ctx) override {
        while (index_ < steps_.size()) {
            auto &step = *steps_[index_];
            if (!running_) {
                if (!step.canStart(ctx)) return ActionStatus::Failure;
                step.start(ctx);
                running_ = true;
            }
            const ActionStatus s = step.update(ctx);
            if (s == ActionStatus::Running) return s;
            step.stop(ctx, s);
            running_ = false;
            if (s != ActionStatus::Success) return ActionStatus::Failure;
            ++index_;
            return index_ >= steps_.size() ? ActionStatus::Success : ActionStatus::Running;
        }
        return ActionStatus::Success;
    }
    void stop(Context &ctx, const ActionStatus status) override {
        if (running_ && index_ < steps_.size()) steps_[index_]->stop(ctx, status);
        running_ = false;
    }

private:
    std::vector<std::unique_ptr<Action>> steps_;
    size_t index_ = 0;
    bool running_ = false;
};

} // namespace

std::unique_ptr<Action> moveTo(const Vec2 target, std::string state, const float arriveDistance) {
    return std::make_unique<MoveTo>(target, std::move(state), arriveDistance);
}

std::unique_ptr<Action> wander(Context &ctx, std::string state, const float maxDistance) {
    const auto &b = ctx.world.bounds();
    Vec2 target = ctx.rng().pointIn(b.min, b.max);
    if (maxDistance > 0.0f) {
        const Vec2 offset = ctx.rng().pointIn({-maxDistance, -maxDistance}, {maxDistance, maxDistance});
        target = b.clamp(ctx.self.position + offset);
    }
    return moveTo(target, std::move(state));
}

std::unique_ptr<Action> follow(const AgentId target, const float reach, std::string state, const double timeout) {
    return std::make_unique<Follow>(target, reach, std::move(state), timeout);
}

std::unique_ptr<Action> wait(const double seconds, std::string state) {
    return Custom("wait").state(std::move(state)).duration(seconds > 0 ? seconds : 1e-9).build();
}

std::unique_ptr<Action> sequence(std::string name, std::vector<std::unique_ptr<Action>> steps) {
    return std::make_unique<Sequence>(std::move(name), std::move(steps));
}

} // namespace act
} // namespace tiny
