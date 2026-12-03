#include "App.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <iterator>

#include "raymath.h"
#include "../render/Theme.h"
#include "../render/Ui.h"

namespace tiny {

using namespace theme;

namespace {
constexpr float kBarH = 40.0f;

std::string speedLabel(const double s) {
    char buf[32];
    if (s < 1.0) std::snprintf(buf, sizeof buf, "x%.2g", s);
    else std::snprintf(buf, sizeof buf, "x%.0f", s);
    return buf;
}
} // namespace

App::App(Simulation &sim, AppOptions options)
    : sim_(sim), opt_(std::move(options)), clock_(sim.dt()) {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(opt_.width, opt_.height, opt_.title.c_str());
    SetTargetFPS(opt_.fps);
    SetExitKey(KEY_NULL); // Escape is used to deselect / close panels

    ui::loadFont(opt_.fontPath);
    assets_ = std::make_unique<Assets>(opt_.assetsRoot);
    visuals_ = std::make_unique<Visuals>(*assets_);
    sim_.scenario().setupVisuals(*visuals_);

    clock_.setSpeed(sim_.config().getDouble("sim.speed", 1.0));
    clock_.setPaused(sim_.config().getBool("sim.start_paused", false));
    graphs_.open = sim_.config().getBool("graphs.open_at_start", false);
    if (sim_.config().getString("graphs.layout", "grid") == "overlay") graphs_.layout = GraphPanel::Layout::Overlay;

    fitCamera();
    afterReset();
}

App::~App() {
    visuals_.reset();
    assets_.reset();
    ui::unloadFont();
    CloseWindow();
}

void App::afterReset() {
    selected_ = kNoAgent;
    visuals_->resetAnimations();
    speedWindowStart_ = GetTime();
    speedWindowSimStart_ = sim_.world().time();
    lastFrameSimTime_ = sim_.world().time();
    auto &bus = sim_.world().events();
    bus.on("objective.completed", [this](const Event &e, World &) {
        toast("Objective completed: " + e.data.text("label"), kGood);
    });
    bus.on("objective.failed", [this](const Event &e, World &) {
        toast("Objective failed: " + e.data.text("label"), kCritical);
    });
}

void App::fitCamera() {
    const Bounds &b = sim_.world().bounds();
    const auto sw = static_cast<float>(GetScreenWidth());
    const auto sh = static_cast<float>(GetScreenHeight()) - kBarH;
    const Vec2 size = b.size();
    camera_.zoom = std::min(sw / std::max(1.0f, size.x), sh / std::max(1.0f, size.y));
    camera_.offset = {sw / 2.0f, kBarH + sh / 2.0f};
    const Vec2 c = b.center();
    camera_.target = {c.x, c.y};
    camera_.rotation = 0.0f;
}

void App::toast(const std::string &text, const Color color) {
    toasts_.push_back({text, GetTime() + 4.0, color});
    if (toasts_.size() > 5) toasts_.erase(toasts_.begin());
}

Rectangle App::graphArea() const {
    return {16, kBarH + 12, static_cast<float>(GetScreenWidth()) - 32, static_cast<float>(GetScreenHeight()) - kBarH - 28};
}

// ----------------------------------------------------------------------------- main loop
void App::run() {
    while (!quit_ && !WindowShouldClose()) {
        if (IsWindowResized()) fitCamera();
        handleInput();
        advanceSimulation();
        processUiRequests();

        const double simNow = sim_.world().time();
        const double simAdvance = simNow - lastFrameSimTime_;
        lastFrameSimTime_ = simNow;
        // Animations follow simulated time, capped so they stay readable when sped up.
        const float animDt = static_cast<float>(std::min(simAdvance, static_cast<double>(GetFrameTime()) * 3.0));

        BeginDrawing();
        ClearBackground(visuals_->clearColor());
        BeginMode2D(camera_);
        visuals_->draw(sim_.world(), std::max(0.0f, animDt), selected_);
        EndMode2D();

        if (showHud_) {
            drawObjectives();
            drawInspector();
            if (showLog_) drawEventLog();
        }
        if (graphs_.open) graphs_.draw(sim_.metrics(), graphArea(), sim_.world().time());
        drawTopBar();
        if (sim_.finished()) {
            const std::string msg = "Simulation finished: " + sim_.finishReason() + "   ·   [R] restart";
            const Vector2 m = ui::measure(msg, 20);
            const Rectangle r{(GetScreenWidth() - m.x) / 2 - 16, kBarH + 14, m.x + 32, 36};
            ui::panel(r, kSurface, kGood);
            ui::text(msg, r.x + 16, r.y + 8, 20, kText);
        }
        drawToasts();
        if (showHelp_) drawHelp();
        EndDrawing();
    }
}

void App::advanceSimulation() {
    const double start = GetTime();
    if (clock_.turbo() && !clock_.paused()) {
        // Turbo: compute for ~14 ms per frame so the display stays smooth.
        while (!sim_.finished() && GetTime() - start < 0.014)
            for (int i = 0; i < 32 && !sim_.finished(); ++i) sim_.step();
    } else {
        const int n = clock_.advance(GetFrameTime());
        for (int i = 0; i < n && !sim_.finished(); ++i) {
            sim_.step();
            if ((i & 127) == 127 && GetTime() - start > 0.030) break; // keep the window responsive
        }
    }

    const double now = GetTime();
    if (now - speedWindowStart_ >= 0.5) {
        effectiveSpeed_ = (sim_.world().time() - speedWindowSimStart_) / (now - speedWindowStart_);
        speedWindowStart_ = now;
        speedWindowSimStart_ = sim_.world().time();
    }
}

void App::processUiRequests() {
    for (const auto &req : sim_.takeUiRequests()) {
        switch (req.kind) {
            case UiRequest::Kind::ShowGraphs:
                graphs_.open = true;
                if (req.pause) clock_.setPaused(true);
                toast("Graphs at t = " + ui::duration(sim_.world().time()) + (req.pause ? "  (paused)" : ""), kText);
                break;
            case UiRequest::Kind::Pause:
                clock_.setPaused(true);
                if (!req.text.empty()) toast(req.text, kWarning);
                break;
            case UiRequest::Kind::Message:
                toast(req.text, kText);
                break;
        }
    }
}

void App::exportCsv() {
    char stamp[32];
    const std::time_t t = std::time(nullptr);
    std::strftime(stamp, sizeof stamp, "%Y%m%d_%H%M%S", std::localtime(&t));
    std::string name = sim_.scenario().name();
    std::ranges::replace(name, ' ', '_');
    const std::string base = opt_.outputDir + "/" + name + "_seed" + std::to_string(sim_.seed()) + "_" + stamp;
    const bool ok = sim_.metrics().exportCsv(base + "_metrics.csv");
    if (!sim_.metrics().snapshots().empty()) sim_.metrics().exportSnapshotsCsv(base + "_snapshots.csv");
    toast(ok ? "Exported: " + base + "_metrics.csv" : "Export failed in " + opt_.outputDir, ok ? kGood : kCritical);
}

// ----------------------------------------------------------------------------- input
void App::handleInput() {
    const bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    const bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);

