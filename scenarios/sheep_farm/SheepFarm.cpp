#include "SheepFarm.h"

#include <cmath>
#include <memory>

#include <tiny/ai/Actions.h>
#include <tiny/ai/Brains.h>
#include <tiny/core/Simulation.h>
#include <tiny/render/Theme.h>
#include <tiny/render/Ui.h>
#include <tiny/render/Visuals.h>

using namespace tiny;

namespace {
constexpr const char *kSheep = "sheep";
constexpr const char *kPawn = "pawn";
constexpr const char *kMeat = "meat";
constexpr const char *kStock = "stock.meat";
} // namespace

// =============================================================================== Rules
void SheepFarm::setup(Simulation &sim) {
    // --- Parameters (config/sheep_farm.cfg, can be overridden on the command line: --pawn.speed=150)
    const Config &c = sim.config();
    p_.sheepSpawnInterval = c.getDouble("sheep.spawn_interval", p_.sheepSpawnInterval);
    p_.sheepInitial = c.getInt("sheep.initial", p_.sheepInitial);
    p_.sheepMax = c.getInt("sheep.max", p_.sheepMax);
    p_.sheepSpeed = static_cast<float>(c.getDouble("sheep.speed", p_.sheepSpeed));
    p_.pawnCount = c.getInt("pawn.count", p_.pawnCount);
    p_.pawnSpeed = static_cast<float>(c.getDouble("pawn.speed", p_.pawnSpeed));
    p_.carryMax = c.getInt("pawn.carry_max", p_.carryMax);
    p_.huntThreshold = c.getInt("pawn.hunt_threshold", p_.huntThreshold);
    p_.rewardKill = c.getDouble("reward.kill", p_.rewardKill);
    p_.rewardDeliver = c.getDouble("reward.deliver_per_meat", p_.rewardDeliver);
    p_.goalMeat = c.getInt("goal.meat", p_.goalMeat);
    p_.goalFlock = c.getInt("goal.flock", p_.goalFlock);
    p_.goalFlockHold = c.getDouble("goal.flock_hold", p_.goalFlockHold);

    World &world = sim.world();
    camp_ = world.bounds().center();
    world.globals().set(kStock, 0);

    // --- Starting population
    for (int i = 0; i < p_.pawnCount; ++i) spawnPawn(world, world.rng().pointIn({10, 10}, world.bounds().max - Vec2{10, 10}));
    for (int i = 0; i < p_.sheepInitial; ++i) spawnSheep(world, world.rng().pointIn({10, 10}, world.bounds().max - Vec2{10, 10}));

    // --- Rule: a sheep spawns regularly (simulated time -> correct at any speed)
    world.scheduler().every(p_.sheepSpawnInterval, [this](World &w) {
        if (static_cast<int>(w.count(kSheep)) < p_.sheepMax)
            spawnSheep(w, w.rng().pointIn({10, 10}, w.bounds().max - Vec2{10, 10}));
    });

    // --- Objectives (including one unlocked during the run)
    const int goal = p_.goalMeat;
    sim.objectives()
        .add("stock", "Store " + std::to_string(goal) + " meat at camp")
        .measure([](World &w) { return w.globals().number(kStock); })
        .atLeast(goal)
        .onComplete([&sim, goal](World &) {
            sim.notify("New objective unlocked!");
            sim.objectives()
                .add("stock2", "Store " + std::to_string(goal * 2) + " meat at camp")
                .measure([](World &w) { return w.globals().number(kStock); })
                .atLeast(goal * 2);
        });

    sim.objectives()
        .add("flock", "Keep ≥ " + std::to_string(p_.goalFlock) + " sheep for " +
                          std::to_string(static_cast<int>(p_.goalFlockHold)) + " s")
        .measure([](World &w) { return static_cast<double>(w.count(kSheep)); })
        .atLeast(p_.goalFlock)
        .holdFor(p_.goalFlockHold);

    sim.objectives()
        .add("survive", "Never lose the whole flock (10 min)")
        .optional()
        .completeWhen([](World &w) { return w.time() >= 600.0; })
        .failWhen([](World &w) { return w.time() > 10.0 && w.count(kSheep) == 0; });

    // --- Metrics (sampled every metrics.interval seconds)
    Metrics &m = sim.metrics();
    m.track("Sheep", [](World &w) { return static_cast<double>(w.count(kSheep)); });
    m.track("Meat stored", [](World &w) { return w.globals().number(kStock); });
    m.track("Meat carried", [](World &w) {
        double n = 0;
        w.forEach(kPawn, [&](const Agent &a) { n += a.inventory.count(kMeat); });
        return n;
    });
    m.track("Pawn reward", [](World &w) {
        double r = 0;
        w.forEach(kPawn, [&](const Agent &a) { r += a.totalReward(); });
        return r;
    });
    m.countEvents(world.events(), "sheep_killed", "Sheep hunted");
}

