# NoorEngine Devlog #110 — Coths & Dungeons

**Date:** 2026-12-12
**Build / commit:** Gameplay foundations, part 10b: NoorIsometric, a dungeon

## This week we actually did

**NoorIsometric is a game now.** Tom named it on sight: *Coths & Dungeons*. Coth, the bearded wanderer from The
Uncounted, wakes up in a torch-lit room with slimes in it:

- **The slimes find their way to him.** Each one asks the room's tilemap for a path twice a second (the grid paths
  from part 9c) and creeps round the pillars after him. A touch costs a heart, then a moment's grace. No hearts left:
  back to the start.
- **A key opens the door in the wall.** It's one tile changing from "door" to "floor", and every slime's next path
  goes through the new gap. Nobody told the slimes about doors. They just noticed.
- **The cellar** beyond: blue-green torchlight, a crooked row of pillars, more slimes, and a chest. Coth is *kept*
  between rooms (part 8), so he arrives with the hearts he had left.
- **An autopilot** plays until you touch a key, using the same grid paths. It finds the treasure in under ten seconds,
  usually with one slimy hit on the way.

![The room: Coth half behind a pillar, a slime half behind another, the door in the wall open](img/devlog110_slimes.jpg)

![The cellar: blue-green torchlight, slimes coming round the pillars, the chest glowing in the far corner](img/devlog110_cellar.jpg)

## Sage vs. Reality

**Same name, same faces.** When you're caught, the room starts again: the same scene, loaded fresh. Coth's script
needed to notice that and look at the new room. My first try asked "is the old map gone?". It never was, by its ID: a
scene loaded again gives its entities the same ids, because the ids come from the scene file. So Coth kept looking at
a map that had been replaced, and couldn't walk. The test that lets the slimes catch him and then tries to walk him
caught it at once.

The fix is simple. `noor.scene()` also says "a change is on its way". Wait for that to turn on and then off, and you
have a new level, whatever its name. It's in the [Levels](../scripting/LEVELS.md) docs now.

**And yesterday's platformer had the same bug.** Restart run from its pause menu counted the coins left over in the
old level and kept its checkpoint. No test pressed Restart run. One does now.

**Picking a new golden frame.** The isometric picture test used to look at 7 seconds in. Now Coth is in the cellar
by then, so it looks at 3.5 s instead, the moment Coth and a slime are each half hidden behind a pillar. That's what
the picture is there to check.

## Alden discovers ...

**... that slimes can use doors.** He is reconsidering every door he has ever left open.
