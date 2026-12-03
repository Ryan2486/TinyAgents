#include "Brains.h"

#include "../core/Agent.h"
#include "../core/Rng.h"

namespace tiny {

// ----------------------------------------------------------------------------- Utility
UtilityBrain &UtilityBrain::add(std::string name, Scorer score, ActionFactory make) {
    options_.push_back({std::move(name), std::move(score), std::move(make)});
    return *this;
}

std::optional<Choice> UtilityBrain::choose(Context &ctx) {
    lastScores_.clear();
    const Option *best = nullptr;
    double bestScore = 0.0;
    for (const auto &opt : options_) {
        double s = opt.score(ctx);
        lastScores_.emplace_back(opt.name, s);
        if (s > 0.0 && opt.name == ctx.self.currentChoice()) s += inertia_;
        if (s > bestScore) {
            bestScore = s;
            best = &opt;
        }
    }
    if (!best) return std::nullopt;
    return Choice{best->name, best->make};
}

// ----------------------------------------------------------------------------- Rules
RuleBrain &RuleBrain::add(std::string name, Condition when, ActionFactory make) {
    rules_.push_back({std::move(name), std::move(when), std::move(make)});
    return *this;
}

std::optional<Choice> RuleBrain::choose(Context &ctx) {
    lastScores_.clear();
    std::optional<Choice> result;
    for (const auto &rule : rules_) {
        const bool ok = !result && rule.when(ctx);
        lastScores_.emplace_back(rule.name, ok ? 1.0 : 0.0);
        if (ok) result = Choice{rule.name, rule.make};
    }
    return result;
}

// ----------------------------------------------------------------------------- Random
RandomBrain &RandomBrain::add(std::string name, double weight, ActionFactory make) {
    return add(std::move(name), [weight](Context &) { return weight; }, std::move(make));
}

RandomBrain &RandomBrain::add(std::string name, Scorer weight, ActionFactory make) {
    options_.push_back({std::move(name), std::move(weight), std::move(make)});
    return *this;
}

std::optional<Choice> RandomBrain::choose(Context &ctx) {
    lastScores_.clear();
    std::vector<double> weights;
    weights.reserve(options_.size());
    for (const auto &opt : options_) {
        weights.push_back(opt.weight(ctx));
        lastScores_.emplace_back(opt.name, weights.back());
    }
    const int i = ctx.rng().weighted(weights);
    if (i < 0) return std::nullopt;
    return Choice{options_[i].name, options_[i].make};
}

// ----------------------------------------------------------------------------- State machine
StateMachineBrain::StateMachineBrain() { rethinkInterval_ = 0.1; }

StateMachineBrain &StateMachineBrain::state(const std::string &name, ActionFactory make) {
    states_[name] = std::move(make);
    if (current_.empty()) current_ = initial_ = name;
    return *this;
}

StateMachineBrain &StateMachineBrain::transition(const std::string &from, const std::string &to, Condition when) {
    transitions_.push_back({from, to, std::move(when)});
    return *this;
}

std::optional<Choice> StateMachineBrain::choose(Context &ctx) {
    for (const auto &t : transitions_) {
        if ((t.from == current_ || (t.from == "*" && t.to != current_)) && t.when(ctx)) {
            current_ = t.to;
            break;
        }
    }
    lastScores_.clear();
    for (const auto &[name, _] : states_) lastScores_.emplace_back(name, name == current_ ? 1.0 : 0.0);

    const auto it = states_.find(current_);
    if (it == states_.end() || !it->second) return std::nullopt;
    return Choice{current_, it->second};
}

void StateMachineBrain::onActionFinished(Context &, const std::string &choice, const ActionStatus status) {
    if (choice != current_) return;
    const auto &table = status == ActionStatus::Success ? success_ : failure_;
    if (status == ActionStatus::Interrupted) return;
    if (const auto it = table.find(current_); it != table.end()) current_ = it->second;
}

} // namespace tiny
