# Navigation

Characters find their way round walls, up stairs and through doorways with a **navmesh**: the walkable surface of a
level, worked out from its colliders and terrain. Ask it for a path, and follow the path.

```lua
local points, complete = noor.nav.path(self.entity:position(), goal)   -- nil if an end is nowhere near the navmesh
if points then
    -- points[1] is where we are (on the navmesh), the last is the goal, corners between: walk from one to the next
end
local spot = noor.nav.closest(click_point)    -- the nearest walkable point, or nil
```

```csharp
var route = Nav.Path(Entity.Position, goal);   // null if an end is nowhere near the navmesh
if (route != null) { /* route.Points, route.Complete */ }
Vector3? spot = Nav.Closest(clickPoint);
```

`complete` is `false` when the goal can't be reached (it's on an island, behind a locked fence): the points then end
as close to it as the walker can get. Both take an optional **reach** (metres, default 2): how far an end may be from
the navmesh and still count.

## Grid paths: tilemaps (no navmesh)

Roguelikes, tactics games and top-down 2D games think in cells. Ask a **tilemap** the way, and it walks its cells by
what its tileset says of each tile. No navmesh, nothing to bake.

```lua
local maps = { noor.find("Ground"), noor.find("Props") }   -- the ground, then any layers over it (or one map alone)
local route = noor.nav.grid_path(maps, self.entity:position(), goal)   -- world points (vectors) or cells ({x, y})
if route then
    -- route.points: each cell's centre in the world, start to goal; route.cells: {{x, y}...}; route.cost; route.complete
end
noor.nav.grid_path(maps, {3, 7}, {15, 3}, { diagonal = false })   -- cell to cell, 4 neighbours
```

```csharp
var route = Nav.GridPath([ground, props], Entity.Position, goal);   // or cells: (3, 7), (15, 3); or one map
if (route != null) { /* route.Points, route.Cells, route.Cost, route.Complete */ }
```