// =============================================================================== Agents
void SheepFarm::spawnSheep(World &world, const Vec2 position) const {
    Agent &sheep = world.spawn(kSheep, position);
    sheep.speed = p_.sheepSpeed;
    sheep.radius = 16.0f;

    // Same behavior as the prototype: 1/3 move, 1/3 graze, 1/3 rest.
    auto brain = std::make_unique<RandomBrain>();
    brain->add("move", 33.0, [](Context &ctx) {
        return act::sequence("move", act::wander(ctx, "move"), act::wait(0.5, "idle"));
    });
    brain->add("graze", 33.0, [](Context &ctx) {
        return act::Custom("graze")
            .state("graze")
            .duration(ctx.rng().uniform(2.0, 5.0))
            .onSuccess([](Context &c) { c.self.props.add("grass eaten", 1); })
            .build();
    });
    brain->add("rest", 34.0, [](Context &ctx) { return act::wait(ctx.rng().uniform(1.0, 3.0), "idle"); });
    sheep.setBrain(std::move(brain));
}

void SheepFarm::spawnPawn(World &world, const Vec2 position) const {
    Agent &pawn = world.spawn(kPawn, position);
    pawn.speed = p_.pawnSpeed;
    pawn.radius = 16.0f;
    pawn.tags.insert("hunter");

    const Params p = p_;
    const Vec2 camp = camp_;

    // Utility brain: each option has a score, the best one wins (re-evaluated every 0.5 s).
    auto brain = std::make_unique<UtilityBrain>();
    brain->setRethinkInterval(0.5);

    // Deliver: mandatory when pockets are full, worthwhile when there is nothing left to hunt.
    brain->add("deliver",
        [p](Context &ctx) {
            const int carried = ctx.self.inventory.count(kMeat);
            if (carried >= p.carryMax) return 1.0;
            if (carried > 0 && static_cast<int>(ctx.world.count(kSheep)) < p.huntThreshold) return 0.6;
            return 0.0;
        },
        [p, camp](Context &) {
            return act::sequence("deliver",
                act::moveTo(camp, "run", 8.0f),
                act::Custom("drop off")
                    .state("idle")
                    .duration(0.3)
                    .onSuccess([p](Context &c) {
                        const int n = c.self.inventory.takeAll(kMeat);
                        c.world.globals().add(kStock, n);
                        c.self.addReward(c.world, n * p.rewardDeliver, "delivery");
                        Event e("meat_delivered", c.self.id());
                        e.data.set("amount", n);
                        c.world.events().emit(std::move(e));
                    })
                    .build());
        });

    // Hunt: only when the flock is large enough (preserve the sheep).
    brain->add("hunt",
        [p](Context &ctx) {
            const bool enough = static_cast<int>(ctx.world.count(kSheep)) >= p.huntThreshold;
            return enough && ctx.self.inventory.count(kMeat) < p.carryMax ? 0.8 : 0.0;
        },
        [p](Context &) {
            // State owned by THIS action (a new instance for every decision).
            auto target = std::make_shared<AgentId>(kNoAgent);
            auto strike = std::make_shared<double>(-1.0);
            return act::Custom("hunt")
                .state("run")
                .timeout(30.0)
                .onStart([target](Context &c) {
                    if (const Agent *s = c.world.nearest(c.self.position, kSheep)) *target = s->id();
                })
                .onTick([target, strike](Context &c) {
                    Agent *sheep = c.world.find(*target);
                    if (!sheep || !sheep->alive()) return ActionStatus::Failure;
                    if (*strike < 0.0) { // phase 1: catch up with the sheep
                        if (c.self.moveTowards(sheep->position, c.dt, c.self.radius + sheep->radius)) {
                            *strike = 0.0;
                            c.self.state = "attack";
                        }
                        return ActionStatus::Running;
                    }
                    *strike += c.dt; // phase 2: attack animation
                    if (*strike < 0.4) return ActionStatus::Running;
                    sheep->kill();
                    c.self.inventory.add(kMeat, 1);
                    c.world.events().emit(Event("sheep_killed", c.self.id(), sheep->id()));
                    return ActionStatus::Success;
                })
                .reward(p.rewardKill, "sheep hunted")
                .build();
        });

    // Wander: default option, low score.
    brain->add("wander",
        [](Context &) { return 0.1; },
        [](Context &ctx) {
            return act::sequence("wander", act::wander(ctx, "run"), act::wait(ctx.rng().uniform(1.0, 3.0), "idle"));
        });

    pawn.setBrain(std::move(brain));
}

