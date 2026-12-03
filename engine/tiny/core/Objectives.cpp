#include "Objectives.h"

#include <algorithm>

#include "World.h"

namespace tiny {

double Objective::progress() const {
    if (status_ == ObjectiveStatus::Completed) return 1.0;
    if (holdFor_ > 0.0 && held_ > 0.0) return std::clamp(held_ / holdFor_, 0.0, 1.0);
    if (!measure_ || atMost_ || target_ == 0.0) return 0.0;
    return std::clamp(value_ / target_, 0.0, 1.0);
}

void Objective::evaluate(World &world, const double dt) {
    if (status_ != ObjectiveStatus::Active) return;

    if (measure_) value_ = measure_(world);

    if (fail_ && fail_(world)) {
        finish(world, ObjectiveStatus::Failed);
        return;
    }

    bool met;
    if (complete_) met = complete_(world);
    else if (measure_) met = atMost_ ? value_ <= target_ : value_ >= target_;
    else met = false;

    if (met) {
        held_ += dt;
        if (held_ >= holdFor_) {
            finish(world, ObjectiveStatus::Completed);
            return;
        }
    } else {
        held_ = 0.0;
    }

    if (deadline_ > 0.0 && world.time() >= deadline_) finish(world, ObjectiveStatus::Failed);
}

void Objective::finish(World &world, const ObjectiveStatus status) {
    status_ = status;
    finishedAt_ = world.time();
    Event e(status == ObjectiveStatus::Completed ? "objective.completed" : "objective.failed");
    e.data.set("id", id_);
    e.data.set("label", label_);
    world.events().emit(std::move(e));
    if (status == ObjectiveStatus::Completed && onComplete_) onComplete_(world);
    if (status == ObjectiveStatus::Failed && onFail_) onFail_(world);
}

Objective &Objectives::add(const std::string &id, const std::string &label) {
    remove(id);
    list_.push_back(std::make_unique<Objective>(id, label));
    return *list_.back();
}

Objective *Objectives::get(const std::string &id) const {
    for (const auto &o : list_)
        if (o->id() == id) return o.get();
    return nullptr;
}

void Objectives::remove(const std::string &id) {
    for (auto it = list_.begin(); it != list_.end();) {
        if ((*it)->id() == id) {
            graveyard_.push_back(std::move(*it));
            it = list_.erase(it);
        } else {
            ++it;
        }
    }
}

void Objectives::evaluate(World &world, const double dt) {
    graveyard_.clear();
    // By index: an onComplete callback may add new objectives.
    for (size_t i = 0; i < list_.size(); ++i) list_[i]->evaluate(world, dt);
}

bool Objectives::allRequiredCompleted() const {
    bool any = false;
    for (const auto &o : list_) {
        if (o->isOptional()) continue;
        any = true;
        if (o->status() != ObjectiveStatus::Completed) return false;
    }
    return any;
}

bool Objectives::anyRequiredFailed() const {
    return std::ranges::any_of(list_, [](const auto &o) {
        return !o->isOptional() && o->status() == ObjectiveStatus::Failed;
    });
}

} // namespace tiny
