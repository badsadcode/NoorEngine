// Navigation meshes (gameplay foundations part 9a), from triangles made here: a floor with a wall (the path goes round
// its end, past the corners worked out by hand), an island that can't be reached (the path ends at the nearest edge),
// a slope too steep and a step too high (not walkable), a floor four tiles across (paths cross tiles), the same bake
// twice (the same bytes), and a cooked file read back (the same paths).
#include "noor/nav/navmesh.h"

#include <ostream>
#include <doctest/doctest.h>

#include <chrono>
#include <cmath>
#include <format>

using namespace noor;
using noor::math::Vec3;

namespace {

// A box's 12 triangles, front faces counter-clockwise seen from outside (glTF's and Jolt's way).
void box(nav::Geometry& g, Vec3 lo, Vec3 hi) {
    const auto base = static_cast<std::uint32_t>(g.positions.size());
    for (int i = 0; i < 8; ++i) g.positions.push_back({i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z});
    // Corners: bit 0 x, bit 1 y, bit 2 z.
    constexpr std::uint32_t faces[6][4] = {
        {2, 6, 7, 3},  // top (+y)
        {0, 1, 5, 4},  // bottom (-y)
        {1, 3, 7, 5},  // +x
        {0, 4, 6, 2},  // -x
        {4, 5, 7, 6},  // +z
        {0, 2, 3, 1},  // -z
    };
    for (const auto& f : faces) g.indices.insert(g.indices.end(), {base + f[0], base + f[1], base + f[2], base + f[0], base + f[2], base + f[3]});
}

// A ramp from (x0, 0) up to (x1, height) along x, as wide as z0..z1: its top face only.
void ramp(nav::Geometry& g, float x0, float x1, float z0, float z1, float height) {
    const auto base = static_cast<std::uint32_t>(g.positions.size());
    g.positions.insert(g.positions.end(), {{x0, 0, z0}, {x1, height, z0}, {x1, height, z1}, {x0, 0, z1}});
    g.indices.insert(g.indices.end(), {base, base + 2, base + 1, base, base + 3, base + 2});
}

float length(const std::vector<Vec3>& points) {
    float l = 0;
    for (std::size_t i = 1; i < points.size(); ++i) {
        const Vec3 d = points[i] - points[i - 1];
        l += std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    }
    return l;
}

float distance_xz(Vec3 a, Vec3 b) { return std::hypot(a.x - b.x, a.z - b.z); }

std::unique_ptr<nav::NavMesh> make(const nav::Geometry& g, nav::Settings s = {}) {
    auto baked = nav::bake(g, s);
    REQUIRE_MESSAGE(baked, (baked ? "" : baked.error().describe()));
    auto mesh = nav::NavMesh::create(*baked);
    REQUIRE_MESSAGE(mesh, (mesh ? "" : mesh.error().describe()));
    return std::move(*mesh);
}

std::string points(const std::vector<Vec3>& p) {
    std::string s;
    for (const auto& v : p) s += std::format("({:.2f}, {:.2f}, {:.2f}) ", v.x, v.y, v.z);
    return s;
}

} // namespace

TEST_CASE("navmesh: a path goes round a wall's end, past the corners worked out by hand") {
    nav::Geometry g;
    box(g, {-10, -0.2f, -10}, {10, 0, 10});  // the floor, its top at y 0
    box(g, {-0.5f, 0, -10}, {0.5f, 2, 6});   // a wall across it, open beyond z 6
    auto mesh = make(g);
    CHECK(mesh->polygon_count() > 0);
    const auto path = mesh->path({-5, 0, 0}, {5, 0, 0});
    REQUIRE(path);
    CAPTURE(points(path->points));
    CHECK(path->complete);
    REQUIRE(path->points.size() >= 3);
    CHECK(distance_xz(path->points.front(), {-5, 0, 0}) < 0.3f);
    CHECK(distance_xz(path->points.back(), {5, 0, 0}) < 0.3f);
    // By hand: the agent (0.4 m) keeps its radius from the wall, so the shortest way bends round the wall's end at
    // (-0.9, 6.4) and (0.9, 6.4) give or take a cell (0.2 m) and the outline's simplification.
    bool left = false, right = false;
    for (const auto& p : path->points) {
        left |= distance_xz(p, {-0.9f, 0, 6.4f}) < 0.5f;
        right |= distance_xz(p, {0.9f, 0, 6.4f}) < 0.5f;
        CHECK_FALSE((std::abs(p.x) < 0.5f && p.z < 6.0f));  // never through the wall
    }
    CHECK(left);
    CHECK(right);
    const float by_hand = std::hypot(4.1f, 6.4f) * 2 + 1.8f;  // to the near corner, across, down to the goal
    CHECK(length(path->points) == doctest::Approx(by_hand).epsilon(0.05));
}

