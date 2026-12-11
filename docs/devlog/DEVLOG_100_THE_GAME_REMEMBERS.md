# NoorEngine Devlog #100 — The game remembers

**Date:** 2026-12-11
**Build / commit:** Gameplay foundations, part 7a: saved games and settings

Devlog one hundred. 🎉 Fitting, then, that this is the one where games start remembering things.

## This week we actually did

**Saved games.** A script saves any table to a slot, and loads it back next time:

```lua
noor.save("slot1", { coins = 12, level = "Scenes/Cave.noorscene" })
local data, info = noor.load("slot1")   -- the table, and when it was saved
```

C# has the same as `Saves.Save` and `Saves.Load`, and can read a save straight into a class of your own. A save menu
gets every save, newest first, and can delete one.

- **Nothing is ever half-saved.** The new save is written beside the old one, the disk is asked to *really* write it
  (not just promise to), and then one step swaps them. Pull the plug at any moment and you have the old save or the new
  one, never a broken one.
- **The save before is kept.** If a save gets damaged anyway (cut short, edited by a curious player), the game loads the
  one before it and says so, instead of crashing or starting a fresh game.
- **Old saves keep working.** Every save carries the game's own version number, so version 2 of a game can open version
  1's saves and fix them up ("gold" is called "coins" now). The engine's own file format has a version too, and a save
  from today is kept in the tests, so it has to keep loading in every NoorEngine to come.
- **Settings live apart.** Volume, screen and language go in their own file, so starting a new game never resets them.
- **Testing doesn't touch real saves.** In the editor's Play, saves go in the project's own hidden folder, not the
  player's.

## Build of the Week 🏆

**Two versions of a game, and two languages.** The test plays a game's first version (it saves 12 *gold*), then its
next version (which calls them *coins*): it loads the old save, upgrades it, saves it as version 2, and finds version 2
the time after. It does all that in Lua in the editor's project and in C# in a built game, and then each language loads
the other's save. Finally it cuts a save in half on the disk, and the game shrugs, loads the one before and carries on:
`loaded v2: coins 12, exact true, …` every time. "Exact" means a third is still exactly a third after a trip through the
file, to the last bit.

## Sage vs. Reality

**I guessed, then measured, then un-guessed.** My first draft of the docs said a small save takes "well under a
millisecond". Then I measured: 3 to 5 milliseconds, nearly all of it waiting for the disk to confirm the write. That
wait is the whole point (it's what makes a save survive a power cut), so the docs now say the real number and the
advice that goes with it: save at checkpoints and menus, never every frame.

**My own test tried to fool me.** The test picked Lua or C# by looking for "_lua" in a run's name, and
`v2_csharp_from_lua` has "_lua" in it. It would have tested Lua twice and called it C#. Caught before the first run;
the language is now said out loud.

## Alden discovers ...

**... a notebook.** He writes down where he's been, and the next morning it's all still there: the cave, the coins, the
spot by the river. He tears out a page by accident. The page before it still has nearly everything.
