# NoorPlatformer

A short pixel-art platformer: the 2D foundations' sample ([plan](../../docs/milestones/M9_2D_PLAN.md)), grown into a
small game in gameplay foundations part 10a. Run, jump, collect the coins, mind the spikes and the pits, and get through
both levels as fast as you can: your best time is kept.

    noor_player samples/NoorPlatformer

**A / D** or **← / →** run, **Space** jumps (hold for higher), **↓ + Space** drops through a plank, **Esc** pauses. A
gamepad works too (the left stick, South jumps, Start pauses). Until you press a key, an autopilot plays.

What it's made of, all public features you can use in your own game:

- **Two levels** (`Scenes/Level.noorscene`, `Scenes/Level2.noorscene`), **tilemaps** with tileset
  `Assets/Tiles/level.noortileset`: solid stone and brick, one-way planks, decoration; the cave's back wall is a second
  tilemap, dimmed, that nothing collides with. Edit them in the editor's 2D view with the Tilemaps panel.
- The built-in **`platformer`** character (speed, jump height, coyote time, jump buffering, animations).
- **The run** (`Scripts/Hero.luau`): coins, spikes, pits and checkpoints are trigger colliders (`on_trigger_enter`);
  spikes and falls send the hero back to the last checkpoint (`e:teleport`). The door changes level
  (`noor.change_scene`, with a fade): the hero has a **`keep`** component and the `player` tag, so it goes along, run and
  all, and arrives at the next level's `Start`. The best time is saved (`noor.save("records", ...)`) and read back.
- **A pause menu** (`Scripts/Pause.luau`, `UI/pause.noorui`): a UI document opened by Esc or Start, while the game is
  paused (`noor.set_paused`); its script runs while paused. Resume, or Restart run.
- A **HUD** (`noor.ui.text`, `noor.ui.rect`), laid out in the game's 320 × 180 pixels.
- **Display settings** (`Settings/display.json`): drawn at 320 × 180 and scaled up in whole steps (4 × 4 screen pixels
  per game pixel at 1280 × 720), black bars where the shape differs ([Display](../../docs/rendering/DISPLAY.md)).
- A **follow camera** (dead zone, smoothing, the level's bounds, snapped to pixels) and **parallax** mountains and pines.
- **The autopilot** looks ahead with `noor.raycast` (past triggers): it jumps pits and spikes and hops up steps.

The art is Tom's own, hand-drawn for an old game of his and used here with his permission. The levels, scenes, scripts
and the menu are written by `tools/samples/make_noorplatformer.py`.
