#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <type_traits>
#include <variant>

#include "Vec2.h"

namespace tiny {

// Dynamic value: lets you add any attribute to an agent or to the world
// (hunger, energy, team, target...) without touching the engine.
using Value = std::variant<bool, int64_t, double, std::string, Vec2>;

class Properties {
public:
    template <class T>
    void set(const std::string &key, T &&v) {
        using D = std::decay_t<T>;
        if constexpr (std::is_same_v<D, bool>) values_[key] = v;
        else if constexpr (std::is_integral_v<D>) values_[key] = static_cast<int64_t>(v);
        else if constexpr (std::is_floating_point_v<D>) values_[key] = static_cast<double>(v);
        else if constexpr (std::is_convertible_v<D, std::string>) values_[key] = std::string(v);
        else values_[key] = std::forward<T>(v); // Vec2 or Value
    }

    [[nodiscard]] bool has(const std::string &key) const { return values_.contains(key); }
    void remove(const std::string &key) { values_.erase(key); }
    void clear() { values_.clear(); }

    // Numeric read (bool -> 0/1, int -> double). Returns def if missing or not numeric.
    [[nodiscard]] double number(const std::string &key, double def = 0.0) const;
    [[nodiscard]] int64_t integer(const std::string &key, int64_t def = 0) const {
        return static_cast<int64_t>(number(key, static_cast<double>(def)));
    }
    [[nodiscard]] bool flag(const std::string &key, bool def = false) const {
        return number(key, def ? 1.0 : 0.0) != 0.0;
    }
    [[nodiscard]] std::string text(const std::string &key, const std::string &def = "") const;
    [[nodiscard]] Vec2 vec(const std::string &key, Vec2 def = {}) const;

    // Adds delta to a numeric value (created at 0 if missing) and returns the new total.
    double add(const std::string &key, double delta);

    [[nodiscard]] const std::map<std::string, Value> &all() const { return values_; }

    static std::string toString(const Value &v);

private:
    std::map<std::string, Value> values_;
};

} // namespace tiny
