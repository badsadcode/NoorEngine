"""The Flooded Keep: grid paths (gameplay foundations part 9c) on Sparky's Ashen Depths tiles.

    python tools/samples/make_flooded_keep.py

Reads art/ashen_depths/tiles (Sparky's pack: the 16 x 16 atlas, tile-index.json, demo-map.json) and writes into
tests/data/ui_project:
  Assets/AshenDepths/ashen-depths-16x16.png, .noorsprite   the atlas, 20 x 10 tiles of 1 m
  Assets/AshenDepths/ashen-depths.noortileset              what's walkable, from the index's suggested flags:
        walls (block + opaque) solid; anything else that blocks (water, lava, acid, the void, props) blocked;
        slow tiles (marsh, shallow water, webs) cost 3; walkable hazards (traps) cost 6
  Scenes/Keep.noorscene, Keep_CSharp.noorscene             the demo map: a Ground tilemap (terrain), a Props tilemap
        over it (objects that aren't actors), the actors as sprites, and a Director (Keep.luau / CsKeep.cs); off to
        the side, a small isometric yard and a hexagonal patch with a wall each, and markers where their paths go

Then works the answers out its own way (Dijkstra in Python, not the engine's A*) for tests/nav_check.cmake: the cleric
in the smelter to the spider in the vault, with the iron gate shut (the long way, by the ladders and the chapel)
and then open (through the gate); and the costs across the yard and the patch.
"""
import hashlib
import heapq
import json
import math
import pathlib
import shutil
import uuid

REPO = pathlib.Path(__file__).resolve().parents[2]
ART = REPO / "art" / "ashen_depths" / "tiles"
ROOT = REPO / "tests" / "data" / "ui_project"
NS = uuid.UUID("9c0d0000-0000-4000-8000-0000000000c9")
DIR = "Assets/AshenDepths"


def gid(name):
    return str(uuid.uuid5(NS, name))


def write_json(path, data):
    path.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8", newline="\n")


def meta(path, guid, importer, settings):
    sha = hashlib.sha256(path.read_bytes()).hexdigest()
    write_json(path.with_name(path.name + ".noormeta"),
               {"guid": guid, "importer": importer, "noor_meta": 1, "settings": settings, "source_sha256": sha})


def entity(name, position, components):
    return {"id": gid(name), "name": name, "layer": "default", "tags": [], "parent": None,
            "transform": {"position": list(position), "rotation": [0, 0, 0, 1], "scale": [1, 1, 1]},
            "components": components}


index = json.loads((ART / "tile-index.json").read_text(encoding="utf-8"))
tiles = index["tiles"]
by_name = {t["name"]: t for t in tiles}
demo = json.loads((ART / "demo-map.json").read_text(encoding="utf-8"))
W, H = demo["width"], demo["height"]

# The atlas and its sheet.
folder = ROOT / DIR
folder.mkdir(parents=True, exist_ok=True)
png = folder / "ashen-depths-16x16.png"
shutil.copyfile(ART / "ashen-depths-16x16.png", png)
meta(png, gid("atlas png"), "texture", {"kind": "color", "max_size": 4096, "mips": False, "normal_convention": "opengl"})
sheet = folder / "ashen-depths-16x16.noorsprite"
write_json(sheet, {"noor_sprite": 1, "name": "ashen-depths", "texture": gid("atlas png"),
                   "grid": {"columns": 20, "rows": 10, "margin": 0, "spacing": 0}, "pivot": [0.5, 0.5],
                   "pixels_per_metre": 16, "filter": "nearest", "animations": {}})
meta(sheet, gid("atlas sheet"), "sprite", {})

# The tileset, from the index's suggested flags.
solid, blocked, costs = [], [], {}
for t in tiles:
    f = set(t["suggested_flags"])
    if "block" in f and "opaque" in f:
        solid.append(t["id"])
    elif "block" in f:
        blocked.append(t["id"])
    elif "slow" in f:
        costs[str(t["id"])] = 3
    elif "hazard" in f:
        costs[str(t["id"])] = 6
tileset = folder / "ashen-depths.noortileset"
write_json(tileset, {"noor_tileset": 1, "name": "Ashen Depths", "sheet": gid("atlas sheet"), "solid": solid,
                     "one_way": [], "blocked": blocked, "costs": costs})
meta(tileset, gid("tileset"), "tileset", {})

