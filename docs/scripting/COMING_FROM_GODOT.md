# Coming from Godot

Tom (and many people) learned to make games in Godot. This page maps what you know there to NoorEngine, and says
plainly what NoorEngine doesn't have yet and when it's planned. It's kept up to date as features land.

The list of Godot features below comes from a real game: an old 2D platformer of Tom's, whose scripts lean on Area2D
(252 uses), signals (194), Timer (169), TileMap (103), AnimationPlayer (76), Camera2D (52), CharacterBody2D with
`move_and_slide` and `is_on_floor`, Tween, and instancing scenes. Those are the things a NoorEngine game needs too.

## The big ideas

| Godot | NoorEngine | Notes |
|---|---|---|
| A **node tree**; each node is one thing (Sprite2D, CollisionShape2D...) | **Entities** with **components**; entities can have children | One entity carries several components (a sprite, a collider, a script). Fewer, richer objects than Godot's tree |
| A **scene** (`.tscn`) | A **scene** (`.noorscene`) | Plain JSON you can read and diff |
| Instancing a scene inside another | A **prefab** (`.noorprefab`), with overrides | In the editor today; **from scripts at runtime: not yet** (planned: gameplay foundations) |
| **GDScript** | **Lua** (Luau) or **C#** | Lua is the GDScript-like one: quick, no compiling. `self.params` are your `@export` variables |
| `_ready`, `_process`, `_physics_process` | `on_start`, `on_update(dt)`, `on_fixed_update(dt)` | Fixed steps are 60 Hz, as in Godot |
| `queue_free()` | `e:destroy()` | |
| `get_node("Child")`, `$Child` | `e:child("Child")`, `noor.find("Name")` | |
| `add_to_group` / `get_nodes_in_group` | Entities have `tags` | **Not readable from scripts yet** (planned: gameplay foundations) |
| `@export var speed = 5` | `"script": {"params": {"speed": 5}}`, read as `self.params.speed` | Edited in the Inspector |

## Physics

| Godot | NoorEngine | Status |
|---|---|---|
| RigidBody2D / RigidBody3D | `rigidbody` (dynamic) + `collider`; in 2D add `"plane": "xy"` | ✅ ([2D physics](../decisions/ADR-040-2d-and-isometric.md)) |
| StaticBody2D | a `collider` with no rigidbody | ✅ |
| AnimatableBody (moved by code) | `rigidbody` `"type": "kinematic"`, moved from a script | ✅ |
| CollisionShape2D: rectangle, circle, convex polygon | `collider`: `rectangle`, `circle`, `polygon` | ✅ |
| **CharacterBody2D / 3D**: set `velocity`, call `move_and_slide()`, read `is_on_floor()`, `is_on_wall()` | `character` with `"motion": "script"`: set `e:set_velocity(v)`, it slides; read `e:is_on_floor()`, `e:is_on_wall()`, `e:is_on_ceiling()` | ✅ (2D part 2b). Or let NoorEngine handle gravity and jumping (`character_move`, `character_jump`), or use the ready-made `platformer` |
| One-way collision on a platform | `"one_way": true` on the collider | ✅ |
| **Area2D** (`body_entered`, `body_exited`) | a `collider` with `"trigger": true`; hooks `on_trigger_enter(other)`, `on_trigger_exit(other)` | ✅ |
| RayCast2D node | `noor.raycast(origin, direction, distance)` | ✅ (a function, not a node) |
| ShapeCast2D, `intersect_shape` | `noor.shape_cast(shape, from, to)`, `noor.overlap(shape, at)` | ✅ (2D part 2b) |

## Drawing, sound and effects

| Godot | NoorEngine | Status |
|---|---|---|
| Sprite2D, AnimatedSprite2D (SpriteFrames) | `sprite` + a `.noorsprite` sheet with animations | ✅ |
| `z_index`, `y_sort_enabled`, an unshaded material | the sprite's `layer` / `order`, `"sort": "y"`, `"unlit": true` | ✅ (2D part 3) |
| Camera2D (follow, smoothing, drag margins, limits) | an orthographic `camera` + `camera_follow` (`smoothing`, `dead_zone`, `bounds`), `"pixel_snap": true` ([Display](../rendering/DISPLAY.md)) | ✅ (2D part 6) |
| Project Settings ▸ Display: window size, fullscreen, stretch mode (`viewport`, `canvas_items`) and aspect, 3D scaling | `Settings/display.json`: `window`, `base_resolution`, `stretch` (`viewport`, `canvas`, `off`), `aspect`, `integer_scale`, `render_scale` ([Display](../rendering/DISPLAY.md)) | ✅ (2D part 6) |
| **TileMap**, TileSet, `set_cell` / `get_cell` | `tilemap` + a `.noortileset`; `e:set_tile(x, y, t)`, `e:tile(x, y)` ([Tilemaps](../fx/TILEMAPS.md)) | ✅ square, isometric, hexagonal (2D part 4); painted in the editor's 2D view (part 5) |
| ParallaxBackground / ParallaxLayer (`motion_scale`) | `parallax`: `factor`, `anchor` | ✅ (2D part 6); repeating layers not yet |
| AnimatedSprite2D with a direction per animation (`walk_down`, `walk_left`...) | a directional sheet and the sprite's `"facing": [x, y]` ([Sprites](../fx/SPRITES.md#8-direction-characters)) | ✅ (2D part 7) |
| TileSet Y-sort origin; a character Y-sorted with a TileMap's walls | the tileset's `"floor"`; the sprite's `"y_depth": true` | ✅ isometric (2D part 7) |
| Project Manager ▸ New Project, templates in the Asset Library | New Project with a template ([Templates](../TEMPLATES.md)), `noor_cli new --template` | ✅ Empty 2D, 2D Platformer, Top-Down 2D (2D part 7) |
| GPUParticles2D | `emitter` + `.noorfx` (works in 2D and 3D) | ✅ |
| Light2D, normal-mapped 2D sprites | | Later (after the 2D foundations) |
| AudioStreamPlayer (2D/3D) | `audio_source`, `noor.play_sound` | ✅ |

