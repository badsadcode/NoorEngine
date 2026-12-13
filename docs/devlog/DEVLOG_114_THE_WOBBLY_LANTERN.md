# NoorEngine Devlog #114 — The wobbly lantern

**Date:** 2026-12-13
**Build / commit:** 9A part 2a: measured first; ADR-013 accepted

## This week we actually did

**Big worlds, step one: measure before building.** Every position in NoorEngine is a 32-bit float. Near the start of
a world that's plenty. Thirty kilometres out, a float can only say "here" in steps of 2 millimetres. How bad is that?
We built a small test yard twice, once at the start of the world and once 30 km away, and compared them.

- **The far-away scenery is nearly fine.** Edges move about a tenth of a pixel. You'd never notice.
- **Anything close to the camera wobbles.** We gave the camera a pink lantern to hold, 60 cm in front of it, like a
  first-person hand. At the start of the world it sits perfectly still on screen. At 30 km it jumps 2 to 4 pixels
  every frame and even tilts (bottom row below, three frames apart; the top row is the same at the start).
- **Physics drifts.** A stack of ten boxes ends up 16 mm away from where it stands at the start of the world, because
  out there it can't lean by less than 2 mm.

![Six close-ups of a pink lantern held in front of the camera: the top three (at the world's start) are identical; the bottom three (30 km out) shift and tilt between frames](img/devlog114_lantern.png)

**The fix, decided: a moving origin** ([ADR-013](../decisions/ADR-013-world-coordinates.md)). The world keeps its
"zero" near you. Walk 2 km away and zero hops along by a kilometre, and everything shifts with it in a single frame.
It's the trick Tom's Baltic Drive uses to cross the whole Baltic. Everything near you is always near zero, where
floats are precise to a hair. A game that never goes 2 km from its start never shifts at all, and pays nothing.

## Sage vs. Reality

**The number I was worried about.** A shift moves *everything* at once, so I set it a budget: under 2 ms for a big
streamed world's worth of stuff. Measured with 10,000 things, 2,000 physics bodies and 20 walking characters:
**0.40 ms**. And it's exact: every position moves by exactly the shift, every speed stays as it was, to the last bit.

**The test that looked like a bug.** My first "does a shifted world carry on normally?" check came back 6 mm off. It
turned out to be the box stack: stacks are chaotic, so a fraction of a millimetre in the first second grows box by
box, bottom to top. The rolling ball, which isn't chaotic, was 0.13 mm off. The shift was innocent; the test now
checks the shift itself at the moment it happens.

**The alternative, measured anyway.** The physics engine (Jolt) has a double-precision mode. We built it both ways and
ran its own benchmarks: the same speed, within noise. We don't need it for this, but a future multiplayer server with
players 50 km apart will, and now we know it's free.

## Alden discovers ...

**... that if you walk far enough, your lantern starts to dance.** He walked back. It stopped. He is keeping this to
himself.
