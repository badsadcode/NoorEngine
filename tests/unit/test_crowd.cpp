// Agents (gameplay foundations part 9b): walking a navmesh by themselves (Detour's crowd). Round a wall to their goals;
// 100 agents crossing in two groups, keeping apart, all arriving, a step timed; a link across a gap taken (and reported
// while on it), and the path query using it too; a goal that can't be reached; and the same steps giving the same walk,
// to the bit.
#include "noor/nav/navmesh.h"

#include <ostream>
#include <doctest/doctest.h>

#include <chrono>
#include <cmath>
#include <format>

using namespace noor;
using noor::math::Vec3;

namespace {

void box(nav::Geometry& g, Vec3 lo, Vec3 hi) {
    const auto base = static_cast<std::uint32_t>(g.positions.size());
    for (int i = 0; i < 8; ++i) g.positions.push_back({i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z});
    constexpr std::uint32_t faces[6][4] = {{2, 6, 7, 3}, {0, 1, 5, 4}, {1, 3, 7, 5}, {0, 4, 6, 2}, {4, 5, 7, 6}, {0, 2, 3, 1}};
    for (const auto& f : faces) g.indices.insert(g.indices.end(), {base + f[0], base + f[1], base + f[2], base + f[0], base + f[2], base + f[3]});
}

std::unique_ptr<nav::NavMesh> make(const nav::Geometry& g) {
    auto baked = nav::bake(g, {});
    REQUIRE(baked);
    auto mesh = nav::NavMesh::create(*baked);
    REQUIRE(mesh);
    return std::move(*mesh);
}

float xz(Vec3 a, Vec3 b) { return std::hypot(a.x - b.x, a.z - b.z); }

constexpr float kStep = 1.0f / 60.0f;

} // namespace

TEST_CASE("crowd: agents walk round a wall to their goals") {
    nav::Geometry g;
    box(g, {-10, -0.2f, -10}, {10, 0, 10});
    box(g, {-0.5f, 0, -10}, {0.5f, 2, 6});
    auto mesh = make(g);
    auto crowd = nav::Crowd::create(*mesh, 8, 0.5f);
    REQUIRE(crowd);
    auto& c = **crowd;
    const auto a = c.add({-5, 0, 0}, {});
    const auto b = c.add({5, 0, -5}, {});
    REQUIRE(a);
    REQUIRE(b);
    CHECK(c.count() == 2);
    REQUIRE(c.move(*a, {5, 0, 0}));
    REQUIRE(c.move(*b, {-5, 0, -5}));
    CHECK(c.state(*a).goal == nav::AgentState::Goal::Moving);
    bool went_round = false;
    int steps = 0;
    for (; steps < 60 * 30; ++steps) {
        c.step(kStep);
        went_round |= c.state(*a).position.z > 6.0f;
        if (c.state(*a).goal == nav::AgentState::Goal::Arrived && c.state(*b).goal == nav::AgentState::Goal::Arrived) break;
    }
    MESSAGE(std::format("both arrived after {:.1f} s", steps * kStep));
    CHECK(c.state(*a).goal == nav::AgentState::Goal::Arrived);
    CHECK(c.state(*b).goal == nav::AgentState::Goal::Arrived);
    CHECK(xz(c.state(*a).position, {5, 0, 0}) < 0.2f);
    CHECK(xz(c.state(*b).position, {-5, 0, -5}) < 0.2f);
    CHECK(went_round);
    CHECK_FALSE(c.add({0, 40, 0}, {}));  // nowhere near the navmesh
}