TEST_CASE("navmesh: an island can't be reached, so the path ends at the nearest edge") {
    nav::Geometry g;
    box(g, {-10, -0.2f, -5}, {0, 0, 5});
    box(g, {3, -0.2f, -5}, {10, 0, 5});  // 3 m of nothing between
    auto mesh = make(g);
    const auto path = mesh->path({-5, 0, 0}, {6, 0, 0});
    REQUIRE(path);
    CHECK_FALSE(path->complete);
    REQUIRE_FALSE(path->points.empty());
    CHECK(path->points.back().x == doctest::Approx(-0.4f).epsilon(0.5));  // the near edge, less the agent's radius
    CHECK_FALSE(mesh->path({-5, 0, 0}, {-5, 50, 0}));                     // nowhere near the navmesh: no path at all
}

TEST_CASE("navmesh: too steep, or too high a step, isn't walkable") {
    nav::Geometry g;
    box(g, {-10, -0.2f, -10}, {10, 0, 10});
    ramp(g, 2, 3, -2, 2, 3);       // 72 degrees
    ramp(g, -8, -2, -2, 2, 1.5f);  // 14 degrees
    auto mesh = make(g);
    const auto steep = mesh->closest({2.9f, 2.6f, 0}, 0.3f);
    CHECK_FALSE((steep && steep->y > 1.0f));  // nothing up the steep one
    const auto gentle = mesh->closest({-3, 1.15f, 0}, 0.3f);
    REQUIRE(gentle);
    CHECK(gentle->y == doctest::Approx(1.25f).epsilon(0.15));

    nav::Geometry steps;
    box(steps, {-10, -0.2f, -10}, {10, 0, 10});
    box(steps, {2, 0, -2}, {5, 0.3f, 2});   // a step of 0.3 m: climbed (max_climb 0.4)
    box(steps, {-5, 0, -2}, {-2, 0.6f, 2}); // a step of 0.6 m: not
    auto stepped = make(steps);
    const auto low = stepped->path({8, 0, 0}, {3.5f, 0.3f, 0});
    REQUIRE(low);
    CHECK(low->complete);
    const auto high = stepped->path({-8, 0, 0}, {-3.5f, 0.6f, 0}, 0.3f);
    CHECK_FALSE((high && high->complete));
}

TEST_CASE("navmesh: a big floor in tiles, paths across them, the same bake twice, a cooked file read back") {
    nav::Geometry g;
    box(g, {-20, -0.2f, -20}, {20, 0, 20});
    box(g, {-1, 0, -1}, {1, 3, 1});  // a pillar in the middle
    nav::BakeStats stats;
    auto baked = nav::bake(g, {}, &stats);
    REQUIRE(baked);
    CHECK(baked->tiles_x == 4);  // 40 m in 12.8 m tiles
    CHECK(baked->tiles_z == 4);
    CHECK(stats.tiles == 16);
    MESSAGE(std::format("{} triangles: {} tiles, {} polygons in {:.1f} ms", stats.triangles, stats.tiles, stats.polygons, stats.ms));
    auto mesh = nav::NavMesh::create(*baked);
    REQUIRE(mesh);
    CHECK((*mesh)->tile_count() == 16);
    const auto path = (*mesh)->path({-18, 0, -18}, {18, 0, 18});
    REQUIRE(path);
    CHECK(path->complete);
    CHECK(length(path->points) == doctest::Approx(std::hypot(36.0f, 36.0f)).epsilon(0.03));  // round the pillar: barely longer
    {
        const auto t0 = std::chrono::steady_clock::now();
        int found = 0;
        for (int i = 0; i < 1000; ++i) found += (*mesh)->path({-18, 0, -18 + i * 0.03f}, {18, 0, 18 - i * 0.03f}).has_value();
        const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 1000.0;
        MESSAGE(std::format("a path across 16 tiles: {:.1f} µs (1000 of them)", us));
        CHECK(found == 1000);
    }

    auto again = nav::bake(g, {});
    REQUIRE(again);
    CHECK(nav::serialize(*again) == nav::serialize(*baked));
    CHECK(again->key == baked->key);
    nav::Settings bigger;
    bigger.agent_radius = 0.6f;
    CHECK(nav::bake_key(g, bigger) != baked->key);

    const auto bytes = nav::serialize(*baked);
    auto read = nav::deserialize(bytes, "test");
    REQUIRE(read);
    auto from_file = nav::NavMesh::create(*read);
    REQUIRE(from_file);
    const auto same = (*from_file)->path({-18, 0, -18}, {18, 0, 18});
    REQUIRE(same);
    CHECK(same->points.size() == path->points.size());
    CHECK(length(same->points) == length(path->points));
    CHECK_FALSE(nav::deserialize(std::vector<std::uint8_t>{'N', 'O', 'P', 'E'}, "junk"));

    CHECK_FALSE(nav::settings_from_json(asset::Json{{"agent_radius", -1}}));
    CHECK_FALSE(nav::settings_from_json(asset::Json{{"tile_size", 3}}));
    CHECK(nav::settings_from_json(asset::Json{{"agent_radius", 0.3}})->agent_radius == 0.3f);
    CHECK(nav::bake({}, {})->tiles.empty());  // nothing to walk on: no tiles, no error
}