    if (ctrl && IsKeyPressed(KEY_Q)) {
        quit_ = true; // clean shutdown at the end of the loop
        return;
    }
    if (IsKeyPressed(KEY_SPACE)) clock_.togglePause();
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_N)) {
        if (!clock_.paused()) clock_.setPaused(true);
        clock_.requestStep(shift ? static_cast<int>(std::round(1.0 / sim_.dt())) : 1);
    }
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD)) clock_.faster();
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT)) clock_.slower();
    if (IsKeyPressed(KEY_T)) clock_.setTurbo(!clock_.turbo());
    if (IsKeyPressed(KEY_G)) graphs_.toggle();
    if (graphs_.open && IsKeyPressed(KEY_L)) graphs_.toggleLayout();
    if (graphs_.open && IsKeyPressed(KEY_A)) graphs_.resetView();
    if (IsKeyPressed(KEY_E)) exportCsv();
    if (IsKeyPressed(KEY_H)) showHud_ = !showHud_;
    if (IsKeyPressed(KEY_V)) showLog_ = !showLog_;
    if (IsKeyPressed(KEY_C)) fitCamera();
    if (IsKeyPressed(KEY_F1) || IsKeyPressed(KEY_SLASH)) showHelp_ = !showHelp_;
    if (IsKeyPressed(KEY_ESCAPE)) {
        if (showHelp_) showHelp_ = false;
        else if (graphs_.open) graphs_.open = false;
        else selected_ = kNoAgent;
    }
    if (IsKeyPressed(KEY_R)) {
        if (shift) sim_.reset(static_cast<uint64_t>(std::time(nullptr)));
        else sim_.reset();
        afterReset();
        toast("Simulation restarted (seed " + std::to_string(sim_.seed()) + ")", kText);
    }

    // --- Mouse: only acts on the world when the graph panel does not capture it
    const Vector2 mouse = GetMousePosition();
    const bool overGraphs = graphs_.open && CheckCollisionPointRec(mouse, graphArea());
    if (overGraphs || mouse.y < kBarH) return;

    if (const float wheel = GetMouseWheelMove(); wheel != 0.0f) {
        const Vector2 before = GetScreenToWorld2D(mouse, camera_);
        camera_.zoom = std::clamp(camera_.zoom * (wheel > 0 ? 1.15f : 1.0f / 1.15f), 0.05f, 20.0f);
        const Vector2 after = GetScreenToWorld2D(mouse, camera_);
        camera_.target = Vector2Add(camera_.target, Vector2Subtract(before, after));
    }
    if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) {
        const Vector2 d = GetMouseDelta();
        camera_.target = Vector2Subtract(camera_.target, Vector2Scale(d, 1.0f / camera_.zoom));
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        const Vector2 wp = GetScreenToWorld2D(mouse, camera_);
        const Agent *hit = sim_.world().nearest({wp.x, wp.y}, "", 60.0f, [&](const Agent &a) {
            return Vec2::distance(a.position, {wp.x, wp.y}) <= std::max(a.radius * 2.0f, 24.0f);
        });
        selected_ = hit ? hit->id() : kNoAgent;
    }
}

