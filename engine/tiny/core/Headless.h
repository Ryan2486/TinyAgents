#pragma once
#include <string>

namespace tiny {

class Simulation;

// Runs a simulation without a window, as fast as possible, until `until` simulated
// seconds (or the end), prints progress and exports the metrics to CSV.
// Returns 0 if every required objective is completed, 1 otherwise (handy in scripts).
int runHeadless(Simulation &sim, double until, const std::string &outputDir);

} // namespace tiny
