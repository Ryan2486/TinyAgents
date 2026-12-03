#include "GraphPanel.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "Theme.h"
#include "Ui.h"

namespace tiny {

namespace {

double niceStep(const double raw) {
    if (raw <= 0 || !std::isfinite(raw)) return 1.0;
    const double p = std::pow(10.0, std::floor(std::log10(raw)));
    const double f = raw / p;
    const double n = f < 1.5 ? 1 : f < 3 ? 2 : f < 7 ? 5 : 10;
    return n * p;
}

double niceTimeStep(const double raw) {
    static constexpr double steps[] = {0.1, 0.2, 0.5, 1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 900, 1800, 3600, 7200, 14400, 21600, 43200, 86400};
    for (const double s : steps)
        if (s >= raw) return s;
    return niceStep(raw);
}

// Index of the first useful sample for a view starting at t0 (one point earlier, for continuity).
size_t firstIndex(const std::vector<Sample> &s, const double t0) {
    const auto it = std::ranges::lower_bound(s, t0, {}, &Sample::t);
    size_t i = static_cast<size_t>(it - s.begin());
    return i > 0 ? i - 1 : 0;
}

// Last sample at or before t.
const Sample *sampleAt(const std::vector<Sample> &s, const double t) {
    const auto it = std::ranges::upper_bound(s, t, {}, &Sample::t);
    if (it == s.begin()) return nullptr;
    return &*(it - 1);
}

} // namespace

void GraphPanel::draw(Metrics &metrics, const Rectangle area, const double now) {
    using namespace theme;
    const Vector2 mouse = GetMousePosition();

    ui::panel(area, kSurface, kGrid);
    ui::text("Graphs", area.x + 14, area.y + 10, 22, kText);
    ui::text("[G] close   [L] layout   [A] auto view   wheel: zoom   drag: pan   click legend: show/hide",
             area.x + 110, area.y + 15, 14, kTextMuted);
    ui::textRight(follow_ ? "automatic view" : "manual view  ·  [A] reset", area.x + area.width - 14, area.y + 15, 14,
                  follow_ ? kTextMuted : kWarning);

    // --- Legend (always shown: identity is never carried by color alone)
    const Rectangle legend{area.x + 10, area.y + 46, 220, area.height - 56};
    float ly = legend.y;
    for (auto &s : metrics.series()) {
        if (ly + 22 > legend.y + legend.height) break;
        const Rectangle row{legend.x, ly, legend.width, 22};
        const bool hover = CheckCollisionPointRec(mouse, row);
        if (hover) {
            DrawRectangleRec(row, Fade(WHITE, 0.06f));
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) s.visible = !s.visible;
        }
        const Color c = series(s.colorSlot);
        const Rectangle sw{row.x + 6, row.y + 5, 12, 12};
        if (s.visible) DrawRectangleRounded(sw, 0.3f, 4, c);
        else DrawRectangleRoundedLinesEx(sw, 0.3f, 4, 1.5f, c);
        ui::text(s.name, row.x + 26, row.y + 3, 15, s.visible ? kText : kTextMuted);
        ui::textRight(ui::number(s.last()), row.x + row.width - 6, row.y + 3, 15, kTextMuted);
        ly += 24;
    }

    // --- Time window
    double first = std::numeric_limits<double>::infinity(), last = 0.0;
    for (const auto &s : metrics.series()) {
        if (s.samples.empty()) continue;
        first = std::min(first, s.samples.front().t);
        last = std::max(last, s.samples.back().t);
    }
    if (!std::isfinite(first)) first = 0.0;
    if (follow_) {
        t0_ = first;
        t1_ = std::max({now, last, first + 1.0});
    }
    if (t1_ - t0_ < 1e-3) t1_ = t0_ + 1e-3;
    const View view{t0_, t1_};

    plotsArea_ = {area.x + 240, area.y + 46, area.width - 252, area.height - 58};
    std::vector<const Series *> visible;
    for (const auto &s : metrics.series())
        if (s.visible) visible.push_back(&s);

    mouseT_ = -1.0;
    if (metrics.series().empty()) {
        ui::text("No metrics. In the scenario: sim.metrics().track(\"name\", [](World& w){ ... });",
                 plotsArea_.x + 10, plotsArea_.y + 10, 16, kTextMuted);
    } else if (visible.empty()) {
        ui::text("All series are hidden (click the legend).", plotsArea_.x + 10, plotsArea_.y + 10, 16,
                 kTextMuted);
    } else if (layout == Layout::Grid) {
        // Small multiples: one Y scale per plot, shared time axis.
        const int n = static_cast<int>(visible.size());
        const int cols = n == 1 ? 1 : n <= 4 ? 2 : 3;
        const int rows = (n + cols - 1) / cols;
        const float gap = 10.0f;
        const float cw = (plotsArea_.width - gap * static_cast<float>(cols - 1)) / static_cast<float>(cols);
        const float ch = (plotsArea_.height - gap * static_cast<float>(rows - 1)) / static_cast<float>(rows);
        for (int i = 0; i < n; ++i) {
            const Rectangle cell{plotsArea_.x + static_cast<float>(i % cols) * (cw + gap),
                                 plotsArea_.y + static_cast<float>(i / cols) * (ch + gap), cw, ch};
            std::string title = visible[i]->name;
            if (!visible[i]->unit.empty()) title += " (" + visible[i]->unit + ")";
            drawPlot(cell, {visible[i]}, view, title, metrics.snapshots(), false);
        }
    } else {
        drawPlot(plotsArea_, visible, view, "", metrics.snapshots(), visible.size() <= 4);
    }

