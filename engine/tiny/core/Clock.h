#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace tiny {

// Fixed-step clock: logic always advances in ticks of fixedDt simulated seconds.
// Result: running at x100 gives exactly the same simulation as x1 (same seed).
class Clock {
public:
    static constexpr std::array<double, 15> kSpeeds{0.1, 0.25, 0.5, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 4096};

    explicit Clock(const double fixedDt = 1.0 / 60.0) : dt_(fixedDt) {}

    [[nodiscard]] double fixedDt() const { return dt_; }

    [[nodiscard]] double speed() const { return speed_; }
    void setSpeed(const double s) { speed_ = std::clamp(s, kSpeeds.front(), kSpeeds.back()); }
    void faster() {
        for (const double s : kSpeeds)
            if (s > speed_ + 1e-9) { speed_ = s; return; }
    }
    void slower() {
        for (auto it = kSpeeds.rbegin(); it != kSpeeds.rend(); ++it)
            if (*it < speed_ - 1e-9) { speed_ = *it; return; }
    }

    [[nodiscard]] bool paused() const { return paused_; }
    void setPaused(const bool p) { paused_ = p; accumulator_ = 0.0; }
    void togglePause() { setPaused(!paused_); }
    // Advance one tick even while paused.
    void requestStep(const int n = 1) { pendingSteps_ += n; }

    // Turbo: the simulation runs as fast as possible (handled by the application).
    [[nodiscard]] bool turbo() const { return turbo_; }
    void setTurbo(const bool t) { turbo_ = t; accumulator_ = 0.0; }

    // Number of ticks to run for `realDt` elapsed real seconds.
    int advance(double realDt) {
        if (paused_) {
            const int n = pendingSteps_;
            pendingSteps_ = 0;
            return n;
        }
        realDt = std::min(realDt, 0.25); // avoids the "spiral of death" after a window freeze
        accumulator_ += realDt * speed_;
        int n = static_cast<int>(std::floor(accumulator_ / dt_));
        accumulator_ -= n * dt_;
        if (n > maxStepsPerFrame) {
            n = maxStepsPerFrame;
            accumulator_ = 0.0; // no catching up: the real speed caps out
        }
        return n;
    }

    int maxStepsPerFrame = 20000;

private:
    double dt_;
    double speed_ = 1.0;
    double accumulator_ = 0.0;
    bool paused_ = false;
    bool turbo_ = false;
    int pendingSteps_ = 0;
};

} // namespace tiny
