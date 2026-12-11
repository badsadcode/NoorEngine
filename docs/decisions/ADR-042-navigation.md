# ADR-042: Navigation, Recast/Detour behind our own API

**Status:** Accepted (Tom approved fetching Recast Navigation, 2026-12-11; part 9a builds on it)
**Date:** 2026-12-11

## Context
Gameplay foundations, part 9 ([plan](../milestones/M9_GAMEPLAY_PLAN.md)): characters need to find their way, round
walls and up stairs, in 3D and on tilemaps, and later across 9A's big streamed worlds. The plan named Recast/Detour as
"the standard and the safe choice", with the risk being baking time on Hillside-sized terrain, and asked for tiled
navmeshes from the start so 9A isn't blocked.

## Decision
1. **Recast Navigation 1.6.0** (zlib; Recast bakes, Detour answers questions, DetourCrowd will move agents in 9b),
   fetched hash-pinned, built static, behind `noor::nav` (`engine/nav`). Nothing else includes its headers, so it could
   be replaced without touching games. It's what Unity's and Unreal's navigation grew from; writing our own would be a
   research project with no gain.
2. **Tiled from the start**: the world is cut into square tiles (64 cells of 0.2 m: 12.8 m), each baked on its own and
   joined by Detour. Big worlds are many small bakes; a later change (rooms, generated content, 9A's streaming) can
   rebuild only the tiles it touches. **64-bit polygon references** (`DT_POLYREF64`), because tiles × polygons in a
   streamed world outgrow 32 bits.
3. **Baked from physics' static world**: every collider on a body that doesn't move, terrain tiles and scattered trunks,
   as Jolt has them (`PhysicsSystem::static_triangles`). What a character can stand on is what navigation walks on,
   with no second geometry loader to keep in step.
4. **Cooked ahead, checked by key**: `noor_cli bake-nav`, `noor_cli build` and the editor's Bake button (9d) write
   `.noor/cooked/nav/<scene id>.noornav`, keyed by a hash of the triangles and the settings. A level whose cooked
   navmesh still matches starts at once; one that doesn't (stale or missing) is baked as it starts, with a warning
   that says how long it took. Games never write to their own folder.
5. **Opt-in per level**: a `navmesh` component on any entity (its fields override the project's
   `Settings/navigation.json`). Levels without one gather nothing and bake nothing (Principle 0).
6. **One request for Lua and C#** (`runtime::api::navigation`: path, closest, info; rt API v22), like saves and levels.

## Consequences
- Paths go round walls, up steps up to `max_climb`, and not up slopes steeper than `max_slope`; a goal that can't be
  reached gives the nearest point, marked incomplete.
- Things that move (dynamic bodies, characters) aren't in the navmesh: agents avoid each other (9b), not crates.
- Rooms added while playing (8b) aren't in a level's navmesh until it's baked with them: rebuilding their tiles at run
  time comes with 9b or 9A.
- One agent size per level for now (several sizes: several navmeshes, later).
- Built games carry Recast's notice (`licenses/RecastNavigation-LICENSE.txt`, `CREDITS.txt`).

## Measured (2026-12-11)
Hillside (its terrain and scattered trees): 157,782 triangles baked into 421 tiles, 2,054 polygons in about 450 ms on
the test machine; `noor_cli bake-nav` for the scene, loading included, about 1.1 s. A floor with a wall: 3 ms.

## Alternatives
- **Our own grid A\***: fine for tilemaps (part 9c does exactly that), poor for 3D levels with slopes, steps and
  overhangs.
- **A navmesh from the render meshes**: they include things nobody walks on (leaves, decals) and miss invisible
  colliders; physics already has the truth.
- **Baking only at run time**: Hillside's 450 ms would be paid on every start; cooking ahead makes it free.