// ----------------------------------------------------------------------------- HUD drawing
void App::drawTopBar() {
    const auto w = static_cast<float>(GetScreenWidth());
    DrawRectangleRec({0, 0, w, kBarH}, kSurface);
    DrawLineEx({0, kBarH}, {w, kBarH}, 1.0f, kGrid);

    float x = 14;
    const auto item = [&](const std::string &s, const Color c, const float gap = 26) {
        ui::text(s, x, 10, 18, c);
        x += ui::measure(s, 18).x + gap;
    };
    item("TinyAgents", kText, 8);
    item("· " + sim_.scenario().name(), kTextMuted);
    item("t = " + ui::duration(sim_.world().time()), kText, 8);
    item("(tick " + std::to_string(sim_.world().tick()) + ")", kTextMuted);

    if (sim_.finished()) item("FINISHED", kGood);
    else if (clock_.paused()) item("PAUSED", kWarning);
    else if (clock_.turbo()) item("TURBO  " + speedLabel(effectiveSpeed_), kWarning);
    else {
        item("speed " + speedLabel(clock_.speed()), kText, 8);
        if (clock_.speed() > 1.0 && effectiveSpeed_ < clock_.speed() * 0.9)
            item("(actual " + speedLabel(effectiveSpeed_) + ")", kTextMuted);
        else x += 18;
    }
    item("agents: " + std::to_string(sim_.world().count()), kText);
    item("seed: " + std::to_string(sim_.seed()), kTextMuted);
    ui::textRight("[F1] help   " + std::to_string(GetFPS()) + " fps", w - 14, 10, 18, kTextMuted);
}

