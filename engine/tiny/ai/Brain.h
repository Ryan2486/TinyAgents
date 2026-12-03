#pragma once
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Action.h"

namespace tiny {

using ActionFactory = std::function<std::unique_ptr<Action>(Context &)>;
using Condition = std::function<bool(Context &)>;
using Scorer = std::function<double(Context &)>;

// A decision: a name (stable, used to detect a change of mind) + how to create the action.
struct Choice {
    std::string name;
    ActionFactory make;
};

// An agent's "way of reasoning". Swappable: an agent can change brains,
// and a scenario can provide its own Brain (GOAP, reinforcement learning, scripts...).
class Brain {
public:
    virtual ~Brain() = default;

    // Optional: update perceptions / memory before deciding.
    virtual void perceive(Context &) {}
    // Choose what to do. nullopt = do nothing for now.
    virtual std::optional<Choice> choose(Context &ctx) = 0;
    // Notified when the current action ends (useful for state machines, learning...).
    virtual void onActionFinished(Context &, const std::string & /*choice*/, ActionStatus) {}
    [[nodiscard]] virtual std::string describe() const { return "Brain"; }

    // > 0: the agent calls choose() again every N seconds even during an action,
    // and interrupts it if the decision changes. 0 = only decide again when the action ends.
    [[nodiscard]] double rethinkInterval() const { return rethinkInterval_; }
    void setRethinkInterval(const double seconds) { rethinkInterval_ = seconds; }

    // Scores / states of the last choice, for the inspector and debugging.
    [[nodiscard]] const std::vector<std::pair<std::string, double>> &lastScores() const { return lastScores_; }

protected:
    double rethinkInterval_ = 0.0;
    std::vector<std::pair<std::string, double>> lastScores_;
};

} // namespace tiny
