#pragma once
#include <string>
#include <unordered_map>

#include "raylib.h"

namespace tiny {

// Texture cache; paths are relative to the assets folder (config "assets.root").
class Assets {
public:
    explicit Assets(std::string root) : root_(std::move(root)) {}
    ~Assets() { unloadAll(); }
    Assets(const Assets &) = delete;
    Assets &operator=(const Assets &) = delete;

    // E.g. assets.texture("Sheep/Sheep_Idle.png"). Empty texture (id 0) if not found.
    const Texture2D &texture(const std::string &relativePath) {
        if (const auto it = textures_.find(relativePath); it != textures_.end()) return it->second;
        const std::string full = root_ + "/" + relativePath;
        Texture2D tex{};
        if (FileExists(full.c_str())) tex = LoadTexture(full.c_str());
        else TraceLog(LOG_WARNING, "TinyAgents: asset not found: %s", full.c_str());
        return textures_.emplace(relativePath, tex).first->second;
    }

    void unloadAll() {
        for (auto &[_, t] : textures_)
            if (t.id != 0) UnloadTexture(t);
        textures_.clear();
    }

    [[nodiscard]] const std::string &root() const { return root_; }

private:
    std::string root_;
    std::unordered_map<std::string, Texture2D> textures_;
};

} // namespace tiny
