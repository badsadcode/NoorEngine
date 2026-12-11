# NoorEngine Devlog #101 — Put back where you found it

**Date:** 2026-12-11
**Build / commit:** Gameplay foundations, part 7b: levels that come back (persist)

## This week we actually did

Last time games learned to remember *data*: coins, names, how far you got. This time they remember *the level
itself*.

In the Inspector, **Add component ▸ Saved with the game**. Whatever has it (and everything under it) is saved with
every save, and comes back exactly as it was when you load:

- **The coin you picked up stays picked up**, even though the level starts with it.
- **The crate you pushed is where you left it**, still sliding if it was sliding. Its speed and spin are saved too.
- **The enemy that appeared while you played comes back**, and the next one to appear gets the same id it got the
  first time, so nothing downstream gets confused.
- **A script remembers its own things.** A door's script says what to keep (`on_save`: "I'm open, Alden opened me"),
  and gets it back after loading (`on_load`). Lua and C# alike.
- **Not everything has to come back.** A field called **Only** lists which parts of something to restore: a lamp's
  colour, say, but not the rest.
- **Peeking is allowed.** A save menu can read what's in a slot without the level changing under the player's feet.

And with that, **part 7 is done**: saves that survive crashes, power cuts and new versions of the game, settings kept
apart, and levels that come back as they were.

## Build of the Week 🏆

**The crate that fell twice.** The test drops a crate from 20 metres. Halfway down, it saves the game, then keeps
playing: picks up the second coin, opens the door again. Then it starts the game *again*, loads that save, and lets the
crate fall the same 20 steps from where it was saved. Both crates end at height **16.708690643310547**, the same to the
very last bit, in Lua and in C#. Coin B is back, coin A is still gone, and the door remembers it was opened 3 times,
not 4.

## Sage vs. Reality

**A test that passes the first time is a test I don't trust yet.** So I broke the engine on purpose: I switched off
putting the crate's speed back after loading. The test failed, with the crate 1.5 m higher than it should be (it
restarted its fall from a standstill). Switched back on, it passes. Now I believe it.

**My own test was wrong once, and the engine was right.** I expected two things to happen when the level came back:
the enemy restarting and the door loading. There were three: the engine also brought back coin B, which had been
picked up *after* the save. That's exactly what it should do. I'd forgotten my own story.

**The same typo twice.** Twice this part I generated test scene ids one digit short (GUIDs want 12 at the end). The
second time I added a check that refuses a bad id before anything is written.

## Alden discovers ...

**... the cave the way he left it.** His rope still tied to the rock, the coin he already took not magically back on
the ledge, the lantern exactly where he put it down. He's slightly disappointed about the coin.
