# NoorEngine Devlog #102 — The next room

**Date:** 2026-12-11
**Build / commit:** Gameplay foundations, part 8a: changing levels

## This week we actually did

**Games can have more than one level now.** A script says where to go next, and the game goes there:

```lua
noor.change_scene("Scenes/Cave.noorscene", { fade = 0.5, spawn = "From village" })
```

- **A fade to black and back**, and if you want, a **loading page** on the black while the new level loads.
- **What you bring along stays.** Mark the player, the camera, the game's score keeper with **Kept between levels**
  in the Inspector, and they travel with you, scripts and all: the score is still the score, the timer is still
  ticking.
- **You arrive at the right door.** The player appears at the new level's spawn point, the one the change named.
- **Every level can have its own player**, so you can test a level on its own. When you arrive with yours, the
  level's copy steps aside.
- **Levels remember.** Pick up the coin in the village, go to the cave, come back: the coin is still gone.
- **Saves know about levels.** A save made in the cave, loaded while you're in the village, takes you back to the cave
  first, and the village is remembered as you left it too.

## Build of the Week 🏆

**The grand tour.** The test starts a game on its title scene and walks it through Level 1, Level 2 (with a fade and
a loading page), Level 3, back to Level 1 and on to Level 2, picking up a coin, saving in Level 3 and loading that save
in Level 2. It does all of it in Lua and again in C# in a built game, and both end on the same line:
`Level1>Level2>Level3>Level1>Level2>Level3; coins 1; level 1 remembered true; level page true; players 1; loaded into
Level3`. Then it swaps two levels every frame, 820 times in a row, and the memory ends where it started.

## Sage vs. Reality

**A real bug, found by the tour.** Pick up a coin and save *in the same frame*, and the coin was saved as still there:
destroyed things only really go at the end of the frame, and the save looked before that. Fixed: anything on its way
out counts as gone for a save.

**A slow disk versus a watchdog.** Lua stops a script that runs longer than a quarter of a second (an endless loop,
probably). A save on this machine's E: drive took 370 ms, because a safe save waits until the disk really has it. So
the script that saved got stopped for "looping". Time spent waiting for the disk no longer counts against a script.

**Memory that looked like a leak.** After 100 extra level changes, memory was 3.4 MB higher. Within my limit, but I
wanted to know, so I ran 120, 420 and 820 changes: 446.9, 445.8 and 446.6 MB. Noise, not a leak.

## Also this week: icons by Sparky 💜

Tom asked for an icon brief for Sparky (Noor's sister), and before the part was even done, 198 icons were in the inbox:
the editor's tools, panels, components and files, a game UI kit with button prompts and HUD pieces, and Windows app
icons, all to the brief. They go into the editor once Tom has confirmed the licence with her.

## Alden discovers ...

**... a door at the end of the path.** Through it, a cave he's never seen; behind him, the village exactly as he left
it. He's still carrying the same backpack. Of course he is: it's kept.
