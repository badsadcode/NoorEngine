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
- **The origin follows the player.** At the start of a frame, if the player (or the camera) is more than 2,048 m from
  the origin along X or Z, the origin jumps to their place, snapped to 1,024 m. Everything moves with it in that one
  step: entities, physics bodies and characters (keeping their speed), particles, sounds still playing, running
  tweens, navigation (paths and agents carry on to the same places). It costs well under a millisecond. Heights stay
  the world's own: the origin moves horizontally only.
- **Scripts hear it**: the game-wide message `origin_shifted`, `{by = {x, y, z}, origin = {x, y, z}}`. A script that
  keeps a position (a vector) across frames moves it by `-by`, or keeps it absolute in the first place.

## In scripts

```lua
noor.on("origin_shifted", function(d)
    self.home = self.home - vector.create(d.by[1], d.by[2], d.by[3])  -- a position kept across frames
end)
```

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

**What you see is tied to the world**, not to the origin: water's waves, ripples and foam, cloud textures and their
shadows, rain and snow, the shadow map's texels and a pixel-snapped 2D camera all stay put when the origin moves.
(Ripples and foam take the origin modulo 16 km: their fine pattern changes once where the origin crosses a multiple of
16,384 m, nowhere else.)

**Component data that holds places in the world** is measured from the origin by the engine: a 2D follow camera's
`bounds`, a parallax layer's `anchor`, particles' collision planes given as a point, and timeline keys of a root
entity's `position` or of `world_position`.

## In the editor

The editor works anywhere: open a scene 40 km out and the Inspector shows `40000.37`, the gizmo moves things on the
world's grid (snapping to whole metres of the world, not of some nearby point), and saving writes back exactly what
you typed or what the file said. Inside, the editor measures from an origin near its camera, which follows it as you
fly about (by whole kilometres, without the view jumping); that's never an edit: nothing to undo, nothing to save.

For tools talking to the editor API (v35): positions of root entities are absolute, in double, everywhere: the scene
JSON, `set_transform`, `create`, `add_asset`, brush points, the viewport's events and `noor_viewport_world_to_screen`.

## Not yet

New entities from the Create menu appear at the world's zero, not where you're looking (far out, that's far away).
Particle previews outside Play and streaming (parts 4–5). A navmesh is used at the coordinates it was made in (a few millimetres of rounding 30 km
out, finer than its polygons); a level that starts with a different origin than when its navmesh was cooked bakes it
again as it starts (cells will fix that in part 4).
