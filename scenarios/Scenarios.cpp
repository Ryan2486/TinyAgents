#include "Scenarios.h"

#include <memory>

#include "foraging/Foraging.h"
#include "sheep_farm/SheepFarm.h"

void registerScenarios(tiny::ScenarioRegistry &registry) {
    registry.add("sheep_farm", [] { return std::make_unique<SheepFarm>(); });
    registerForaging(registry);
}
