cmake_minimum_required(VERSION 3.24)
project(TinyAgents LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.5
    GIT_SHALLOW TRUE
)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(raylib)

# ---------------------------------------------------------------------------
# tiny_core: the engine, WITHOUT any graphics dependency (time, agents, brains,
# objectives, metrics, configuration, headless runs).
# ---------------------------------------------------------------------------
add_library(tiny_core STATIC
    engine/tiny/core/Agent.cpp
    engine/tiny/core/Config.cpp
    engine/tiny/core/Events.cpp
    engine/tiny/core/Headless.cpp
    engine/tiny/core/Objectives.cpp
    engine/tiny/core/Properties.cpp
    engine/tiny/core/Scheduler.cpp
    engine/tiny/core/Simulation.cpp
    engine/tiny/core/World.cpp
    engine/tiny/ai/Actions.cpp
    engine/tiny/ai/Brains.cpp
    engine/tiny/metrics/Metrics.cpp
)
target_include_directories(tiny_core PUBLIC engine)

# ---------------------------------------------------------------------------
# tiny_app: raylib rendering, interactive graphs, UI.
# ---------------------------------------------------------------------------
add_library(tiny_app STATIC
    engine/tiny/render/GraphPanel.cpp
    engine/tiny/render/Ui.cpp
    engine/tiny/render/Visuals.cpp
    engine/tiny/app/App.cpp
)
target_link_libraries(tiny_app PUBLIC tiny_core raylib)

# ---------------------------------------------------------------------------
# Executable: engine + scenarios.
# For a new scenario: add its .cpp files here and one line in scenarios/Scenarios.cpp.
# ---------------------------------------------------------------------------
add_executable(simulation
    main.cpp
    scenarios/Scenarios.cpp
    scenarios/sheep_farm/SheepFarm.cpp
    scenarios/foraging/Foraging.cpp
)
target_include_directories(simulation PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(simulation PRIVATE tiny_app)
# Default asset and config paths, regardless of the working directory.
target_compile_definitions(simulation PRIVATE TINY_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

if (MSVC)
    target_compile_options(tiny_core PRIVATE /W4 /utf-8)
    target_compile_options(tiny_app PRIVATE /W4 /utf-8)
    target_compile_options(simulation PRIVATE /W4 /utf-8)
else ()
    target_compile_options(tiny_core PRIVATE -Wall -Wextra)
    target_compile_options(tiny_app PRIVATE -Wall -Wextra)
    target_compile_options(simulation PRIVATE -Wall -Wextra)
endif ()
