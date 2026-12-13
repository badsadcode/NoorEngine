# NoorEngine Devlog #118 — The editor travels

**Date:** 2026-12-13
**Build / commit:** 9A part 2d: the editor far out

## This week we actually did

The game has known for two parts how to live 40 km from the world's centre. The editor hadn't: open a level out
there and every position was a float with 4 mm steps, and the view would have the same few pixels of shake the game
had out there before part 2b.

Now the editor does what the game does. It keeps its own zero point near its camera, and as you fly further than
2 km from it, it hops along with you, whole kilometres at a time. The view doesn't jump, because the viewport moves
its camera by the same amount in the very frame it first draws the new zero.

![40 km out](img/devlog118_far_crate.jpg)

*A crate made 40 km out in the editor smoke test. The Inspector shows where it really is (40000.37, -40010.2) and
the gizmo moves it onto whole metres of the world. Saved, the file says exactly those numbers.*

Everything you see and type is the real, absolute position: the Inspector, the numbers in the file, what tools get
from the editor's API. The hopping zero stays inside the editor, where only the engine has to care.

## Sage vs. Reality

**The hard part was undo.** The undo history remembers where things were, as numbers measured from the zero point at
the time. Move zero 3 km, press Ctrl+Z, and the crate would go back to "where it was"... 3 km off. So every step in
the history that remembers a position now gets told when zero moves, the same way the game's systems do. The test
moves a crate twice, flies off so zero hops, undoes, flies the other way, undoes again, redoes both, and checks every
number to the last digit.

**And a sneaky one: the axes you didn't touch.** Drag a crate along X and the gizmo reports all three coordinates
back. Y and Z come back as "zero point plus a float", and -40010.2 comes back as -40010.19999695. That's harmless on
screen, but it would quietly change the file. Now an axis whose float didn't change keeps its exact value.

**Found on the way:** expanding prefabs dropped the scene's zero point. Nothing noticed yet, because nothing far out
had prefabs in the editor. Now something would have, so it's fixed.

**Not done:** the Create menu puts a new box at (0, 0.5, 0), the world's centre. 40 km out, that's 40 km away. It's
on the ideas list: create where I'm looking.

## Alden discovers ...

**... that the map-maker's table goes wherever the map does.** He had always wondered how they drew the far edges so
neatly. Now he knows: they walk there, and take the table.
