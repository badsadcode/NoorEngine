#pragma once
// A level's navmesh (gameplay foundations part 9a, ADR-042): baked from the static world as physics has it, kept cooked
// beside the project, and asked by scripts (runtime::api::navigation).
//
// A level uses navigation when an entity in it has a `navmesh` component ({} or settings to change: "agent_radius"...,
// over the project's Settings/navigation.json). Levels without one pay nothing: no geometry gathered, no navmesh made.
// At the start of a level the navmesh is read from <project>/.noor/cooked/nav/<scene id>.noornav if its key (the
// triangles' and settings' hash) still matches; otherwise it's baked there and then, with a warning that says how long it
// took (noor_cli bake-nav, noor_cli build and the editor cook it ahead).

#include "noor/nav/grid.h"
#include "noor/nav/navmesh.h"
#include "noor/runtime/world.h"

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace noor::game {

[[nodiscard]] std::filesystem::path cooked_nav_path(const std::filesystem::path& project_root, const Guid& scene);

// The level's navmesh settings: the project's Settings/navigation.json, then the navmesh component's fields over them.
// Nothing if no entity has a navmesh component (the level doesn't use navigation).
[[nodiscard]] std::optional<Result<nav::Settings>> level_nav_settings(const std::filesystem::path& project_root, const scene::Scene& scene);

// What the level's navmesh is baked from: the static world's triangles (physics::PhysicsSystem::static_triangles), and
// its links (part 9b): each entity with a `nav_link` component, from where it is to its "end" ([x, y, z] in its own
// space), "radius" (0.5), "both_ways" (true), "kind" (what scripts hear when an agent takes it: "jump", "ladder"...).
// Links are numbered in scene order; `kinds` gets each one's kind.
[[nodiscard]] nav::Geometry nav_geometry(runtime::World& world, std::vector<std::string>* kinds = nullptr);

// Agents (part 9b): an entity with a `nav_agent` component walks the navmesh by itself once a script says where
// (api::navigation "move"): {"speed": 3.5, "acceleration": 8, "radius" and "height" (the navmesh's), "avoidance": true,
// "stopping_distance": 0.1, "turn": true (faces where it walks)}. It moves on the fixed step, keeps its height above the
// navmesh, and sends from its own entity: "arrived", "unreachable", "blocked" ({position}), and "nav_link" ({kind, id})
// as it takes a link. It moves the entity itself: not together with a character controller.
//
// Grid paths (part 9c): no navmesh needed. {"op": "grid_path", "map": <tilemap entity> or [ground, layers...], "from",
// "to" (world points [x, y, z], or "from_cell" / "to_cell" [x, y]), "diagonal": true} walks the cells of tilemaps (square,
// isometric, hexagonal) by their tilesets: the first map is the ground (an empty cell there can't be walked on); a cell
// can't be walked on if any map's tile there is "solid" or "blocked", and costs the most any of its tiles' "costs" say.
// The maps are read cell by cell together, so layers line up (same layout, cell size and place). Answers {"cells",
// "points" (cell centres in the world), "cost", "complete"}; grids are kept until a map's rows change.
class NavigationSystem final : public runtime::System {
public:
    // `tileset` finds a tileset's file by its id (for grid paths; without it, grid paths say they can't).
    using AssetFile = std::function<std::optional<std::filesystem::path>(const Guid&)>;
    explicit NavigationSystem(std::filesystem::path project_root, AssetFile tileset = {});
    ~NavigationSystem() override;
    [[nodiscard]] std::string_view name() const override { return "navigation"; }
    void attached(runtime::World& world) override;
    // At the first frame of each level (physics has made its bodies by then): the navmesh, cooked or baked; agents join.
    void update(runtime::World& world, double dt) override;
    void fixed_update(runtime::World& world, double fixed_dt) override;
    void entity_started(runtime::World& world, scene::Entity& entity) override;
    void entity_destroyed(runtime::World& world, const scene::Entity& entity) override;
    // The world's origin moved (9A part 2c, ADR-013): the navmesh and the crowd stay where they were made, and an
    // offset (how far the origin has moved since) is added to every point going in and taken off every point coming out.
    void origin_shifted(runtime::World&, math::Vec3 by) override { nav_offset_ = nav_offset_ + by; }

    [[nodiscard]] const nav::NavMesh* mesh() const noexcept { return mesh_.get(); }
    struct Stats {
        bool cooked = false;   // read from the cooked file (false: baked at the level's start)
        double baked_ms = 0;   // what baking took when it was baked here
        std::size_t tiles = 0, polygons = 0;
    };
    [[nodiscard]] const Stats& stats() const noexcept { return stats_; }

    [[nodiscard]] std::size_t agent_count() const noexcept { return agents_.size(); }

private:
    void prepare(runtime::World& world);
    void join(runtime::World& world, const Guid& entity);
    std::variant<asset::Json, std::string> answer(runtime::World& world, const asset::Json& request);

    std::variant<asset::Json, std::string> grid_path(runtime::World& world, const asset::Json& request);

    math::Vec3 nav_offset_{0, 0, 0};  // the navmesh's coordinates = positions + this (whole kilometres)
    [[nodiscard]] math::Vec3 to_nav(math::Vec3 p) const noexcept { return p + nav_offset_; }
    [[nodiscard]] math::Vec3 from_nav(math::Vec3 p) const noexcept { return p - nav_offset_; }

    std::filesystem::path root_;
    AssetFile tileset_file_;
    struct GridCache {
        std::uint64_t key = 0;
        nav::Grid grid;
    };
    std::map<std::string, GridCache> grids_;  // by the maps' ids
    std::optional<Guid> level_;  // the level the navmesh is for
    bool uses_navigation_ = false;
    std::unique_ptr<nav::NavMesh> mesh_;
    std::unique_ptr<nav::Crowd> crowd_;
    std::vector<std::string> link_kinds_;
    struct Agent {
        int index = -1;
        float height_above = 0.0f;  // the entity's height over the navmesh where it joined
        bool turn = true;
        nav::AgentState::Goal goal = nav::AgentState::Goal::Idle;
        std::optional<std::uint32_t> link;
    };
    std::map<Guid, Agent> agents_;   // ordered: the same order every run
    std::vector<Guid> waiting_;      // started before the navmesh was ready
    Stats stats_;
};

// Bakes the world's level's navmesh and writes it cooked (noor_cli bake-nav and build, the editor's Bake). Nothing if the
// level doesn't use navigation.
[[nodiscard]] Result<std::optional<nav::BakeStats>> cook_navigation(runtime::World& world, const std::filesystem::path& project_root);

} // namespace noor::game