## Game logic helpers

These are the ones a NoorEngine game misses most today. They're the **gameplay foundations** group, planned right
after the 2D foundations ([why that order](../milestones/M9_PLAN.md#the-order-from-here-sage-2026-11-20)).

| Godot | NoorEngine | Status |
|---|---|---|
| **Signals**: `emit_signal("hit")`, `lever.pulled.connect(...)` | `self.entity:emit("hit", data)`, `lever:on("pulled", fn)`; game-wide `noor.emit` / `noor.on`; C#: `Entity.Emit`, `On(...)` | ✅ (gameplay foundations, part 3); Lua and C# hear each other |
| Calling a method on another node, `door.open()`, `call("open")` | `door:call("open")` / `door.Call("open")` (any language) | ✅ (part 3) |
| `body_entered` on an Area | the trigger's own `on_trigger_enter`, or anyone's `plate:on("trigger_enter", fn)` | ✅ (part 3) |
| **Timer** node, `await get_tree().create_timer(1).timeout` | `noor.after(1, fn)`, `noor.every`; `noor.wait(1)` inside `noor.start(function() ... end)`; C#: `After`, `Every`, `await Wait(1)` | ✅ (gameplay foundations, part 2) |
| `get_tree().paused = true`, a node's `process_mode = ALWAYS` | `noor.set_paused(true)`; the script's **Runs while paused** (`"pause": "always"`) | ✅ (part 2) |
| `Engine.time_scale` | `noor.set_time_scale(0.25)` | ✅ (part 2) |
| **Tween**: `create_tween().tween_property(door, "position", up, 0.5).set_ease(...)` | `door:tween("position", up, 0.5, "ease_out")`; `loops`, `yoyo`, `delay`, `on_done`, `t:wait()`; C#: `door.Tween(...)` | ✅ (gameplay foundations, part 4) |
| **AnimationPlayer**: animate any property, call methods on a track, the Animation panel | `animation_player` + `.noortimeline` timelines (value, call and emit tracks), the **Timeline** tab, `e:play_timeline("open")` ([Timelines](../animation/TIMELINES.md)) | ✅ (gameplay foundations, part 5); no curve editor or blending between timelines yet |
| `preload("res://Bullet.tscn").instantiate()`, `add_child` | `noor.spawn("Assets/Bullet.noorprefab", position [, euler, parent])` / `Noor.Spawn(...)` | ✅ (gameplay foundations, part 1) |
| Groups: `add_to_group`, `is_in_group`, `get_tree().get_nodes_in_group()` | Tags: `e:add_tag`, `e:has_tag`, `noor.find_all(tag)` | ✅ (part 1) |
| Setting a CharacterBody's `global_position` (a respawn) | `e:teleport(position)` (physics owns where a character is) | ✅ (part 1) |
| `preload("res://util.gd")`, `class_name` shared scripts | `local util = require("util")` (Lua); C# classes as usual | ✅ (part 1) |
| `get_tree().change_scene_to_file()` | `noor.change_scene(path [, {fade, loading, spawn}])` / `Noor.ChangeScene(...)` ([Levels](LEVELS.md)) | ✅ (part 8a) |
| Control, Label, Button, containers, themes | UI documents: `noor.ui.open(path)` / `Ui.Open(path)` (built in the editor's UI tab), and `noor.ui.text`, `noor.ui.rect` for a HUD ([UI documents](LUA_API.md#ui-documents-menus)) | ✅ (part 6) |
| FileAccess, ConfigFile, saving a game | `noor.save(slot, data)`, `noor.load(slot)`, `noor.settings()` / C#'s `Saves` ([Saving](SAVING.md)) | ✅ (part 7) |
| NavigationRegion3D, NavigationAgent3D | A `navmesh` component; `nav_agent` with `noor.nav.move` ([Navigation](NAVIGATION.md)) | ✅ (parts 9a, 9b) |
| AStarGrid2D, TileMap navigation | `noor.nav.grid_path(map, from, to)` by the tileset's `solid`, `blocked`, `costs` | ✅ (part 9c) |
| NavigationAgent2D on a navmesh | | Not yet: grid paths for tilemaps; 2D navmeshes aren't planned yet |
| Path2D / PathFollow2D | | Not yet (planned, with the spline tool) |
| Autoload singletons | A "Game" entity with a script and a `keep` component: it stays when the level changes ([Levels](LEVELS.md#keeping-things-the-keep-component)) | ✅ (part 8a) |

## What's different on purpose

- **Units are metres**, even in 2D. A pixel-art sprite says how many pixels make a metre (`pixels_per_metre`, often
  16). Physics then behaves like the real world: gravity is 9.81 m/s², and a platformer simply turns it up
  (`gravity_scale`).
- **2D is the XY plane of a 3D world** (ADR-040): one physics engine, one renderer, one editor. 2D and 3D mix freely.
- **Built games are checked to play exactly like the editor** (to the bit), so what you test is what you ship.
