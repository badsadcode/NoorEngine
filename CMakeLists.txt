cmake_minimum_required(VERSION 3.28)

project(NoorEngine
    VERSION 0.0.1
    DESCRIPTION "NoorEngine by Bad Ideas Works"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

option(NOOR_BUILD_TESTS "Build NoorEngine tests" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(NoorCompilerOptions)
include(NoorDependencies)
include(NoorShaders)

add_subdirectory(engine/foundation)
add_subdirectory(engine/platform)
add_subdirectory(engine/render)
add_subdirectory(engine/asset)
add_subdirectory(engine/scene)
add_subdirectory(engine/runtime)
add_subdirectory(engine/physics)
add_subdirectory(engine/audio)
add_subdirectory(engine/scripting)
add_subdirectory(engine/terrain)
add_subdirectory(engine/terrain_edit)
add_subdirectory(engine/procgraph)
add_subdirectory(engine/fx)  # NoorFX: particles (Milestone 8B)
add_subdirectory(engine/fonts)  # the built-in font (HUD and game UI)
add_subdirectory(engine/ui)  # game UI documents (RmlUi, ADR-041)
add_subdirectory(engine/nav)  # navigation meshes and paths (Recast/Detour, ADR-042)
add_subdirectory(engine/game)
add_subdirectory(engine/csg)  # editor and cooking only (ADR-016): games load cooked meshes
add_subdirectory(tools/noor_cli)
add_subdirectory(tools/noor_player)
if(WIN32)
    add_subdirectory(engine/editor_api)  # native child-window viewports are Windows-only for now
endif()
add_subdirectory(tools/noor_diag)
# The UI spike (gameplay foundations, part 6; ADR-041): off unless asked for (it fetches RmlUi and FreeType).
option(NOOR_UI_SPIKE "Build the game UI spike (fetches RmlUi and FreeType)" OFF)
if(NOOR_UI_SPIKE)
    add_subdirectory(tools/ui_spike)
endif()

if(NOOR_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
