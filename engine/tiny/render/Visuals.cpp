#include "Visuals.h"

#include <algorithm>

#include "Theme.h"
#include "../core/World.h"

namespace tiny {

// ----------------------------------------------------------------------------- Tileset / TileMap
Rectangle Tileset::rect(const int col, const int row, const int w, const int h) const {
    const float tw = static_cast<float>(texture.width) / static_cast<float>(columns);
    const float th = static_cast<float>(texture.height) / static_cast<float>(rows);
    return {static_cast<float>(col) * tw, static_cast<float>(row) * th, static_cast<float>(w) * tw,
            static_cast<float>(h) * th};
}

TileMap::TileMap(const Tileset &set, const int columns, const int rows, const float tileSize)
    : set_(set), columns_(columns), rows_(rows), tileSize_(tileSize),
      cells_(static_cast<size_t>(columns) * static_cast<size_t>(rows), -1) {}

void TileMap::fill(const int tileId) { std::ranges::fill(cells_, tileId); }

void TileMap::set(const int col, const int row, const int tileId) {
    if (col < 0 || row < 0 || col >= columns_ || row >= rows_) return;
    cells_[static_cast<size_t>(row) * columns_ + col] = tileId;
}

int TileMap::get(const int col, const int row) const {
    if (col < 0 || row < 0 || col >= columns_ || row >= rows_) return -1;
    return cells_[static_cast<size_t>(row) * columns_ + col];
}

void TileMap::draw() const {
    if (set_.texture.id == 0) return;
    for (int r = 0; r < rows_; ++r) {
        for (int c = 0; c < columns_; ++c) {
            const int id = get(c, r);
            if (id < 0) continue;
            const Rectangle dst{static_cast<float>(c) * tileSize_, static_cast<float>(r) * tileSize_, tileSize_, tileSize_};
            DrawTexturePro(set_.texture, set_.rect(id), dst, {0, 0}, 0.0f, WHITE);
        }
    }
}

// ----------------------------------------------------------------------------- Visuals
Color Visuals::colorFor(const std::string &type) {
    if (const auto it = defs_.find(type); it != defs_.end() && it->second.color.a != 0) return it->second.color;
    if (const auto it = autoColors_.find(type); it != autoColors_.end()) return it->second;
    const Color c = theme::series(static_cast<int>(autoColors_.size()) % 8);
    autoColors_[type] = c;
    return c;
}

void Visuals::draw(const World &world, const float animDt, const AgentId selected) {
    if (background_) background_(world);

    // Sort by Y: agents lower on screen are drawn in front (top-down view).
    std::vector<const Agent *> order;
    order.reserve(world.agents().size());
    for (const auto &a : world.agents())
        if (a->alive()) order.push_back(a.get());
    std::ranges::stable_sort(order, [](const Agent *a, const Agent *b) { return a->position.y < b->position.y; });

    for (auto &[_, s] : anim_) s.seen = false;
    for (const Agent *a : order) drawAgent(*a, animDt, a->id() == selected);
    std::erase_if(anim_, [](const auto &p) { return !p.second.seen; });

    if (foreground_) foreground_(world);
}

void Visuals::drawAgent(const Agent &a, const float animDt, const bool selected) {
    const auto defIt = defs_.find(a.type());
    const AgentVisual *def = defIt == defs_.end() ? nullptr : &defIt->second;
    const Vector2 pos{a.position.x + (def ? def->offset.x : 0.0f), a.position.y + (def ? def->offset.y : 0.0f)};

    if (selected) {
        DrawEllipseLines(static_cast<int>(a.position.x), static_cast<int>(a.position.y + a.radius * 0.8f),
                         a.radius * 1.6f, a.radius * 0.7f, theme::kWarning);
    }

    const SpriteAnimation *anim = nullptr;
    std::string key;
    if (def && !def->animations.empty()) {
        key = def->animationFor ? def->animationFor(a) : a.state;
        auto it = def->animations.find(key);
        if (it == def->animations.end()) it = def->animations.find(a.state);
        if (it == def->animations.end()) it = def->animations.find("idle");
        if (it == def->animations.end()) it = def->animations.begin();
        key = it->first;
        anim = &it->second;
    }

    if (!anim || anim->texture.id == 0) {
        const Color c = colorFor(a.type());
        DrawCircleV(pos, a.radius, c);
        DrawCircleLinesV(pos, a.radius, Fade(BLACK, 0.5f));
        if (a.facing.lengthSq() > 0.0f)
            DrawLineV(pos, {pos.x + a.facing.x * a.radius, pos.y + a.facing.y * a.radius}, Fade(BLACK, 0.6f));
        anim_[a.id()].seen = true;
        if (def && def->drawExtra) def->drawExtra(a);
        return;
    }

    AnimState &st = anim_[a.id()];
    st.seen = true;
    if (st.key != key) {
        st = {key, 0, 0.0f, true};
    }
    st.time += animDt;
    while (anim->frameTime > 0.0f && st.time >= anim->frameTime) {
        st.time -= anim->frameTime;
        if (st.frame + 1 < anim->frames) ++st.frame;
        else if (anim->loop) st.frame = 0;
    }

    const float fw = static_cast<float>(anim->texture.width) / static_cast<float>(anim->frames);
    const float fh = static_cast<float>(anim->texture.height);
    const bool flip = def->flipWithFacing && a.facing.x < 0.0f;
    const Rectangle src{static_cast<float>(st.frame) * fw, 0.0f, flip ? -fw : fw, fh};
    const float scale = def->scale;
    const Rectangle dst{pos.x, pos.y, fw * scale, fh * scale};
    DrawTexturePro(anim->texture, src, dst, {fw * scale / 2.0f, fh * scale / 2.0f}, 0.0f, WHITE);

    if (def->drawExtra) def->drawExtra(a);
}

} // namespace tiny
