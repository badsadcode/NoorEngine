# NoorEngine Devlog #113 — From a scene to a game

**Date:** 2026-12-12
**Build / commit:** Gameplay foundations, part 10e: the review

## This week we actually did

**The gameplay foundations are done.** They started on 2026-11-21 with a short list of things NoorEngine couldn't do
yet: spawn something while you play, wait a second, let two scripts talk, show a menu, read a gamepad, remember a
game, change level, find a way round a wall. Ten parts later, every one of them is there, in Lua and in C#, with an
editor for whatever a person would author by hand, and tests for all of it ([the review](../milestones/M9_GAMEPLAY_REVIEW.md)).

The best proof isn't the test count (681, all passing). It's that the samples turned into games:

- **NoorPlatformer:** two levels, checkpoints, a pause menu, a best time to beat.
- **NoorIsometric** ("Coths & Dungeons", in Tom's words): slimes that find their way to Coth round the pillars, a key
  that opens a door they then use too, a cellar with treasure.
- **Alden's lost map:** you play Alden on Hillside, Coth follows you, you find the pages, you save and load.
- **Two templates** to start your own: First-Person (with a door you open with E) and Third-Person.

## Sage vs. Reality

**The review found one gap, and filled it.** The gate says built games play to the bit. Alden's lost map had no
built-game check yet, so the review added one: fifteen seconds in the project and in the built Hillside game, and
Alden, Coth, the HUD and every bone come out the same to the last digit.

**The review also wrote down what it couldn't explain.** Some timing tests failed four times this week, always on GPU
time, and passed when run again with the same programs open. The lightest scenes move most. It's in the review and
the ideas inbox as an open question, not swept under a rug.

**What the samples taught the engine** (all fixed, all tested now): a reloaded level keeps its entity ids, so "has the
old one gone?" is the wrong question to ask; a level's first path request could trip the script watchdog while baking;
and Tom's eye caught Alden rubber-banding, which no test was looking at until then.

**Not done, and written down:** scripts can't quit the game yet, the third-person camera goes through trees, only a
simulated gamepad has been tested, and the samples are Lua (C# has every feature, and its own tests).

**Next:** 9A part 2, the big world: streaming world cells. It starts with its own plan.

## Alden discovers ...

**... that he isn't alone any more.** Alden on the path by the house, looking back over his shoulder: Coth is right
behind him, waving the last page of the map. Somewhere off to the side, three small green slimes are trying very hard
to look like bushes.

*(Noor's picture to come.)*
