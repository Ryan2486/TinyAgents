#pragma once
#include <cstdint>
#include <random>
#include <vector>

#include "Vec2.h"

namespace tiny {

// Seeded random generator: same seed = same simulation (replayable).
class Rng {
public:
    explicit Rng(const uint64_t seed = 42) : engine_(seed), seed_(seed) {}

    void reseed(const uint64_t seed) {
        seed_ = seed;
        engine_.seed(seed);
    }
    [[nodiscard]] uint64_t seed() const { return seed_; }

    // Integer in [lo, hi] (inclusive).
    int range(const int lo, const int hi) { return std::uniform_int_distribution<int>(lo, hi)(engine_); }
    double uniform(const double lo = 0.0, const double hi = 1.0) {
        return std::uniform_real_distribution<double>(lo, hi)(engine_);
    }
    bool chance(const double p) { return uniform() < p; }
    Vec2 pointIn(const Vec2 min, const Vec2 max) {
        return {static_cast<float>(uniform(min.x, max.x)), static_cast<float>(uniform(min.y, max.y))};
    }

    // Index drawn from weights (>= 0). Returns -1 if all weights are zero.
    int weighted(const std::vector<double> &weights) {
        double total = 0;
        for (const double w : weights) total += w > 0 ? w : 0;
        if (total <= 0) return -1;
        double r = uniform(0.0, total);
        for (size_t i = 0; i < weights.size(); ++i) {
            if (weights[i] <= 0) continue;
            if (r < weights[i]) return static_cast<int>(i);
            r -= weights[i];
        }
        for (size_t i = weights.size(); i-- > 0;)
            if (weights[i] > 0) return static_cast<int>(i);
        return -1;
    }

    std::mt19937_64 &engine() { return engine_; }

private:
    std::mt19937_64 engine_;
    uint64_t seed_;
};

} // namespace tiny