What a cell costs comes from the tileset ([Tilemaps](../fx/TILEMAPS.md#the-tileset-noortileset)):

- **`solid`** tiles (walls) and **`blocked`** tiles (water, lava, a pit: nothing collides, but nobody walks there)
  can't be entered. Neither can a cell with no ground tile (the first map): there's nothing to stand on.
- **`costs`** make some tiles dearer to cross (`{"18": 3}`: marsh costs three steps), so paths go round them when
  that's cheaper, and through them when it isn't. Any other tile costs 1.
- With layers, a cell can't be entered if any layer's tile there can't, and costs the most any of them says. The maps
  are read cell by cell together, so they must line up (the same layout, cell size and place).

Square and isometric maps step to 8 neighbours (diagonals cost √2, and never cut the corner of a blocked cell; or 4 with
`diagonal = false`); hexagonal maps to their 6. The same map always gives the same path. If the goal can't be reached,
`complete` is `false` and the path ends at the reachable cell nearest it; if the start can't be walked on, the answer is
`nil`. Change a tile (`e:set_tile`, a door opening) and the next path knows: grids are kept until a map's rows change.

Characters aren't part of the map: paths go through cells where others stand. A game that minds marks those cells
itself (a "taken" layer of its own, or a check before each step). The Keep scenes in the tests are a whole example:
Sparky's Flooded Keep, where the way to the vault changes when the iron gate opens.

## Agents: walking by themselves

Give a character a **`nav_agent`** component (Inspector ▸ Add component ▸ Navigation ▸ Navigation agent), tell it
where to go, and it walks there: along the navmesh, slowing to arrive, steering round other agents, taking links.

```lua
local guard = noor.find("Guard")
noor.nav.move(guard, vector.create(12, 0, 4))           -- true, or false and why
guard:on("arrived", function(d) noor.log("there") end)
guard:on("nav_link", function(d) guard:play_animation(d.kind) end)   -- "jump", "ladder"...
noor.nav.stop(guard)
noor.nav.agent(guard).state                             -- "idle", "moving", "arrived", "unreachable", "blocked"
```

```csharp
var guard = Noor.Find("Guard")!;
Nav.Move(guard, new Vector3(12, 0, 4));
On(guard, "arrived", (d, _) => Log("there"));
var (state, velocity, link) = Nav.Agent(guard);
```

| `nav_agent` field | Default | |
|---|---|---|
| `speed` | 3.5 | m/s at most |
| `acceleration` | 8 | m/s² |
| `radius`, `height` | the navmesh's | its size, for keeping apart from others |
| `avoidance` | true | steers round other agents (off: walks through them) |
| `stopping_distance` | 0.1 | arrived this close to the destination |
| `turn` | true | faces where it walks (its -Z forward) |

**What it says** (messages from its own entity): `arrived`, `unreachable` (the destination can't be reached: it stops
as near as it gets), `blocked` (it hasn't got anywhere for 4 seconds: others standing in a tight spot round its goal,
which the crowd can't ask to step aside; pick another spot or try again), and `nav_link` with the link's `kind` as it
starts a jump or a climb. An agent stopped within its own width of a destination others crowd round counts as arrived.

Agents move on the fixed step (the same in every run, and in built games), keep the height above the navmesh they
started at (a capsule's middle stays a capsule's middle), and are moved by the navigation, not by physics: don't give
one a character controller too.

**Links**: a jump across a gap, a ladder, a drop. Put a **`nav_link`** component on an entity where it starts, with
`"end": [x, y, z]` (where it lands, in the entity's own space), `"kind": "jump"`, and optionally `"radius"` (0.5) and
`"both_ways"` (true). Paths and agents use it like any other step; agents say `nav_link` as they take it.

## Making a level's navmesh

1. Add a **`navmesh` component** to any entity in the level (an empty one called "Navmesh" is tidy). Levels without one
   don't use navigation and pay nothing for it.
2. That's it: the navmesh is made from everything **static and solid** in the level: colliders on entities that don't
   move (no rigidbody, or a static one), terrain, scattered rocks and trunks. Dynamic bodies, characters and triggers
   aren't part of it.
3. **Bake it** so the level starts at once. In the editor: select the entity, and press **Bake** on the Inspector's
   Navmesh card. It bakes the scene as it is now, saved or not, and writes it where games read it. Tick **Show
   navmesh** to see it in the viewport: see-through cyan where agents can walk (each polygon a slightly different
   shade), jumps and ladders as yellow lines. Walls hide it, as they hide the floor. From a terminal:
   `noor_cli bake-nav <project>` (every level with a navmesh) or `noor_cli bake-nav <project> Scenes/Cave.noorscene`;
   `noor_cli build` does it for the game.
4. A level whose baked navmesh no longer matches (you moved a wall) is baked again when it starts, with a warning
   saying how long it took. If a script asks for a path first, the bake happens inside that request; it counts as
   the engine's time, not the script's, so the endless-loop watchdog doesn't stop the script (part 10c). The editor doesn't notice that by itself yet: after moving walls or floors, press Bake
   again (the viewport shows the navmesh as last baked).

## Settings

The project's `Settings/navigation.json`, and any field on the `navmesh` component over it:

| Field | Default | |
|---|---|---|
| `agent_radius` | 0.4 | How far paths keep from walls and edges (m) |
| `agent_height` | 1.8 | Lower spaces aren't walkable (m) |
| `max_climb` | 0.4 | Steps up to this are walked up (m) |
| `max_slope` | 45 | Steeper ground isn't walkable (degrees) |
| `cell_size`, `cell_height` | 0.2, 0.1 | How finely the level is sampled (m): smaller is more exact and slower to bake |
| `tile_size` | 64 | Cells per tile side (12.8 m tiles by default) |
| `min_region_area`, `merge_region_area` | 2, 8 | m²: smaller walkable islands are dropped, small areas merged |

```json
{ "agent_radius": 0.3, "max_slope": 35 }
```

## Cost

On the test machine Hillside (157,782 triangles of terrain and trees) bakes in about 450 ms into 421 tiles; a small
level in a few milliseconds. A crowd of 100 agents crossing an open floor in two groups: a step 0.2 to 0.3 ms on average,
0.5 ms at worst; 94 arrived and 6 were blocked (boxed into pockets by agents already standing at their goals). A path across a simple floor of 16 tiles took about 2 µs; busier levels take longer (not
measured yet). Cooked, a level starts without baking at all. Grid paths: corner to corner across a
256 × 256 map with a quarter of its cells blocked, about 4 ms (366 cells; 3.6 and 4.0 ms in two runs); The Flooded Keep
(25 × 17) too quick to see in its frame. A game asking for many long paths at once can spread them over frames.

## Not yet

Grid paths that know where characters stand, or agents that walk grids by themselves (a script walks the points); the
editor telling you the navmesh is out of date, and baking in the background (a big level holds the editor for as long
as baking takes: about half a second for Hillside); rooms added while playing (part 8b) aren't in the navmesh until it's
baked with them; one agent size per level; agents moved by physics (a character controller walking a path: for now, a
script can follow `noor.nav.path`'s points); agents asking others to make way. How it's built: [ADR-042](../decisions/ADR-042-navigation.md).
