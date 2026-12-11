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

// A way the navmesh's walking can't find by itself (part 9b): a jump across a gap, a ladder, a drop. Agents use it like
// any other step on a path, and say when they're on it (to play a jump or a climb).
struct Link {
    math::Vec3 start{0, 0, 0}, end{0, 0, 0};  // world space, each near the navmesh (within `radius`)
    float radius = 0.5f;                      // how near its ends must be to the walkable surface
    bool both_ways = true;
    std::uint32_t id = 0;                     // the caller's own number for it (agents report it)
};

// The world to bake: triangles in world space, front faces counter-clockwise seen from outside (glTF's and Jolt's way):
// walkable is facing up. And the links.
struct Geometry {
    std::vector<math::Vec3> positions;
    std::vector<std::uint32_t> indices;  // triangle list
    std::vector<Link> links;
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
    // The walkable surface as triangles (the polygons' detail meshes), and its links (ids in the order they're stored),
    // for drawing it (the editor). `polygon`: each triangle's polygon, numbered across the navmesh.
    [[nodiscard]] Geometry triangles(std::vector<std::uint32_t>* polygon = nullptr) const;

private:
    friend class Crowd;
    NavMesh();
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// Agents walking a navmesh by themselves (part 9b; Detour's crowd): each follows its path, slows to arrive, steers round
// the others, and takes links. Step it at a fixed rate (the game's fixed step) and the same steps give the same walk.
struct AgentParams {
    float radius = 0.4f;
    float height = 1.8f;
    float speed = 3.5f;          // m/s at most
    float acceleration = 8.0f;   // m/s²
    bool avoidance = true;       // steers round other agents (off: walks through them)
    float stopping_distance = 0.1f;  // arrived when this close to the destination (or stopped within `radius` of it:
                                     // others standing round the spot keep it from the exact point)
    float blocked_after = 4.0f;      // seconds without getting anywhere before it's blocked
};

struct AgentState {
    // Blocked: hasn't got anywhere (half a metre) for `blocked_after` seconds: others standing in its way in a tight
    // spot (the crowd can't ask them to step aside). It stops; a script can pick another spot or try again.
    enum class Goal : std::uint8_t { Idle, Moving, Arrived, Unreachable, Blocked } goal = Goal::Idle;
    math::Vec3 position{0, 0, 0};
    math::Vec3 velocity{0, 0, 0};
    std::optional<std::uint32_t> link;  // on a link now: its id
};

class Crowd {
public:
    // Up to `max_agents` agents no wider than `max_radius` on `mesh` (which must outlive the crowd).
    [[nodiscard]] static Result<std::unique_ptr<Crowd>> create(const NavMesh& mesh, int max_agents, float max_radius);
    ~Crowd();
    Crowd(const Crowd&) = delete;
    Crowd& operator=(const Crowd&) = delete;

    // A new agent at `position` (moved onto the navmesh): its index, or nothing if it's nowhere near it or there's no room.
    [[nodiscard]] std::optional<int> add(math::Vec3 position, const AgentParams& params);
    void remove(int agent);
    // Walks to `destination` (the nearest navmesh point to it). False if it's nowhere near the navmesh.
    bool move(int agent, math::Vec3 destination);
    void stop(int agent);
    void step(float dt);
    [[nodiscard]] AgentState state(int agent) const;
    [[nodiscard]] int count() const;

private:
    Crowd();
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace noor::nav