# The map: demo-map.json's rows are top row first, as tilemaps' are; cell (x, y) counts y up from the bottom row.
objects = {(o["column"], o["row"]): o["name"] for o in demo["objects"]}
ground = [[-1 if n is None else by_name[n]["id"] for n in row] for row in demo["terrain"]]
props = [[-1] * W for _ in range(H)]
actors = []
for (c, r), name in objects.items():
    if by_name[name]["layer"] == "actor":
        actors.append((name, c, r))
    else:
        props[r][c] = by_name[name]["id"]


def rows(grid):
    return [" ".join("." if v < 0 else str(v) for v in row) for row in grid]


ORIGIN = (-12.0, -8.0, 0.0)  # the map's cell (0, 0): the map's middle at the world's origin


def cell_of(c, r):
    return c, H - 1 - r


def world_of(c, r):
    x, y = cell_of(c, r)
    return [ORIGIN[0] + x, ORIGIN[1] + y]


SMALL = (6, 6)  # the small maps' width and height
FLOOR, WALL = by_name["slate-floor"]["id"], by_name["wall-isolated"]["id"]
SMALL_MAPS = [
    # name, layout, cell, where, wall cells, (start, goal)
    ("Yard", "isometric", (2, 1), (40, 0, 0), [(3, y) for y in range(5)], ((0, 0), (5, 0))),
    ("Hexes", "hexagonal", (1, 1), (60, 0, 0), [(3, y) for y in range(5)], ((0, 0), (5, 0))),
]


def small_rows(walls):
    w, h = SMALL
    return [" ".join(str(WALL if (x, y) in walls else FLOOR) for x in range(w)) for y in reversed(range(h))]


def centre(layout, cell, x, y):
    if layout == "isometric":
        return (x - y) * cell[0] / 2, (x + y) * cell[1] / 2
    if layout == "hexagonal":
        return (x + (0.5 if y % 2 else 0)) * cell[0], y * cell[1] * 0.75
    return x * cell[0], y * cell[1]


def scene(name, script):
    ents = [
        entity("Camera", (0, 0, 20), {"camera": {"projection": "orthographic", "height": 18, "near": 0.1, "far": 60, "ev100": 14}}),
        entity("Sun", (0, 0, 30), {"light": {"type": "directional", "color": "#FFFFFF", "illuminance": 90000, "shadows": False}}),
        entity("Ground", ORIGIN, {"tilemap": {"tileset": gid("tileset"), "rows": rows(ground), "unlit": True, "collision": False}}),
        entity("Props", (ORIGIN[0], ORIGIN[1], 0.05),
               {"tilemap": {"tileset": gid("tileset"), "rows": rows(props), "unlit": True, "collision": False}}),
    ]
    for actor, c, r in sorted(actors):
        label = "Cleric" if actor == "hero-cleric" else actor.title().replace("-", "")
        x, y = world_of(c, r)
        ents.append(entity(f"{label}", (x, y, 0.1),
                           {"sprite": {"sheet": gid("atlas sheet"), "frame": by_name[actor]["id"], "billboard": "none",
                                       "cast_shadows": False, "unlit": True}}))
    # Off to the side (out of the camera's view): a small isometric yard and a hexagonal patch, each with a wall to go
    # round, and markers where their paths start and end (asked by world points, so cells and points are both tried).
    for map_name, layout, cell, at, walls, ends in SMALL_MAPS:
        ents.append(entity(map_name, at, {"tilemap": {"tileset": gid("tileset"), "layout": layout, "cell": list(cell),
                                                       "rows": small_rows(walls), "unlit": True, "collision": False}}))
        for marker, (x, y) in zip(("Start", "Goal"), ends):
            cx, cy = centre(layout, cell, x, y)
            ents.append(entity(map_name + marker, (at[0] + cx, at[1] + cy, 0), {}))
    ents.append(entity("Director", (0, 0, 0), {"script": {"file": script}}))
    for e in ents:  # the C# scene's entities are its own
        if name.endswith("_CSharp"):
            e["id"] = gid(name + " " + e["name"])
    write_json(ROOT / "Scenes" / f"{name}.noorscene", {"noor_scene": 2, "id": gid("scene " + name), "name": name, "entities": ents})


scene("Keep", "Scripts/Keep.luau")
scene("Keep_CSharp", "Scripts/CsKeep.cs")

