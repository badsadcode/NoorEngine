#pragma once
// Paths on grids (gameplay foundations part 9c): tilemaps, square, isometric (the same grid, drawn as diamonds) and
// hexagonal (pointy tops, odd rows shifted right by half a cell: game/tilemap.h's layout). A* over the cells, each with a
// cost to enter (or blocked), moving to neighbours: 4 or 8 on square grids (diagonals never cut a blocked corner), 6 on
// hexagonal ones. Ties are broken the same way every time, so the same grid gives the same path.

#include <cstdint>
#include <optional>
#include <vector>

namespace noor::nav {

struct GridCell {
    int x = 0, y = 0;
    bool operator==(const GridCell&) const = default;
};

struct Grid {
    enum class Shape : std::uint8_t { Square, Hexagonal } shape = Shape::Square;
    int width = 0, height = 0;
    // What entering each cell costs, cost[y * width + x]: 1 for plain ground, more for slow ground; a negative cost (or
    // a cell outside the grid) is blocked.
    std::vector<float> cost;

    [[nodiscard]] float at(int x, int y) const noexcept {
        return x < 0 || y < 0 || x >= width || y >= height ? -1.0f : cost[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
    }
};

struct GridOptions {
    bool diagonal = true;  // square grids: 8 neighbours (√2 a diagonal step) or 4
};

struct GridPath {
    std::vector<GridCell> cells;  // from the start to the goal (or as near as it gets), both included
    float cost = 0;               // what walking it costs
    bool complete = false;        // false: the goal can't be reached (or is blocked); the path ends nearest to it
};

// The cheapest way from `from` to `to`. Nothing if `from` itself is blocked or outside the grid.
[[nodiscard]] std::optional<GridPath> grid_path(const Grid& grid, GridCell from, GridCell to, const GridOptions& options = {});

} // namespace noor::nav
