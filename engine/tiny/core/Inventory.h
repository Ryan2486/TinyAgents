#pragma once
#include <map>
#include <string>

namespace tiny {

// Generic inventory: any item identified by a name ("meat", "wood", "gold"...).
// Adding a new item to a scenario requires no engine change.
class Inventory {
public:
    [[nodiscard]] int count(const std::string &item) const {
        const auto it = items_.find(item);
        return it == items_.end() ? 0 : it->second;
    }
    [[nodiscard]] bool has(const std::string &item, const int n = 1) const { return count(item) >= n; }

    void add(const std::string &item, const int n = 1) {
        if (n <= 0) return;
        items_[item] += n;
    }

    // Removes n items; returns false (and removes nothing) if there are not enough.
    bool remove(const std::string &item, const int n = 1) {
        const auto it = items_.find(item);
        if (it == items_.end() || it->second < n) return false;
        it->second -= n;
        if (it->second == 0) items_.erase(it);
        return true;
    }

    // Removes the whole stock of an item and returns the removed quantity.
    int takeAll(const std::string &item) {
        const int n = count(item);
        items_.erase(item);
        return n;
    }

    [[nodiscard]] int total() const {
        int t = 0;
        for (const auto &[_, n] : items_) t += n;
        return t;
    }
    [[nodiscard]] bool empty() const { return items_.empty(); }
    void clear() { items_.clear(); }
    [[nodiscard]] const std::map<std::string, int> &items() const { return items_; }

private:
    std::map<std::string, int> items_;
};

} // namespace tiny