# The answers, worked out apart from the engine: Dijkstra over the same cells, 8 neighbours, no corner cut.
SOLID, BLOCKED, COSTS = set(solid), set(blocked), {int(k): v for k, v in costs.items()}


def cost_at(grid_g, grid_p, x, y):
    if not (0 <= x < W and 0 <= y < H):
        return -1
    r = H - 1 - y
    g, p = grid_g[r][x], grid_p[r][x]
    if g < 0:
        return -1
    c = 1
    for t in (g, p):
        if t < 0:
            continue
        if t in SOLID or t in BLOCKED:
            return -1
        c = max(c, COSTS.get(t, 1))
    return c


def dijkstra(grid_p, start, goal):
    best = {start: 0.0}
    came = {}
    q = [(0.0, start)]
    while q:
        d, c = heapq.heappop(q)
        if c == goal:
            break
        if d > best[c]:
            continue
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                if dx == dy == 0:
                    continue
                n = (c[0] + dx, c[1] + dy)
                enter = cost_at(ground, grid_p, *n)
                if enter < 0:
                    continue
                if dx and dy and (cost_at(ground, grid_p, c[0] + dx, c[1]) < 0 or cost_at(ground, grid_p, c[0], c[1] + dy) < 0):
                    continue
                nd = d + enter * (math.sqrt(2) if dx and dy else 1)
                if nd < best.get(n, math.inf) - 1e-9:
                    best[n] = nd
                    came[n] = c
                    heapq.heappush(q, (nd, n))
    path = [goal]
    while path[-1] != start:
        path.append(came[path[-1]])
    return best[goal], path[::-1]


cleric = next((c, r) for a, c, r in actors if a == "hero-cleric")
spider = next((c, r) for a, c, r in actors if a == "spider")
gate = next(k for k, v in objects.items() if v == "gate-iron")
web = next(k for k, v in objects.items() if v == "web")
ladders = {cell_of(*k) for k, v in objects.items() if v == "ladder"}
start, goal, gate_cell = cell_of(*cleric), cell_of(*spider), cell_of(*gate)
shut_cost, shut = dijkstra(props, start, goal)
opened = [row[:] for row in props]
opened[gate[1]][gate[0]] = by_name["door-open"]["id"]
open_cost, through = dijkstra(opened, start, goal)
wet = {cell_of(c, r) for r, row in enumerate(demo["terrain"]) for c, n in enumerate(row) if n and n.startswith(("water", "lava"))
       and n not in ("water-shallow", "bridge-wood")}
print(f"cleric {start}, spider {goal}, gate {gate_cell}, web {cell_of(*web)}")
print(f"gate shut: {len(shut) - 1} steps, cost {shut_cost:.2f}, by a ladder {bool(ladders & set(shut))}, dry {not (wet & set(shut))}")
print(f"gate open: {len(through) - 1} steps, cost {open_cost:.2f}, through the gate {gate_cell in through}, "
      f"round the web {cell_of(*web) not in through}")


def small_path(layout, walls, start, goal):
    """Dijkstra on a small map: 8 neighbours (no corner cut) for isometric, 6 for hexagonal (odd rows shifted right)."""
    w, h = SMALL
    open_ = lambda c: 0 <= c[0] < w and 0 <= c[1] < h and c not in walls
    def steps(c):
        x, y = c
        if layout == "hexagonal":
            side = [(x, y - 1), (x + 1, y - 1), (x, y + 1), (x + 1, y + 1)] if y % 2 else \
                   [(x - 1, y - 1), (x, y - 1), (x - 1, y + 1), (x, y + 1)]
            return [(n, 1.0) for n in [(x - 1, y), (x + 1, y)] + side]
        out = []
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                if (dx or dy) and not (dx and dy and (not open_((x + dx, y)) or not open_((x, y + dy)))):
                    out.append(((x + dx, y + dy), math.sqrt(2) if dx and dy else 1.0))
        return out
    best, q = {start: 0.0}, [(0.0, start)]
    while q:
        d, c = heapq.heappop(q)
        if d > best[c]:
            continue
        for n, step in steps(c):
            if open_(n) and d + step < best.get(n, math.inf) - 1e-9:
                best[n] = d + step
                heapq.heappush(q, (d + step, n))
    return best[goal]


for map_name, layout, cell, at, walls, (a, b) in SMALL_MAPS:
    print(f"{map_name} ({layout}): cost {small_path(layout, set(walls), a, b):.2f}")
