# First-Person

A small walled yard to walk round in first person, to build from (a shooter, a puzzle game, a walking adventure):

- **The player** (`Player`): a `character` controller (it walks up steps and ramps, stops at walls) with
  `Scripts/PlayerController.luau`: **W A S D** walk, **Shift** runs, **Space** jumps; click into the game to look
  round with the mouse (**Esc** gives the mouse back). Its child `Camera` is at eye height. The same script as the
  editor's Create ▸ Player (first person).
- **Interactions** (`Scripts/Interact.luau`, on the camera): look at something tagged `interactable` within reach and
  press **E** (or a pad's West button): its script's `interact()` runs. Two to start from: **the door**
  (`Scripts/Door.luau`: its hinge is a kinematic body, turned by a tween, so its collider turns too) and **the lamp**
  (`Scripts/Lamp.luau`: its light off and on). Tag anything and give its script an `interact(player)` to add more.
- **The yard** (`Scenes/Main.noorscene`): ground, walls, crates, a ramp and steps, all static colliders, and a sun.

Next: [Lua API](https://github.com/badsadcode/NoorEngine/blob/main/docs/scripting/LUA_API.md),
[Coming from Godot](https://github.com/badsadcode/NoorEngine/blob/main/docs/scripting/COMING_FROM_GODOT.md).