    // --- Interactions: zoom (wheel) and pan (drag)
    const bool inPlots = CheckCollisionPointRec(mouse, plotsArea_);
    if (const float wheel = GetMouseWheelMove(); inPlots && wheel != 0.0f && mouseT_ >= 0.0) {
        const double f = wheel > 0 ? 0.8 : 1.25;
        t0_ = mouseT_ - (mouseT_ - t0_) * f;
        t1_ = mouseT_ + (t1_ - mouseT_) * f;
        follow_ = false;
    }
    if (inPlots && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        dragging_ = true;
        dragStartX_ = mouse.x;
        dragT0_ = t0_;
        dragT1_ = t1_;
    }
    if (dragging_) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            if (const float dx = mouse.x - dragStartX_; std::fabs(dx) > 2.0f && innerW_ > 1.0f) {
                const double shift = -static_cast<double>(dx) / innerW_ * (dragT1_ - dragT0_);
                t0_ = dragT0_ + shift;
                t1_ = dragT1_ + shift;
                follow_ = false;
            }
        } else {
            dragging_ = false;
        }
    }

    hoverT_ = mouseT_;
    if (mouseT_ >= 0.0 && !dragging_) drawTooltip(visible, mouseT_, mouse, area);
}

void GraphPanel::drawPlot(const Rectangle r, const std::vector<const Series *> &list, const View &v,
                          const std::string &title, const std::vector<Snapshot> &snapshots, const bool directLabels) {
    using namespace theme;
    DrawRectangleRounded(r, 4.0f / std::fmin(r.width, r.height), 4, kSurfaceRaised);

    const float top = title.empty() ? 12.0f : 30.0f;
    if (!title.empty()) {
        ui::text(title, r.x + 10, r.y + 7, 16, kText);
        if (list.size() == 1) ui::textRight(ui::number(list[0]->last()), r.x + r.width - 10, r.y + 7, 16, kText);
    }
    const Rectangle in{r.x + 54, r.y + top, r.width - 54 - 14, r.height - top - 24};
    if (in.width < 20 || in.height < 20) return;
    innerW_ = in.width;

    // --- Y scale from the visible data
    double lo = std::numeric_limits<double>::infinity(), hi = -lo;
    for (const Series *s : list) {
        const auto &smp = s->samples;
        for (size_t i = firstIndex(smp, v.t0); i < smp.size(); ++i) {
            lo = std::min(lo, smp[i].v);
            hi = std::max(hi, smp[i].v);
            if (smp[i].t > v.t1) break;
        }
    }
    if (lo > hi) { lo = 0.0; hi = 1.0; }
    if (lo >= 0.0) lo = 0.0;
    if (hi - lo < 1e-9) hi = lo + 1.0;
    const double yStep = niceStep((hi - lo) / 4.0);
    hi = std::ceil(hi / yStep) * yStep;
    lo = std::floor(lo / yStep) * yStep;

    const auto X = [&](const double t) { return in.x + static_cast<float>((t - v.t0) / (v.t1 - v.t0)) * in.width; };
    const auto Y = [&](const double val) { return in.y + in.height - static_cast<float>((val - lo) / (hi - lo)) * in.height; };

    // --- Grid and axes (subdued)
    for (double y = lo; y <= hi + yStep * 0.5; y += yStep) {
        const float py = Y(y);
        DrawLineEx({in.x, py}, {in.x + in.width, py}, 1.0f, kGrid);
        ui::textRight(ui::number(y), in.x - 8, py - 7, 13, kTextMuted);
    }
    const double xStep = niceTimeStep((v.t1 - v.t0) / std::max(2.0, static_cast<double>(in.width) / 110.0));
    for (double t = std::ceil(v.t0 / xStep) * xStep; t <= v.t1; t += xStep) {
        const float px = X(t);
        const std::string label = ui::duration(t);
        ui::text(label, px - ui::measure(label, 13).x / 2, in.y + in.height + 5, 13, kTextMuted);
    }
    DrawLineEx({in.x, in.y + in.height}, {in.x + in.width, in.y + in.height}, 1.0f, kAxis);

    // --- Snapshot markers
    for (const auto &snap : snapshots) {
        if (snap.t < v.t0 || snap.t > v.t1) continue;
        const float px = X(snap.t);
        for (float y = in.y; y < in.y + in.height; y += 8.0f)
            DrawLineEx({px, y}, {px, std::min(y + 4.0f, in.y + in.height)}, 1.0f, kTextMuted);
        ui::text(snap.label, px + 4, in.y + 2, 12, kTextMuted);
    }

    // --- Lines (min/max aggregation per pixel column when there are many points)
    BeginScissorMode(static_cast<int>(in.x), static_cast<int>(in.y - 3), static_cast<int>(in.width) + 1,
                     static_cast<int>(in.height) + 6);
    for (const Series *s : list) {
        const Color c = series(s->colorSlot);
        const auto &smp = s->samples;
        if (smp.size() == 1) {
            DrawCircleV({X(smp[0].t), Y(smp[0].v)}, 3.0f, c);
            continue;
        }
        bool have = false, havePrev = false;
        int curPx = 0;
        float cMin = 0, cMax = 0, cFirst = 0, cLast = 0;
        Vector2 prevLast{};
        const auto flush = [&] {
            if (!have) return;
            const auto x = static_cast<float>(curPx);
            if (havePrev) DrawLineEx(prevLast, {x, cFirst}, 2.0f, c);
            if (cMax - cMin > 0.5f) DrawLineEx({x, cMin}, {x, cMax}, 2.0f, c);
            prevLast = {x, cLast};
            havePrev = true;
        };
        for (size_t i = firstIndex(smp, v.t0); i < smp.size(); ++i) {
            const int px = static_cast<int>(std::floor(X(smp[i].t)));
            const float py = Y(smp[i].v);
            if (!have || px != curPx) {
                flush();
                have = true;
                curPx = px;
                cMin = cMax = cFirst = cLast = py;
            } else {
                cMin = std::min(cMin, py);
                cMax = std::max(cMax, py);
                cLast = py;
            }
            if (smp[i].t > v.t1) break;
        }
        flush();
    }
    EndScissorMode();

    // --- Direct labels (overlay, <= 4 series)
    if (directLabels) {
        for (const Series *s : list) {
            const Sample *last = sampleAt(s->samples, v.t1);
            if (!last || last->t < v.t0) continue;
            const float px = std::min(X(last->t), in.x + in.width - ui::measure(s->name, 13).x - 6);
            ui::text(s->name, px + 4, Y(last->v) - 16, 13, kText);
        }
    }

    // --- Hover: synced crosshair + points
    const Vector2 m = GetMousePosition();
    if (CheckCollisionPointRec(m, in)) mouseT_ = v.t0 + (m.x - in.x) / in.width * (v.t1 - v.t0);
    if (hoverT_ >= v.t0 && hoverT_ <= v.t1) {
        const float px = X(hoverT_);
        DrawLineEx({px, in.y}, {px, in.y + in.height}, 1.0f, Fade(kText, 0.45f));
        for (const Series *s : list) {
            if (const Sample *smp = sampleAt(s->samples, hoverT_)) {
                const Vector2 p{X(smp->t), Y(smp->v)};
                DrawCircleV(p, 6.0f, kSurfaceRaised);
                DrawCircleV(p, 4.0f, series(s->colorSlot));
            }
        }
    }
}

