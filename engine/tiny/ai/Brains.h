#pragma once
#include <map>
#include <string>
#include <vector>

#include "Brain.h"

namespace tiny {

// --- Utility: each option has a score, the best one (> 0) wins. ----------------------------
// Ideal for arbitrating between needs (hunger, danger, goal...).
class UtilityBrain : public Brain {
public:
    UtilityBrain &add(std::string name, Scorer score, ActionFactory make);
    // Bonus added to the current option's score to avoid constant changes of mind.
    UtilityBrain &setInertia(double bonus) { inertia_ = bonus; return *this; }

    std::optional<Choice> choose(Context &ctx) override;
    [[nodiscard]] std::string describe() const override { return "Utility"; }

private:
    struct Option { std::string name; Scorer score; ActionFactory make; };
    std::vector<Option> options_;
    double inertia_ = 0.05;
};

// --- Rules: the first rule whose condition is true wins (priorities). --------------------
class RuleBrain : public Brain {
public:
    RuleBrain &add(std::string name, Condition when, ActionFactory make);
    RuleBrain &fallback(std::string name, ActionFactory make) {
        return add(std::move(name), [](Context &) { return true; }, std::move(make));
    }

    std::optional<Choice> choose(Context &ctx) override;
    [[nodiscard]] std::string describe() const override { return "Rules"; }

private:
    struct Rule { std::string name; Condition when; ActionFactory make; };
    std::vector<Rule> rules_;
};

// --- Weighted random: draw according to weights (fixed or computed). ----------------------
class RandomBrain : public Brain {
public:
    RandomBrain &add(std::string name, double weight, ActionFactory make);
    RandomBrain &add(std::string name, Scorer weight, ActionFactory make);

    std::optional<Choice> choose(Context &ctx) override;
    [[nodiscard]] std::string describe() const override { return "Weighted random"; }

private:
    struct Option { std::string name; Scorer weight; ActionFactory make; };
    std::vector<Option> options_;
};

// --- State machine: states + conditional transitions. -------------------------------------
// Each state runs its action in a loop; transitions are checked on every rethink.
class StateMachineBrain : public Brain {
public:
    StateMachineBrain();

    StateMachineBrain &state(const std::string &name, ActionFactory make);
    StateMachineBrain &initial(const std::string &name) { current_ = initial_ = name; return *this; }
    // from = "*": from any state.
    StateMachineBrain &transition(const std::string &from, const std::string &to, Condition when);
    // Transition fired when the state's action ends with success / failure.
    StateMachineBrain &onSuccess(const std::string &from, const std::string &to) { success_[from] = to; return *this; }
    StateMachineBrain &onFailure(const std::string &from, const std::string &to) { failure_[from] = to; return *this; }

    [[nodiscard]] const std::string &current() const { return current_; }

    std::optional<Choice> choose(Context &ctx) override;
    void onActionFinished(Context &ctx, const std::string &choice, ActionStatus status) override;
    [[nodiscard]] std::string describe() const override { return "State machine (" + current_ + ")"; }

private:
    struct Transition { std::string from, to; Condition when; };
    std::map<std::string, ActionFactory> states_;
    std::vector<Transition> transitions_;
    std::map<std::string, std::string> success_, failure_;
    std::string current_, initial_;
};

} // namespace tiny
