// TinyAgents: entry point.
//
//   simulation                                  -> default scenario, windowed
//   simulation --scenario=foraging              -> another scenario
//   simulation --headless --until=3600          -> no window, 1 simulated hour, CSV export
//   simulation --seed=7 --pawn.speed=150        -> override any .cfg setting
//   simulation --config=my_file.cfg             -> another settings file
//   simulation --list                           -> list scenarios
#include <cstdio>
#include <string>

#include <tiny/app/App.h>
#include <tiny/core/Config.h>
#include <tiny/core/Headless.h>
#include <tiny/core/Simulation.h>

#include "scenarios/Scenarios.h"

#ifdef _WIN32
extern "C" __declspec(dllimport) int __stdcall SetConsoleOutputCP(unsigned int codePage);
#endif

#ifndef TINY_SOURCE_DIR
#define TINY_SOURCE_DIR "."
#endif

int main(int argc, char **argv) {
#ifdef _WIN32
    SetConsoleOutputCP(65001); // proper UTF-8 output in the Windows console
#endif
    auto &registry = tiny::ScenarioRegistry::instance();
    registerScenarios(registry);

    tiny::Config cli;
    cli.parseArgs(argc, argv);

    if (cli.getBool("sim.list") || cli.getBool("sim.help")) {
        std::printf("Available scenarios:\n");
        for (const auto &id : registry.ids()) std::printf("  %s\n", id.c_str());
        std::printf("\nOptions: --scenario=<id> --config=<file.cfg> --headless --until=<s> --seed=<n> --<section>.<key>=<value>\n");
        return 0;
    }

    const std::string sourceDir = TINY_SOURCE_DIR;
    const std::string scenarioId = cli.getString("sim.scenario", "sheep_farm");
    const std::string configPath = cli.getString("sim.config", sourceDir + "/config/" + scenarioId + ".cfg");

    // File first, then the command line on top.
    tiny::Config config;
    if (!config.loadFile(configPath)) std::printf("(no file %s: using defaults)\n", configPath.c_str());
    for (const auto &e : config.errors()) std::printf("config: %s\n", e.c_str());
    config.merge(cli);

    auto scenario = registry.create(scenarioId);
    if (!scenario) {
        std::printf("Unknown scenario: %s\nAvailable:", scenarioId.c_str());
        for (const auto &id : registry.ids()) std::printf(" %s", id.c_str());
        std::printf("\n");
        return 2;
    }

    tiny::Simulation sim(std::move(scenario), config);
    const std::string outputDir = config.getString("output.dir", "output");

    if (config.getBool("sim.headless")) return tiny::runHeadless(sim, config.getDouble("sim.until", 600.0), outputDir);

    tiny::AppOptions options;
    options.width = config.getInt("window.width", 1280);
    options.height = config.getInt("window.height", 720);
    options.fps = config.getInt("window.fps", 60);
    options.title = "TinyAgents - " + sim.scenario().name();
    options.assetsRoot = config.getString("assets.root", sourceDir + "/assets");
    options.fontPath = config.getString("ui.font", "C:/Windows/Fonts/segoeui.ttf");
    options.outputDir = outputDir;

    tiny::App app(sim, options);
    app.run();
    return 0;
}
