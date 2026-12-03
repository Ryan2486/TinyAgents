#include "Ui.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace tiny::ui {

namespace {
Font gFont{};
bool gLoaded = false;
} // namespace

void loadFont(const std::string &path, const int baseSize) {
    unloadFont();
    if (path.empty() || !FileExists(path.c_str())) return;
    std::vector<int> cps;
    for (int c = 32; c < 127; ++c) cps.push_back(c);
    for (int c = 160; c < 384; ++c) cps.push_back(c); // Latin-1 + Latin Extended-A
    for (const int c : {0x2014, 0x2026, 0x2192, 0x2190, 0x2191, 0x2193, 0x2265, 0x2264, 0x00d7, 0x2022, 0x2713, 0x2717})
        cps.push_back(c);
    gFont = LoadFontEx(path.c_str(), baseSize, cps.data(), static_cast<int>(cps.size()));
    if (gFont.texture.id != 0) {
        SetTextureFilter(gFont.texture, TEXTURE_FILTER_BILINEAR);
        gLoaded = true;
    }
}

void unloadFont() {
    if (gLoaded) UnloadFont(gFont);
    gLoaded = false;
}

Font font() { return gLoaded ? gFont : GetFontDefault(); }

void text(const std::string &s, const float x, const float y, const float size, const Color color) {
    DrawTextEx(font(), s.c_str(), {std::round(x), std::round(y)}, size, gLoaded ? 0.0f : size / 10.0f, color);
}

Vector2 measure(const std::string &s, const float size) {
    return MeasureTextEx(font(), s.c_str(), size, gLoaded ? 0.0f : size / 10.0f);
}

void textRight(const std::string &s, const float x, const float y, const float size, const Color color) {
    text(s, x - measure(s, size).x, y, size, color);
}

void panel(const Rectangle r, const Color fill, const Color border) {
    DrawRectangleRounded(r, 6.0f / std::fmin(r.width, r.height), 6, fill);
    DrawRectangleRoundedLinesEx(r, 6.0f / std::fmin(r.width, r.height), 6, 1.0f, border);
}

std::string number(const double v) {
    char buf[32];
    const double a = std::fabs(v);
    if (a >= 1e9) std::snprintf(buf, sizeof buf, "%.2fG", v / 1e9);
    else if (a >= 1e6) std::snprintf(buf, sizeof buf, "%.2fM", v / 1e6);
    else if (a >= 1e4) std::snprintf(buf, sizeof buf, "%.1fk", v / 1e3);
    else if (v == std::floor(v)) std::snprintf(buf, sizeof buf, "%.0f", v);
    else if (a >= 100) std::snprintf(buf, sizeof buf, "%.1f", v);
    else std::snprintf(buf, sizeof buf, "%.2f", v);
    return buf;
}

std::string duration(const double seconds) {
    char buf[32];
    const double s = seconds < 0 ? 0 : seconds;
    if (s < 60) std::snprintf(buf, sizeof buf, "%.0fs", s);
    else if (s < 3600) std::snprintf(buf, sizeof buf, "%d:%02d", static_cast<int>(s) / 60, static_cast<int>(s) % 60);
    else std::snprintf(buf, sizeof buf, "%dh%02d", static_cast<int>(s) / 3600, (static_cast<int>(s) % 3600) / 60);
    return buf;
}

} // namespace tiny::ui
