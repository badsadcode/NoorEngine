# NoorEngine Devlog #116 — Zero follows you

**Date:** 2026-12-13
**Build / commit:** 9A part 2c-1: the origin follows the player (simulation)

## This week we actually did

**The world's zero now walks with you.** Last time a level that *started* far away got its own zero point nearby.
Now it moves while you play: get 2 km from it and it hops along to where you are, by whole kilometres, at the start of
a frame. Everything near you stays near zero, where numbers are precise.

The hard part isn't the hop. It's that **everything** has to hop with it, at once, or something ends up a kilometre
away. Before writing a line, we listed every place in the engine that remembers a position on its own. The list was
long, so this part does the half that *moves*:

- **Physics:** bodies, characters (still running at the same speed), the smoothing between frames.
- **Particles:** smoke and sparks in the air move with the world; the ones attached to their emitter don't need to.
- **Sounds** still playing where they started.
- **Tweens** halfway through moving something: they still end exactly where they were going.
- **Navigation:** paths asked for after a hop are the same paths, and a character sent walking before the hop still
  arrives where it was told to.
- **Scripts** hear `origin_shifted`, so they can move anything they're holding on to.

A test walks a player 3.3 km and checks every one of these.

## Sage vs. Reality

**Up is still up.** The first version hopped in height too. The list showed why that's a bad idea: fog, cloud heights
and the sky all compare against real heights. And a float is still precise to a quarter of a millimetre 3 km up. So
the origin only moves sideways now. A game set in space would need the vertical too; that's written down.

**Navigation got an offset, not a rebuild.** Rebuilding a navmesh at every hop would take far too long. Instead the
navigation system remembers how far zero has moved since the navmesh was made, and adds that on the way in and takes
it off on the way out. The walker in the test was mid-route when the world hopped 2 km, and arrived 17 cm from its
spot, inside its own stopping distance.

**Still to do (2c-2):** things *drawn* from world positions (water waves, cloud patterns, rain and snow) would jump
once at a hop. That's the next step, along with the 64 km flight that checks nothing jumps.

## Alden discovers ...

**... that home moves with him.** Wherever he stops for the night, it turns out to be exactly the centre of the world.
He suspects it's flattery.
