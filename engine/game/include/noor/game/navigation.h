#pragma once
// A level's navmesh (gameplay foundations part 9a, ADR-042): baked from the static world as physics has it, kept cooked
// beside the project, and asked by scripts (runtime::api::navigation).
//
// A level uses navigation when an entity in it has a `navmesh` component ({} or settings to change: "agent_radius"...,
// over the project's Settings/navigation.json). Levels without one pay nothing: no geometry gathered, no navmesh made.
// At the start of a level the navmesh is read from <project>/.noor/cooked/nav/<scene id>.noornav if its key (the
// triangles' and settings' hash) still matches; otherwise it's baked there and then, with a warning that says how long it
// took (noor_cli bake-nav, noor_cli build and the editor cook it ahead).

#include "noor/nav/navmesh.h"
#include "noor/runtime/world.h"

#include <filesystem>
#include <memory>
#include <optional>

namespace noor::game {

[[nodiscard]] std::filesystem::path cooked_nav_path(const std::filesystem::path& project_root, const Guid& scene);

// The level's navmesh settings: the project's Settings/navigation.json, then the navmesh component's fields over them.
// Nothing if no entity has a navmesh component (the level doesn't use navigation).
[[nodiscard]] std::optional<Result<nav::Settings>> level_nav_settings(const std::filesystem::path& project_root, const scene::Scene& scene);

// What the level's navmesh is baked from: the static world's triangles (physics::PhysicsSystem::static_triangles).
[[nodiscard]] nav::Geometry nav_geometry(runtime::World& world);

class NavigationSystem final : public runtime::System {
public:
    explicit NavigationSystem(std::filesystem::path project_root) : root_(std::move(project_root)) {}
    [[nodiscard]] std::string_view name() const override { return "navigation"; }
    void attached(runtime::World& world) override;
    // At the first frame of each level (physics has made its bodies by then): the navmesh, cooked or baked.
    void update(runtime::World& world, double dt) override;

    [[nodiscard]] const nav::NavMesh* mesh() const noexcept { return mesh_.get(); }
    struct Stats {
        bool cooked = false;   // read from the cooked file (false: baked at the level's start)
        double baked_ms = 0;   // what baking took when it was baked here
        std::size_t tiles = 0, polygons = 0;
    };
    [[nodiscard]] const Stats& stats() const noexcept { return stats_; }

private:
    void prepare(runtime::World& world);
    std::variant<asset::Json, std::string> answer(runtime::World& world, const asset::Json& request);

    std::filesystem::path root_;
    std::optional<Guid> level_;  // the level the navmesh is for
    bool uses_navigation_ = false;
    std::unique_ptr<nav::NavMesh> mesh_;
    Stats stats_;
};

// Bakes the world's level's navmesh and writes it cooked (noor_cli bake-nav and build, the editor's Bake). Nothing if the
// level doesn't use navigation.
[[nodiscard]] Result<std::optional<nav::BakeStats>> cook_navigation(runtime::World& world, const std::filesystem::path& project_root);

} // namespace noor::game
