#pragma once
#include <cstdint>
#include <functional>
#include <vector>

namespace tiny {

class World;

// Scheduler based on SIMULATED time (not real time):
// "at t = 300 s", "in 5 s", "every 2 s". Stays correct at any speed.
class Scheduler {
public:
    using Task = std::function<void(World &)>;
    using TaskId = uint64_t;

    TaskId at(double time, Task task);
    TaskId after(double delay, Task task) { return at(now_ + delay, std::move(task)); }
    // firstAt < 0: first run at now + interval.
    TaskId every(double interval, Task task, double firstAt = -1.0);
    void cancel(TaskId id);
    void clear() { entries_.clear(); }

    // Runs every due task (called by the simulation each tick).
    void run(World &world, double now);

    [[nodiscard]] size_t size() const { return entries_.size(); }

private:
    struct Entry {
        TaskId id;
        double time;
        double interval; // 0 = run once
        Task task;
    };
    std::vector<Entry> entries_;
    TaskId nextId_ = 1;
    double now_ = 0.0;
};

} // namespace tiny