void App::drawObjectives() {
    const auto &list = sim_.objectives().all();
    if (list.empty() || graphs_.open) return;
    const float w = 340;
    const float x = static_cast<float>(GetScreenWidth()) - w - 12;
    float y = kBarH + 12;
    const float h = 36.0f + 46.0f * static_cast<float>(list.size());
    ui::panel({x, y, w, h}, kSurface, kGrid);
    ui::text("Objectives", x + 12, y + 8, 18, kText);
    y += 34;
    for (const auto &o : list) {
        // Status = colored dot + text label (never color alone).
        Color c = kTextMuted;
        std::string status;
        if (o->status() == ObjectiveStatus::Completed) { c = kGood; status = "done at " + ui::duration(o->finishedAt()); }
        if (o->status() == ObjectiveStatus::Failed) { c = kCritical; status = "failed at " + ui::duration(o->finishedAt()); }
        DrawCircleV({x + 18, y + 9}, 5.0f, c);
        ui::text(o->label() + (o->isOptional() ? " (optional)" : ""), x + 30, y, 16, kText);

        std::string detail;
        if (!status.empty()) detail = status;
        else if (o->holdDuration() > 0.0 && o->held() > 0.0)
            detail = "held " + ui::duration(o->held()) + " / " + ui::duration(o->holdDuration());
        else if (o->hasMeasure()) detail = ui::number(o->value()) + " / " + ui::number(o->target());
        const Rectangle bar{x + 30, y + 24, w - 150, 6};
        DrawRectangleRounded(bar, 1.0f, 4, kGrid);
        DrawRectangleRounded({bar.x, bar.y, bar.width * static_cast<float>(o->progress()), bar.height}, 1.0f, 4,
                             o->status() == ObjectiveStatus::Failed ? kCritical : kGood);
        ui::textRight(detail, x + w - 12, y + 18, 14, kTextMuted);
        y += 46;
    }
}

void App::drawInspector() {
    if (selected_ == kNoAgent || graphs_.open) return;
    const Agent *a = sim_.world().find(selected_);
    if (!a || !a->alive()) {
        selected_ = kNoAgent;
        return;
    }

    std::vector<std::pair<std::string, std::string>> rows;
    rows.emplace_back("state", a->state);
    if (a->currentAction())
        rows.emplace_back("action", a->currentChoice() + " → " + a->currentAction()->name() + " (" +
                                        ui::duration(a->currentAction()->elapsed()) + ")");
    else rows.emplace_back("action", "-");
    char pos[48];
    std::snprintf(pos, sizeof pos, "%.0f, %.0f", a->position.x, a->position.y);
    rows.emplace_back("position", pos);
    rows.emplace_back("reward", ui::number(a->totalReward()));
    rows.emplace_back("age", ui::duration(a->age));
    if (a->brain()) rows.emplace_back("brain", a->brain()->describe());
    for (const auto &[k, v] : a->props.all()) rows.emplace_back(k, Properties::toString(v));
    for (const auto &[item, n] : a->inventory.items()) rows.emplace_back("item: " + item, std::to_string(n));
    if (!a->tags.empty()) {
        std::string tags;
        for (const auto &t : a->tags) tags += (tags.empty() ? "" : ", ") + t;
        rows.emplace_back("tags", tags);
    }

    std::vector<std::pair<std::string, double>> scores;
    if (a->brain()) scores = a->brain()->lastScores();

    const float w = 320;
    const float h = 44.0f + 20.0f * static_cast<float>(rows.size()) + (scores.empty() ? 0.0f : 30.0f + 20.0f * static_cast<float>(scores.size()));
    const float x = 12, y0 = kBarH + 12;
    ui::panel({x, y0, w, h}, kSurface, kGrid);
    ui::text(a->type() + "  #" + std::to_string(a->id()), x + 12, y0 + 9, 18, kText);
    float y = y0 + 38;
    for (const auto &[k, v] : rows) {
        ui::text(k, x + 12, y, 15, kTextMuted);
        ui::textRight(v, x + w - 12, y, 15, kText);
        y += 20;
    }
    if (!scores.empty()) {
        y += 8;
        ui::text("Reasoning (scores of the last choice)", x + 12, y, 14, kTextMuted);
        y += 22;
        double maxScore = 0.0;
        for (const auto &[_, s] : scores) maxScore = std::max(maxScore, s);
        for (const auto &[name, s] : scores) {
            const bool current = name == a->currentChoice();
            if (current) DrawCircleV({x + 17, y + 9}, 4.0f, series(0));
            ui::text(name, x + 28, y, 15, current ? kText : kTextMuted);
            const float bw = 90;
            const Rectangle bar{x + w - 12 - bw - 50, y + 6, bw, 6};
            DrawRectangleRounded(bar, 1.0f, 4, kGrid);
            if (maxScore > 0)
                DrawRectangleRounded({bar.x, bar.y, bw * static_cast<float>(std::max(0.0, s) / maxScore), 6}, 1.0f, 4,
                                     series(0));
            ui::textRight(ui::number(s), x + w - 12, y, 15, kText);
            y += 20;
        }
    }
}

