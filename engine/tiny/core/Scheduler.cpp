#include "Scheduler.h"

#include <algorithm>

namespace tiny {

Scheduler::TaskId Scheduler::at(const double time, Task task) {
    const TaskId id = nextId_++;
    entries_.push_back({id, time, 0.0, std::move(task)});
    return id;
}

Scheduler::TaskId Scheduler::every(const double interval, Task task, const double firstAt) {
    const TaskId id = nextId_++;
    const double safeInterval = interval > 1e-9 ? interval : 1e-9;
    entries_.push_back({id, firstAt >= 0.0 ? firstAt : now_ + safeInterval, safeInterval, std::move(task)});
    return id;
}

void Scheduler::cancel(const TaskId id) {
    std::erase_if(entries_, [id](const Entry &e) { return e.id == id; });
}

void Scheduler::run(World &world, const double now) {
    now_ = now;
    // Safety net against a repeating task with a tiny interval.
    for (int guard = 0; guard < 100000; ++guard) {
        auto due = entries_.end();
        for (auto it = entries_.begin(); it != entries_.end(); ++it) {
            if (it->time > now) continue;
            if (due == entries_.end() || it->time < due->time || (it->time == due->time && it->id < due->id))
                due = it;
        }
        if (due == entries_.end()) return;

        // Copy: the task may add/cancel entries while it runs.
        Entry fired = *due;
        if (fired.interval > 0.0) due->time += fired.interval;
        else entries_.erase(due);
        fired.task(world);
    }
}

} // namespace tiny
