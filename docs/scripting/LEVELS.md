# Levels

A game is usually more than one scene: a title screen, a village, a cave, the village again. Changing from one to
another keeps the game going: the player you brought, the score, the music, what you picked up in the village.

```lua
noor.change_scene("Scenes/Cave.noorscene")                               -- at the start of the next frame
noor.change_scene("Scenes/Cave.noorscene", { fade = 0.5 })               -- half a second to black, then back
noor.change_scene("Scenes/Cave.noorscene", { spawn = "From village", fade = 0.5, loading = "UI/loading.noorui" })
local path, changing = noor.scene()                                     -- "Scenes/Village.noorscene", false
noor.on("scene_changed", function(d) noor.log("now in " .. d.path .. ", from " .. d.from) end)
```

```csharp
Noor.ChangeScene("Scenes/Cave.noorscene", fade: 0.5, spawn: "From village");
var here = Noor.Scene;
On("scene_changed", (d, _) => Log($"now in {d!["path"]}"));
```

`change_scene` returns `true`, or `false` and why: there's no such scene (a typo is caught at once, before any fade),
or a change is already on its way. In C# those are an `InvalidOperationException`.

## What happens

1. **Fade out** (`fade` seconds, real time: it runs while the game is paused). The game keeps running underneath.
2. **Loading page** (`loading`, a UI page from the UI tab): shown on the black for the frame the new level loads in.
3. **The swap**, at the start of a frame, before any script runs:
   - the level you leave **remembers what persists in it** ([Saving](SAVING.md#the-level-persist): coming back finds
     the coin still picked up);
   - everything goes **except what's kept** (below): its scripts' `on_destroy` run, its pages close;
   - the new level's entities arrive and start (`on_start`), its UI pages open, and if you've been there before, it's
     as you left it;
   - kept entities tagged **`player`** go to the **spawn point** (`spawn`: the name of an entity in the new level,
     usually a marker from Create ▸ Spawn point);
   - the game-wide message **`scene_changed`** `{path, from, spawn}` is sent.
4. **Fade in.**

If the scene can't be loaded (a broken file), the game stays where it was, fades back in, says why in the log and
sends `scene_change_failed` `{path, reason}`.

## Keeping things: the `keep` component

In the Inspector, **Add component ▸ Kept between levels**. That entity and everything under it stay through every
change, **scripts and all**: a kept script keeps its own fields, timers and listeners (Godot calls these autoloads). Use
it for the player, the camera that follows them, a game-state script (score, inventory, what's been seen), the music,
the HUD's pages.

**Every level can have its own copy** of the kept player (handy for playing a level on its own while making it): when
you arrive with yours, the level's copy (kept, with the same name) isn't made. The one you brought wins.

A kept entity that sat under one that wasn't kept is lifted out (it stays where it was in the world) before the rest
goes.

**Noticing a new level from a kept script.** Compare `noor.scene()` with the level you last saw, *and* use its second
value, "a change is on its way": wait for it to turn on and then off. Changing to the same scene again (Restart, or
caught and sent back) gives a fresh level under the same name, **with the same entity ids** (they come from the scene
file), so neither the name nor `e:exists()` on something from the old level tells you it was reloaded:

```lua
local level, on_its_way = noor.scene()
if on_its_way then
    self.waiting = true
elseif self.waiting or level ~= self.level then
    self.waiting = false
    self:arrive(level)   -- find this level's entities again, count its coins...
end
```

## Saves and levels

A save made in a level remembers that level *and* every level visited before (as they were left). If something
persists there (or levels are remembered), loading it from another level goes back to the level it was made in first: `info.scene` names it, and the level comes back as saved
at the start of the frame after. Kept entities stay as they are, unless they persist too (then they're put back where
they were when the game was saved: the player at the spot they saved at).

## Rooms: another scene inside this one

A **room** is a scene placed inside the level, under one entity: a shop on the street, the inside of a house when its
door opens, the same corridor piece five times. Its entities are the scene's; moving or turning the room's entity
moves them; destroying it takes them away.

- **In the editor:** select an entity (an empty one, where the room should be) and **Add component ▸ Room (another
  scene)**. The viewport shows the room's contents; they're made from its scene each time, never copied into this one,
  so editing the shop's scene changes every shop.
- **While playing:**

```lua
local shop = noor.add_scene("Scenes/Shop.noorscene", vector.create(10, 0, 4), vector.create(0, 90, 0))
shop:destroy()   -- the room and everything in it
```

```csharp
var shop = Noor.AddScene("Scenes/Shop.noorscene", new Vector3(10, 0, 4), new Vector3(0, 90, 0));
```

A room's entities get ids of their own (made from the room's and theirs), so the same scene can be a room many times,
and the ids are the same in every run. Rooms can hold rooms (8 deep; a scene that would hold itself is refused). Their
UI pages open and their scripts start like anything else that arrives.

**Saves and level memory remember rooms:** a room that was there when the game was saved (or the level was left) is
there again, made from its scene, and what persists inside it is as it was (the gem picked up in the shop stays
picked up); a room added after the save is taken away.

## Cost

On the test machine a swap between small test levels took about **0.3 ms**; the whole frame it happened in, with the
new level's first draw (its models and textures going to the GPU), 50 to 100 ms. Big levels cost more, all in that one
frame: use a fade (and a loading page) so the player sees black, not a hitch. Changing 820 times in a row left the
memory where it was after 120 (the tests check it).

## Not yet

Loading a level in the background while the current one plays (the frame of the swap does all the work; 9A's
streaming is the way there). Lights, skies and cameras in a room's scene join the level's (a room usually has none of
its own). CSG models (Create ▸ Brush) inside a room aren't supported yet: cooked models are kept by their entity's id,
and a room's ids are made as it arrives, so a built game has none cooked for them. In the
editor's Play,
changing levels works as in a game, with one difference: CSG models (Create ▸ Brush) are cooked for the scene you
pressed Play in; another level's are as they were cooked the last time it was open in the editor (built games cook
every scene).
