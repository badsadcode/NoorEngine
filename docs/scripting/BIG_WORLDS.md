# Big worlds: positions far from the start

Positions in a game are 32-bit floats. Near the start of a world that's precise to a hair; 30 km out a float can only
say "here" in steps of 2 mm, and things close to the camera visibly wobble
([ADR-013](../decisions/ADR-013-world-coordinates.md) has the measurements). So NoorEngine measures positions from a
**world origin** that is kept near the player.

**If your game stays within 2 km of its start, none of this concerns you.** The origin is (0, 0, 0), positions are
what they always were, and nothing on this page costs anything.

## What happens

- A level whose player (the root entity tagged `player`), or else its first camera, is more than 2,048 m from the
  world's zero starts with its **origin** there, snapped to whole kilometres (1,024 m). Positions in scripts, physics
  and rendering are then measured from it: small numbers, full precision.
- **Files always hold absolute positions** (in double precision): scenes, prefabs placed in them, saved games. An entity
  nobody moved is written back exactly as it was read, whatever the origin was meanwhile.
- *Coming in 9A part 2c:* the origin follows the player as they travel, jumping by a kilometre at a time; scripts will
  hear `origin_shifted`.

## In scripts

Positions (`vector`, `Vector3`) are measured from the origin, as always. For a place that must stay put whatever the
origin does (a quest marker 40 km away, a waypoint in a script's params), use **absolute positions**, which are
doubles: plain numbers in Lua, `Vector3d` in C#.

```lua
local x, y, z = noor.origin()                     -- where the floats' (0, 0, 0) is in the world
local ax, ay, az = self.entity:absolute_position() -- where it really is
local here = noor.to_local(30000.5, 4, -45000.5)  -- an absolute place as a position (vector)
local x2, y2, z2 = noor.to_absolute(here)          -- and back
```

```csharp
Vector3d origin = World.Origin;
Vector3d where = Entity.AbsolutePosition;
Vector3 here = World.ToLocal(new Vector3d(30000.5, 4, -45000.5));
Vector3d back = World.ToAbsolute(here);
```

A script whose params hold places in the world should turn them into positions with `noor.to_local` / `World.ToLocal`
(the far-world test's camera does: `tests/data/far_world/Scripts/Orbit.luau`).

## Not yet

The origin following the player (9A part 2c), the editor far from the start (2d), streaming (parts 4–5).
