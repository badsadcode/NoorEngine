# NoorEngine Devlog #105 — The way round

**Date:** 2026-12-11
**Build / commit:** Gameplay foundations, part 9a: navmeshes and paths

## This week we actually did

**Characters can find their way now.** Ask for the way from here to there, and you get it: round the wall, up the
steps, not up the cliff.

```lua
local points, complete = noor.nav.path(self.entity:position(), goal)
```

- **A navmesh**: the floor of a level that can be walked on, worked out from what's solid and doesn't move (walls,
  floors, terrain, the rocks and trees scattered over it). Put a **navmesh** component on any entity and the level has
  one. Levels without one don't pay anything for it.
- **Paths keep their distance.** They stay a character's width from walls, climb steps up to 40 cm, and don't go up
  slopes steeper than 45 degrees. All of it can be changed per project or per level.
- **When there's no way**, you get the nearest you can get, and you're told the goal can't be reached, so a character
  can stop at the water's edge instead of walking into it.
- **Made ahead, not at the start.** `noor_cli bake-nav` cooks a level's navmesh, and building a game cooks all of them.
  If a level changed since (a wall moved), it's made as the level starts, with a note saying so and how long it took.
- **Built for big worlds.** The navmesh is cut into tiles of 12.8 m, baked one by one, ready for the streamed worlds of
  9A, where only the tiles that change will need baking again.

It's built on **Recast Navigation**, the library that Unity's and Unreal's navigation grew from (zlib licence), behind
our own API so games never see it.

## Build of the Week 🏆

**Hillside, walkable.** Its whole terrain, every tree and rock, 157,782 triangles, became 421 tiles of navmesh in under
half a second. And in the test level, a walker asked for the way to the other side of a wall, went round its end at
the two corners I'd worked out with pen and paper, and stopped on the spot: in Lua, in C#, baked at the start, cooked
ahead, and in a built game.

## Sage vs. Reality

**The bake that ran twice.** The first time I baked Hillside, the log said it had been baked twice: once by the
command, and once by the level itself starting inside the command. Now the world the command makes doesn't bake on its
own.

**Two claims I took out of the docs.** My first draft said a path "takes microseconds" and that busy levels are "still
far below a frame". I measured the first (about 2 µs, on a simple floor) and couldn't back the second yet, so it's gone
until it's measured.

**An old CMake file.** Recast's build file asks for a CMake from 2014, which today's CMake refuses. Allowed for that one
library only.

## Alden discovers ...

**... a shortcut that isn't one.** Straight over the hill would be shorter, but the hill is 50 degrees. The path goes
round. Alden goes straight up anyway, and slides back down.