void GraphPanel::drawTooltip(const std::vector<const Series *> &list, const double t, const Vector2 mouse,
                             const Rectangle bounds) {
    using namespace theme;
    const std::string header = "t = " + ui::duration(t);
    float w = ui::measure(header, 15).x;
    std::vector<std::pair<const Series *, std::string>> rows;
    for (const Series *s : list) {
        const Sample *smp = sampleAt(s->samples, t);
        std::string val = smp ? ui::number(smp->v) : "-";
        if (!s->unit.empty() && smp) val += " " + s->unit;
        w = std::max(w, ui::measure(s->name, 14).x + ui::measure(val, 14).x + 50);
        rows.emplace_back(s, val);
    }
    const float h = 30.0f + 20.0f * static_cast<float>(rows.size());
    float x = mouse.x + 18, y = mouse.y + 18;
    if (x + w + 20 > bounds.x + bounds.width) x = mouse.x - w - 38;
    if (y + h > bounds.y + bounds.height) y = bounds.y + bounds.height - h - 4;
    const Rectangle box{x, y, w + 20, h};
    ui::panel(box, kSurfaceRaised, kAxis);
    ui::text(header, x + 10, y + 7, 15, kText);
    float ry = y + 28;
    for (const auto &[s, val] : rows) {
        DrawRectangleRounded({x + 10, ry + 3, 10, 10}, 0.3f, 4, series(s->colorSlot));
        ui::text(s->name, x + 26, ry, 14, kText);
        ui::textRight(val, x + w + 10, ry, 14, kText);
        ry += 20;
    }
}

} // namespace tiny
