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

## Making a level's navmesh

1. Add a **`navmesh` component** to any entity in the level (an empty one called "Navmesh" is tidy). Levels without one
   don't use navigation and pay nothing for it.
2. That's it: the navmesh is made from everything **static and solid** in the level: colliders on entities that don't
   move (no rigidbody, or a static one), terrain, scattered rocks and trunks. Dynamic bodies, characters and triggers
   aren't part of it.
3. **Cook it ahead** so the level starts at once: `noor_cli bake-nav <project>` (every level with a navmesh) or
   `noor_cli bake-nav <project> Scenes/Cave.noorscene`; `noor_cli build` does it for the game. A level whose cooked
   navmesh no longer matches (you moved a wall) is baked when it starts, with a warning saying how long it took.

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
level in a few milliseconds. A path across a simple floor of 16 tiles took about 2 µs; busier levels take longer (not
measured yet). Cooked, a level starts without baking at all.

## Not yet

Agents that walk by themselves, avoid each other and take jumps and ladders (9b); grid paths on tilemaps (9c); seeing
the navmesh in the editor and a Bake button (9d); rooms added while playing (part 8b) aren't in the navmesh until it's
baked with them; one agent size per level. How it's built: [ADR-042](../decisions/ADR-042-navigation.md).
