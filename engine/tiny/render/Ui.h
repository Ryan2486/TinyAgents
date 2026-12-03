#pragma once
#include <string>

#include "raylib.h"

// Small UI helpers (UTF-8 text with accents, panels, formatting).
namespace tiny::ui {

// Loads a TTF font with accented Latin characters. Falls back to the raylib font.
void loadFont(const std::string &path, int baseSize = 32);
void unloadFont();
Font font();

void text(const std::string &s, float x, float y, float size, Color color);
Vector2 measure(const std::string &s, float size);
// Text right-aligned on x.
void textRight(const std::string &s, float x, float y, float size, Color color);

void panel(Rectangle r, Color fill, Color border);

// Compact formatting: 12, 3.5, 12.3k, 4.1M
std::string number(double v);
// Simulated time: 42s, 3:05, 1h02
std::string duration(double seconds);

} // namespace tiny::ui
