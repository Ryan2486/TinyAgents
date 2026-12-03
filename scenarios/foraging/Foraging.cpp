// Example / template scenario: "foraging".
// Shows what you can do WITHOUT sprites and with another way of reasoning:
//  - bushes (passive agents, no brain) whose berries grow back
//  - gatherers driven by a STATE MACHINE, with energy that drains over time
//  - a global per-tick rule (Scenario::update) plus objectives/metrics
// Copy this file to start a new scenario.
#include "Foraging.h"

#include <algorithm>
#include <limits>

#include <tiny/ai/Actions.h>
#include <tiny/ai/Brains.h>
#include <tiny/core/Simulation.h>
#include <tiny/render/Theme.h>
#include <tiny/render/Ui.h>
#include <tiny/render/Visuals.h>

using namespace tiny;

namespace {
constexpr const char *kBush = "bush";
constexpr const char *kGatherer = "gatherer";
constexpr const char *kBerry = "berry";
constexpr const char *kStock = "stock.berries";

class Foraging final : public Scenario {
public:
    [[nodiscard]] std::string name() const override { return "foraging"; }
    [[nodiscard]] std::string description() const override { return "Gatherers, bushes and energy"; }

    void setup(Simulation &sim) override {
        const Config &c = sim.config();
        const int bushes = c.getInt("foraging.bushes", 12);
        const int gatherers = c.getInt("foraging.gatherers", 5);
        capacity_ = c.getInt("foraging.capacity", 4);
        drain_ = c.getDouble("foraging.energy_drain", 2.0);
        const double regrow = c.getDouble("foraging.regrow_interval", 4.0);
        const int goal = c.getInt("foraging.goal", 150);

        World &world = sim.world();
        base_ = world.bounds().center();
        world.globals().set(kStock, 0);

        for (int i = 0; i < bushes; ++i) {
            Agent &b = world.spawn(kBush, world.rng().pointIn({40, 40}, world.bounds().max - Vec2{40, 40}));
            b.radius = 14.0f;
            b.props.set("berries", world.rng().range(1, 5));
        }
        for (int i = 0; i < gatherers; ++i) spawnGatherer(world);

        // Rule: berries grow back.
        world.scheduler().every(regrow, [](World &w) {
            w.forEach(kBush, [](Agent &b) {
                if (b.props.integer("berries") < 5) b.props.add("berries", 1);
            });
        });

        sim.objectives()
            .add("stock", "Gather " + std::to_string(goal) + " berries")
            .measure([](World &w) { return w.globals().number(kStock); })
            .atLeast(goal);
        sim.objectives()
            .add("energy", "No gatherer runs out of energy")
            .optional()
            .completeWhen([](World &w) { return w.time() >= 300.0; })
            .failWhen([](World &w) {
                bool exhausted = false;
                w.forEach(kGatherer, [&](const Agent &a) { exhausted |= a.props.number("energy") <= 0.0; });
                return exhausted;
            });

        Metrics &m = sim.metrics();
        m.track("Berries stored", [](World &w) { return w.globals().number(kStock); });
        m.track("Berries on bushes", [](World &w) {
            double n = 0;
            w.forEach(kBush, [&](const Agent &b) { n += b.props.number("berries"); });
            return n;
        });
        m.track("Average energy", [](World &w) {
            double e = 0, n = 0;
            w.forEach(kGatherer, [&](const Agent &a) { e += a.props.number("energy"); n += 1; });
            return n > 0 ? e / n : 0.0;
        });
        m.countEvents(world.events(), "berry_picked", "Berries picked");
    }

    // Global rule applied every tick: energy drains.
    void update(Simulation &sim, const double dt) override {
        sim.world().forEach(kGatherer, [&](Agent &a) {
            if (a.state != "sleep") a.props.set("energy", std::max(0.0, a.props.number("energy") - drain_ * dt));
        });
    }

