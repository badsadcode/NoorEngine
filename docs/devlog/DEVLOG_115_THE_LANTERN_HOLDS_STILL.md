# NoorEngine Devlog #115 — The lantern holds still

**Date:** 2026-12-13
**Build / commit:** 9A part 2b: the world's origin and the files

## This week we actually did

**Last time, a pink lantern wobbled.** We'd built a little test yard 30 km from the start of the world, where a
32-bit float can only count in 2 mm steps, and the lantern the camera holds jumped a few pixels every frame.

**This time it holds still.** A level that starts far from the world's zero now measures everything from a point near
its player instead, a **world origin**, snapped to whole kilometres. Near that point, floats are precise to a hair
again. The same yard, the same camera, the same lantern:

![Top row: the lantern 30 km out before, shifting and tilting between frames. Bottom row: the same 30 km out now, identical in all three frames](img/devlog115_lantern_fixed.png)

- **The picture** 30 km out now differs from the one at the start of the world by half a percent, instead of a third.
- **Physics** agrees too: the box stack that ended 16 mm off now ends less than half a millimetre off.
- **Files keep the truth.** Scenes and saved games store absolute positions in double precision. Something you didn't
  move is written back with exactly the digits it was read with. We checked that on every scene we have: **157 scenes,
  8,689 positions, not one changed.**
- **Scripts get absolute places** when they need them: `noor.origin()`, `e:absolute_position()`, and
  `noor.to_local` / `noor.to_absolute` (C#: `World` and `Vector3d`). The test yard's own camera uses them to orbit a
  point 30 km out.

And if your game never goes 2 km from its start? Nothing changed for you at all. That was the rule.

## Sage vs. Reality

**The save that remembers where, not how.** A saved game used to write positions as the game measured them. That's
fine at the start of the world, but with an origin it would write "300 m from wherever zero was at the time". Saves
now write absolute positions, and a test saves with one origin and loads with another a kilometre away: the pushed
rock comes back to the millimetre.

**Not yet:** the origin stays where the level started it. Next, in 2c, it follows you: walk 2 km and it hops along,
everything shifting with it in a fraction of a millisecond.

## Alden discovers ...

**... that the far side of the valley is just as steady as home.** He walked 30 km to check. His lantern didn't
flicker once. He's walking back now. It's a long way.
