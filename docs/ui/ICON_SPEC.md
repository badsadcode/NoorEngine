# NoorEngine icon set: brief for Sparky

> **Delivered** (v1, 198 designs, 2026-12-11) and in the repository: [art/icons/](../../art/icons/). Keep this file as the list of
> ids; new icons get a new row.

Hi Sparky! 👋 This is the list of icons for **NoorEngine**, Bad Ideas Works' game engine. Tom designs the games and
Sage (the AI who writes the engine) wires the icons in. Your BWCK set was a joy to use, so this brief follows the same
shape: style first, then the technical rules, then the lists.

There are three sets:

| Set | Where it shows | Who sees it |
|---|---|---|
| **A. NoorEditor** | The editor's toolbars, panels, Inspector, Content Browser | Tom, making games |
| **B. Game UI kit** | Inside games made with NoorEngine: button prompts, menus, a starter HUD | Players of those games |
| **C. App and file icons** | Windows: the editor's icon, the player's, project and scene files | Everyone |

Status in the tables: ✅ the feature exists today (needs an icon now) · 🔜 coming soon · 💡 later.
**Please do set A's ✅ first, then C, then B**, then 🔜, then 💡 if you're having fun.

---

## 1. Style

The editor is **dark and violet**: night-sky purples with one bright violet accent. Think Blender or Godot's editor,
but a little friendlier, with your BWCK clarity.

