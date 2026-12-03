#pragma once
#include <map>
#include <string>
#include <vector>

namespace tiny {

// "key = value" settings read from a .cfg file and/or the command line.
//
// File:            [sheep]
//                  speed = 80        # comment
//   -> key "sheep.speed"
//
// Command line:    --sheep.speed=80   --headless   --seed=7
//   (a key without a dot goes into "sim.": --seed=7 -> sim.seed)
class Config {
public:
    bool loadFile(const std::string &path);
    void parseArgs(int argc, char **argv);
    // Values from `other` override ours.
    void merge(const Config &other);

    void set(const std::string &key, const std::string &value) { values_[key] = value; }
    [[nodiscard]] bool has(const std::string &key) const { return values_.contains(key); }

    [[nodiscard]] std::string getString(const std::string &key, const std::string &def = "") const;
    [[nodiscard]] double getDouble(const std::string &key, double def = 0.0) const;
    [[nodiscard]] int getInt(const std::string &key, int def = 0) const;
    [[nodiscard]] bool getBool(const std::string &key, bool def = false) const;

    [[nodiscard]] const std::map<std::string, std::string> &all() const { return values_; }
    [[nodiscard]] const std::vector<std::string> &errors() const { return errors_; }

private:
    std::map<std::string, std::string> values_;
    std::vector<std::string> errors_;
};

} // namespace tiny
