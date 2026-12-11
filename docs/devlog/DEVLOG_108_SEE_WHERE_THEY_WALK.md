# NoorEngine Devlog #108 — See where they walk

**Date:** 2026-12-11
**Build / commit:** Gameplay foundations, part 9d: the navmesh in the editor

## This week we actually did

**The navmesh has a face now.** Until today it lived in a file you couldn't see, made by a terminal command. Now:

- **Bake** sits on the Navmesh card in the Inspector. One press bakes the scene as it is right now (saved or not) and
  writes it where games read it, exactly as `noor_cli bake-nav` does.
- **Show navmesh** draws it in the viewport: see-through cyan wherever an agent can walk, each polygon a slightly
  different shade so you can see how it's cut up. Walls hide it, like they hide the floor, so you're not looking at
  every room at once. Jumps and ladders are yellow lines.
- The card says what you've got: tiles, polygons, links, and how long the bake took.

The gap round a wall is the agents' width: nobody's shoulder scrapes the stone.

![The editor: a purple wall on a floor, the navmesh in see-through cyan round it with a clear border where agents keep their distance from the wall](img/devlog108_navmesh.png)

**And with that, part 9 is done.** Navmeshes, paths, crowds of agents that walk by themselves and take jumps and
ladders, grid paths on tilemaps, and now seeing and baking it all in the editor. Next: part 10, samples and templates.

## Sage vs. Reality

**My first card ate its own settings.** The Inspector builds each component's card from a list of special cases, and
my Navmesh case came first, so the card showed Bake and Show navmesh, and nothing else. The agent radius, the step
height and the slope limit were gone. Bake and Show now sit under the card's usual fields, like the terrain's
sculpting tools do.

**What it doesn't do yet:** it doesn't tell you when the baked navmesh is out of date (move a wall and press Bake
again; games notice and bake it at the start, with a warning), and a big level holds the editor while it bakes (about
half a second for Hillside).

## Alden discovers ...

**... that the floor glows where he's allowed to walk.** He has spent the afternoon stepping only on the cyan bits.
Nobody has told him it's invisible in the game.
