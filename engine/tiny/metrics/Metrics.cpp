#include "Metrics.h"

#include <filesystem>
#include <fstream>
#include <set>

#include "../core/World.h"

namespace tiny {

Series &Metrics::ensure(const std::string &name, const std::string &unit) {
    if (Series *s = find(name)) return *s;
    Series s;
    s.name = name;
    s.unit = unit;
    s.colorSlot = static_cast<int>(series_.size());
    series_.push_back(std::move(s));
    return series_.back();
}

Series *Metrics::find(const std::string &name) {
    for (auto &s : series_)
        if (s.name == name) return &s;
    return nullptr;
}

Series &Metrics::track(const std::string &name, Probe probe, const std::string &unit) {
    Series &s = ensure(name, unit);
    // One probe per series: declaring a metric again replaces its probe.
    const auto index = static_cast<size_t>(s.colorSlot);
    std::erase_if(probes_, [index](const auto &p) { return p.first == index; });
    probes_.emplace_back(index, std::move(probe));
    return s;
}

void Metrics::increment(const std::string &name, const double by) {
    if (!counters_.contains(name)) {
        counters_[name] = 0.0;
        track(name, [this, name](World &) { return counters_[name]; });
    }
    counters_[name] += by;
}

double Metrics::counter(const std::string &name) const {
    const auto it = counters_.find(name);
    return it == counters_.end() ? 0.0 : it->second;
}

void Metrics::countEvents(EventBus &bus, const std::string &eventName, const std::string &seriesName) {
    const std::string name = seriesName.empty() ? eventName : seriesName;
    increment(name, 0.0); // create the series right away
    bus.on(eventName, [this, name](const Event &, World &) { increment(name, 1.0); });
}

void Metrics::push(Series &s, const double t, const double v, const size_t maxSamples) {
    if (!s.samples.empty() && s.samples.back().t == t) {
        s.samples.back().v = v; // same instant: replace
        return;
    }
    s.samples.push_back({t, v});
    if (maxSamples > 0 && s.samples.size() > maxSamples) {
        std::vector<Sample> half;
        half.reserve(s.samples.size() / 2 + 1);
        for (size_t i = 0; i < s.samples.size(); i += 2) half.push_back(s.samples[i]);
        if (half.back().t != s.samples.back().t) half.push_back(s.samples.back());
        s.samples = std::move(half);
    }
}

void Metrics::record(const std::string &name, const double t, const double v) {
    push(ensure(name), t, v, maxSamplesPerSeries);
}

void Metrics::sample(World &world) {
    const double t = world.time();
    for (auto &[index, probe] : probes_) push(series_[index], t, probe(world), maxSamplesPerSeries);
    nextSample_ = t + interval_;
}

void Metrics::maybeSample(World &world) {
    if (world.time() + 1e-9 >= nextSample_) sample(world);
}

void Metrics::snapshot(World &world, const std::string &label) {
    sample(world);
    Snapshot snap{world.time(), label, {}};
    for (const auto &s : series_) snap.values.emplace_back(s.name, s.last());
    snapshots_.push_back(std::move(snap));
}

void Metrics::snapshotAt(Scheduler &scheduler, const double time, const std::string &label) {
    scheduler.at(time, [this, label](World &w) { snapshot(w, label); });
}

void Metrics::snapshotEvery(Scheduler &scheduler, const double interval, const std::string &labelPrefix) {
    scheduler.every(interval, [this, labelPrefix](World &w) {
        snapshot(w, labelPrefix + std::to_string(static_cast<long long>(w.time())) + "s");
    });
}

namespace {
std::string csvEscape(const std::string &s) {
    if (s.find_first_of(",;\"\n") == std::string::npos) return s;
    std::string out = "\"";
    for (const char c : s) out += c == '"' ? std::string("\"\"") : std::string(1, c);
    return out + "\"";
}

bool openOut(const std::string &path, std::ofstream &out) {
    const std::filesystem::path p(path);
    if (p.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(p.parent_path(), ec);
    }
    out.open(p, std::ios::binary);
    return out.good();
}
} // namespace

bool Metrics::exportCsv(const std::string &path) const {
    std::ofstream out;
    if (!openOut(path, out)) return false;

    std::set<double> times;
    for (const auto &s : series_)
        for (const auto &smp : s.samples) times.insert(smp.t);

    out << "time";
    for (const auto &s : series_) out << ',' << csvEscape(s.name);
    out << '\n';

    std::vector<size_t> cursor(series_.size(), 0);
    for (const double t : times) {
        out << t;
        for (size_t i = 0; i < series_.size(); ++i) {
            out << ',';
            const auto &smp = series_[i].samples;
            while (cursor[i] < smp.size() && smp[cursor[i]].t < t) ++cursor[i];
            if (cursor[i] < smp.size() && smp[cursor[i]].t == t) out << smp[cursor[i]].v;
        }
        out << '\n';
    }
    return out.good();
}

bool Metrics::exportSnapshotsCsv(const std::string &path) const {
    std::ofstream out;
    if (!openOut(path, out)) return false;
    out << "time,label,metric,value\n";
    for (const auto &snap : snapshots_)
        for (const auto &[name, v] : snap.values)
            out << snap.t << ',' << csvEscape(snap.label) << ',' << csvEscape(name) << ',' << v << '\n';
    return out.good();
}

void Metrics::clear() {
    series_.clear();
    probes_.clear();
    counters_.clear();
    snapshots_.clear();
    nextSample_ = 0.0;
}

} // namespace tiny
