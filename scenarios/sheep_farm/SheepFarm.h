#pragma once
#include <tiny/core/Scenario.h>
#include <tiny/core/Vec2.h>

namespace tiny {
class World;
}

// The project's original scenario, rewritten on top of the engine:
//  - sheep spawn regularly and wander / graze / rest (weighted random)
//  - the pawn arbitrates between wandering, hunting and delivering meat to camp (utility brain)
//  - rewards, evolving objectives, metrics and graphs
// All settings live in config/sheep_farm.cfg.
class SheepFarm final : public tiny::Scenario {
public:
    [[nodiscard]] std::string name() const override { return "sheep_farm"; }
    [[nodiscard]] std::string description() const override { return "Sheep, a hunting pawn and a camp"; }

    void setup(tiny::Simulation &sim) override;
    void setupVisuals(tiny::Visuals &visuals) override;

private:
    struct Params {
        double sheepSpawnInterval = 2.0;
        int sheepInitial = 3;
        int sheepMax = 40;
        float sheepSpeed = 60.0f;
        int pawnCount = 1;
        float pawnSpeed = 100.0f;
        int carryMax = 3;
        int huntThreshold = 6;
        double rewardKill = 1.0;
        double rewardDeliver = 2.0;
        int goalMeat = 20;
        int goalFlock = 5;
        double goalFlockHold = 60.0;
    };

    void spawnSheep(tiny::World &world, tiny::Vec2 position) const;
    void spawnPawn(tiny::World &world, tiny::Vec2 position) const;

    Params p_;
    tiny::Vec2 camp_;
};
