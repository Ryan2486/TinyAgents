#include "Agent.h"

#include "World.h"

namespace tiny {

Agent::Agent(const AgentId id, std::string type, const Vec2 position)
    : position(position), id_(id), type_(std::move(type)) {}

Agent::~Agent() = default;

void Agent::addReward(World &world, const double amount, const std::string &reason) {
    totalReward_ += amount;
    Event e("reward", id_, id_);
    e.data.set("amount", amount);
    e.data.set("reason", reason);
    world.events().emit(std::move(e));
}

void Agent::setBrain(std::unique_ptr<Brain> brain) {
    brain_ = std::move(brain);
    action_.reset();
    choice_.clear();
    rethinkTimer_ = 0.0;
}

void Agent::interrupt(World &world) {
    if (!action_) return;
    Context ctx{world, *this, 0.0};
    finishAction(ctx, ActionStatus::Interrupted);
}

bool Agent::moveTowards(const Vec2 target, const double dt, const float arriveDistance) {
    const Vec2 delta = target - position;
    const float dist = delta.length();
    if (dist <= arriveDistance) return true;
    const float step = speed * static_cast<float>(dt);
    const Vec2 dir = delta / dist;
    facing = dir;
    if (step >= dist - arriveDistance) {
        position = target - dir * arriveDistance * 0.5f;
        return true;
    }
    position += dir * step;
    return false;
}

void Agent::finishAction(Context &ctx, const ActionStatus status) {
    // Detach the action before calling callbacks (they may trigger a new decision).
    const std::unique_ptr<Action> done = std::move(action_);
    const std::string choice = std::move(choice_);
    choice_.clear();
    done->stop(ctx, status);
    if (brain_) brain_->onActionFinished(ctx, choice, status);
}

void Agent::update(World &world, const double dt) {
    age += dt;
    if (!brain_ || !alive_) return;

    Context ctx{world, *this, dt};
    brain_->perceive(ctx);

    bool rethink = !action_;
    if (brain_->rethinkInterval() > 0.0) {
        rethinkTimer_ += dt;
        if (rethinkTimer_ >= brain_->rethinkInterval()) {
            rethinkTimer_ = 0.0;
            rethink = true;
        }
    }

    if (rethink) {
        if (auto choice = brain_->choose(ctx); choice && (!action_ || choice->name != choice_)) {
            if (action_) finishAction(ctx, ActionStatus::Interrupted);
            if (choice->make) {
                auto next = choice->make(ctx);
                if (next && next->canStart(ctx)) {
                    action_ = std::move(next);
                    choice_ = choice->name;
                    action_->start(ctx);
                }
            }
        }
    }

    if (action_ && alive_) {
        if (const ActionStatus s = action_->update(ctx); s != ActionStatus::Running) finishAction(ctx, s);
    }
}

} // namespace tiny
