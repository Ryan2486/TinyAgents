#include "Config.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>

namespace tiny {

namespace {
std::string trim(const std::string &s) {
    const auto b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) return "";
    const auto e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

std::string unquote(const std::string &s) {
    if (s.size() >= 2 && ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\'')))
        return s.substr(1, s.size() - 2);
    return s;
}

// Strips a # or ; comment that is not inside quotes.
std::string stripComment(const std::string &line) {
    bool quoted = false;
    for (size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '"') quoted = !quoted;
        if (!quoted && (line[i] == '#' || line[i] == ';')) return line.substr(0, i);
    }
    return line;
}
} // namespace

bool Config::loadFile(const std::string &path) {
    std::ifstream in(path);
    if (!in) return false;
    std::string line, section;
    int lineNo = 0;
    while (std::getline(in, line)) {
        ++lineNo;
        line = trim(stripComment(line));
        if (line.empty()) continue;
        if (line.front() == '[' && line.back() == ']') {
            section = trim(line.substr(1, line.size() - 2));
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string::npos) {
            errors_.push_back(path + ":" + std::to_string(lineNo) + ": line ignored (no '=')");
            continue;
        }
        const std::string key = trim(line.substr(0, eq));
        const std::string value = unquote(trim(line.substr(eq + 1)));
        values_[section.empty() ? key : section + "." + key] = value;
    }
    return true;
}

void Config::parseArgs(const int argc, char **argv) {
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg.rfind("--", 0) != 0) continue;
        arg = arg.substr(2);
        std::string key, value;
        if (const auto eq = arg.find('='); eq != std::string::npos) {
            key = arg.substr(0, eq);
            value = arg.substr(eq + 1);
        } else if (i + 1 < argc && std::string(argv[i + 1]).rfind("--", 0) != 0) {
            key = arg;
            value = argv[++i];
        } else {
            key = arg;
            value = "true";
        }
        if (key.find('.') == std::string::npos) key = "sim." + key;
        values_[key] = value;
    }
}

void Config::merge(const Config &other) {
    for (const auto &[k, v] : other.values_) values_[k] = v;
}

std::string Config::getString(const std::string &key, const std::string &def) const {
    const auto it = values_.find(key);
    return it == values_.end() ? def : it->second;
}

double Config::getDouble(const std::string &key, const double def) const {
    const auto it = values_.find(key);
    if (it == values_.end()) return def;
    char *end = nullptr;
    const double v = std::strtod(it->second.c_str(), &end);
    return end == it->second.c_str() ? def : v;
}

int Config::getInt(const std::string &key, const int def) const {
    return static_cast<int>(getDouble(key, def));
}

bool Config::getBool(const std::string &key, const bool def) const {
    const auto it = values_.find(key);
    if (it == values_.end()) return def;
    std::string v = it->second;
    std::ranges::transform(v, v.begin(), [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (v == "1" || v == "true" || v == "yes" || v == "on") return true;
    if (v == "0" || v == "false" || v == "no" || v == "off") return false;
    return def;
}

} // namespace tiny
