# NoorIsometric

A small torch-lit dungeon in the classic 2:1 isometric view: the 2D foundations' isometric sample
([plan](../../docs/milestones/M9_2D_PLAN.md)), grown into a little game in gameplay foundations part 10b. Coth, from
Tom's game The Uncounted, has to find the key, get through the door it opens and reach the treasure in the cellar,
while slimes find their way to him.

    noor_player samples/NoorIsometric

**W A S D** or the **arrows** walk (up is up on screen), or a gamepad's left stick. A slime's touch costs a heart; with
none left, it's back to the start. Until you press a key, an autopilot plays.

What it's made of, all public features:

- **Isometric tilemaps** (`"layout": "isometric"`, 2 × 1 m diamonds): floor flagstones, tall wall blocks, a door,
  drawn by `tools/samples/make_noorisometric.py`. Nearer tiles hide the ones behind. Two rooms: `Scenes/Room.noorscene`
  and `Scenes/Cellar.noorscene`.
- **Grid paths** ([Navigation](../../docs/scripting/NAVIGATION.md#grid-paths-tilemaps-no-navmesh)): the tileset says
  walls, pillars and the closed door are `blocked`; each slime (`Scripts/Slime.luau`) asks
  `noor.nav.grid_path(map, from, to)` for the way to Coth twice a second and goes round the pillars. The key opens the
  door by setting one tile (`e:set_tile`), and from then on the paths go through it. The autopilot uses the same paths.
- **Coth**, an 8-direction sprite sheet. The script says which way he faces on screen (`"facing"`), and the sheet shows
  that view. **`"y_depth": true`** gives him (and the slimes) the map's depth rule, so a pillar in front of him hides him
  and he hides a pillar behind him, pixel by pixel ([Sprites](../../docs/fx/SPRITES.md)).
- **Walking on the floor only**: isometric maps don't collide, so `Scripts/Walker.luau` asks the map which tile is
  under the next step (`e:tile(x, y)`) and slides along walls.
- **Two rooms, one Coth**: the door changes scene (`noor.change_scene`, with a fade); Coth has a **`keep`** component
  and the `player` tag, so he goes along, hearts and all, and arrives at the cellar's `Start`.
- **Lighting**: moonlight, warm torches in the room, blue-green ones in the cellar, a lantern that walks with Coth, a
  glint on the key and the chest (point lights; sprites and tiles are lit).
- A **follow camera** and **display settings** for smooth art (`canvas`: sharp at any window size).

Coth is Tom's art from The Uncounted, used with his permission. The tiles, slimes, key and chest are drawn by the
generator.
