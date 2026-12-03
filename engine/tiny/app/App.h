#pragma once
#include <memory>
#include <string>
#include <vector>

#include "raylib.h"
#include "../core/Clock.h"
#include "../core/Simulation.h"
#include "../render/Assets.h"
#include "../render/GraphPanel.h"
#include "../render/Visuals.h"

namespace tiny {

struct AppOptions {
    int width = 1280;
    int height = 720;
    int fps = 60;
    std::string title = "TinyAgents";
    std::string assetsRoot = "assets";
    std::string fontPath;            // optional TTF (accented glyphs)
    std::string outputDir = "output"; // CSV exports
};

// Interactive window around a Simulation:
// time control, camera, agent selection/inspection, objectives, graphs, export.
class App {
public:
    App(Simulation &sim, AppOptions options);
    ~App();
    App(const App &) = delete;
    App &operator=(const App &) = delete;

    void run();

    Clock &clock() { return clock_; }
    GraphPanel &graphs() { return graphs_; }

private:
    void afterReset();
    void fitCamera();
    void handleInput();
    void advanceSimulation();
    void processUiRequests();
    void exportCsv();
    void toast(const std::string &text, Color color);

    void drawTopBar();
    void drawObjectives();
    void drawInspector();
    void drawEventLog();
    void drawHelp();
    void drawToasts();
    [[nodiscard]] Rectangle graphArea() const;

    Simulation &sim_;
    AppOptions opt_;
    Clock clock_;
    std::unique_ptr<Assets> assets_;
    std::unique_ptr<Visuals> visuals_;
    GraphPanel graphs_;
    Camera2D camera_{};

    AgentId selected_ = kNoAgent;
    bool showHud_ = true;
    bool showHelp_ = false;
    bool showLog_ = false;
    bool quit_ = false;

    struct Toast {
        std::string text;
        double until;
        Color color;
    };
    std::vector<Toast> toasts_;

    double effectiveSpeed_ = 0.0;
    double speedWindowStart_ = 0.0;
    double speedWindowSimStart_ = 0.0;
    double lastFrameSimTime_ = 0.0;
};

} // namespace tiny