    void setupVisuals(Visuals &visuals) override {
        visuals.setClearColor({0x2b, 0x3a, 0x2c, 255});
        visuals.define(kBush).color = {0x0a, 0x8c, 0x23, 255};
        visuals.define(kBush).drawExtra = [](const Agent &b) {
            const int n = static_cast<int>(b.props.integer("berries"));
            for (int i = 0; i < n; ++i)
                DrawCircleV({b.position.x - 10 + static_cast<float>(i) * 5, b.position.y - 2}, 2.5f, {0xe2, 0x4d, 0x8b, 255});
        };
        visuals.define(kGatherer).color = {0xd2, 0x8e, 0x05, 255};
        visuals.define(kGatherer).drawExtra = [](const Agent &a) {
            const float e = static_cast<float>(a.props.number("energy") / 100.0);
            DrawRectangleV({a.position.x - 14, a.position.y - 24}, {28, 4}, Fade(BLACK, 0.5f));
            DrawRectangleV({a.position.x - 14, a.position.y - 24}, {28 * e, 4}, e > 0.25f ? theme::kGood : theme::kCritical);
        };
        visuals.setForeground([](const World &w) {
            const Vec2 c = w.bounds().center();
            DrawCircleLinesV({c.x, c.y}, 30.0f, theme::kText);
            const std::string label = "Base: " + ui::number(w.globals().number(kStock));
            ui::text(label, c.x - ui::measure(label, 16).x / 2, c.y + 34, 16, theme::kText);
        });
    }

private:
    void spawnGatherer(World &world) const {
        Agent &g = world.spawn(kGatherer, base_ + world.rng().pointIn({-30, -30}, {30, 30}));
        g.speed = 90.0f;
        g.radius = 10.0f;
        g.props.set("energy", 100.0);

        const int capacity = capacity_;
        const Vec2 base = base_;
        const auto full = [capacity](Context &c) { return c.self.inventory.count(kBerry) >= capacity; };
        const auto tired = [](Context &c) { return c.self.props.number("energy") < 20.0; };

        auto fsm = std::make_unique<StateMachineBrain>();
        fsm->state("search", [](Context &c) -> std::unique_ptr<Action> {
               const Agent *bush = c.world.nearest(c.self.position, kBush, std::numeric_limits<float>::infinity(),
                                                   [](const Agent &b) { return b.props.integer("berries") > 0; });
               if (!bush) return act::Custom("nothing found").duration(0.01).onTick([](Context &) { return ActionStatus::Failure; }).build();
               c.self.props.set("target", static_cast<int64_t>(bush->id()));
               return act::follow(bush->id(), 14.0f, "walk");
           })
            .state("pick", [](Context &) {
                return act::Custom("pick")
                    .state("pick")
                    .duration(1.0)
                    .onSuccess([](Context &c) {
                        Agent *bush = c.world.find(static_cast<AgentId>(c.self.props.integer("target")));
                        if (bush && bush->props.integer("berries") > 0) {
                            bush->props.add("berries", -1);
                            c.self.inventory.add(kBerry);
                            c.world.events().emit("berry_picked", c.self.id(), bush->id());
                        }
                    })
                    .build();
            })
            .state("return", [base](Context &) {
                return act::sequence("return", act::moveTo(base, "walk", 20.0f),
                                     act::Custom("drop off").onSuccess([](Context &c) {
                                         const int n = c.self.inventory.takeAll(kBerry);
                                         c.world.globals().add(kStock, n);
                                         c.self.addReward(c.world, n, "berries delivered");
                                     }).build());
            })
            .state("rest", [base](Context &) {
                return act::sequence("rest", act::moveTo(base, "walk", 20.0f),
                                     act::Custom("sleep").state("sleep").duration(5.0).onSuccess([](Context &c) {
                                         c.self.props.set("energy", 100.0);
                                     }).build());
            })
            .state("wander", [](Context &c) { return act::wander(c, "walk", 150.0f); })
            .initial("search")
            .transition("*", "rest", tired)
            .transition("search", "return", full)
            .transition("pick", "return", full)
            .onSuccess("search", "pick")
            .onFailure("search", "wander")
            .onSuccess("pick", "search")
            .onSuccess("return", "search")
            .onSuccess("rest", "search")
            .onSuccess("wander", "search")
            .onFailure("wander", "search");
        g.setBrain(std::move(fsm));
    }

    int capacity_ = 4;
    double drain_ = 2.0;
    Vec2 base_;
};
} // namespace

void registerForaging(ScenarioRegistry &registry) {
    registry.add("foraging", [] { return std::make_unique<Foraging>(); });
}