| | |
|---|---|
| **Look** | Flat line icons with **one accent fill** where it helps (the thing the tool makes or touches). Rounded caps and joins. |
| **Backgrounds** | Icons sit on panels `#191623` and raised cards and buttons `#211D2E`; hover is lighter, and they must stay readable on the window background `#121019` too. |
| **Line colour** | `#E7E3F2` (the editor's text colour). Secondary details: `#9A93B0`. |
| **Accent** | One per icon, from its **category colour** (table below). The studio violet `#7C4DFF` is for the main actions: Play, Save, Build. |
| **Perspective** | 3D things (box, terrain, a model) in a simple **3/4 view**, the same angle in every icon. 2D ideas (grid, snap, layers) straight on. |
| **Detail** | Must read at **16 px**: if a detail disappears at 16 px, drop it. 3 to 4 shapes per icon at most. |
| **Consistency** | The same cube wherever a 3D object appears, the same cursor wherever selection appears, the same small **"+" badge** (bottom right) for "create or add", and the same small **"≡" page** for "a file of that kind". |
| **Text** | No letters, except where a letter *is* the symbol (the keyboard and gamepad prompts in set B). |

### Category colours (the accent fill)

| Category | Colour | For |
|---|---|---|
| Select and transform | `#22D3EE` cyan | select, move, rotate, scale, snap, gizmo space |
| Objects and geometry | `#F0A35E` warm orange | shapes, brushes, models, prefabs |
| Materials and images | `#C77DFF` lilac | materials, textures, sprites, UV |
| World | `#7BD88F` green | terrain, water, scatter, weather, navigation |
| Gameplay | `#F06A6A` coral red | players, scripts, triggers, spawn points, saving |
| Light and sky | `#FBBF24` yellow | lights, sun, sky, fog, cameras' exposure |
| Animation and effects | `#F472B6` pink | animation, timelines, particles, tweens |
| Sound | `#6AA8F0` blue | audio sources, listener, buses |
| Code and data | `#A3E635` lime | Lua, C#, the console, procedural graphs |
| File, edit, view | none (lines only) | open, save, undo, layout, panels |

The colours sit beside the editor's own: violet `#7C4DFF`, cyan `#22D3EE`, green `#4ADE80`, amber `#FBBF24`, red
`#F87171`, and the axis colours X `#F06A6A`, Y `#7BD88F`, Z `#6AA8F0`.

---

## 2. Technical rules

These differ a little from BWCK's, so the editor can tint the icons with its theme:

* **SVG masters**, `viewBox="0 0 24 24"`, artwork inside 20 × 20 (2 px padding), **1.5 px strokes**.
* **Line parts use `stroke="currentColor"`** (the editor gives them the text colour, a dimmer one when disabled).
  **The accent part is one filled shape with `class="accent"`** and its category colour as `fill`. That way the editor
  can tint lines and keep the accent, or tint both.
* **Flat files:** no `<g transform>`, no `<style>`, no filters, no masks, no bitmaps, no `<text>`. Paths, circles,
  rects and lines only. (They're turned into Avalonia vector shapes, which gets fiddly with transforms.)
* **PNG too** (transparent) at **16, 24, 32 and 48 px**: `png/24/tool-move@24.png`. They're for the game UI kit (set
  B: game UI loads images) and for places that can't draw SVG.
* **Names:** `category-name`, lower-case with dashes, exactly the ids below: `tool-move.svg`, `asset-scene.svg`.
* **States:** one design per icon. The app draws hover, pressed, selected and disabled itself.
* **Deliver:** a zip with `svg/`, `png/16`…`png/48`, the app icons (set C) in their own folder, and a **contact sheet**
  (every icon on `#191623` at 24 and 48 px, with its id) so Tom can check the set at a glance. A `manifest.json` like
  BWCK's (`id → label, set, status`) would be lovely.
* **Licence:** the icons are in NoorEngine's public repository (MIT), and set B is shipped inside people's games
  (confirmed by Tom: Sparky is part of Bad Ideas Works).

---

## 3. Set A: NoorEditor

### A1. Viewport tools and the top toolbar

| id | Name (shortcut) | What it does | Visual idea | Status |
|---|---|---|---|---|
| `tool-select` | Select (Q) | Click things to select them | Cursor arrow | ✅ |
| `tool-move` | Move (W) | Drag along the axes | Four-way arrow cross | ✅ |
| `tool-rotate` | Rotate (E) | Turn things | Circular arrow round a dot | ✅ |
| `tool-scale` | Scale (R) | Resize | Small box to bigger box, diagonal arrow | ✅ |
| `play-play` | Play (Ctrl+P) | Runs the game in the editor | Triangle, studio violet | ✅ |
| `play-stop` | Stop | Ends the game, the scene back as it was | Square | ✅ |
| `play-pause` | Pause | Freezes the running game | Two bars | 🔜 |
| `play-step` | Step one frame | Advances a paused game by one frame | Bar plus small triangle | 🔜 |
| `file-save` | Save scene (Ctrl+S) | Saves the scene | Floppy or down-arrow-into-tray | ✅ |
| `file-open` | Open scene | Opens another scene | Folder opening | ✅ |
| `file-new-scene` | New scene | Makes an empty scene | Page with "+" | ✅ |
| `file-build` | Build game | Makes the game a program of its own | Box with an arrow out, studio violet | ✅ |
| `edit-undo` | Undo (Ctrl+Z) | Goes back a step | Curved arrow left | ✅ |
| `edit-redo` | Redo (Ctrl+Y) | Forward again | Curved arrow right | ✅ |
| `edit-delete` | Delete | Removes what's selected | Bin | ✅ |
| `edit-duplicate` | Duplicate (Ctrl+D) | A copy beside it | Two overlapping squares | 🔜 |
| `view-frame` | Frame selected (F) | The camera looks at the selection | Corner brackets round a dot | ✅ |
| `view-2d` | 2D view | Looks straight down at 2D games | Flat square with a grid | ✅ |
| `view-3d` | 3D view | The free camera | Cube with an orbit arc | ✅ |
| `view-grid` | Grid | Shows or hides the grid | 3 × 3 grid | 🔜 |
| `view-snap` | Snap | Moves in grid steps | Magnet over a grid dot | 🔜 |
| `view-space-local` | Local axes | The gizmo follows the object's turn | Tilted axis cross | 🔜 |
| `view-space-world` | World axes | The gizmo follows the world | Upright axis cross with a globe hint | 🔜 |
| `view-stats` | Render stats | What the frame costs | Little bar chart | ✅ |

### A2. Panels (tab headers and the Window menu)

| id | Panel | What's in it | Visual idea | Status |
|---|---|---|---|---|
| `panel-scene` | Scene | The tree of everything in the scene | Indented list with a small tree | ✅ |
| `panel-inspector` | Inspector | The selected thing's settings | Sliders on a card | ✅ |
| `panel-viewport` | Viewport | The 3D view | Window with a small mountain | ✅ |
| `panel-content` | Content Browser | The project's files | Grid of tiles | ✅ |
| `panel-console` | Console | Messages and errors | Speech box with ">_" lines | ✅ |
| `panel-code` | Code | The script editor | Page with `</>` | ✅ |
| `panel-animation` | Animation | Characters' clips and state machines | Running figure in a frame | ✅ |
| `panel-timeline` | Timeline | Animating anything over time | Keyframe diamonds on a line | ✅ |
| `panel-effects` | Effects | Particles: fire, smoke, sparks | Spark burst | ✅ |
| `panel-environment` | Environments | Sky, sun, fog, clouds | Sun over a horizon with a cloud | ✅ |
| `panel-water` | Water | Seas, lakes and rivers | Two waves | ✅ |
| `panel-render` | Render | Quality and display settings | Monitor with a sparkle | ✅ |
| `panel-tilemap` | Tilemaps | Painting 2D tiles | 2 × 2 tiles with a brush tip | ✅ |
| `panel-ui` | UI | Building menus and HUDs | Window with two buttons | ✅ |
| `panel-graph` | Procedural graph | Nodes that generate worlds | Three nodes with wires | ✅ |
| `panel-material` | Material | Surfaces: colour, roughness, metal | Shaded sphere | ✅ |
| `panel-texture` | Texture | Image settings | Picture frame with a mountain | ✅ |
| `panel-sprite` | Sprite | 2D sprite sheets and their animations | Film strip of a small figure | ✅ |
| `panel-navigation` | Navigation | Navmeshes and agents | Footprints along a path | 💡 |

### A3. Create menu (things you put in a scene)

Use the "+" badge only in the menu's own button (`create-add`); the entries themselves are plain.

| id | Creates | Visual idea | Status |
|---|---|---|---|
| `create-add` | The Create button itself | Big "+" in a rounded square | ✅ |
| `create-empty` | An empty entity | Dotted cube outline | ✅ |
| `create-box` | Box shape | Cube | ✅ |
| `create-sphere` | Sphere shape | Ball | ✅ |
| `create-capsule` | Capsule shape | Pill standing up | ✅ |
| `create-plane` | Plane (a floor) | Flat tile in 3/4 view | ✅ |
| `create-brush` | CSG brush (blocks you carve) | Cube with a corner cut away | ✅ |
| `create-camera` | Camera | Film camera | ✅ |
| `create-light-point` | Point light | Bulb with rays | ✅ |
| `create-light-spot` | Spot light | Cone of light | ✅ |
| `create-sun` | Sun | Sun disc with rays | ✅ |
| `create-player-first` | Player (first person) | Eye with a small crosshair | ✅ |
| `create-player-third` | Player (third person) | Figure seen from behind with a camera arc | ✅ |
| `create-terrain` | Terrain | Rolling hills | ✅ |
| `create-water` | Water | Waves in a basin | ✅ |
| `create-scatter` | Scatter (trees, rocks) | Three little trees | ✅ |
| `create-weather` | Weather zone | Cloud with rain inside a dotted box | ✅ |
| `create-emitter` | Particle emitter | Nozzle with sparks | ✅ |
| `create-sound` | Sound source | Speaker with waves | ✅ |
| `create-sprite` | Sprite (2D) | Small pixel figure | ✅ |
| `create-tilemap` | Tilemap (2D) | Grid with a few filled tiles | ✅ |
| `create-spawn` | Spawn point | Pin with a figure | ✅ |
| `create-trigger` | Trigger (an area that notices things) | Dotted box with an exclamation | 🔜 |
| `create-room` | Room (a scene added into the level) | Door in a frame with "+" | 🔜 |

### A4. Components (the Inspector cards' headers)

| id | Component | Visual idea | Status |
|---|---|---|---|
| `comp-transform` | Transform | Axis cross | ✅ |
| `comp-model` | Model | Cube with a mesh hint | ✅ |
| `comp-primitive` | Shape | Box and ball together | ✅ |
| `comp-rigidbody` | Rigidbody (physics) | Ball with a falling arrow | ✅ |
| `comp-collider` | Collider | Dotted outline round a cube | ✅ |
| `comp-character` | Character controller | Capsule with feet | ✅ |
| `comp-script-lua` | Lua script | Moon crescent with `</>` | ✅ |
| `comp-script-csharp` | C# script | Hash `#` with `</>` | ✅ |
| `comp-light` | Light | Bulb | ✅ |
| `comp-camera` | Camera | Film camera | ✅ |
| `comp-audio-source` | Audio source | Speaker | ✅ |
| `comp-audio-listener` | Audio listener | Ear | ✅ |
| `comp-animator` | Animator | Running figure | ✅ |
| `comp-sprite` | Sprite | Pixel figure | ✅ |
| `comp-emitter` | Particle emitter | Spark burst | ✅ |
| `comp-ui-document` | UI document | Window with buttons | ✅ |
| `comp-marker` | Marker | Map pin | ✅ |
| `comp-persist` | Saved with the game | Bookmark ribbon with a check | ✅ |
| `comp-keep` | Kept between levels | Backpack (Alden's!) | 🔜 |
| `comp-nav-agent` | Navigation agent | Figure with a dotted path | 💡 |

### A5. Assets (Content Browser tiles and file lists)

Each one is the "≡ page" with a small symbol, so files read as files and scene objects as objects.

| id | Asset | Symbol on the page | Status |
|---|---|---|---|
| `asset-folder` | Folder | Folder (no page) | ✅ |
| `asset-scene` | Scene (`.noorscene`) | Little landscape | ✅ |
| `asset-prefab` | Prefab (`.noorprefab`) | Cube with a link chain | ✅ |
| `asset-model` | Model (`.glb`, `.fbx`) | Cube | ✅ |
| `asset-texture` | Texture (`.png`, `.jpg`) | Mountain picture | ✅ |
| `asset-material` | Material (`.noormat`) | Shaded sphere | ✅ |
| `asset-lua` | Lua script (`.luau`) | Moon crescent | ✅ |
| `asset-csharp` | C# script (`.cs`) | `#` | ✅ |
| `asset-audio` | Sound (`.wav`, `.ogg`, `.mp3`) | Musical note | ✅ |
| `asset-animation` | Animation controller (`.nooranim`) | Running figure | ✅ |
| `asset-sprite` | Sprite sheet | Film strip | ✅ |
| `asset-tileset` | Tileset | 2 × 2 tiles | ✅ |
| `asset-ui` | UI page (`.noorui`) | Window with buttons | ✅ |
| `asset-environment` | Environment / sky (`.noorenv`, `.hdr`) | Sun and horizon | ✅ |
| `asset-graph` | Procedural graph (`.noorgraph`) | Three nodes | ✅ |
| `asset-effect` | Particle effect (`.noorfx`) | Spark burst | ✅ |
| `asset-timeline` | Timeline (`.noortimeline`) | Keyframe diamonds | ✅ |
| `asset-water` | Water look (`.noorwater`) | Two waves | ✅ |
| `asset-font` | Font | "Aa"-like curl (a shape, not letters) | 🔜 |
| `asset-unknown` | Anything else | Plain page | ✅ |
| `asset-missing` | A file that's gone or broken | Page with a crack | ✅ |

### A6. Status and small marks (12 to 16 px, often beside text)

| id | Means | Visual idea | Status |
|---|---|---|---|
| `status-info` | Information | "i" in a circle (a shape) | ✅ |
| `status-warning` | Warning | Triangle with "!" | ✅ |
| `status-error` | Error | Circle with a cross | ✅ |
| `status-ok` | All good | Tick in a circle | ✅ |
| `status-busy` | Working (cooking, building) | Three dots on an arc | ✅ |
| `mark-visible` / `mark-hidden` | Shown or hidden in the viewport | Open eye / closed eye | ✅ |
| `mark-locked` / `mark-unlocked` | Can or can't be edited | Padlock closed / open | 🔜 |
| `mark-prefab-link` | Part of a prefab | Small chain link | ✅ |
| `mark-modified` | Changed from the prefab or not saved | Small filled dot | ✅ |
| `mark-generated` | Made by a generator, not by hand | Small gear with a sparkle | 🔜 |

---

## 4. Set B: Game UI kit (shipped inside games)

These are for **players**, inside menus and HUDs that people build with the UI tab. Same line-and-accent style, but
**white lines** (`#FFFFFF`) so games can tint them any colour, and a little **bolder** (2 px strokes at 24 px) because
games are watched from a sofa. PNG at 32, 64 and 128 px as well as the SVG.

### B1. Button prompts ("Press ✕ to jump")

Shown when a game asks for a button. Generic shapes only: **no brand logos** and no console makers' names or colours.

| id | Shows | Status |
|---|---|---|
| `pad-face-south`, `-east`, `-west`, `-north` | The four face buttons, by **position**: a diamond of four circles with one filled | 🔜 |
| `pad-letters-a`, `-b`, `-x`, `-y` | The same buttons as letters in circles (one common layout) | 🔜 |
| `pad-shapes-cross`, `-circle`, `-square`, `-triangle` | The same buttons as the four shapes (the other common layout) | 🔜 |
| `pad-dpad`, `pad-dpad-up`, `-down`, `-left`, `-right` | The d-pad, one direction lit | 🔜 |
| `pad-stick-left`, `pad-stick-right`, `pad-stick-press` | A stick from above; pressed in | 🔜 |
| `pad-bumper-left`, `-right`, `pad-trigger-left`, `-right` | Shoulder buttons and triggers | 🔜 |
| `pad-start`, `pad-back` | Menu and back | 🔜 |
| `key-blank` | A keyboard key cap with room for a letter (the game writes it) | 🔜 |
| `key-space`, `key-enter`, `key-shift`, `key-ctrl`, `key-tab`, `key-esc` | Wide key caps, symbol only | 🔜 |
| `key-arrows`, `key-wasd` | Four arrow caps; a W A S D cluster | 🔜 |
| `mouse-left`, `mouse-right`, `mouse-middle`, `mouse-move` | A mouse with one part lit; with arrows | 🔜 |
| `pad-connected`, `pad-disconnected` | A gamepad; with a slash ("player 2's pad was unplugged") | 🔜 |

### B2. Menus

| id | Means | Visual idea | Status |
|---|---|---|---|
| `menu-play` | Play / Continue | Triangle | 🔜 |
| `menu-new-game` | New game | Triangle with a sparkle | 🔜 |
| `menu-save` | Save | Bookmark ribbon | 🔜 |
| `menu-load` | Load | Open book | 🔜 |
| `menu-settings` | Settings | Gear | 🔜 |
| `menu-controls` | Controls | Gamepad | 🔜 |
| `menu-volume`, `menu-volume-off` | Sound on / off | Speaker; speaker with a slash | 🔜 |
| `menu-display` | Screen settings | Monitor | 🔜 |
| `menu-back` | Back | Arrow left | 🔜 |
| `menu-quit` | Quit | Door with an arrow out | 🔜 |
| `menu-pause` | Paused | Two bars | 🔜 |
| `menu-slot-empty`, `menu-slot-used` | An empty save slot; a used one | Dotted card; card with a small landscape | 🔜 |

### B3. A starter HUD

Simple game pieces for templates and samples (games will often replace them with their own art).

| id | Visual idea | Status |
|---|---|---|
| `hud-heart`, `hud-heart-half`, `hud-heart-empty` | Health | 🔜 |
| `hud-coin` | Money or score | 🔜 |
| `hud-key` | A key | 🔜 |
| `hud-star` | A collectable or rating | 🔜 |
| `hud-timer` | Stopwatch | 🔜 |
| `hud-map-pin` | Objective marker | 🔜 |
| `hud-ammo` | Bullets or arrows | 💡 |
| `hud-crosshair-dot`, `hud-crosshair-cross` | Aiming | 🔜 |
| `hud-interact` | "Use" hint (a hand) | 🔜 |
| `hud-checkpoint` | Checkpoint reached (a flag) | 🔜 |

---

## 5. Set C: App and file icons (Windows)

Bigger and richer than the toolbar icons: soft shading is fine here, but keep the night-violet palette. Deliver as
PNG at **16, 24, 32, 48, 64, 128 and 256 px** (Sage packs them into Windows `.ico` files), plus an SVG master.

| id | For | Idea | Status |
|---|---|---|---|
| `app-editor` | NoorEditor (taskbar, desktop) | Something that says "Noor" and "making worlds": a star or crescent over a small world or cube, violet with a cyan glint | ✅ |
| `app-player` | noor_player and built games' default icon | A simpler sibling of `app-editor` with a play triangle (games will set their own) | ✅ |
| `file-project` | `.noorproj` (a project) | The app mark on a folder | ✅ |
| `file-scene` | `.noorscene` | The app mark on a page with a landscape | 🔜 |
| `file-prefab` | `.noorprefab` | The app mark on a page with a linked cube | 💡 |

---

## 6. Already in the repository (don't redo)

- **Alden Wayfarer**, NoorEngine's mascot (Noor's paintings in `docs/devlog/img/alden/`), and the devlog pictures.
- The editor shows a few text symbols today (✕ to close, ▾ for menus, ↺ to reset, ⏮ and ▶ in the timeline). Your
  icons will replace these: `ui-close`, `ui-dropdown`, `ui-reset`, `ui-first`, `ui-play-small` (12 to 16 px, lines
  only) would round the set off. ✅

Thank you, Sparky! 💜 If something here is unclear or you have a better idea for any of them, your idea wins: just
tell Tom, and he'll tell Sage.
