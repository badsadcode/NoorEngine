// Grid paths (gameplay foundations part 9c), against answers worked out by hand on maps drawn as text: a wall with a gap
// (4 and 8 neighbours, no corner cut), slow ground worth going round and not, a goal that can't be reached (the nearest
// cell instead), hexagonal grids, the same path every time; and tilesets' "blocked" and "costs".
#include "noor/asset/tileset_asset.h"
#include "noor/nav/grid.h"

#include <ostream>
#include <doctest/doctest.h>

#include <chrono>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

using namespace noor;
using nav::GridCell;

namespace {

// A grid from rows drawn top row first: '#' blocked, '~' costs 5, anything else 1. 'S' and 'G' mark the start and the
// goal. Cell y counts up from the bottom row, as tilemaps do.
struct Drawn {
    nav::Grid grid;
    GridCell start, goal;
};
Drawn draw(std::vector<std::string> rows, nav::Grid::Shape shape = nav::Grid::Shape::Square) {
    Drawn d;
    d.grid.shape = shape;
    d.grid.height = static_cast<int>(rows.size());
    d.grid.width = static_cast<int>(rows[0].size());
    d.grid.cost.assign(static_cast<std::size_t>(d.grid.width * d.grid.height), 1.0f);
    for (int r = 0; r < d.grid.height; ++r)
        for (int x = 0; x < d.grid.width; ++x) {
            const int y = d.grid.height - 1 - r;
            const char ch = rows[static_cast<std::size_t>(r)][static_cast<std::size_t>(x)];
            float& c = d.grid.cost[static_cast<std::size_t>(y * d.grid.width + x)];
            if (ch == '#') c = -1;
            if (ch == '~') c = 5;
            if (ch == 'S') d.start = {x, y};
            if (ch == 'G') d.goal = {x, y};
        }
    return d;
}

bool neighbours(GridCell a, GridCell b) { return std::abs(a.x - b.x) <= 1 && std::abs(a.y - b.y) <= 1 && !(a == b); }

} // namespace

TEST_CASE("grid paths: round a wall through its gap, by hand") {
    const auto d = draw({
        "#########",
        "#S..#..G#",
        "#...#...#",
        "#.......#",
        "#########",
    });
    // 4 neighbours: down 2, right 6, up 2 = 10 steps.
    const auto four = nav::grid_path(d.grid, d.start, d.goal, {.diagonal = false});
    REQUIRE(four);
    CHECK(four->complete);
    CHECK(four->cost == doctest::Approx(10.0f));
    CHECK(four->cells.size() == 11);
    CHECK(four->cells.front() == d.start);
    CHECK(four->cells.back() == d.goal);
    // 8 neighbours, never cutting the wall's corner: two diagonals down to the gap, two steps along it (the diagonal past
    // the wall's foot would cut its corner), two diagonals up: 2 + 4 x 1.414 = 7.657.
    const auto eight = nav::grid_path(d.grid, d.start, d.goal);
    REQUIRE(eight);
    CHECK(eight->cost == doctest::Approx(2.0f + 4.0f * std::sqrt(2.0f)));
    for (std::size_t i = 1; i < eight->cells.size(); ++i) {
        CHECK(neighbours(eight->cells[i - 1], eight->cells[i]));
        CHECK(d.grid.at(eight->cells[i].x, eight->cells[i].y) >= 0);
    }
    // The same grid, the same path: every time.
    const auto again = nav::grid_path(d.grid, d.start, d.goal);
    CHECK(again->cells == eight->cells);
}

TEST_CASE("grid paths: slow ground is crossed when going round costs more, and not when it costs less") {
    // One mud row (5 a step) with a gap far to the right: across it costs 5 + 1 = 6, round it 9 + 2 + 9 = 20.
    const auto cross = draw({
        "############",
        "#S.........#",
        "#~~~~~~~~~.#",
        "#G.........#",
        "############",
    });
    const auto across = nav::grid_path(cross.grid, cross.start, cross.goal, {.diagonal = false});
    REQUIRE(across);
    CHECK(across->cost == doctest::Approx(6.0f));
    CHECK(across->cells.size() == 3);  // straight through the mud
    // Three mud rows with a gap near by: across costs 3 x 5 + 1 = 16, round it 4 + 4 + 4 = 12.
    const auto detour = draw({
        "#######",
        "#S....#",
        "#~~~~.#",
        "#~~~~.#",
        "#~~~~.#",
        "#G....#",
        "#######",
    });
    const auto round = nav::grid_path(detour.grid, detour.start, detour.goal, {.diagonal = false});
    REQUIRE(round);
    CHECK(round->cost == doctest::Approx(12.0f));
    for (const auto& c : round->cells) CHECK(detour.grid.at(c.x, c.y) == 1.0f);  // none of it in the mud
}

