#pragma once
#include <cmath>

namespace tiny {

// 2D vector independent from raylib: the engine core can run without a window.
struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    constexpr Vec2() = default;
    constexpr Vec2(const float x, const float y) : x(x), y(y) {}

    constexpr Vec2 operator+(const Vec2 o) const { return {x + o.x, y + o.y}; }
    constexpr Vec2 operator-(const Vec2 o) const { return {x - o.x, y - o.y}; }
    constexpr Vec2 operator*(const float s) const { return {x * s, y * s}; }
    constexpr Vec2 operator/(const float s) const { return {x / s, y / s}; }
    Vec2 &operator+=(const Vec2 o) { x += o.x; y += o.y; return *this; }
    Vec2 &operator-=(const Vec2 o) { x -= o.x; y -= o.y; return *this; }
    constexpr bool operator==(const Vec2 &) const = default;

    [[nodiscard]] float lengthSq() const { return x * x + y * y; }
    [[nodiscard]] float length() const { return std::sqrt(lengthSq()); }
    [[nodiscard]] Vec2 normalized() const {
        const float l = length();
        return l > 1e-6f ? *this / l : Vec2{};
    }

    static float distance(const Vec2 a, const Vec2 b) { return (b - a).length(); }
    static float distanceSq(const Vec2 a, const Vec2 b) { return (b - a).lengthSq(); }
};

} // namespace tiny
