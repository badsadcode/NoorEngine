# NoorEngine Devlog #117 — Nothing jumps

**Date:** 2026-12-13
**Build / commit:** 9A part 2c-2: what you see stays put (rendering)

## This week we actually did

Last time the world's zero point learnt to follow the player, and everything that *moves* moved with it. This time
it's everything that's *drawn*: the waves on the sea, the clouds, the rain, the shadows. All of these are patterns
worked out from where things are. If "where" is measured from a zero point that just hopped a kilometre, the pattern
hops with it: the sea changes its mind about where its waves are.

So now the renderer knows where zero is, and each pattern takes it into account:

- **Waves** get it in their timing, worked out in double precision on the CPU, so a boat floating on them agrees.
- **Clouds** drift by the wind, minus where zero is.
- **Rain and snow** are a lattice of drops repeating every 40 m or so; zero's position modulo 240 m lines them up
  exactly.
- **Shadow maps and pixel-art cameras** snap to a grid of the world, not of the frame.
- **Ripples, foam and caustics** are random noise with no repeat, so they take zero's position modulo 16 km instead.
  That keeps them 2 mm fine, and their fine pattern changes only where zero crosses a multiple of 16 km.

**The test:** the same view of a rainy sea 30 km out, drawn from three different zero points. The pictures have to
match. They do: 0.01% of pixels differ.

![95 km out](img/devlog117_flight.jpg)

*The end of the 64 km flight, 95 km from the world's centre: zero hopped 32 times on the way. The pink lantern held
0.6 m in front of the camera is where precision trouble would show first. It's sharp.*

## Sage vs. Reality

**The first try: 46% of pixels different.** Waves and clouds lined up, but every sunlit surface was 6% brighter in
one picture. The culprit was the sky's environment light (reflections, the light from all around). It's a separate
picture of the sky, taken from the frame's (0, 0, 0). Move zero and it photographs different clouds overhead. It's
taken from the camera's place in the world now, retaken in steps as the camera travels (as it already was when the
wind blows).

**Then 1.3%: the edges of the clouds, one pixel off.** This one predates the moving origin. The sky works out which
way each pixel looks by un-projecting a point 10 cm in front of the camera. With the camera 1.3 km from zero, a float
holds that point to a tenth of a millimetre, which over 10 cm is a pixel's worth of angle. The fix was to take the
camera's position out of that sum: directions are measured from the eye now. As a bonus, this fixes every game
whose camera wanders a kilometre or two from the centre: its sky was off by up to a pixel, and now it isn't.

**The flight costs nothing you'd notice.** The hop itself takes 0.015 ms. A frame where zero hops spends 0.22 ms on
the game update instead of 0.13 ms (the rest is telling scripts about it, and a line in the log).

**Except once: 16 ms.** Running among the other 700 tests, one hop frame took a whole frame's worth. Ordinary frames
never went above 0.27 ms, so it wasn't the machine being busy in general. It was the log: each hop writes a line, the
log writes itself to disk at most once a second, and at the flight's speed hops come every 0.85 s. So the hop frames
were the ones paying for the disk write, and with six tests at once the disk was slow. The test now times the hop
itself, and runs alone like the other timing tests. A log that never makes the game wait goes on the ideas list.

## Alden discovers ...

**... that the sea doesn't care where he thinks the centre of the world is.** The waves are where they always were.
He finds this reassuring, in a large, wet way.
