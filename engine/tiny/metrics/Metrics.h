#pragma once
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace tiny {

class World;
class EventBus;
class Scheduler;

struct Sample {
    double t;
    double v;
};

struct Series {
    std::string name;
    std::string unit;
    std::vector<Sample> samples;
    int colorSlot = -1; // fixed creation order -> stable color in the graphs
    bool visible = true;

    [[nodiscard]] double last() const { return samples.empty() ? 0.0 : samples.back().v; }
};

// Snapshot of every metric at a given moment (e.g. "end of season 1").
struct Snapshot {
    double t;
    std::string label;
    std::vector<std::pair<std::string, double>> values;
};

// Collects simulation data.
//   metrics.track("Sheep", [](World& w){ return w.count("sheep"); });     // sampled periodically
//   metrics.countEvents(world.events(), "sheep_killed", "Sheep killed");  // cumulative counter
//   metrics.snapshotAt(world.scheduler(), 300, "5 minutes");              // snapshot at t = 300 s
class Metrics {
public:
    using Probe = std::function<double(World &)>;

    Series &track(const std::string &name, Probe probe, const std::string &unit = "");
    // Cumulative counter (created at 0); also plotted as a series.
    void increment(const std::string &name, double by = 1.0);
    [[nodiscard]] double counter(const std::string &name) const;
    // Increments a counter every time the event is emitted.
    void countEvents(EventBus &bus, const std::string &eventName, const std::string &seriesName = "");
    // Manually add a point (non-periodic series).
    void record(const std::string &name, double t, double v);

    // Sampling interval (in simulated seconds).
    void setSampleInterval(double seconds) { interval_ = seconds > 0 ? seconds : 1.0; }
    [[nodiscard]] double sampleInterval() const { return interval_; }

    void sample(World &world);      // samples every probe now
    void maybeSample(World &world); // only if the interval has elapsed

    void snapshot(World &world, const std::string &label);
    void snapshotAt(Scheduler &scheduler, double time, const std::string &label);
    void snapshotEvery(Scheduler &scheduler, double interval, const std::string &labelPrefix = "t=");

    [[nodiscard]] const std::deque<Series> &series() const { return series_; }
    std::deque<Series> &series() { return series_; }
    [[nodiscard]] const std::vector<Snapshot> &snapshots() const { return snapshots_; }
    [[nodiscard]] Series *find(const std::string &name);

    // CSV export (wide format: one column per series). Returns false on error.
    bool exportCsv(const std::string &path) const;
    bool exportSnapshotsCsv(const std::string &path) const;

    void clear();

    // Beyond this, every other point is dropped (very long simulations).
    size_t maxSamplesPerSeries = 100000;

private:
    Series &ensure(const std::string &name, const std::string &unit = "");
    static void push(Series &s, double t, double v, size_t maxSamples);

    std::deque<Series> series_;
    std::vector<std::pair<size_t, Probe>> probes_;
    std::map<std::string, double> counters_;
    std::vector<Snapshot> snapshots_;
    double interval_ = 1.0;
    double nextSample_ = 0.0;
};

} // namespace tiny
