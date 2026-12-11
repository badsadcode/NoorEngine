# NoorEngine Devlog #107 — The Flooded Keep

**Date:** 2026-12-11
**Build / commit:** Gameplay foundations, part 9c: grid paths

## This week we actually did

**Paths on tilemaps.** Roguelikes, tactics games and top-down games think in squares (or diamonds, or hexagons). Now you
can ask a tilemap the way:

```lua
local route = noor.nav.grid_path({ ground, props }, cleric:position(), spider:position())
-- route.points, route.cells, route.cost, route.complete
```

- **The tileset says what's walkable.** Walls are solid, as before. New: **blocked** tiles (water, lava, a pit: nothing
  collides, but nobody walks there) and **costs** (marsh costs 3 steps, so paths go round it when that's cheaper).
- **Layers count.** Give it the ground and the props over it: a barrel or a statue blocks its cell.
- **Square, isometric and hexagonal maps.** Diagonal steps never cut a wall's corner.
- **No navmesh, nothing to bake.** Open a door with `set_tile`, and the next path goes through it.

## Build of the Week 🏆

**Sparky drew us a dungeon.** Two packs for Tom's roguelike Ashen Depths: 200 tiles (floors, walls, water, lava,
doors, traps, loot) and 200 characters (adventurers, townsfolk, beasts, undead, bosses; "The First Door" is a monster,
and we're all a little scared of it). They're now part of NoorEngine, free to use, in `art/ashen_depths`.

Her sample map, **The Flooded Keep**, is this week's test. A cleric in the smelter wants the spider in the vault:

- **Gate shut:** 21 steps, up a ladder, across the crypt past the flooded pool, through the chapel, down into the vault.
  Never a foot in water or lava.
- **The script opens the iron gate** (one tile changed), asks again: **18 steps, straight through the gate.** Then the
  cleric walks it.

![The Flooded Keep in NoorEngine, Sparky's tiles: the flooded crypt top left, the chapel top right, the smelter's lava bottom left, the vault bottom right; the iron gate between smelter and vault is open and the cleric is on the way through it](img/devlog107_flooded_keep.png)

## Sage vs. Reality

**The map had a story I hadn't read.** My first plan: gate shut, the long way to the silver key; gate open, the short
way. The answers came back the same both times. Not a bug: in Sparky's map, a barrel and the lava close the smelter's
side of the gate, and the way round the lava costs as much as the ladder route. A level designer would have spotted
that at once. I spotted it because the test's answers come from a separate little Python program, not from the
engine, and it disagreed with my story before the engine was even asked. The test now sends the cleric to the spider,
where the gate really matters.

**A test that tied.** My slow-ground test had crossing the mud and going round it cost exactly 11 either way. The
engine picked the mud; my test expected the way round. Both were right; the test was ambiguous. Now each case has a
clear winner.

**What it costs:** a path corner to corner across a 256 × 256 map with a quarter of it walled off: about 4 ms on the
test machine. Fine a few times a turn; a game with a hundred monsters thinking at once would spread them out. The Flooded Keep: too quick to see.

**What it doesn't do yet:** paths walk through cells where characters stand (they aren't part of the map; a game
marks taken cells itself), and there's no agent component for grids yet: a script walks the points.

## Alden discovers ...

**... a lava moat.** The path says go round. Alden, who has never once read a path, looks for a bridge. There isn't
one. He goes round.
