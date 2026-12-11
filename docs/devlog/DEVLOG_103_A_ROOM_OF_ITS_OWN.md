# NoorEngine Devlog #103 — A room of its own

**Date:** 2026-12-11
**Build / commit:** Gameplay foundations, part 8b: rooms

## This week we actually did

**Rooms: one scene inside another.** Build a shop once, as its own little scene, then put it wherever you like:

- **In the editor:** pick an empty spot, **Add component ▸ Room**, choose the scene. The shop appears right there in
  the viewport. Change the shop's scene, and every place that uses it changes too.
- **While playing:** `noor.add_scene("Scenes/Shop.noorscene", position)` drops one in (the inside of a house when its
  door opens, a corridor piece, a surprise). Destroy the room's entity and the whole thing goes.
- **The same room, many times.** Each copy gets ids of its own, and the same ones in every run, so scripts, saves and
  tests can count on them.
- **Rooms inside rooms** work too (a street with a corner shop in it). A scene that would contain itself is politely
  refused instead of filling the computer.
- **Saves remember rooms.** Pick up the gem in the shop you added, save, play on, load: the shop is back, and the gem
  is still in your pocket, not back on the counter.

With that, **part 8 is done**: games can change levels with fades and loading pages, carry the player and their stuff
along, arrive at the right door, remember every level as it was left, and grow rooms on the fly.

## Build of the Week 🏆

**The tour, now with shops.** Last time's grand tour through three levels got two more stops. Level 1 now has a shop
placed in it with the Room component, and the tour checks its counter is there. In Level 3 the script adds a second
shop, picks up its gem and saves. Two levels later, loading that save goes back to Level 3, and the shop is there
again, gem-less. Lua and C# both end the long line with `rooms true`.

## Sage vs. Reality

**Two corrections before anything ran.** My first version filled a room only if nothing was parented under it yet,
which would have quietly broken the moment someone put a label on a shop. Then my rule for removing rooms on load kept
a room the save never had. Both changed to the simple rule: a scene file never holds a room's insides, so fill them all;
a room the save doesn't have, goes.

**What I don't know, I don't claim.** CSG blocks inside rooms don't work in built games yet: cooked blocks are filed
by their entity's id, and a room's ids are made as it arrives. I first wrote that they "show in the editor", then
realised I'd never checked that. The docs now say only what's true.

## Alden discovers ...

**... a shop on the corner that wasn't there yesterday.** It's exactly like the shop in the village, down to the bell
on the counter. The shopkeeper insists they've never met.