void App::drawEventLog() {
    const auto &recent = sim_.world().events().recent();
    const size_t n = std::min<size_t>(recent.size(), 10);
    const float w = 420, h = 34.0f + 18.0f * static_cast<float>(n);
    const float x = 12, y = static_cast<float>(GetScreenHeight()) - h - 12;
    ui::panel({x, y, w, h}, kSurface, kGrid);
    ui::text("Recent events  [V]", x + 12, y + 8, 15, kTextMuted);
    float ry = y + 30;
    for (size_t i = recent.size() - n; i < recent.size(); ++i) {
        const Event &e = recent[i];
        std::string line = ui::duration(e.time) + "  " + e.name;
        if (e.source != kNoAgent) line += "  #" + std::to_string(e.source);
        if (e.target != kNoAgent && e.target != e.source) line += " → #" + std::to_string(e.target);
        ui::text(line, x + 12, ry, 14, kText);
        ry += 18;
    }
}

void App::drawHelp() {
    static const std::pair<const char *, const char *> keys[] = {
        {"Space", "pause / resume"},
        {"→ or N", "step one tick (Shift: 1 second)"},
        {"↑ / ↓  (+ / -)", "speed up / slow down"},
        {"T", "turbo (as fast as possible)"},
        {"G", "graphs  (L: layout, A: auto view)"},
        {"E", "export metrics to CSV"},
        {"R", "restart (Shift+R: new seed)"},
        {"Left click", "inspect an agent"},
        {"Right click / wheel", "pan / zoom the camera   (C: recenter)"},
        {"V", "event log"},
        {"H", "hide the UI"},
        {"Escape", "close / deselect      Ctrl+Q: quit"},
    };
    const float w = 620, h = 60.0f + 26.0f * static_cast<float>(std::size(keys));
    const Rectangle r{(GetScreenWidth() - w) / 2, (GetScreenHeight() - h) / 2, w, h};
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.4f));
    ui::panel(r, kSurface, kAxis);
    ui::text("Controls", r.x + 20, r.y + 14, 22, kText);
    float y = r.y + 52;
    for (const auto &[k, d] : keys) {
        ui::text(k, r.x + 20, y, 17, kWarning);
        ui::text(d, r.x + 220, y, 17, kText);
        y += 26;
    }
}

void App::drawToasts() {
    const double now = GetTime();
    std::erase_if(toasts_, [now](const Toast &t) { return t.until < now; });
    float y = static_cast<float>(GetScreenHeight()) - 20;
    for (auto it = toasts_.rbegin(); it != toasts_.rend(); ++it) {
        const Vector2 m = ui::measure(it->text, 17);
        y -= m.y + 20;
        const Rectangle r{(GetScreenWidth() - m.x) / 2 - 14, y, m.x + 28, m.y + 14};
        ui::panel(r, kSurface, it->color);
        ui::text(it->text, r.x + 14, r.y + 7, 17, kText);
        y -= 6;
    }
}

} // namespace tiny
