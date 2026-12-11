// A* on grids: grid.h says what and how.
#include "noor/nav/grid.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <queue>
#include <tuple>

namespace noor::nav {

namespace {

// Hexagonal cells (odd rows shifted right) as cube coordinates, for the distance between two of them.
struct Cube {
    int q, r, s;
};
Cube cube(GridCell c) {
    const int q = c.x - (c.y - (c.y & 1)) / 2;
    return {q, c.y, -q - c.y};
}
int hex_distance(GridCell a, GridCell b) {
    const Cube ca = cube(a), cb = cube(b);
    return std::max({std::abs(ca.q - cb.q), std::abs(ca.r - cb.r), std::abs(ca.s - cb.s)});
}

// The cheapest any step can be (cost 1): an estimate that never overshoots, so A* stays exact.
float estimate(const Grid& g, GridCell a, GridCell b, bool diagonal) {
    if (g.shape == Grid::Shape::Hexagonal) return static_cast<float>(hex_distance(a, b));
    const int dx = std::abs(a.x - b.x), dy = std::abs(a.y - b.y);
    if (!diagonal) return static_cast<float>(dx + dy);
    constexpr float kDiagonal = 1.41421356f;
    return static_cast<float>(std::max(dx, dy) - std::min(dx, dy)) + kDiagonal * static_cast<float>(std::min(dx, dy));
}

struct Step {
    int dx, dy;
    float length;
};

// A cell's neighbours, in a fixed order (the tie-breaker's other half).
int neighbours(const Grid& g, GridCell c, bool diagonal, Step* out) {
    int n = 0;
    if (g.shape == Grid::Shape::Hexagonal) {
        const bool odd = (c.y & 1) != 0;
        const int shift = odd ? 0 : -1;  // the rows above and below sit half a cell to the side
        const Step steps[6] = {{1, 0, 1}, {-1, 0, 1}, {shift, 1, 1}, {shift + 1, 1, 1}, {shift, -1, 1}, {shift + 1, -1, 1}};
        for (const auto& s : steps) out[n++] = s;
        return n;
    }
    const Step straight[4] = {{1, 0, 1}, {-1, 0, 1}, {0, 1, 1}, {0, -1, 1}};
    for (const auto& s : straight) out[n++] = s;
    if (!diagonal) return n;
    constexpr float kDiagonal = 1.41421356f;
    const Step diag[4] = {{1, 1, kDiagonal}, {-1, 1, kDiagonal}, {1, -1, kDiagonal}, {-1, -1, kDiagonal}};
    for (const auto& s : diag)
        // No cutting a corner: both cells beside the diagonal must be open.
        if (g.at(c.x + s.dx, c.y) >= 0 && g.at(c.x, c.y + s.dy) >= 0) out[n++] = s;
    return n;
}

} // namespace

std::optional<GridPath> grid_path(const Grid& g, GridCell from, GridCell to, const GridOptions& options) {
    if (g.width <= 0 || g.height <= 0 || g.cost.size() != static_cast<std::size_t>(g.width) * static_cast<std::size_t>(g.height)) return std::nullopt;
    if (g.at(from.x, from.y) < 0) return std::nullopt;
    const auto index = [&g](GridCell c) { return static_cast<std::size_t>(c.y) * static_cast<std::size_t>(g.width) + static_cast<std::size_t>(c.x); };
    const std::size_t cells = g.cost.size();
    std::vector<float> best(cells, INFINITY);
    std::vector<std::int64_t> came(cells, -1);
    std::vector<bool> closed(cells, false);
    // Open cells by (estimated total, estimate to the goal, the order they were found in): the same path every time.
    using Entry = std::tuple<float, float, std::uint64_t, int, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
    std::uint64_t order = 0;
    const bool goal_open = g.at(to.x, to.y) >= 0;
    best[index(from)] = 0;
    const float h0 = estimate(g, from, to, options.diagonal);
    open.emplace(h0, h0, order++, from.x, from.y);
    GridCell nearest = from;  // the reached cell nearest the goal (by the estimate), for a goal that can't be reached
    float nearest_h = h0, nearest_cost = 0;
    bool reached = false;
    Step steps[8];
    while (!open.empty()) {
        const auto [f, h, o, x, y] = open.top();
        open.pop();
        const GridCell c{x, y};
        const std::size_t ci = index(c);
        if (closed[ci]) continue;
        closed[ci] = true;
        if (h < nearest_h || (h == nearest_h && best[ci] < nearest_cost)) {
            nearest = c;
            nearest_h = h;
            nearest_cost = best[ci];
        }
        if (goal_open && c == to) {
            reached = true;
            break;
        }
        const int n = neighbours(g, c, options.diagonal, steps);
        for (int k = 0; k < n; ++k) {
            const GridCell nc{c.x + steps[k].dx, c.y + steps[k].dy};
            const float enter = g.at(nc.x, nc.y);
            if (enter < 0) continue;
            const std::size_t ni = index(nc);
            if (closed[ni]) continue;
            const float cost = best[ci] + enter * steps[k].length;
            if (cost >= best[ni]) continue;
            best[ni] = cost;
            came[ni] = static_cast<std::int64_t>(ci);
            const float nh = estimate(g, nc, to, options.diagonal);
            open.emplace(cost + nh, nh, order++, nc.x, nc.y);
        }
    }
    const GridCell end = reached ? to : nearest;
    GridPath path;
    path.complete = reached;
    path.cost = best[index(end)];
    for (std::int64_t i = static_cast<std::int64_t>(index(end)); i >= 0; i = came[static_cast<std::size_t>(i)])
        path.cells.push_back({static_cast<int>(static_cast<std::size_t>(i) % static_cast<std::size_t>(g.width)),
                              static_cast<int>(static_cast<std::size_t>(i) / static_cast<std::size_t>(g.width))});
    std::ranges::reverse(path.cells);
    return path;
}

} // namespace noor::nav
