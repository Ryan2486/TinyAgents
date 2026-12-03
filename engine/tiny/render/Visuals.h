#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "raylib.h"
#include "Assets.h"
#include "../core/Agent.h"

namespace tiny {

class World;

// Horizontal strip animation (all frames side by side in one texture).
struct SpriteAnimation {
    Texture2D texture{};
    int frames = 1;
    float frameTime = 0.1f;
    bool loop = true;

    static SpriteAnimation strip(const Texture2D &tex, int frames, float frameTime = 0.1f, bool loop = true) {
        return {tex, frames > 0 ? frames : 1, frameTime, loop};
    }
    // Square frames: the frame count is derived from the texture.
    static SpriteAnimation squares(const Texture2D &tex, float frameTime = 0.1f, bool loop = true) {
        return strip(tex, tex.height > 0 ? tex.width / tex.height : 1, frameTime, loop);
    }
};

// Appearance of an agent type.
struct AgentVisual {
    // Animation key -> animation. By default the key is agent.state.
    std::map<std::string, SpriteAnimation> animations;
    // Optional: pick the animation from the agent (e.g. "run" + carried item).
    std::function<std::string(const Agent &)> animationFor;
    float scale = 1.0f;
    Vector2 offset{0, 0};
    bool flipWithFacing = true;
    // Without animation: a disc of this color (alpha 0 = automatic color).
    Color color{0, 0, 0, 0};
    // Extra drawing after the sprite (health bar, carried item icon...).
    std::function<void(const Agent &)> drawExtra;

    AgentVisual &anim(const std::string &key, const SpriteAnimation &a) {
        animations[key] = a;
        return *this;
    }
};

// Splits a texture into tiles.
class Tileset {
public:
    Tileset() = default;
    Tileset(const Texture2D &tex, const int columns, const int rows) : texture(tex), columns(columns), rows(rows) {}

    [[nodiscard]] Rectangle rect(int col, int row, int w = 1, int h = 1) const;
    // id = row * columns + col
    [[nodiscard]] Rectangle rect(const int id) const { return rect(id % columns, id / columns); }
    [[nodiscard]] int id(const int col, const int row) const { return row * columns + col; }

    Texture2D texture{};
    int columns = 1;
    int rows = 1;
};

// Tile grid (map background).
class TileMap {
public:
    TileMap() = default;
    TileMap(const Tileset &set, int columns, int rows, float tileSize);

    void fill(int tileId);
    void set(int col, int row, int tileId);
    [[nodiscard]] int get(int col, int row) const;
    void draw() const;

    [[nodiscard]] int columns() const { return columns_; }
    [[nodiscard]] int rows() const { return rows_; }

private:
    Tileset set_;
    int columns_ = 0, rows_ = 0;
    float tileSize_ = 64.0f;
    std::vector<int> cells_;
};

// Render registry: how to draw each agent type + background + foreground.
class Visuals {
public:
    explicit Visuals(Assets &assets) : assets_(assets) {}

    Assets &assets() { return assets_; }
    AgentVisual &define(const std::string &type) { return defs_[type]; }
    // Background drawn before agents, in world coordinates.
    void setBackground(std::function<void(const World &)> fn) { background_ = std::move(fn); }
    // Drawn after agents, in world coordinates (zones, targets, debug...).
    void setForeground(std::function<void(const World &)> fn) { foreground_ = std::move(fn); }
    void setClearColor(const Color c) { clear_ = c; }
    [[nodiscard]] Color clearColor() const { return clear_; }

    void draw(const World &world, float animDt, AgentId selected);
    void resetAnimations() { anim_.clear(); }
    Color colorFor(const std::string &type);

private:
    struct AnimState {
        std::string key;
        int frame = 0;
        float time = 0.0f;
        bool seen = false;
    };

    void drawAgent(const Agent &a, float animDt, bool selected);

    Assets &assets_;
    std::unordered_map<std::string, AgentVisual> defs_;
    std::unordered_map<AgentId, AnimState> anim_;
    std::map<std::string, Color> autoColors_;
    std::function<void(const World &)> background_, foreground_;
    Color clear_{0x47, 0xab, 0xa9, 255};
};

} // namespace tiny
