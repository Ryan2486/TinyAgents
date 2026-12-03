#pragma once
#include <string>
#include <vector>

#include "raylib.h"
#include "../metrics/Metrics.h"

namespace tiny {

// Interactive graph panel (inside the raylib window).
//   - hover: vertical line synced across all plots + exact values
//   - mouse wheel: zoom the time axis around the cursor; drag: pan
//   - click on the legend: show / hide a series
//   - [L] one plot per series <-> all series on one plot; [A] automatic view
class GraphPanel {
public:
    enum class Layout { Grid, Overlay };

    bool open = false;
    Layout layout = Layout::Grid;

    void toggle() { open = !open; }
    void resetView() { follow_ = true; }
    void toggleLayout() { layout = layout == Layout::Grid ? Layout::Overlay : Layout::Grid; }

    // Handles the mouse and draws. `area` = the panel's screen rectangle.
    void draw(Metrics &metrics, Rectangle area, double now);

private:
    struct View {
        double t0, t1;
    };

    void drawPlot(Rectangle r, const std::vector<const Series *> &list, const View &v, const std::string &title,
                  const std::vector<Snapshot> &snapshots, bool directLabels);
    void drawTooltip(const std::vector<const Series *> &list, double t, Vector2 mouse, Rectangle bounds);

    bool follow_ = true;
    double t0_ = 0.0, t1_ = 1.0;
    bool dragging_ = false;
    float dragStartX_ = 0.0f;
    double dragT0_ = 0.0, dragT1_ = 0.0;
    double hoverT_ = -1.0; // hovered time (previous frame: synced crosshair)
    double mouseT_ = -1.0; // time under the mouse (current frame)
    float innerW_ = 1.0f;  // pixel width of a plot area (for dragging)
    Rectangle plotsArea_{};
};

} // namespace tiny
