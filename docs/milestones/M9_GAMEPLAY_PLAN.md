# Gameplay foundations: plan

**Where it sits:** after the 2D foundations ([review](M9_2D_REVIEW.md)), before 9A part 2 ([why](M9_PLAN.md#the-order-from-here-sage-2026-11-20)).
Tom approved the order (2026-11-20) and this group (2026-11-21). **Principle 0 holds:** every piece is optional; a
project that uses none of it pays nothing (the yardsticks guard that).

**Goal:** what turns a scene into a game, in 3D first and in 2D too: things appear and disappear while you play,
things wait, talk to each other and move smoothly, there are menus, the game remembers, there's more than one level,
and characters find their way. Lua and C# get the same features (the rule since Milestone 4).

**Gate:** each piece has editor authoring where a person would author it, runtime behaviour, serialization, docs,
performance notes and tests (the Milestone 8 gate, kept); built games play to the bit; the samples grow into games
that use all of it; every existing golden and yardstick unchanged.

## Where it starts

- **Have:** `World::spawn` and `e:destroy` (engine side; scripts can destroy, not spawn); prefabs as assets, expanded
  when a scene loads; entity `tags` (no script API); engine events as hooks (`on_collision_enter`, `on_trigger_enter`,
  `on_animation_end`...); the immediate HUD (`noor.ui.text`, `noor.ui.rect`); model clips and controllers (8C), sprite
  animations (8B); keyboard and mouse input with actions and axes; deterministic fixed steps; built-game checks.
- **Haven't:** spawning from scripts; teleporting characters; `require` (one file per script, no shared code);
  timers, waiting, pause; messages between scripts; tweens; animating any property; menus and widgets; **gamepads (none
  at all)**; saving; changing level; navigation.

## Parts (each ends tested, documented and pushed)

| Part | What | Proves |
|---|---|---|
| 1 ✅ | **Spawning and the things around it**: `noor.spawn(prefab, position [, rotation, parent])` and C#'s `Spawn`, returning the new entity (its scripts, bodies, sprites, sounds start the next frame); `e:teleport(v)` for characters and bodies (velocity and contacts cleared); **groups**: `noor.find_all(tag)`, `e:has_tag`, `e:add_tag`, `e:remove_tag`; Lua **`require`** for shared script files | A spawned prefab is the same as one placed in the editor (its components, to the bit); 1,000 bullets spawned and destroyed a second, measured; a respawn at a checkpoint; built game identical |
| 2 ✅ | **Time**: timers (`noor.after(seconds, fn)`, `noor.every`), waiting inside a hook (`noor.wait(seconds)`, Luau coroutines; C#'s `await`), **pause** (the game's clock stops, physics and animation with it; UI and real-time timers go on), time scale (slow motion) | Timers fire on the right fixed step, the same in a built game; a paused game's world doesn't move while its pause menu does; coroutines stopped cleanly when their entity is destroyed |
| 3 ✅ | **Messages between scripts** (Godot's signals): `e:emit("opened", data)`, `e:on("opened", fn)` (listening to another entity), `noor.on(...)` for game-wide messages; calling a function on another entity's script (`e:call("open")`); engine events as messages too; listeners tidied away when either side is destroyed | Order of delivery is the order sent, within a frame, deterministic; a door opened by a lever two entities away; nothing leaks after 10,000 spawn-and-destroy cycles |
| 4 ✅ | **Tweens**: `noor.tween(e, "position", to, seconds, "ease_out")` for transforms, colours, a component's numbers; sequences and parallel groups; on finish callbacks; easing functions | Every easing against its formula; a tween lands exactly on its target; tweens on a destroyed entity stop silently; built game identical |
| 5 ✅ | **Animating any property** (Godot's AnimationPlayer): a `.noortimeline` asset of keyframed tracks (a door's rotation, a light's colour, a component's field, a function call at a moment) played by an `animation_player` component; an editor Timeline panel to key and scrub | A timeline plays the same values as its keys (interpolated by hand); events fire once each; the editor keys a door opening and the game plays it |
| 6 ✅ | **Game UI**: retained widgets (panel, label, button, image, slider, toggle, list, text box), layout (anchors, stacks, grids), themes, **focus and keyboard / gamepad navigation**; `.noorui` files built in a UI editor or from scripts; it lives in the display's picture (2D part 6) | A pause menu and an inventory made in the editor work with mouse, keyboard and gamepad; layout at three resolutions by readback; cost of 500 widgets measured |
| 6b ✅ | **Gamepads and rebinding**: SDL gamepads in the input map (buttons, sticks, triggers, dead zones), several players, hot-plugging, rebinding at run time from a settings menu (saved) | A simulated gamepad drives the platformer and the menus; a pad unplugged and back; rebinding survives a restart |
| 7 ✅ | **Saving and loading**: `noor.save(slot, table)` / `noor.load(slot)` (versioned JSON in the user's save folder, written atomically, a backup kept); a `persist` component that saves chosen entities' state (transform, chosen fields) and restores it; settings saved apart from games | A save from one version loads in the next (a migration test); a crash while saving loses nothing (the atomic write, simulated); a level restored to the bit |
| 8 ✅ | **Levels**: `noor.change_scene(path)` with a fade and a loading screen, additive scenes (load a room into the level), entities that survive a change (`"keep": true`, Godot's autoload), spawn points | Three levels walked through and back with the game's state intact; no leaks across 100 changes; the first frame after a change measured |
| 9 ✅ | **Navigation and agents**: navmeshes baked from colliders and terrain (Recast/Detour, zlib licence), a `nav_agent` component (path following, simple avoidance, off-mesh links for jumps and ladders), grid paths for tilemaps (2D, isometric); the navmesh drawn in the editor, baked by a button and by `noor_cli` | Agents reach their goals round obstacles in 3D and on a tilemap; paths against hand-made answers; a crowd of 100 agents measured; built game identical |
| 10 ✅ | **Samples, templates and review**: NoorPlatformer grows a respawn, a pause menu, a second level and a saved best time; NoorIsometric grows enemies that find their way to Coth and a door to a second room; a 3D sample (Alden on Hillside, or NoorFPS-lite) gets a menu, saving and a companion who follows by navmesh; templates **First-Person** and **Third-Person** (spec 24.1), made of these | The gate |

Why this order: spawning, time and messages (1–3) are what every later part is built from; tweens and timelines (4–5)
make things move without code per frame; UI (6) needs time (pause) and messages (buttons); saving (7) needs to know
what's in the world; levels (8) need saving to carry state across; navigation (9) is the biggest and the most
independent, so it goes last before the samples tie everything together.

## Part 1 result (2026-11-21)
Done. **Spawning:** `noor.spawn(prefab, position [, euler, parent])` / `Noor.Spawn`, by asset id or path; the prefab
is expanded as an editor instance would be (nested prefabs and all), then **flattened**: its root takes the placement's
place, so the returned entity is the bullet itself and destroying it leaves nothing behind. Ids are deterministic (the
scene's id and a spawn count), so built games stay identical. **Teleport:** `e:teleport` / `Teleport`, through physics
for characters (velocity, run, jump, buffered jump, coyote time and contacts reset; a 2D character stays in its plane)
and bodies (velocities zeroed), anything else by its transform; the drawing's smoothing starts again from there.
**Groups:** `noor.find_all`, `e:has_tag` / `add_tag` / `remove_tag` (and C#). **`require`:** shared Lua files by name
or path, loaded once and shared, kept inside the project, cycles reported. rt API v13.

Proved: a spawned prefab is its root, placed and turned with its children, by id or path, the same ids in two worlds;
under a parent; started the next frame (unit); 1,000 bullets a second (about 1,000 alive, dynamic bodies) spawned,
simulated and destroyed at **about 2 ms a frame**, nothing left over (unit); a character teleported mid-jump stops,
keeps neither its run nor its jump, falls from rest and lands; a body stopped and turned (unit); tags (unit); `require`
shares one table, finds `Scripts/` by name, refuses paths outside and cycles, missing files are errors (unit); the same
spawning, tags, teleport and trail lookup from Lua in a project, Lua in a built game and C# in a built game, the first
bullet in the same place to the centimetre (`player.spawn_lua_csharp`).

Found on the way: an editor instance is a placement entity *above* the prefab's root (where overrides live); spawning it
that way would have left an empty entity behind every destroyed bullet and teleported the placement instead of the
body. Hence the flattening.

Not here: the samples' respawns and the like come with part 10, as planned.

## Part 2 result (2026-11-21)
Done. **Pause and time scale** in the World: paused, systems' update and late update get dt 0 and no fixed steps run, so
physics, animation, particles, cameras and game-time timers stop; time scale stretches the game's clock with physics
keeping its fixed step size; a real clock beside the game's; a change made during a frame applies to the rest of it.
**Runs while paused** (`"pause": "always"`, a checkbox in the Inspector): those scripts keep running on the real dt, and
the paused scripts' HUD stays on screen under them. **Timers** (`noor.after`, `noor.every`, cancellable, an `every`
returning false stops) and **sequences** (`noor.start` with `noor.wait`), owned by their entity, run before any
`on_update`, oldest first, on the game or the real clock. **C#:** `After`, `Every`, `await Wait`, `Noor.Paused`,
`TimeScale`, `RealTime` (rt API v14; the host runs every script's timers before any OnUpdate, as Lua does).

Proved: the clock (paused: no steps, dt 0, real time on; slow motion: half the steps; clamping), a pause made during
update freezes a falling body to the bit (unit); timers once on time, every until false or cancelled, a failing timer
stopped alone; sequences waiting and resuming at the right times, `noor.wait` outside one an error; pause: only
"always" scripts run, on the real dt, their real-time waits and timers, the game's timer resuming on the game clock;
timers and sequences gone with their entity, a failing or misbehaving sequence reported; the HUD under a pause menu
(unit); Lua in a project, Lua and C# in a built game showing exactly the same HUD: a 0.5 s timer at 0.500, waits at
0.300 and 0.800, a half-second real pause with the falling box frozen, slow motion after (`player.time_lua_csharp`);
the Inspector's checkbox (smoke).

Not as planned: timers are checked each frame against the game clock (first frame at or after their time), not on
fixed steps: simpler, and built games still replay them exactly. Found on the way: thirty steps of 1/60 s add up to
0.49999999999999994, which made 0.5 s timers fire a frame late (a hair of slack fixes it); a pause made in a script
used to let physics take one more step; C# ran each script's timers just before its own OnUpdate, so it disagreed
with Lua by one frame after a resume; the paused game's HUD vanished under the pause menu.

## Part 3 result (2026-11-21)
Done. A **message bus in the World** (`listen`, `unlisten`, `emit`, `invoke`): messages from an entity or game-wide,
delivered at once to listeners in the order they started listening, data as JSON so Lua and C# hear each other;
`invoke` calls a script function by name in whichever language runs it. Lua: `e:emit`, `e:on`, `noor.emit`, `noor.on`
(listeners with `:cancel()`), `e:call`. C#: `Entity.Emit`, `On(...)`, `Noor.Emit`, `Entity.Call` (rt API v15; the host
table gains `deliver` and `invoke`). Engine events are also messages from their entity (`trigger_enter`...). Listeners go
with either entity; a throwing listener is stopped alone; a loop is cut at 32 deep.

Proved: a lever's message reaching the listening door with data and sender, synchronously; game-wide messages in
listening order, a cancelled listener deaf, `e:call` with arguments and a result, a missing function an error; nothing
left after 10,000 listening entities came and went, listeners to a destroyed emitter gone; a throwing listener and a
message loop (unit); a pressure plate's `trigger_enter` heard by a door (unit, physics); a Lua lever and a door in Lua
(project, built game) and in C# (built game) showing the same HUD: messages Lua to C#, calls C# to Lua and Lua to C#
(`player.messages_lua_csharp`).

## Part 4 result (2026-11-21)
Done. **Tweens** owned by the World (`runtime/tween.h`), stepped right after the systems' update on the game or real
clock: transforms (`position`, `euler`, `rotation` by slerp the short way, `scale`, `world_position`) and component
numbers, arrays and `#RRGGBB` colours; 22 easings; delay, loops (or forever), yoyo; a new tween of the same property
replaces the old; exact landing; quiet stop when the entity goes. Lua: `e:tween` with `on_done`, `t:cancel()`,
`t:active()`, `t:wait()` in sequences. C#: `Entity.Tween`, `NoorScript.Tween(..., onDone)`, `await WaitUntil(...)`; rt
API v16 (with `last_error`). `math::slerp` added.

Proved: every easing at 0 and 1 and against its formula (overshoot and dip included); a tween's midpoint and exact end,
an easing's shape; delay, a three-play yoyo, forever until replaced, cancelling, a destroyed entity, bad requests with
reasons; a light's intensity, a colour, a number array, rotation the short way and Euler the long way; paused,
real-time and slow-motion tweens (unit); `on_done` and `t:wait()` in Lua (unit); a door chained by on_done (rise,
bounce, turn red) and a kinematic yoyo platform, identical in Lua in a project and Lua and C# in a built game
(`player.tween_lua_csharp`).

Not as planned: no separate "sequence and parallel group" objects: tweens run side by side by default, and one after
another with `on_done`, `delay` or `t:wait()` in a sequence. Found on the way: a 0.5 s tween finished a frame late
(the same thirty-sixtieths sum as part 2's timers), fixed the same way.

## Part 5 result (2026-11-21)
Done. **`.noortimeline`** assets ([Timelines](../animation/TIMELINES.md); `asset/timeline_asset.h`): value tracks on the
entity or its children by path (anything a tween moves, an easing per key), call tracks (a script function, Lua or C#)
and emit tracks (a message). The **`animation_player`** component and `TimelineSystem` (`game/timeline.h`): named
timelines, autoplay, speed, looping, keys fired once as play passes them, `timeline_end` when one ends, on the game
clock. Scripts: `e:play_timeline`, `e:stop_timeline`, `e:timeline()`; C# `PlayTimeline`, `StopTimeline`, `Timeline`
(rt API v17). **Editor:** `noor_doc_timeline` (editor API v32: list, info, new, set, key from the scene, event,
remove_key, preview) and the **Timeline** tab (a track view with a ruler and keys, a scrub that previews in the viewport
without touching the scene or its undo history, Play and Stop, Key position / rotation / scale / property, Add call,
Delete key). The tweens' property code is shared (`read_property`, `write_property`).

Proved: files parsed, saved and read back the same, keys sorted, bad ones refused; keys around a time (unit); a door
timeline with a hinge, a light with an easing, call keys and an emit, once each, ending with `timeline_end`; looping
fires every pass; play, stop and ask from scripts; pausing freezes it (unit); the editor API: new (file and component),
keys read from the scene, events, info, a preview that shows a moment and leaves the scene and its undo as they were,
removing keys, errors with reasons (API test); the smoke test makes a door's timeline in the panel, keys the hinge,
scrubs to 0.5 s (the engine shows 45 degrees, the scene keeps 90, no undo step) and plays the game: the hinge opens; Lua
in a project, Lua and C# in a built game end on exactly the same state and events (`player.timeline_lua_csharp`).

Exceptions: key edits are saved to the file at once, not undo steps; no key dragging, curve editor or blending between
timelines; scrubbing doesn't fire call or emit keys.

## Part 6: how it's split (2026-11-21)
The spike chose RmlUi ([ADR-041](../decisions/ADR-041-game-ui.md), accepted). Part 6 is too big for one step:

| Step | What | Proves |
|---|---|---|
| 6a | RmlUi and FreeType as pinned dependencies; a `ui` module wrapping them; a UI pass in the Vulkan renderer (textured, scissored, premultiplied geometry and the textures RmlUi makes); `.noorui` documents shown in a game | A document drawn in the player matches its golden; the renderer's UI pass under Vulkan validation; a project without UI pays nothing (yardsticks) |
| 6b | Scripts: open and close documents, events from elements (`click`, `change`, `submit`), data from scripts into the page, Lua and C# | A menu that pauses and resumes the game, the same from Lua and C# in a built game |
| 6c | Beautiful: gradients, shadows, blur (layers and filters), transforms in the renderer; built games carry the credits and licence files | Goldens of each effect |
| 6d | The editor's UI builder: `.noorui` files edited with a live preview | The smoke test builds a menu |
| 6e | Gamepads and rebinding (the plan's 6b) | As planned |

## Part 6a result (2026-11-21)
Done. **RmlUi 6.3 and FreeType 2.14.3** are pinned dependencies (`cmake/NoorDependencies.cmake`, SHA-256 checked, static;
`third_party/manifest.json`); the spike uses the same ones. The **`ui` module** (`engine/ui`, `noor::ui::Ui`) wraps them:
documents opened from inside the project only, the built-in font always loaded, a default style sheet given to each
document as it loads (blocks, the font, a light text colour), `dp` = 1/720 of the picture's height, the viewport's
offset, the mouse, textures through a `TextureHost` (the renderer's, or a test's). The **renderer's UI pass**
(`vulkan_ui.cpp`, `ui.hlsl`): indexed triangles with a texture, translation and scissor per draw, CSS's premultiplied
sRGB colours turned into linear light, textures from the bindless table with a new clamping sampler (binding 4), drawn
after the HUD; its pipeline is made the first time a frame has UI. **In games:** a `ui_document` component
(`{"document": "UI/x.noorui", "visible": true}`) opens a document in noor_player and built games, laid out in the
display's picture, on the world's real-time clock. The built-in font moved to its own small target (`engine/fonts`) so
the HUD and the UI share one copy. Built games carry `RmlUi-LICENSE.txt`, `FreeType-FTL.txt` and `CREDITS.txt` (moved
here from 6c: the player links them from now on). Docs: [Game UI](../ui/GAME_UI.md).

Proved: a document becomes draws with the font's textures, moved by the viewport, clipped boxes as clip rectangles in
screen pixels that follow the picture's height, hidden and closed documents draw nothing, the default style sheet's
blocks, files outside the project refused, missing ones with a reason, one `Ui` at a time and its textures all given
back (unit, no GPU); a pause menu and a settings panel (rounded boxes, three text sizes, a border, an image, a clipped
list) over the Daylight scene match their 640 x 360 golden under Vulkan validation with no errors or warnings
(`render.golden_UI_Menu`); a game without UI doesn't start it: the yardsticks' memory, threads, CPU and GPU are
unchanged, and side by side with the player before 6a (on a busy PC) the first frame and the GPU time are the same.

Exceptions: the player is 4.2 MB bigger (16.5 to 20.6 MB) whether a game uses UI or not; documents don't show in the
editor's Play yet (6d); no scripts, keyboard or gamepad yet (6b, 6e); rounded clipping, gradients, shadows and filters
need the renderer's clip masks and layers (6c); destroying a UI texture waits for the GPU (as every texture does today).

## Part 6b result (2026-11-21)
Done. **Scripts and UI documents.** One operation, `runtime::api::ui(world, caller, {"op": ...})`, does everything for
Lua and C# alike: open (the document belongs to the caller's entity and closes with it), find, show, hide, close,
visible, and by element id set_text (escaped), set_rml, set_class, set_attribute, set_style, value, set_value, focus,
click. The runtime knows UI only through `runtime::UiDocuments` (`ui_documents.h`); `noor::ui::WorldUi` implements it,
starts RmlUi with the first document (a component's or a script's), and sends RmlUi's events (click, change, submit,
focus, blur, mouseover, mouseout; hover ones only when listened to) to the World as messages from each document's
emitter id: "click" and "click#resume", with {type, element, value}, queued and delivered at the start of the next
frame (`World::queue_message`). **Lua:** `noor.ui.open`, `noor.ui.find`, document methods, `d:on(event [, element],
fn)`. **C#** (rt API v18, one `ui` entry carrying the same JSON requests): `Ui.Open(path, owner)`, `Ui.Find`,
`UiDocument` with the same methods, `NoorScript.On(document, type, element, handler)`. **Input:** the player gives the
UI the mouse (not while captured), key presses with their auto-repeats, typed text (SDL text input, turned on while a
text box has focus) and the Windows clipboard; documents take the keyboard when opened or shown, so Tab, arrows (with
`nav`) and Enter work. The platform gained Delete, Home, End, Page Up and Page Down, `InputState::key_presses` and
`text`, `set_text_input`, the clipboard.

Proved: elements by id (text escaped, markup, classes, attributes, styles), control values (a range a number, a
checkbox true / false, a text box a string), clicks naming the element with an id, changes with their value, Tab
moving focus and Enter clicking, typing and Backspace in a text box (accents too), copy and paste through the host's
clipboard, missing elements refused (unit); documents in a World: a component's opened by `WorldUi`, a script's request
answered, mistakes named, events delivered as "click" and "click#go" the frame after, a document closed with its owner
and the component's kept, RmlUi not started until a document opens (unit); a menu script that pauses the game, fills
in the menu, reads it back, clicks Resume (which resumes the game) and keeps a HUD page up to date ends on exactly the
same line from Lua in the project and Lua and C# in a built game (`player.ui_lua_csharp`). `tests/data/ui_project`'s
`Scenes/Try` is the same kind of menu to play with by hand.

Exceptions: binding a page to a script's data (RmlUi's data models) isn't there yet: scripts set values; the editor's
Play doesn't show documents (6d); `ui_document` components on entities spawned later aren't opened (scripts open
documents instead); the mouse also reaches the game while over a menu (pausing makes that harmless); the player's mouse
and keyboard mapping is checked by hand, not by a test.

## Part 6c result (2026-11-21)
Done. **Effects.** RmlUi's whole render interface is implemented: transforms (2D and perspective), clip masks (a shared
stencil: Set, SetInverse, Intersect, so rounded boxes cut their children), layers (push, composite with Blend or
Replace, pop), filters (opacity, blur, drop-shadow, the colour matrices: brightness, contrast, grayscale, sepia,
hue-rotate, saturate, invert; mask images), gradient shaders (linear, radial, conic and their repeating forms, up to 16
stops) and layers saved as textures (box-shadow) or masks. The `ui` module records them as `render::UiCommand`s
(`renderer.h`: `UiCommand`, `UiGradient`, `UiFilter`, `UiFrame::transforms` and `origin`), each call meaning what it
does in RmlUi's reference renderer. The renderer runs them after the screen pass (`vulkan_ui.cpp`, `ui.hlsl`, 13
programs): the screen is copied; the UI goes into its own layers (8-bit sRGB premultiplied, 2x multisampled, a shared
stencil), filters ping-pong between three single-sample images read through the bindless table (which gained slots for
images it doesn't own), the finished base layer is laid over the screen's copy in sRGB and written back in linear
light; a backdrop filter sees the screen under the base layer (frosted glass over the game). Resolves and filter passes
touch only the element's area; everything is made with the first frame that has UI and remade on resize. The
renderer's stats gained a "Game UI" pass, the player's report `timing_ms.ui_gpu`. **Changed:** the UI now blends in
sRGB, as CSS does (6a blended in linear light: dims looked lighter than meant); `render.golden_UI_Menu` was made again.

Proved: a page of fourteen effects (four gradients, box-shadow with a ring, backdrop blur over the scene, blur,
grayscale, drop-shadow, rotate, perspective, a rounded box cutting a bar across its corners, a mask, opacity) matches
its 960 x 540 golden under Vulkan validation with no errors (`render.golden_UI_Effects`); the menu still matches its
golden; the unit tests read the new command list. Measured at 1280 x 720 (RTX 3080, a light scene, low clocks): the menu's
UI 0.40 ms, the effects page 1.7 ms; 4x multisampling cost the menu 0.67 ms, 1x 0.30 ms, so 2x (RmlUi's own choice) is
the default; GPU memory for the UI's images about 26 MB (40 MB with nested layers).

Exceptions: RmlUi's `shader` decorator (custom shaders) and `mix-blend-mode` aren't supported; a big blur is scaled back
up in one filtered step (RmlUi adds a second, exact one; a slowly moving blurred element may shimmer slightly); barriers
between UI passes are conservative (correct, not the fastest); a swapchain that can't be copied (none we've seen) loses
backdrop filters and blends the UI over the screen in linear light.

## Part 6d result (2026-11-21)
Done. **The UI tab.** Pages from four templates (blank, pause menu, HUD, settings), shown over the scene in the viewport
while they're built; elements selected by a click in the viewport or the tree and outlined; their id, classes, text and
common styles changed in an inspector; eight widgets from a palette (panel, title, label, button, image, slider,
checkbox, text box), each with an id of its own; move up, move down, delete; undo and redo per page; **Put in the
scene** and the Inspector's **+ Add component ▸ UI document…**; NoorCode for anything else, the viewport and the tab
following the file (the tab reads a page changed elsewhere again within a second, and refuses an edit started from its
old tree rather than make it in the wrong place). Underneath: `noor::ui::PageSource` (`page_source.h`) reads a page's body with where each element sits in its text
and makes each edit a small splice of it, so hand-written formatting, comments and style sheets survive (an edit that
would break the page is refused); `noor_doc_ui` (editor API v33); `noor_viewport_set_ui`, `ui_pick` events and
`Ui::element_at` / `element_box`. A **built-in theme** in the default style sheet (`noor-panel`, `noor-button`, inputs:
RmlUi's have no look of their own). **Documents in the editor's Play:** the viewport attaches a `WorldUi` to the
playing world (ui_document components and scripts' pages, with the mouse and focus keys), and lets go of the world
before the document stops it.

Proved: pages read with paths and attributes in any quoting, a `<body>` inside a style sheet's comment not taken for the
body (a bug the test caught), edits that change only their own text (attributes, text escaped, style properties one at
a time, widgets on lines of their own with unique ids, removal with the line, moves), broken markup refused with its
line, every template taking every widget (unit); new pages, edits written to the file, undo and redo, an edit made by
hand meanwhile kept by undo, mistakes refused with nothing written, a page that doesn't read answering with the reason
(API test); the smoke test builds a menu in the tab on a blank page (a panel, a title, two buttons, ids, text, styles),
sees the viewport show it with the selection outlined, clicks Resume in the viewport and gets it selected, undoes and
redoes, changes the file behind the tab's back and sees the tab read it again, puts the page in the scene and plays it: the game shows it, and after Stop the builder's preview is back.

Exceptions: typing into a text box in the editor's Play doesn't work yet (the viewport passes keys, not typed text; it
works in noor_player and built games); the tab edits one element at a time (no multi-select, drag and drop, or copy and
paste of elements); styles beyond the inspector's nine common ones are written in NoorCode; while a page is previewed,
clicks on it select its elements, not the scene's entities behind it.

## Part 6e result (2026-11-21)
Done. **Gamepads:** SDL's (`platform::Gamepads`): Xbox, PlayStation, Switch and generic pads read alike, plugged in and
out any time; four players' slots, a pad plugged back in getting its old slot. **Bindings** are keys, pad buttons or one
direction of a stick or trigger, by name (`Space`, `Pad.South`, `Pad.LeftX-`, `Pad.RT`), in `Settings/input.json`; the
default map has the usual pad controls; sticks read smoothly past a round dead zone (`dead_zone`), sticks and triggers
press past `press`. **Players** 1 to 4 (1: keyboard, mouse and the first pad): `noor.input.down(action, player)` and C#'s
`Input.Down(action, player)`; `pad_connected` / `pad_disconnected` game-wide messages. **Rebinding:** `bindings`,
`rebind` (a control taken from another action moves), `reset_bindings`, `last_pressed` (a settings menu's "press a
key"), `save_bindings` (only what changed, to the player's own `input.json` in `%APPDATA%\NoorEngine\<game>`, read over
the game's map at the next start); one request for Lua and C# alike (`runtime::api::input`, rt API v19). **Menus** follow
the first pad (d-pad or stick moves focus, South presses, East is Escape). noor_player gained `--pad-script` (a
simulated pad, for tests) and `--user-dir`.

Proved: binding names both ways, the default map's pad controls, the round dead zone and smooth values, the keyboard
being player 1's only, button, stick and trigger presses, what was pressed, pads plugged in and out as messages,
rebinding, moving, resetting, saving only what changed and reading it back over the game's map (unit); a simulated pad
moves a menu's focus with the d-pad and the stick, presses its buttons, is unplugged and back as player 1 again, and a
second pad jumps as player 2, the same from Lua in the project and Lua and C# in a built game; rebinding survives a
restart in Lua and C#; the pad runs NoorPlatformer's hero left and jumps (`player.gamepads`).

Exceptions: pads in the editor's Play (its viewport has no SDL: pads work in noor_player and built games); rumble, gyro,
touchpads, lights; button pictures by the pad's make; the right stick isn't part of `look_x` / `look_y` (scripts read
`look_stick_x` / `look_stick_y` with their own speed); the tests drive a simulated pad, so reading a real pad through SDL
is checked only as far as it starts cleanly with none plugged in: it needs a try with a real one.

## Part 6: done
UI documents (RmlUi behind our API, [ADR-041](../decisions/ADR-041-game-ui.md)), shown in games and the editor's Play,
driven by scripts in Lua and C#, with the effects that make menus look good, built in the editor's UI tab, and driven by
mouse, keyboard and gamepads, with bindings players can change and keep. Next: part 7, saving and loading.

## Part 7a result (2026-12-11)
Done. **Saved games:** `noor.save(slot, data [, version])` / `noor.load(slot)` (data and `{slot, saved, version, game,
from_backup}`), `noor.saves()`, `noor.delete_save(slot)`; C#'s `Saves.Save` / `Load` (`As<T>()`) / `List` / `Delete`. One
JSON file per slot in the player's folder (`%APPDATA%\NoorEngine\<game>\saves`; the editor's Play: the project's
`.noor/user`, so testing never touches a player's saves), versioned twice: `noor_save` is the engine's format (upgraded by
the engine; newer ones refused) and `version` the game's data version (scripts upgrade their data: the docs show how).
**Written safely:** `fs::write_file_safely` writes the new save beside the old one, flushes it to the disk itself
(`FlushFileBuffers` / `fsync`), keeps the old one as `.bak` and swaps them in one write-through atomic step; a damaged
save falls back to its backup with a warning. **Settings** (`noor.settings()` / `noor.save_settings(t)`, C#'s
`Saves.Settings`) live apart from saves. One request for Lua and C# alike (`runtime::api::saves`, rt API v20). Slot names
are checked (Windows' reserved names too). [Saving and loading](../scripting/SAVING.md).

Proved: slot names; saves read back to the bit (doubles, big integers, text); the save before kept; a crash at each of a
save's three steps losing nothing, and the next save working; damaged saves (cut short, garbage, not a save, gone) falling
back to the backup, and both damaged reported; a format 1 save kept in the tests loading (it must forever); a newer format
refused; listing, deleting, settings and their backup; the scripts' request (unit, `test_saves.cpp`); a game's next
version loading and upgrading its first version's save, in Lua in the project and C# in a built game, each loading the
other's saves, the files on the disk, and a save cut in half falling back with a warning (`player.saves`). Measured: a
small save 3 to 5 ms (the disk's wait), 1.5 MB 16 to 18 ms.

Exceptions: saving waits for the disk on the calling script (no background saving yet: a quiet moment is the advice);
entities in a save are just their id's text; slot names are plain letters (a player's own name for a save goes in its
data). Next: **7b**, the `persist` component, which brings a level back as it was saved (below).

## Part 7b result (2026-12-11)
Done. **The `persist` component** (Inspector ▸ Add component ▸ **Saved with the game**; an **Only** field limits which
components come back): an entity with it, and everything under it, is saved with every `noor.save` (the save's
`"world"`: each entity in the scene format, its body's motion, its script's `on_save()` / C#'s `OnSave()`), and
`noor.load` brings it back at the start of the next frame, if the save is of the scene being played: persisted
entities that weren't there are destroyed, saved ones are set back (name, layer, tags, parent, transform, components)
or made again with their ids, the spawn counter is set back, the new ones start, then bodies get their motion back
(teleported, linear and angular velocity) and scripts their state (`on_load(state, version)`, C#'s `OnLoad`).
`noor.load(slot, false)` / `Saves.Load(slot, restore: false)` only reads. A save of another scene loads its data, not
its level (`info.restored`, `info.level_problem`). `runtime/persist.h`; `World::restore`, motion access (physics
registers it), `spawned_count`; `scene::entity_to_json` / `entity_from_json` public.

Proved: a level saved, played on (picked up, moved, spawned, changed) and loaded comes back to the bit: entity data
equal, what was gone gone, what was spawned back with its id and the next spawn's id the same, what was spawned later
gone, "only" components, scripts' state after the new entities started, motion put back, a save of another scene and
damaged ones refused, reading without restoring (unit, `test_persist.cpp`); a level saved while a crate falls, then
changed, comes back in a second run (coin A gone, coin B back, the door script's count), and the crate lands on the same
bit after 20 physics steps with and without the trip through the save, in Lua in the project and C# in a built game,
both languages the same (`player.persist`; with the velocity's restore switched off, it fails by 1.5 m); the Inspector
adds and limits the component, undo removes it (smoke test).

Exceptions: only the scene that was saved comes back (changing levels is part 8); the physics engine's own caches
(contacts, sleeping) aren't saved, so a body resting on another may settle a little differently after loading (bodies in
the air go on to the bit); a persisted entity reparented by a script to one that's made again later in the scene's
order isn't reordered; characters' jump state starts again.

## Part 7: done
Saved games and settings that survive crashes and power cuts and older versions of the game (7a), and levels that come
back as they were saved (7b), from Lua and C#, in the editor's Play and built games. Next: part 8, levels.

## Part 8a result (2026-12-11)
Done. **Changing levels** inside the running World (its systems stay: scripts, physics, sound, UI): `noor.change_scene(path,
{fade, loading, spawn})`, C#'s `Noor.ChangeScene`; a fade to black on real time (it runs while paused), a frame of a
loading page, the swap at the start of a frame, the fade back; `scene_changed` / `scene_change_failed` messages;
`noor.scene()` / `Noor.Scene`. **Kept entities** (`keep`, Inspector ▸ Kept between levels) stay with their scripts'
state; a level's own copy of a kept entity (same name) gives way to the one brought; kept `player`s go to the spawn
point. **Levels remember** what persisted in them when left (`World::level_memory`), and **saves** carry every level
visited: loaded elsewhere, a save goes back to its level first (`info.scene`), when it has a level to bring back
(something persists, or levels are remembered: a save of the game's data alone leaves the game where it is). Scene ids for UI pages' events come
from the session (a kept page keeps its listeners); a level's (or a spawned prefab's) `ui_document` opens as it starts;
spawn ids skip ones in use. rt API v21 (`levels_op`). The player's report has the level numbers. [Levels](../scripting/LEVELS.md).

Proved: a change keeps what's kept and ends the rest, the player brought wins, spawn points, the message after the new
level started, the fade's frames (even paused), levels remembering when left and found again, a save made in one level
loaded from another, mistakes (no such scene, a scene that won't load, a change during a change) leaving the game where
it was, 100 changes leaving the same entities, listeners and memory of levels, spawn ids never repeating (unit,
`test_levels.cpp`); three levels walked through and back in Lua in the project and C# in a built game, the same line in
both (a fade and a loading page, a level's own page open, the coin remembered, one player at the spawn point, a save
made in level 3 loaded in level 2 going back there with the player where they saved), 20 and 800 changes with the same
entities and listeners and memory (one run differs from another by up to about 10 MB, the driver's own; 8b's rooms made
the old 20-against-120 check trip on that noise, so it compares 20 with 800) (and by hand: 120, 420 and 820 changes, 446.9, 445.8 and 446.6 MB), the frame of a
change measured: the swap about 0.3 ms, the frame with it 50 to 100 ms (`player.levels`); the Inspector's keep (smoke
test).

Found and fixed on the way: something destroyed in the same frame as a save (or a change of level) was saved as still
there; a save on a slow disk (370 ms on this machine's E: drive) tripped Lua's endless-loop watchdog, which now doesn't
count time spent waiting for the disk.

Exceptions: the swap's frame does all the loading (no background loading: 9A's streaming); additive rooms are 8b; in
the editor's Play, another level's CSG is as it was last cooked.

## Part 8b result (2026-12-11)
Done. **Rooms**: another scene inside the level under one entity (a `room` component, `{"scene": path}`;
`scene/rooms.h`): its entities placed under it with ids derived from the room's (the same scene many times, the same ids
every run), rooms in rooms (8 deep; a scene holding itself refused). Placed in the editor (Inspector ▸ Add component ▸
**Room (another scene)**; the viewport shows the contents, made from the scene each time) and filled when a level starts
or arrives; added while playing with `noor.add_scene(path, position, euler, parent)` / C#'s `Noor.AddScene`
(`World::add_scene`), taken away by destroying the room's entity. **Saves and level memory remember rooms**: rooms there
then come back (made from their scenes, what persisted in them as it was), rooms added since go.

Proved: contents, derived ids, parents, nested rooms, a room holding itself and a missing scene reported; a room added
while playing carried by its entity's place and turn and taken away whole; a level's rooms filled on arrival; a saved
level bringing back an added room (its coin still picked up) and taking away one added after the save (unit,
`test_rooms.cpp`); in the tour (Lua in the project, C# in a built game) a room placed in Level1 is there, a shop added
in Level3 (its gem picked up) comes back with the save loaded from Level2 (`player.levels`); the Inspector adds a room
and undo removes it (smoke test).

Exceptions: CSG brushes inside rooms (cooked models are kept by entity id; a room's ids are made as it arrives); a
room's lights and sky join the level's.

## Part 8: done
Levels: changing scenes with fades and a loading page, kept entities and spawn points, levels and saves remembering
what persisted, and rooms added into a level in the editor or while playing; Lua and C#, editor's Play and built
games. Next: part 9, navigation.

## Part 9a result (2026-12-11)
Done. **Navmeshes** with Recast Navigation 1.6.0 (zlib, hash-pinned, behind `noor::nav`;
[ADR-042](../decisions/ADR-042-navigation.md)): tiled from the start (64 cells of 0.2 m; 64-bit polygon references for
9A's worlds), baked from physics' static world (`PhysicsSystem::static_triangles`: colliders that don't move, terrain,
scattered trunks), the same triangles and settings giving the same bytes. A level uses navigation when an entity has a
`navmesh` component (its fields over `Settings/navigation.json`); others pay nothing. **Cooked ahead**
(`noor_cli bake-nav`, and `noor_cli build` for every level) into `.noor/cooked/nav/<scene id>.noornav`, checked by a key
of the triangles and settings; a stale or missing one is baked as the level starts, with a warning. **Paths** for Lua
(`noor.nav.path`, `closest`, `info`) and C# (`Nav.Path`, `Closest`, `Info`) through one request (`api::navigation`, rt
API v22): the points to walk, and whether the goal is reached. [Navigation](../scripting/NAVIGATION.md).

Proved: a path round a wall's end past the corners worked out by hand, its length within 5 % of the hand-made one, never
through the wall; an island that can't be reached (the path ends at the near edge); too steep a slope and too high a
step not walkable, a gentle ramp and a low step walkable; a floor four tiles across crossed; the same bake twice
byte-identical; a cooked file read back giving the same paths (unit, `test_navmesh.cpp`); a walker following the
navmesh's path round a wall to its goal, baked at the level's start, then cooked by `noor_cli bake-nav`, in Lua, and
cooked by `noor_cli build` in C# in a built game (`player.navigation`). Measured: Hillside's 157,782 triangles into 421
tiles in about 450 ms; a path across a simple floor of 16 tiles about 2 µs.

Exceptions: agents, avoidance and off-mesh links are 9b; tilemap grids 9c; the editor's drawing and Bake button 9d;
rooms added while playing aren't in the navmesh; one agent size per level; a level change makes the new level's
navmesh (as its first frame starts) but that isn't tested separately yet.

## Part 9b result (2026-12-11)
Done. **Agents**: an entity with a `nav_agent` component walks the navmesh by itself once a script says where
(`noor.nav.move(e, point)`, C#'s `Nav.Move`; `stop`, `agent`), with Detour's crowd (`nav::Crowd`): following its path,
slowing to arrive, steering round other agents (avoidance and separation as Recast's demo has them at best), on the fixed
step, keeping its height above the navmesh, facing where it walks. Its entity says `arrived`, `unreachable`, `blocked`
(no half metre of progress in 4 s: boxed in by others standing round its goal) and `nav_link` (`{kind, id}`) as it takes
a link. **Links**: a `nav_link` component (`end`, `kind`, `radius`, `both_ways`) bakes a jump or ladder into the
navmesh (`nav::Link`, in the bake key); paths and agents use it. The Inspector's Add component ▸ Navigation adds
navmesh, agent and link.

Proved: agents walk round a wall to their goals; 100 agents crossing in two groups never closer than 0.8 m (radius 0.4),
every one ending arrived or told it's blocked (94 and 6), a step timed; a link across a gap taken by the path query and
by an agent, reported while on it; a goal past a gap with no link: unreachable, stopped at the near edge; the same
steps giving the same walk to the bit (unit, `test_crowd.cpp`); three agents sent off by a director in a real game, one
round a wall, one over a jump link (heard as `nav_link` "jump"), one across the far floor, all arriving at their goals,
the same line in Lua in the project and C# in a built game (`player.navigation`). Measured: a step for 100 agents 0.2 to
0.3 ms on average, 0.5 ms at worst.

Found on the way: agents can't squeeze onto exact spots others crowd round (arrived now counts stopping within the
agent's own width), and can be boxed in by agents already standing at their goals (now `blocked`, never waiting forever);
"no progress" is measured by moving, not by getting nearer, since going round a wall takes an agent further away first.

Exceptions: agents are moved by navigation, not physics (no character controller with a nav_agent yet); no "make way" for
agents standing in the way; tilemap grids are 9c; the editor's view of the navmesh 9d.

## Part 9c result (2026-12-11)
Done. **Grid paths**: `noor.nav.grid_path(map, from, to)` (C#'s `Nav.GridPath`) walks a tilemap's cells by what its
tileset says (walls `solid`, water and lava the new `blocked`, slow ground the new `costs`), with layers over the ground
(props), on square, isometric and hexagonal maps, from world points or cells, without a navmesh (`nav::grid_path`, A*,
our own: Recast has nothing for grids). Changing a tile changes the next path. Sparky's Ashen Depths tiles and bestiary
are in `art/ashen_depths`; her demo map, The Flooded Keep, is the test.

Proved: paths against answers worked out by hand (round a wall with 4 and 8 neighbours, no corner cut; slow ground crossed
when going round costs more and not when it costs less; the nearest cell for a goal that can't be reached; hexagons;
the same path every time) and timed on a 256 × 256 map (about 4 ms corner to corner, a quarter of it blocked) (unit, `test_grid_paths.cpp`); in a real game, the
cleric's way to the spider in The Flooded Keep: with the iron gate shut, 21 steps by a ladder through the crypt and
the chapel, never through water or lava; the gate opened by a script, 18 steps through it; then walked; and round a
wall on an isometric and a hexagonal map, ending on their goals. All against answers worked out apart (Dijkstra in
Python, `tools/samples/make_flooded_keep.py`), in Lua in the project and C# in a built game (`player.navigation`).

Found on the way: in Sparky's map the gate alone doesn't open a shorter way to the vault's key (a barrel and the lava
close the smelter's side of it), which is why the test goes to the spider instead; the map had a story the generator's
own Dijkstra caught before the engine was asked.

Exceptions: paths go through cells where characters stand (they aren't part of the map: games mark taken cells
themselves); no agent component for grids (a script walks the points, as the Keep's director does); the milestone's
"agents reach their goals on a tilemap" is met by that script, not by a `nav_agent`.

## Part 9d result (2026-12-11)
Done. **The navmesh in the editor**: the Inspector's Navmesh card bakes it (**Bake**: the scene as it is now, saved or
not, written where games read it; the same as `noor_cli bake-nav`) and shows it (**Show navmesh**: see-through cyan in
the viewport, a shade per polygon, hidden by walls like the floor; jumps and ladders as yellow lines), and says what was
baked. Editor API v34, `noor_doc_navigation`.

Proved: baking refused with no navmesh component (the reason says what to add) and while playing; a floor, a wall and a
jump link baked, the cooked file written under the scene's id, shown and hidden, and read back the same by a project
opened again (API, `test_document_api.cpp`); in the real editor, the card's Bake button pressed, the navmesh drawn (one
more see-through draw) and taken away again, with a screenshot (`editor.smoke`).

Exceptions: the editor doesn't tell when the baked navmesh is out of date (games do, and bake again as the level
starts); baking holds the editor while it runs (about half a second for Hillside).

## Part 9: done
Navigation: navmeshes baked from the static world, paths, agents in crowds with jump and ladder links, grid paths on
tilemaps (square, isometric, hexagonal), and the navmesh baked and shown in the editor; Lua and C#, editor's Play and
built games. Next: part 10.

## Part 10: how it's split (2026-12-12)
- **10a NoorPlatformer**: respawn at checkpoints, a pause menu (a UI document), a second level (a door changes scene,
  the run's coins and time carried), a best time saved between runs.
  **Result (2026-12-12): done.** Two levels, the hero kept between them with the run (coins, time); checkpoints that
  spikes and pits send you back to; a pause menu (Esc / Start: Resume, Restart run, the best run); the best time saved
  and shown at the end. Proved by `sample.noorplatformer_run`: the autopilot finishes both levels, a second run reads the
  best back, and a simulated pad falls into a pit (back at the Start), pauses (the clock stops for exactly the pause) and
  resumes from the menu; the golden picture, the gamepad test and the built game playing the same still pass. Found on
  the way: the old autopilot only finished Level 1 because spikes bounced it back to try again; with checkpoints it
  looped forever, so it now looks ahead with raycasts. And my first cave had a pit just where a leap off the shelf
  lands, and a checkpoint the hero flew over (checkpoints are now tall gates). Not here: a Quit button (no
  `noor.quit` yet).
- **10b NoorIsometric**: enemies that find their way to Coth with grid paths, a door to a second room.
  **Result (2026-12-12): done.** Slimes that find their way to Coth with grid paths (round pillars, and through the door
  once it's open: the key sets one tile); the Cellar beyond it with a chest; hearts; an autopilot that plays with grid
  paths. Proved by `sample.noorisometric_run`: the autopilot reaches the chest (in under 10 s, with a hit on the way);
  a Coth who stands still is caught, the Room starts again with his hearts refilled, and he can walk in it. Found on the
  way: a level reloaded under the same name keeps its entities' ids, so "the old map has gone" can't be told by
  `e:exists()`; scripts take a level as started when the change is over (`noor.scene()`'s second value). NoorPlatformer
  had the same mistake in Restart run (10a), found by the new test and fixed. The enemies are slimes drawn by the
  generator, not Tom's other Uncounted characters (they're real friends' likenesses, not cleared for this).
- **10c Alden on Hillside** (the open question below, decided for Alden: it also exercises water, animation and the big
  world): a menu, saving, and a companion who follows by navmesh.
  **10c result (2026-12-12): done.** Alden's lost map (`Hillside_Adventure`): Alden played in third person, Coth
  following by navmesh paths, three pages to find, a pause menu that saves and loads (Tom chose the box Alden and Coth).
  Proved by `sample.hillside_adventure` (the pages found by the autopilot with Coth along; saved after one page and
  loaded back with a pad). Found on the way: a level's first path request, baking its uncooked navmesh, tripped the Lua
  watchdog (now engine time); and Tom spotted Alden rubber-banding: his clips' root motion played on the model while a
  script moved him (root motion is back on; the test watches his hips). Not yet: the camera doesn't avoid trees and
  walls; Coth only follows (he doesn't help find pages).
- **10d Templates**: First-Person and Third-Person (spec 24.1), made from those samples.
  **10d result (2026-12-12): done.** Templates First-Person (the yard, a controller with a camera, interactions: a
  door and a lamp used with E) and Third-Person (Ward, an orbiting camera, idle/walk/run), made from the editor's own
  player scripts. Proved by `cli.template_FirstPerson` / `_ThirdPerson`: made by `noor_cli new`, played under validation;
  the door opens with a pad's E; Ward walks with his hips over him. Not here: choosing Lua or C# when creating (the
  templates are Lua), Empty 3D and the other spec 24.1 templates.
- **10e The gate**: the milestone reviewed against its table, docs and numbers checked, what's left written down.

  **10e result (2026-12-12): done.** The [review](M9_GAMEPLAY_REVIEW.md): the gate passes, two clauses read honestly
  (goldens and yardstick baselines changed only where samples became games on purpose, each recorded); the adventure got
  its built-game check (`player.hillside_adventure_built`, identical to the digit); NoorPlatformer's and NoorIsometric's
  yardsticks measured again; the noisy GPU timings and the exceptions written down.

## Part 10: done
The samples became small games (a two-level platformer with checkpoints, a menu and a best time; an isometric dungeon
with slimes on grid paths; Alden's lost map on Hillside with Coth following by navmesh and saving), two 3D templates,
and the [review](M9_GAMEPLAY_REVIEW.md). **The gameplay foundations are done.** Next: 9A part 2, the big world.

## Highest risks (settle early)

1. **UI: our own or a library.** A retained UI with layout, focus, gamepad navigation, text input and themes is a big
   system. RmlUi (MIT; HTML/CSS-like documents, used in shipped games) would bring layout and styling at once, but
   its own document format and a second text renderer beside ours. Our own, on the HUD we have, keeps one look, one
   font system and the editor's style. **An ADR in part 6 decides, from a prototype of the same pause menu both ways.**
   My lean is our own, kept small, with RmlUi as the fallback if layout becomes a project of its own.
2. **Coroutines and determinism.** `noor.wait` must resume on fixed steps, not frames, or built games drift. A
   paused coroutine can't be saved (part 7 saves data, not running code), which the docs must say plainly.
3. **Navigation: Recast/Detour** (zlib) is the standard and the safe choice; the risk is baking time on Hillside-sized
   terrain and later on 9A's streamed worlds (tiled navmeshes from the start, so part 9 doesn't block 9A).
4. **Saving what's in a world.** Generated content (9B–9E) is regenerated, not saved; only what changed is (ADR-039's
   rule). Part 7's `persist` must fit that from the start.
5. **Small-game cost.** Each part is measured on the yardsticks: a project using none of it gets no new threads,
   memory or frame time.

## Open questions

1. **UI authoring:** a visual UI editor (drag widgets, like Godot's Control nodes) is the plan; is a code-first way
   (build menus from Lua, like an immediate-mode GUI) wanted as well, or only for debugging tools? (My call: both,
   since the HUD already is code-first.)
2. **Which 3D sample grows in part 10:** Alden on Hillside (a third-person adventure: a companion, a quest-ish task,
   saving) or NoorFPS-lite (a shooter: enemies with navigation, a menu)? Tom leans 3D; I'd take Alden on Hillside,
   because it also exercises water, animation and the big-world path 9A takes next.

## Not here (later)

Networking and multiplayer (spec: its own milestone); dialogue trees and quest systems (game-level, built from these
parts); behaviour trees and state machines for AI beyond navigation (after part 9, when a game needs them); localisation
of UI text (with the UI's text pipeline, after part 6); 2D lighting and normal-mapped sprites (ideas inbox).