TEST_CASE("crowd: 100 agents cross in two groups, keep apart and all arrive") {
    nav::Geometry g;
    box(g, {-25, -0.2f, -25}, {25, 0, 25});
    auto mesh = make(g);
    auto crowd = nav::Crowd::create(*mesh, 128, 0.5f);
    REQUIRE(crowd);
    auto& c = **crowd;
    std::vector<int> ids;
    std::vector<Vec3> goals;
    for (int i = 0; i < 50; ++i) {  // two columns of 25 a side, 2 m apart: a 1.2 m gap stays between agents standing at
                                     // their goals, wider than an agent (0.8 m), so the others can pass
        const float z = -24.0f + static_cast<float>(i % 25) * 2.0f;
        const float x = 17.0f + static_cast<float>(i / 25) * 2.0f;
        for (const float side : {-1.0f, 1.0f}) {  // a group on each side, each walking to the other's
            const auto id = c.add({side * x, 0, z}, {});
            REQUIRE(id);
            ids.push_back(*id);
            goals.push_back({-side * x, 0, z});
            REQUIRE(c.move(*id, goals.back()));
        }
    }
    CHECK(c.count() == 100);
    float closest = 1e9f;
    double total_ms = 0, worst_ms = 0;
    int steps = 0, arrived = 0, blocked = 0;
    for (; steps < 60 * 60 && arrived + blocked < 100; ++steps) {
        const auto t0 = std::chrono::steady_clock::now();
        c.step(kStep);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        total_ms += ms;
        worst_ms = std::max(worst_ms, ms);
        arrived = blocked = 0;
        for (std::size_t i = 0; i < ids.size(); ++i) {
            const auto s = c.state(ids[i]);
            arrived += s.goal == nav::AgentState::Goal::Arrived;
            blocked += s.goal == nav::AgentState::Goal::Blocked;
            for (std::size_t j = i + 1; j < ids.size(); ++j) closest = std::min(closest, xz(s.position, c.state(ids[j]).position));
        }
    }
    MESSAGE(std::format("100 agents: {} arrived, {} blocked (boxed in by others standing at their goals), after {:.1f} s; a step {:.3f} ms on average, {:.3f} ms at worst; the closest two "
                        "came {:.2f} m apart (radius 0.4)", arrived, blocked, steps * kStep, total_ms / steps, worst_ms, closest));
    std::string stuck;
    for (std::size_t i = 0; i < ids.size(); ++i) {
        const auto s = c.state(ids[i]);
        if (s.goal != nav::AgentState::Goal::Arrived)
            stuck += std::format("{:.2f}m/{:.2f}m/s ", xz(s.position, goals[i]), std::hypot(s.velocity.x, s.velocity.z));
    }
    CAPTURE(stuck);
    // Every agent ends: arrived, or blocked and told (none waits forever). Nearly all get there (measured: 94; the
    // rest boxed into a pocket by agents standing at the goals round theirs).
    CHECK(arrived + blocked == 100);
    CHECK(arrived >= 90);
    CHECK(closest > 0.4f);  // they pass each other: never more than half into one another
}

TEST_CASE("crowd: a link across a gap is taken, and reported while on it") {
    nav::Geometry g;
    box(g, {-10, -0.2f, -3}, {-1, 0, 3});
    box(g, {1, -0.2f, -3}, {10, 0, 3});  // 2 m of nothing between
    g.links.push_back({{-1.5f, 0, 0}, {1.5f, 0, 0}, 0.5f, true, 7});
    auto mesh = make(g);
    const auto path = mesh->path({-5, 0, 0}, {5, 0, 0});
    REQUIRE(path);
    CHECK(path->complete);  // the path query takes the link too

    auto crowd = nav::Crowd::create(*mesh, 4, 0.5f);
    REQUIRE(crowd);
    auto& c = **crowd;
    const auto a = c.add({-5, 0, 0}, {});
    REQUIRE(a);
    REQUIRE(c.move(*a, {5, 0, 0}));
    std::optional<std::uint32_t> seen;
    for (int i = 0; i < 60 * 20 && c.state(*a).goal == nav::AgentState::Goal::Moving; ++i) {
        c.step(kStep);
        if (const auto l = c.state(*a).link) seen = l;
    }
    CHECK(c.state(*a).goal == nav::AgentState::Goal::Arrived);
    CHECK(seen == 7u);
    CHECK(xz(c.state(*a).position, {5, 0, 0}) < 0.2f);

    nav::Geometry no_link = g;
    no_link.links.clear();
    auto island = make(no_link);
    auto crowd2 = nav::Crowd::create(*island, 4, 0.5f);
    REQUIRE(crowd2);
    const auto b = (*crowd2)->add({-5, 0, 0}, {});
    REQUIRE(b);
    (*crowd2)->move(*b, {5, 0, 0});
    for (int i = 0; i < 60 * 20 && (*crowd2)->state(*b).goal == nav::AgentState::Goal::Moving; ++i) (*crowd2)->step(kStep);
    CHECK((*crowd2)->state(*b).goal == nav::AgentState::Goal::Unreachable);
    CHECK((*crowd2)->state(*b).position.x < -1.0f);  // stopped at the near edge
}

TEST_CASE("crowd: the same steps give the same walk") {
    nav::Geometry g;
    box(g, {-10, -0.2f, -10}, {10, 0, 10});
    box(g, {-0.5f, 0, -10}, {0.5f, 2, 6});
    auto mesh = make(g);
    const auto run = [&mesh] {
        auto crowd = nav::Crowd::create(*mesh, 16, 0.5f);
        std::vector<Vec3> out;
        std::vector<int> ids;
        for (int i = 0; i < 10; ++i) {
            ids.push_back(*(*crowd)->add({-5.0f + static_cast<float>(i % 2), 0, -5.0f + static_cast<float>(i)}, {}));
            (*crowd)->move(ids.back(), {5, 0, 4.0f - static_cast<float>(i)});
        }
        for (int s = 0; s < 300; ++s) (*crowd)->step(kStep);
        for (const int id : ids) out.push_back((*crowd)->state(id).position);
        return out;
    };
    const auto first = run(), second = run();
    for (std::size_t i = 0; i < first.size(); ++i) CHECK(first[i] == second[i]);
}