// =============================================================================== Appearance
void SheepFarm::setupVisuals(Visuals &visuals) {
    Assets &a = visuals.assets();

    // Background: the tileset's grass tile, as in the prototype.
    // The map adapts to the world size (world.width / world.height in the .cfg).
    const Tileset grass(a.texture("Tileset/Tilemap_color1.png"), 9, 6);
    auto map = std::make_shared<TileMap>();
    visuals.setBackground([grass, map](const World &w) {
        constexpr float tile = 64.0f;
        const int cols = static_cast<int>(std::ceil(w.bounds().max.x / tile));
        const int rows = static_cast<int>(std::ceil(w.bounds().max.y / tile));
        if (map->columns() != cols || map->rows() != rows) {
            *map = TileMap(grass, cols, rows, tile);
            map->fill(grass.id(1, 1));
        }
        map->draw();
    });

    // Camp: delivery area + stock.
    visuals.setForeground([](const World &w) {
        const Vec2 c = w.bounds().center();
        DrawCircleLinesV({c.x, c.y}, 26.0f, Fade(BLACK, 0.45f));
        DrawCircleV({c.x, c.y}, 24.0f, Fade(WHITE, 0.18f));
        const std::string label = "Camp: " + ui::number(w.globals().number(kStock)) + " meat";
        ui::text(label, c.x - ui::measure(label, 16).x / 2, c.y + 28, 16, theme::kText);
    });

    AgentVisual &pawn = visuals.define(kPawn);
    pawn.anim("idle", SpriteAnimation::strip(a.texture("Pawn/Pawn_Idle.png"), 8))
        .anim("run", SpriteAnimation::strip(a.texture("Pawn/Pawn_Run.png"), 6))
        .anim("attack", SpriteAnimation::strip(a.texture("Pawn/Pawn_Interact Knife.png"), 4))
        .anim("idle_meat", SpriteAnimation::strip(a.texture("Pawn/Pawn_Idle Meat.png"), 8))
        .anim("run_meat", SpriteAnimation::strip(a.texture("Pawn/Pawn_Run Meat.png"), 6));
    // The animation depends on the state AND the carried item.
    pawn.animationFor = [](const Agent &ag) {
        if (ag.inventory.has(kMeat) && (ag.state == "idle" || ag.state == "run")) return ag.state + "_meat";
        return ag.state;
    };

    AgentVisual &sheep = visuals.define(kSheep);
    sheep.anim("idle", SpriteAnimation::strip(a.texture("Sheep/Sheep_Idle.png"), 6))
        .anim("graze", SpriteAnimation::strip(a.texture("Sheep/Sheep_Grass.png"), 12))
        .anim("move", SpriteAnimation::strip(a.texture("Sheep/Sheep_Move.png"), 4));
}
