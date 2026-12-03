# TinyAgents — multi-agent simulation engine

A C++20 / raylib engine to run a world of agents, control time (pause, single step,
speed-up to x4096, turbo), inspect interactive graphs at a given moment or at a regular
interval, and export the data. **The rules (objectives, actions, ways of reasoning,
rewards, items) live in swappable scenarios**: the engine itself does not change.

```
engine/tiny/
  core/      Simulation, World, Agent, Clock, Scheduler, Events, Objectives, Config, Properties, Inventory, Rng
  ai/        Action (+ act:: library), Brain + 4 ready-made brains
  metrics/   time series, event counters, snapshots, CSV export
  render/    sprites, tiles, interactive graphs, theme
  app/       window: time control, camera, inspector, objectives, help
scenarios/   sheep_farm (original prototype), foraging (example/template without sprites)
config/      one .cfg per scenario
```

`tiny_core` does not depend on raylib: a simulation can run without a window (`--headless`).

## Running

```
simulation                                   # sheep_farm, windowed
simulation --scenario=foraging               # another scenario
simulation --headless --until=3600           # 1 simulated hour, no window, CSV in output/
simulation --seed=7 --pawn.speed=150         # override any .cfg setting
simulation --list                            # available scenarios
```

| Key | Action |
|---|---|
| Space | pause / resume |
| → or N | step one tick (Shift: one second) |
| ↑ / ↓ (+ / -) | speed up / slow down (x0.1 → x4096) |
| T | turbo: as fast as the CPU allows |
| G | graphs — L: one plot per series / overlay, A: auto view |
| E | export metrics (+ snapshots) to CSV |
| R / Shift+R | restart (same seed / new seed) |
| Left click | inspect an agent (state, action, inventory, properties, **reasoning scores**) |
| Right click, wheel, C | pan, zoom, recenter the camera |
| V, H, F1 | event log, hide UI, help |

Graphs: hover = exact values and a crosshair synced across plots; wheel = zoom the time
axis; drag = pan; click the legend = show/hide a series.

**Time uses a fixed step**: x1, x100 or turbo give exactly the same simulation for a given
seed. Everything scheduled (spawns, graphs, snapshots) uses simulated time.

## Graphs at a given time / at a regular interval

No code needed, in any scenario's `.cfg`:

```ini
[graphs]
show_at = 60, 600     # opens the graphs at t = 60 s and 600 s
show_every = 300      # and every 5 minutes
pause = true          # pauses the simulation when they open
[metrics]
interval = 1.0        # sampling interval
snapshot_at = 300     # snapshot of every metric (marker on the graphs + CSV)
```

Or from a scenario: `sim.showGraphsAt(120)`, `sim.showGraphsEvery(60, false)`,
`sim.requestPause("reason")`, `sim.metrics().snapshot(world, "end of season")`.

## Writing a scenario

1. Create a class inheriting from `tiny::Scenario` (copy `scenarios/foraging/Foraging.cpp`).
2. Register it in `scenarios/Scenarios.cpp` and add the `.cpp` to `CMakeLists.txt`.
3. (Optional) `config/<id>.cfg`.

```cpp
void setup(Simulation &sim) override {          // called again on every reset
    World &w = sim.world();

    // Agents: a type, free-form properties, an inventory, a brain
    Agent &a = w.spawn("wolf", {100, 100});
    a.speed = 120;
    a.props.set("hunger", 0.0);
    a.inventory.add("bone", 2);
    a.setBrain(std::move(brain));

    // Rules: scheduler (simulated time) and events
    w.scheduler().every(10.0, [](World &w) { /* ... */ });
    w.events().on("prey_caught", [](const Event &e, World &w) {
        w.find(e.source)->addReward(w, 5, "catch");
    });

    // Objectives: measure + threshold, free-form condition, hold duration, deadline, callbacks
    sim.objectives().add("pop", "Keep ≥ 10 wolves for 2 min")
        .measure([](World &w) { return (double)w.count("wolf"); })
        .atLeast(10).holdFor(120).deadline(1800)
        .onComplete([&sim](World &) { sim.objectives().add("next", "Next objective")/*...*/; });

    // Metrics -> graphs + CSV
    sim.metrics().track("Wolves", [](World &w) { return (double)w.count("wolf"); });
    sim.metrics().countEvents(w.events(), "prey_caught", "Catches");
}
void update(Simulation &sim, double dt) override { /* global rule every tick (optional) */ }
void setupVisuals(Visuals &v) override { /* sprites (optional: colored circles otherwise) */ }
```

### Ways of reasoning (`Brain`)

| Brain | Principle | Example |
|---|---|---|
| `UtilityBrain` | each option has a score, the best one wins | pawn: wander / hunt / deliver |
| `RuleBrain` | first true rule wins (priorities) | flee if in danger, else eat, else wander |
| `RandomBrain` | weighted draw (fixed or computed weights) | sheep |
| `StateMachineBrain` | states + transitions (conditions, success, failure) | gatherers |

`setRethinkInterval(s)` re-evaluates the decision during an action (and interrupts it if it
changes). For anything else (GOAP, reinforcement learning, scripts...), inherit from `Brain`
and implement `choose()`; `onActionFinished()` receives the result of every action.

### Actions

Ready-made (`tiny::act`): `moveTo`, `wander`, `follow`, `wait`, `sequence`.
Custom, without writing a class:

```cpp
act::Custom("eat").state("eat")
    .when([](Context &c) { return c.self.inventory.has("berry"); })  // precondition
    .duration(2.0)                                                    // or .onTick(...) / .timeout(...)
    .onSuccess([](Context &c) { c.self.inventory.remove("berry"); c.self.props.add("hunger", -30); })
    .reward(1.0, "meal")
    .build();
```

### Evolving a scenario

New item = a new name in `inventory`; new attribute = a key in `props`; new condition =
a lambda; new reward = `addReward`, `.reward()` or an event subscriber; new objective =
`objectives().add(...)` (at any time, even mid-run); new parameter = a line in the `.cfg`
read with `sim.config().getDouble("section.key", fallback)`.

## Building

CMake ≥ 3.24 and a C++20 compiler (CLion + MinGW/MSVC, GCC 13+, Clang 16+). raylib 5.5 is
downloaded automatically. The `assets/` and `config/` paths are resolved from the project
root, regardless of the working directory.
