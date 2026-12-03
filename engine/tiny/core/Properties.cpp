#include "Properties.h"

#include <cmath>
#include <cstdio>

namespace tiny {

double Properties::number(const std::string &key, const double def) const {
    const auto it = values_.find(key);
    if (it == values_.end()) return def;
    return std::visit([def](auto &&v) -> double {
        using V = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<V, bool>) return v ? 1.0 : 0.0;
        else if constexpr (std::is_arithmetic_v<V>) return static_cast<double>(v);
        else return def;
    }, it->second);
}

std::string Properties::text(const std::string &key, const std::string &def) const {
    const auto it = values_.find(key);
    if (it == values_.end()) return def;
    if (const auto *s = std::get_if<std::string>(&it->second)) return *s;
    return toString(it->second);
}

Vec2 Properties::vec(const std::string &key, const Vec2 def) const {
    const auto it = values_.find(key);
    if (it == values_.end()) return def;
    if (const auto *v = std::get_if<Vec2>(&it->second)) return *v;
    return def;
}

double Properties::add(const std::string &key, const double delta) {
    const auto it = values_.find(key);
    // Keeps an integer if both the value and the delta are whole numbers (easier to read).
    if (it != values_.end()) {
        if (const auto *i = std::get_if<int64_t>(&it->second); i && delta == std::floor(delta)) {
            const int64_t r = *i + static_cast<int64_t>(delta);
            it->second = r;
            return static_cast<double>(r);
        }
    } else if (delta == std::floor(delta)) {
        values_[key] = static_cast<int64_t>(delta);
        return delta;
    }
    const double r = number(key) + delta;
    values_[key] = r;
    return r;
}

std::string Properties::toString(const Value &v) {
    return std::visit([](auto &&x) -> std::string {
        using V = std::decay_t<decltype(x)>;
        char buf[64];
        if constexpr (std::is_same_v<V, bool>) return x ? "true" : "false";
        else if constexpr (std::is_same_v<V, int64_t>) return std::to_string(x);
        else if constexpr (std::is_same_v<V, double>) {
            std::snprintf(buf, sizeof buf, "%.3g", x);
            return buf;
        } else if constexpr (std::is_same_v<V, std::string>) return x;
        else {
            std::snprintf(buf, sizeof buf, "(%.1f, %.1f)", x.x, x.y);
            return buf;
        }
    }, v);
}

} // namespace tiny
