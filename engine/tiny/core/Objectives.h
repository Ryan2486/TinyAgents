#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace tiny {

class World;

enum class ObjectiveStatus { Active, Completed, Failed };

// A measurable objective. Configured by chaining:
//   sim.objectives().add("stock", "Store 20 meat")
//       .measure([](World& w){ return w.globals().number("stock.meat"); })
//       .atLeast(20).deadline(600)
//       .onComplete([&](World& w){ /* unlock the next part of the scenario */ });
// Objectives can be added at any time (the scenario evolves during the run).
class Objective {
public:
    using Measure = std::function<double(World &)>;
    using Predicate = std::function<bool(World &)>;
    using Callback = std::function<void(World &)>;

    Objective(std::string id, std::string label) : id_(std::move(id)), label_(std::move(label)) {}

    Objective &measure(Measure m) { measure_ = std::move(m); return *this; }
    Objective &atLeast(double target) { target_ = target; atMost_ = false; return *this; }
    Objective &atMost(double target) { target_ = target; atMost_ = true; return *this; }
    // Free-form success condition (replaces atLeast/atMost).
    Objective &completeWhen(Predicate p) { complete_ = std::move(p); return *this; }
    Objective &failWhen(Predicate p) { fail_ = std::move(p); return *this; }
    // The condition must stay true for `seconds` in a row.
    Objective &holdFor(double seconds) { holdFor_ = seconds; return *this; }
    // Fails if not reached before this (simulated) time.
    Objective &deadline(double time) { deadline_ = time; return *this; }
    // An optional objective does not block "all objectives completed".
    Objective &optional(bool v = true) { optional_ = v; return *this; }
    Objective &onComplete(Callback c) { onComplete_ = std::move(c); return *this; }
    Objective &onFail(Callback c) { onFail_ = std::move(c); return *this; }

    void evaluate(World &world, double dt);

    [[nodiscard]] const std::string &id() const { return id_; }
    [[nodiscard]] const std::string &label() const { return label_; }
    [[nodiscard]] ObjectiveStatus status() const { return status_; }
    [[nodiscard]] double value() const { return value_; }
    [[nodiscard]] double target() const { return target_; }
    [[nodiscard]] bool isOptional() const { return optional_; }
    [[nodiscard]] bool hasMeasure() const { return static_cast<bool>(measure_); }
    [[nodiscard]] double held() const { return held_; }
    [[nodiscard]] double holdDuration() const { return holdFor_; }
    [[nodiscard]] double finishedAt() const { return finishedAt_; }
    // Progress 0..1 (for display bars).
    [[nodiscard]] double progress() const;

private:
    void finish(World &world, ObjectiveStatus status);

    std::string id_, label_;
    Measure measure_;
    Predicate complete_, fail_;
    Callback onComplete_, onFail_;
    double target_ = 1.0;
    bool atMost_ = false;
    double holdFor_ = 0.0;
    double deadline_ = 0.0;
    bool optional_ = false;

    ObjectiveStatus status_ = ObjectiveStatus::Active;
    double value_ = 0.0;
    double held_ = 0.0;
    double finishedAt_ = -1.0;
};

class Objectives {
public:
    Objective &add(const std::string &id, const std::string &label);
    [[nodiscard]] Objective *get(const std::string &id) const;
    void remove(const std::string &id);
    void clear() { list_.clear(); graveyard_.clear(); }

    void evaluate(World &world, double dt);

    [[nodiscard]] const std::vector<std::unique_ptr<Objective>> &all() const { return list_; }
    [[nodiscard]] bool allRequiredCompleted() const;
    [[nodiscard]] bool anyRequiredFailed() const;

private:
    std::vector<std::unique_ptr<Objective>> list_;
    // Objectives removed during an evaluation: destroyed later (they may be executing).
    std::vector<std::unique_ptr<Objective>> graveyard_;
};

} // namespace tiny
