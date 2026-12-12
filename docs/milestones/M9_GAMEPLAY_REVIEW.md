# Gameplay foundations gate review

**Date:** 2026-12-12 · **Reviewed by:** Sage (engineering)

**Goal (plan):** what turns a scene into a game, in 3D first and in 2D too: things appear and disappear while you play,
things wait, talk to each other and move smoothly, there are menus, the game remembers, there's more than one level,
and characters find their way. Lua and C# get the same features. ([plan](M9_GAMEPLAY_PLAN.md))
**Gate (plan):** each piece has editor authoring where a person would author it, runtime behaviour, serialization, docs,
performance notes and tests; built games play to the bit; the samples grow into games that use all of it; every
existing golden and yardstick unchanged.
**Verdict:** the gate passes, with two clauses read honestly rather than to the letter (below): two golden pictures
and two yardstick baselines changed **because their samples became games on purpose**, and the change of each is
recorded with why. Every part meets the other columns. The samples found four engine bugs, all fixed with tests, and
Tom found a fifth by watching.

## Deliverables (the plan's parts)

| Part | What | Status | Evidence |
|---|---|---|---|
| 1 | Spawning (`noor.spawn`), teleport, groups (tags), Lua `require` | ✅ | A spawned prefab equals a placed one (unit); 1,000 bullets a second at about 2 ms a frame, nothing left over; built game identical |
| 2 | Time: timers, `noor.wait` (coroutines; C# `await`), pause, time scale | ✅ | Timers on the right fixed step in Lua, C# and a built game, the same HUD to the digit; a paused world doesn't move while its menu does |
| 3 | Messages: `e:emit`, `e:on`, game-wide `noor.on`, `e:call`, engine events as messages | ✅ | Delivery order deterministic; a lever opens a door two entities away; nothing left after 10,000 listening entities came and went |
| 4 | Tweens: transforms, colours, a component's numbers; easings; sequences | ✅ | Every easing against its formula; tweens land exactly; stop quietly with their entity; built game identical |
| 5 | Timelines (`.noortimeline`, `animation_player`), the Timeline panel | ✅ | Values against keys by hand; events once each; the editor keys a door and the game plays it |
| 6 | Game UI (RmlUi behind our API, ADR-041): documents, scripts, effects, the UI tab, mouse, keyboard and pads | ✅ | A pause menu made in the editor driven by mouse, keyboard and a pad (Lua and C#); layout at three resolutions; costs measured (the pause menu 0.40 ms of GPU) |
| 6b/6e | Gamepads (SDL, four players, hot-plugging) and rebinding, saved | ✅ | A simulated pad drives menus and the platformer; unplugged and back; rebinding survives a restart |
| 7 | Saves and settings (atomic, a backup kept, versions), `persist` | ✅ | A crash at every step of a save loses nothing; a version-1 save upgraded on load; a level restored to the bit |
| 8 | Levels: `noor.change_scene` (fades, loading pages), `keep`, spawn points, level memory; rooms | ✅ | Three levels and back with the state intact; 20 and 800 changes leave the same entities and memory; the swap 0.3 ms |
| 9 | Navigation: navmeshes (Recast/Detour, ADR-042), agents and links, grid paths, the editor's Bake and view | ✅ | Paths against hand-made answers; 100 agents 0.2–0.3 ms a step; grid paths against a separate Dijkstra; Bake pressed in the real editor; built game identical |
| 10 | Samples grown into games; First- and Third-Person templates; this review | ✅ | Below |

## Gate criteria, piece by piece

| Piece | Editor authoring | Runtime | Serialization | Docs | Performance notes | Tests |
|---|---|---|---|---|---|---|
| Spawning, groups, `require` | prefabs as assets; tags in the Inspector | `World::spawn`, flattened prefabs, deterministic ids | prefabs; spawned entities in saves (7b) | LUA_API, CSHARP_API | 1,000 a second ≈ 2 ms a frame | unit, built game |
| Time, pause | the script component's "Runs while paused" | fixed-step timers, coroutines, the game's and real clocks | timers aren't saved (documented: `on_load` starts them again) | LUA_API (Time) | not measurable at sample scale | unit, built game (Lua and C#) |
| Messages | listening is code (as in Godot) | the World's listeners, tidied with their entities | not saved (documented) | LUA_API (Messages) | 10,000 listeners came and went, nothing left | unit, built game |
| Tweens, timelines | the Timeline panel keys and scrubs | `runtime/tween.h`, the `animation_player` | `.noortimeline` (versioned) | LUA_API, TIMELINES | per tween, per frame (small) | unit, golden-free checks by value, smoke test |
| Game UI | the UI tab (palette, tree, inspector, NoorCode) | the `ui` module (RmlUi), pages over the game | `.noorui` (RML/RCSS text) | GAME_UI.md, ADR-041 | GPU per page measured; 4 MB bigger player; none of it without a page | unit, API, smoke, goldens, player tests |
| Gamepads, rebinding | Settings/input.json | SDL pads, four players | bindings in the player's folder | INPUT.md | n/a | unit, `player.gamepads` |
| Saves, persist | "Saved with the game" in the Inspector | `runtime/saves.h`, `persist.h` | slot JSON, versioned, backups | SAVING.md | a small save 3–5 ms, 1.5 MB 16–18 ms (the disk) | unit (crash at every step), player tests |
| Levels, rooms | "Kept between levels", "Room" in the Inspector; rooms shown in the viewport | `World::change_scene`, rooms | level memory in saves | LEVELS.md | the swap 0.3 ms; its frame 50–100 ms (loading) | unit, `player.levels`, smoke test |
| Navigation | the Navmesh card: Bake, Show navmesh; Navigation components | `nav` (Recast/Detour), `NavigationSystem`, grid paths | cooked `.noornav` by key | NAVIGATION.md, ADR-042 | Hillside baked in 450 ms; 100 agents 0.2–0.3 ms; a 256² grid path 4 ms | unit, API, smoke, `player.navigation` (Lua and C#, built) |

## The samples (part 10)

The plan asked the samples to grow into games that use all of it. Each did, and each has its own test:

| Sample | Became | Uses | Test |
|---|---|---|---|
| **NoorPlatformer** (10a) | Two levels, checkpoints, a pause menu, a best time kept | tilemaps, triggers, `teleport`, `change_scene` + `keep`, UI documents, pause, saves, raycasts (the autopilot), a pad | `sample.noorplatformer_run`, the golden, the built game identical |
| **NoorIsometric** (10b), "Coths & Dungeons" (Tom's name) | Slimes that find their way to Coth, a key and a door, a cellar, hearts | grid paths, `set_tile` changing paths, `change_scene` + `keep`, sprites with depth | `sample.noorisometric_run`, the golden, the built game identical |
| **Alden's lost map** (10c, Hillside) | Alden played in third person, Coth following, three pages, Save and Load | root motion, navmesh paths, `persist`, saves, UI documents, pause, `e:call` | `sample.hillside_adventure`; `player.hillside_adventure_built` (added in this review: the built game plays it identically, to the digit, Alden and Coth in the same places) |
| **First-Person, Third-Person** templates (10d) | New projects with a player, a camera and (first person) interactions | the editor's own player scripts, kinematic doors by tween, `e:call` | `cli.template_FirstPerson` / `_ThirdPerson` |

## What the samples found

1. **A level reloaded under the same name keeps its entity ids** (they come from the scene file), so a kept script
   can't tell a fresh level from the old one by an entity being gone. NoorIsometric's Coth kept the replaced map and
   couldn't walk after being caught; NoorPlatformer's Restart run counted the old level's leftover coins. Scripts now
   take a level as started when `noor.scene()` says the change is over; documented in LEVELS.md; both tested.
2. **The first path request in a level whose navmesh isn't cooked bakes it**, and that half second counted against the
   Lua watchdog, which stopped the script (every game with a navmesh would have hit it). Navigation calls now wait as
   engine time, as saves did.
3. **Rubber-banding** (Tom, watching): Alden's clips carry root motion; with it off while a script moved him, his hips
   ran up to 2.3 m ahead and snapped back each stride. Root motion is back on, and two tests watch hips (Alden, and
   Ward in the Third-Person template, which turned out fine: his clips play in place, so Create ▸ Player never had it).
4. **NoorPlatformer's autopilot was cheating**: its list of take-off points only ever finished the level because spikes
   bounced it back for another try. With checkpoints it looped forever; it now looks ahead with raycasts.
5. Level design, mine: a pit where a leap lands, a checkpoint you fly over (checkpoints are tall gates now), and in Sparky's
   Flooded Keep a gate that didn't open a shorter way to where my first test sent the cleric.

## The gate's two clauses, read honestly

- **"Every existing golden and yardstick unchanged."** Two goldens changed in part 10: NoorPlatformer's (the new
  autopilot is further along at 5 s) and NoorIsometric's (taken at 3.5 s instead of 7 s, where Coth and a slime are
  each half behind a pillar, which is what the picture is for). Both were compared by eye before they were replaced.
  Two yardsticks were measured again (2026-12-12) because their games changed on purpose: NoorPlatformer CPU
  0.39 → 0.41 ms, NoorIsometric 0.23 → 0.28 ms (the slimes' paths); [M9_YARDSTICKS.md](M9_YARDSTICKS.md) keeps both.
  The other four baselines are as they were, and all six pass. No golden changed for an engine reason.
- **"Built games play to the bit."** Every part's built-game check passes; the adventure didn't have one when 10c
  landed, and has now.

## Yardsticks and a noisy GPU

During part 10 the yardsticks failed four times, always on **GPU** time only (CPU within limits), with OBS and a
browser open; run alone later, with the same programs open, all six passed, some far *under* baseline (the cube's GPU
median 0.91 ms against 2.07). The light scenes take 1–2 ms of GPU, where the GPU's clock state moves them most. That
is not explained yet, and it's written here, not hidden: the GPU limits of the lightest scenes may need warming the GPU
up first or a wider margin (ideas inbox). CPU numbers have been steady throughout.

## Exceptions (accepted, tracked)

1. **Scripts can't quit the game** (`noor.quit` doesn't exist): no sample menu has Quit.
2. **Timelines:** key edits aren't undo steps; no key dragging, curves or blending between timelines.
3. **UI:** the player is 4 MB bigger whether a game uses UI or not; no data binding (scripts set values); typing into a
   text box in the editor's Play; one element edited at a time; pads don't reach the editor's Play.
4. **Gamepads:** only a simulated pad is tested; a real one needs trying (Tom has none). No rumble, gyro or button
   pictures.
5. **Saves:** saving waits for the disk on the calling script; the physics engine's own caches aren't saved (a resting
   stack may settle slightly differently after loading).
6. **Levels:** the change's frame does all the loading (no background loading: 9A's streaming); CSG inside rooms.
7. **Navigation:** agents aren't physics characters; no "make way"; grid paths go through cells where characters
   stand; no grid agent component; the editor doesn't tell when a navmesh is out of date; baking holds the editor.
8. **Samples:** the third-person camera doesn't avoid trees and walls; Coth only follows; the samples are Lua (C# has
   every feature; NoorFPS-lite and the test projects keep C# exercised).
9. **Templates:** Lua only (no choosing C# when creating); Empty 3D, Vehicle and the rest of spec 24.1 aren't made yet.
10. **One GPU tested** (NVIDIA RTX 3080, Windows 10), at 1280×720; the GPU timings noise above.

## Open questions

1. A picture for the line below (Noor), when there's time.
2. Eranu and Dunstan (The Uncounted, real friends' likenesses) as characters in samples: still not asked, still not used.

## Measurements

- Tests: **681/681** (RelWithDebInfo: unit, API, GPU, editor smoke, samples, built games, templates), all passing on
  2026-12-12.
- Golden-image scenes: 83 pictures.
- Costs: in the table above and in each part's result in the [plan](M9_GAMEPLAY_PLAN.md).

## Alden discovers ...

**... that he isn't alone any more.** Alden on the path by the house, looking back over his shoulder: Coth is right
behind him, waving the last page of the map. Somewhere off to the side, three small green slimes are trying very hard
to look like bushes.

*Picture: to come (Noor's).* And this time it isn't only a picture: Alden's lost map is a game you can play.

## Next

**9A part 2: the big world** (streaming world cells, as [M9_PLAN.md](M9_PLAN.md) orders it after this group). It
starts with its own plan.