TEST_CASE("grid paths: a goal that can't be reached gives the nearest cell") {
    const auto d = draw({
        "#########",
        "#S..#...#",
        "#...#.G.#",
        "#...#...#",
        "#########",
    });
    const auto p = nav::grid_path(d.grid, d.start, d.goal);
    REQUIRE(p);
    CHECK_FALSE(p->complete);
    CHECK(p->cells.back().x == 3);  // against the wall, as near as it gets
    CHECK_FALSE(nav::grid_path(d.grid, {0, 0}, d.goal));  // starting inside a wall: no path at all
}

TEST_CASE("grid paths: hexagonal grids, six neighbours") {
    // Odd rows shifted right half a cell. Along a row: one step a cell.
    nav::Grid open{nav::Grid::Shape::Hexagonal, 6, 5, std::vector<float>(30, 1.0f)};
    const auto row = nav::grid_path(open, {0, 2}, {5, 2});
    REQUIRE(row);
    CHECK(row->cost == doctest::Approx(5.0f));
    // Up two rows and across: (0, 0) to (1, 2) is 2 steps (up-right, then up-left... the cube distance); to (2, 4): 4.
    CHECK(nav::grid_path(open, {0, 0}, {1, 2})->cost == doctest::Approx(2.0f));
    CHECK(nav::grid_path(open, {0, 0}, {2, 4})->cost == doctest::Approx(4.0f));
    // A wall down the middle with a gap at the top: round it.
    auto walled = open;
    for (int y = 0; y < 4; ++y) walled.cost[static_cast<std::size_t>(y * 6 + 3)] = -1;
    const auto round = nav::grid_path(walled, {0, 0}, {5, 0});
    REQUIRE(round);
    CHECK(round->complete);
    CHECK(round->cost > 5.0f);
    for (const auto& c : round->cells) CHECK(walled.at(c.x, c.y) >= 0);
}

TEST_CASE("grid paths: tilesets say what's blocked and what costs more") {
    auto t = asset::parse_tileset(asset::Json{{"noor_tileset", 1}, {"solid", {20}}, {"blocked", {40, 60}}, {"costs", {{"2", 3}}}});
    REQUIRE(t);
    CHECK(t->blocked == std::set<int>{40, 60});
    CHECK(t->costs.at(2) == 3.0f);
    const auto j = asset::tileset_file_json(*t);
    CHECK(j["blocked"] == asset::Json::array({40, 60}));
    CHECK(j["costs"]["2"] == 3.0f);
    CHECK_FALSE(asset::parse_tileset(asset::Json{{"noor_tileset", 1}, {"costs", {{"2", 0.5}}}}));  // cheaper than plain ground: no
    CHECK_FALSE(asset::tileset_file_json(*asset::parse_tileset(asset::Json{{"noor_tileset", 1}})).contains("blocked"));
}

TEST_CASE("grid paths: what a big map costs") {
    // 256 x 256 (Tilemap_Big's size), a quarter of the cells blocked at random (the same every run), corner to corner.
    nav::Grid g{nav::Grid::Shape::Square, 256, 256, std::vector<float>(256 * 256, 1.0f)};
    std::uint32_t seed = 12345;
    for (auto& c : g.cost) {
        seed = seed * 1664525u + 1013904223u;
        if ((seed >> 24) < 64) c = -1;
    }
    g.cost.front() = g.cost.back() = 1;
    const auto start = std::chrono::steady_clock::now();
    constexpr int kRuns = 20;
    std::optional<nav::GridPath> p;
    for (int i = 0; i < kRuns; ++i) p = nav::grid_path(g, {0, 0}, {255, 255});
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / kRuns;
    REQUIRE(p);
    MESSAGE("256 x 256, a quarter blocked, corner to corner: " << ms << " ms a path, " << p->cells.size() << " cells, complete "
                                                                << p->complete);
    CHECK(ms < 100.0);  // not a budget: a guard against something gone badly wrong (measured in the docs)
}
