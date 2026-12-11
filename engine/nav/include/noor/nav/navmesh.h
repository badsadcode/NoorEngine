#pragma once
// Navigation meshes (gameplay foundations part 9, ADR-042): where characters can walk, baked from the static world's
// triangles with Recast, and paths across it with Detour. Recast Navigation (zlib) stays behind this header: nothing
// else in the engine includes it.
//
// Baking cuts the world into square tiles (tile_size cells a side) and builds each on its own, so a big world (9A's
// streamed ones) is many small bakes, and a change rebuilds only the tiles it touches. The same triangles and settings
// always give the same bytes: a baked navmesh is cooked once (noor_cli, the editor) and checked by its key.

#include "noor/asset/json.h"
#include "noor/foundation/error.h"
#include "noor/foundation/math.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace noor::nav {

// What the navmesh is made for: the agent's size and how it moves, and how finely the world is sampled. Metres,
// degrees. A project's Settings/navigation.json (all optional) changes them.
struct Settings {
    float agent_radius = 0.4f;   // how far from walls and edges paths keep
    float agent_height = 1.8f;   // spaces lower than this aren't walkable
    float max_climb = 0.4f;      // steps up to this height are walked up
    float max_slope = 45.0f;     // steeper ground isn't walkable
    float cell_size = 0.2f;      // the sampling grid's cell, across (smaller: finer, slower to bake)
    float cell_height = 0.1f;    // and up
    int tile_size = 64;          // cells per tile side (64 x 0.2: 12.8 m tiles)
    float min_region_area = 2.0f;    // m²: walkable islands smaller than this are dropped
    float merge_region_area = 8.0f;  // m²: regions smaller than this are merged with a neighbour
    float edge_max_length = 12.0f;   // a polygon's edge is no longer than this
    float edge_max_error = 1.3f;     // cells: how far its outline may stray from the walkable area's
    float detail_sample_distance = 6.0f;  // cells: the height detail's sampling
    float detail_max_error = 1.0f;        // cells

    [[nodiscard]] asset::Json to_json() const;
};
// From JSON (missing fields keep their defaults); what's wrong, if something is.
[[nodiscard]] Result<Settings> settings_from_json(const asset::Json& j);

// The world to bake: triangles in world space (any winding: walkable means facing up; others are walls).
struct Geometry {
    std::vector<math::Vec3> positions;
    std::vector<std::uint32_t> indices;  // triangle list
};

struct Tile {
    int x = 0, z = 0;                   // its place in the grid of tiles
    std::vector<std::uint8_t> data;     // Detour's tile data
};

struct Baked {
    Settings settings;
    math::Vec3 origin{0, 0, 0};         // the grid's corner (min x, min y, min z of the world's bounds)
    float tile_world_size = 12.8f;      // metres a side
    int tiles_x = 0, tiles_z = 0;
    std::vector<Tile> tiles;            // only tiles with something walkable
    std::string key;                    // the geometry's and settings' hash: a cooked one is current if it matches
};

struct BakeStats {
    double ms = 0;
    std::size_t triangles = 0;  // input
    std::size_t tiles = 0, polygons = 0;
};

// A key for this geometry and these settings (SHA-256, hex): bakes with the same key are the same.
[[nodiscard]] std::string bake_key(const Geometry& geometry, const Settings& settings);
// Bakes the navmesh. Empty geometry gives a navmesh with no tiles (nothing is walkable), not an error.
[[nodiscard]] Result<Baked> bake(const Geometry& geometry, const Settings& settings, BakeStats* stats = nullptr);

// A cooked navmesh's file (.noornav): settings, grid, tiles, key.
[[nodiscard]] std::vector<std::uint8_t> serialize(const Baked& baked);
[[nodiscard]] Result<Baked> deserialize(std::span<const std::uint8_t> bytes, std::string_view source);

struct Path {
    std::vector<math::Vec3> points;  // from the start (moved onto the navmesh) to the goal, corners in between
    bool complete = false;           // false: the goal can't be reached; the points end as near to it as possible
};

// A baked navmesh, ready for questions.
class NavMesh {
public:
    [[nodiscard]] static Result<std::unique_ptr<NavMesh>> create(const Baked& baked);
    ~NavMesh();
    NavMesh(const NavMesh&) = delete;
    NavMesh& operator=(const NavMesh&) = delete;

    // The way from `from` to `to`, each first moved to the nearest point on the navmesh (within `reach` metres across
    // and twice that up and down). Nothing if either end has no navmesh near it.
    [[nodiscard]] std::optional<Path> path(math::Vec3 from, math::Vec3 to, float reach = 2.0f) const;
    // The nearest point on the navmesh, or nothing within `reach`.
    [[nodiscard]] std::optional<math::Vec3> closest(math::Vec3 point, float reach = 2.0f) const;
    [[nodiscard]] std::size_t tile_count() const;
    [[nodiscard]] std::size_t polygon_count() const;
    // The walkable surface as triangles (the polygons' detail meshes), for drawing it (the editor).
    [[nodiscard]] Geometry triangles() const;

private:
    NavMesh();
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace noor::nav
