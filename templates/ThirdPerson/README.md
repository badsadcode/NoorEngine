# Third-Person

A small walled yard to walk round in third person, to build from (an adventure, an action game):

- **The player** (`Player`): a `character` controller with `Scripts/ThirdPersonPlayer.luau`: **W A S D** walk
  (relative to where the camera looks), **Shift** runs, **Space** jumps; click into the game to orbit the camera with
  the mouse (**Esc** gives the mouse back). The same script as the editor's Create ▸ Player (third person).
- **Ward** (`Assets/Characters/Ward`), NoorEngine's test character, is the player's child: he turns to face where he
  walks, and his animator's controller (`Ward.nooranim`) blends idle, walk and run by `speed`. Put your own character
  there: any rigged glTF with idle, walk and run clips (or Ward's clips on your character: `retarget_from`).
- **The camera**: `CameraRig` turns round the player (the script sets its angles), `Camera` sits behind and above.
- **The yard** (`Scenes/Main.noorscene`): ground, walls, crates, a ramp and steps, all static colliders, and a sun.

Next: [Animation](https://github.com/badsadcode/NoorEngine/blob/main/docs/animation/ANIMATION.md),
[Lua API](https://github.com/badsadcode/NoorEngine/blob/main/docs/scripting/LUA_API.md).
