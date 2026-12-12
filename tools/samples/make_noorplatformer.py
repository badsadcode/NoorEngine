"""NoorPlatformer: the 2D foundations' platformer sample (2D part 7).

    python tools/samples/make_noorplatformer.py      (needs Pillow)

Writes samples/NoorPlatformer: a short pixel-art game to run and jump through, built only from public engine features:
two tilemap levels, the built-in `platformer` character, coins, spikes, pits and checkpoints, a door to the next level
(the hero kept between them), a saved best time, a pause menu, a HUD, a pixel-perfect 320 x 180 display, a follow camera
and parallax layers (part 10a). Two Lua scripts: the run (on the hero) and the pause menu.

The art is Tom's own (hand-drawn for an old game of his, used here with his permission, 2026-11-21). This script cuts
from his original files once, by a local script outside this repository; the committed PNGs are the sample's art. This
script writes everything else (the level, the scene, the script, the settings) and the art's metadata.

  NoorPlatformer.noorproj, .gitignore, README.md
  Settings/display.json           320 x 180, viewport stretch, whole steps
  Assets/Sprites/hero.png         the hero: idle, run, jump (12 x 18 pixel frames)
  Assets/Sprites/coin.png         a coin spinning (4 frames)
  Assets/Sprites/tiles.png        16 x 16 tiles: stone, brick, grass, planks, a crate, torches, spikes, a door
  Assets/Sprites/mountains.png, pine.png, sky.png   the backdrop (sky.png is one pixel, drawn here)
  Assets/Tiles/level.noortileset  which tiles are solid and which are one-way
  Scripts/Hero.luau               the run: coins, checkpoints, respawns, the door, the best time, the HUD, an autopilot
  Scripts/Pause.luau, UI/pause.noorui   the pause menu
  Scenes/Level.noorscene, Level2.noorscene   the levels
"""
import hashlib
import json
import pathlib
import sys
import uuid

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[2]
PROJECT = ROOT / "samples" / "NoorPlatformer"
NS = uuid.UUID("9a07d000-0000-4000-8000-00000000c0de")
PPM = 16  # pixels a metre: one tile is one metre


def gid(name):
    return str(uuid.uuid5(NS, name))


def write(rel, text):
    p = PROJECT / rel
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(text, encoding="utf-8", newline="\n")
    return p


def meta(path, guid, importer, settings):
    sha = hashlib.sha256(path.read_bytes()).hexdigest()
    m = {"guid": guid, "importer": importer, "noor_meta": 1, "settings": settings, "source_sha256": sha}
    path.with_name(path.name + ".noormeta").write_text(json.dumps(m, indent=2) + "\n", newline="\n")


def texture(img, rel):
    p = PROJECT / rel
    p.parent.mkdir(parents=True, exist_ok=True)
    if img is not None:
        img.save(p)
    meta(p, gid(rel), "texture", {"kind": "color", "max_size": 4096, "mips": False, "normal_convention": "opengl"})
    return gid(rel)


def sheet(rel, tex, columns, rows, pivot, animations=None, ppm=PPM):
    s = {"noor_sprite": 1, "name": pathlib.Path(rel).stem, "texture": tex,
         "grid": {"columns": columns, "rows": rows, "margin": 0, "spacing": 0},
         "pivot": pivot, "pixels_per_metre": ppm, "filter": "nearest", "animations": animations or {}}
    p = write(rel, json.dumps(s, indent=2) + "\n")
    meta(p, gid(rel), "sprite", {})
    return gid(rel)


# ---- The art -------------------------------------------------------------------------------------------------------

# The tiles, in the order the level uses them.
T = dict(COBBLE=0, COBBLE2=1, COBBLE3=2, DARK=3, DARK2=4, DEEP=5, RED=6, RED_BLOCK=7, DARK_BRICK=8, RED_DARK=9,
         GRASS=10, GRASS2=11, GRASS3=12, COBWEB=13, PLANK=14, CRATE=15, TORCH=16, SPIKES=17, DOOR=18)
SOLID = [T[k] for k in ("COBBLE", "COBBLE2", "COBBLE3", "DARK", "DARK2", "DEEP", "RED", "RED_BLOCK", "DARK_BRICK", "RED_DARK", "CRATE")]
ONE_WAY = [T["PLANK"]]


# The art PNGs are committed; they were cut once from Tom's original files by a local script that isn't part of this
# repository (the original game stays private). A missing PNG means a broken checkout, not something to regenerate.
if not (PROJECT / "Assets" / "Sprites" / "tiles.png").exists():
    sys.exit("samples/NoorPlatformer/Assets/Sprites/*.png are missing: they're committed art, not generated")
art = {}

tiles_sheet = sheet("Assets/Sprites/tiles.noorsprite", texture(art.get("tiles"), "Assets/Sprites/tiles.png"), 19, 1, [0.5, 0.5])
hero_sheet = sheet("Assets/Sprites/hero.noorsprite", texture(art.get("hero"), "Assets/Sprites/hero.png"), 11, 1, [0.5, 0.0], {
    "idle": {"frames": [0, 1, 2], "fps": 7, "loop": True},
    "run": {"frames": [4, 5, 6, 7, 8], "fps": 10, "loop": True},
    "jump": {"frames": [10], "fps": 5, "loop": True},
    "fall": {"frames": [10], "fps": 5, "loop": True}})
coin_sheet = sheet("Assets/Sprites/coin.noorsprite", texture(art.get("coin"), "Assets/Sprites/coin.png"), 4, 1, [0.5, 0.5], {
    "spin": {"frames": [0, 1, 2, 3], "fps": 8, "loop": True}})
mountains_sheet = sheet("Assets/Sprites/mountains.noorsprite", texture(art.get("mountains"), "Assets/Sprites/mountains.png"), 1, 1, [0.5, 0.0])
pine_sheet = sheet("Assets/Sprites/pine.noorsprite", texture(art.get("pine"), "Assets/Sprites/pine.png"), 1, 1, [0.5, 0.0])
sky_img = Image.new("RGBA", (1, 1), (24, 20, 46, 255))  # ours: one dark violet pixel, stretched
sky_sheet = sheet("Assets/Sprites/sky.noorsprite", texture(sky_img, "Assets/Sprites/sky.png"), 1, 1, [0.5, 0.5], ppm=1)

tileset = {"noor_tileset": 1, "name": "Level", "sheet": tiles_sheet, "solid": SOLID, "one_way": ONE_WAY}
p = write("Assets/Tiles/level.noortileset", json.dumps(tileset, indent=2) + "\n")
meta(p, gid("Assets/Tiles/level.noortileset"), "tileset", {})
TILESET = gid("Assets/Tiles/level.noortileset")

# ---- The level ------------------------------------------------------------------------------------------------------
# A grid of cells, x to the right, y up; (0, 0) bottom-left. The ground's top row is y = 1 (its surface at 1.5 m). A full
# jump rises 2.2 m, so every ledge is at most 2 m above where you jump from, and every pit can be climbed out of.
W, H = 64, 14
grid = {}


def put(x, y, t):
    grid[(x, y)] = t


def box(x0, x1, y0, y1, t):
    for x in range(x0, x1 + 1):
        for y in range(y0, y1 + 1):
            put(x, y, t)


for x in range(W):  # the ground: dark stone under cobbles
    put(x, 0, T["DARK2"] if x % 3 else T["DARK"])
    put(x, 1, [T["COBBLE"], T["COBBLE2"], T["COBBLE3"]][x % 3])
box(0, 0, 2, H - 1, T["DARK_BRICK"])         # walls at both ends
box(W - 1, W - 1, 2, H - 1, T["DARK_BRICK"])
put(8, 2, T["CRATE"])                         # a crate to hop onto
box(11, 14, 3, 3, T["PLANK"])                 # planks to jump up through
for i, top in enumerate([2, 3, 4]):           # a red brick staircase, a step a metre
    box(18 + 2 * i, 19 + 2 * i, 2, top, T["RED"])
box(25, 27, 2, 2, T["SPIKES"])                # spikes in the gap...
box(28, 30, 2, 3, T["RED_BLOCK"])             # ...and a block beyond it (2 m: a fall in can climb out)
box(34, 38, 3, 3, T["PLANK"])                 # high road: planks, then higher planks
box(40, 44, 5, 5, T["PLANK"])
box(46, 50, 2, 2, T["SPIKES"])                # spikes on the ground, a plank bridge over them
box(45, 51, 3, 3, T["PLANK"])
box(55, 56, 2, 2, T["RED_DARK"])              # a last step
put(60, 2, T["DOOR"])                         # the way out
for x, t in [(3, T["GRASS"]), (5, T["GRASS3"]), (15, T["GRASS2"]), (24, T["GRASS"]), (33, T["GRASS3"]), (53, T["GRASS2"]), (58, T["GRASS"])]:
    put(x, 2, t)
for x, y in [(1, 12), (W - 2, 12)]:
    put(x, y, T["COBWEB"])
for x in (1, W - 2):  # torches on the end walls
    put(x, 4, T["TORCH"])

rows = []
for y in range(H - 1, -1, -1):
    rows.append(" ".join(str(grid[(x, y)]) if (x, y) in grid else "." for x in range(W)))

ents = []
PREFIX = ""  # Level 2's entities get ids of their own ("L2 " before the name)


def entity(name, pos, comps, parent=None, scale=(1, 1, 1), tags=()):
    e = {"id": gid(PREFIX + "e " + name), "name": name, "layer": "default", "tags": list(tags), "parent": parent,
         "transform": {"position": list(pos), "rotation": [0, 0, 0, 1], "scale": list(scale)}, "components": comps}
    ents.append(e)
    return e


def sprite(sheet_id, **extra):
    s = {"sheet": sheet_id, "billboard": "none", "cast_shadows": False, "unlit": True}
    s.update(extra)
    return {"sprite": s}


START = (3.0, 1.51)
CAMERA_HEIGHT = 180 / PPM  # 11.25 m: exactly the 320 x 180 base resolution's height in 16-pixel metres
entity("Camera", (START[0] + 6, 6.125, 20), {
    "camera": {"projection": "orthographic", "height": CAMERA_HEIGHT, "near": 0.1, "far": 60, "ev100": 14, "pixel_snap": True},
    "camera_follow": {"target": "Hero", "offset": [2, 2], "dead_zone": [3, 2], "smoothing": 0.15, "bounds": [-0.5, -0.5, W - 0.5, H - 0.5]}})
entity("Sky", (0, 0, -10), dict(sprite(sky_sheet, layer=-3), parallax={"factor": [0, 0], "anchor": [0, 0]}), scale=(60, 30, 1))
far = entity("Mountains", (0, 0, -8), {"parallax": {"factor": [0.15, 0.3], "anchor": [START[0] + 6, 6.125]}})
for i in range(3):
    entity(f"Mountains {i + 1}", (-10 + i * 18.75, -2.5, 0), sprite(mountains_sheet, layer=-2), parent=far["id"])
near = entity("Pines", (0, 0, -6), {"parallax": {"factor": [0.5, 0.7], "anchor": [START[0] + 6, 6.125]}})
for i, x in enumerate(range(-4, 66, 7)):
    entity(f"Pine {i + 1}", (x, -0.5 + (i % 2) * 0.5, 0), sprite(pine_sheet, layer=-1), parent=near["id"])
entity("Level", (0, 0, 0), {"tilemap": {"tileset": TILESET, "rows": rows, "unlit": True}})

COINS = [(8, 3.5), (12.5, 4.6), (23, 5.5), (29, 4.6), (36, 4.6), (42, 6.6), (48, 4.6), (55.5, 3.6)]
for i, (x, y) in enumerate(COINS):
    entity(f"Coin {i + 1}", (x, y, 0.05), dict(sprite(coin_sheet, animation="spin", order=1),
                                               collider={"shape": "rectangle", "size": [0.6, 0.8], "trigger": True}), tags=["coin"])
for name, (x0, x1) in {"Spikes 1": (25, 27), "Spikes 2": (46, 50)}.items():
    entity(name, ((x0 + x1) / 2, 2.2, 0), {"collider": {"shape": "rectangle", "size": [x1 - x0 + 0.8, 0.5], "trigger": True}}, tags=["spikes"])
entity("Door", (60, 2, 0), {"collider": {"shape": "rectangle", "size": [0.8, 1], "trigger": True}})
def hero_and_game(start):
    """The hero (kept between levels, tagged player: it arrives at the next level's Start), the spawn point, and the
    pause menu's entity (its script runs while paused)."""
    entity("Start", (start[0], start[1], 0), {"marker": {"kind": "spawn"}})
    entity("Hero", (start[0], start[1], 0.1), dict(sprite(hero_sheet, animation="idle", order=2), **{
        "character": {"radius": 0.3, "height": 1.05, "plane": "xy", "gravity_scale": 3, "acceleration": 40, "deceleration": 50,
                      "air_acceleration": 25, "coyote_time": 0.1, "jump_buffer": 0.1},
        "platformer": {"speed": 6.5, "jump_height": 2.2, "animations": {"idle": "idle", "run": "run", "jump": "jump", "fall": "fall"}},
        "script": {"file": "Scripts/Hero.luau"}, "keep": {}}), tags=["player"])
    entity("Game", (0, 0, 0), {"script": {"file": "Scripts/Pause.luau", "pause": "always"}})


def checkpoint(name, x, y=1.51):
    """A torch on the ground that's also a tall gate (8 m of trigger): passed over in a jump, it still counts."""
    entity(name, (x, y + 0.5, 0.02), dict(sprite(tiles_sheet, frame=T["TORCH"]),
                                          collider={"shape": "rectangle", "size": [0.8, 8], "trigger": True}))


checkpoint("Checkpoint 1", 52)  # past the second spikes (out of the picture the golden test takes)
hero_and_game(START)
write("Scenes/Level.noorscene", json.dumps({"noor_scene": 2, "id": gid("scene"), "name": "Level", "entities": ents}, indent=2) + "\n")

# ---- Level 2: the cave ------------------------------------------------------------------------------------------------
# Three pits to jump (fall in: back to the last checkpoint), spikes, a plank shelf, two checkpoints, the exit.
W2, H2 = 56, 14
grid = {}
PITS = [(12, 14), (27, 29), (44, 46)]
for x in range(W2):
    if any(a <= x <= b for a, b in PITS):
        continue
    put(x, 0, T["DEEP"])
    put(x, 1, T["DARK"] if x % 2 else T["DARK2"])
box(0, 0, 2, H2 - 1, T["DARK_BRICK"])
box(W2 - 1, W2 - 1, 2, H2 - 1, T["DARK_BRICK"])
box(0, W2 - 1, H2 - 1, H2 - 1, T["DARK_BRICK"])   # a cave: a ceiling
box(20, 21, 2, 2, T["SPIKES"])
box(33, 37, 3, 3, T["PLANK"])                     # a shelf (2 m up: within a jump) with a coin on it
put(53, 2, T["DOOR"])
for x in (1, W2 - 2):
    put(x, 4, T["TORCH"])
for x, y in [(1, H2 - 2), (30, H2 - 2), (W2 - 2, H2 - 2)]:
    put(x, y, T["COBWEB"])
rows2 = []
for y in range(H2 - 1, -1, -1):
    rows2.append(" ".join(str(grid[(x, y)]) if (x, y) in grid else "." for x in range(W2)))

ents = []
PREFIX = "L2 "
START2 = (3.0, 1.51)
entity("Camera", (START2[0] + 6, 6.125, 20), {
    "camera": {"projection": "orthographic", "height": CAMERA_HEIGHT, "near": 0.1, "far": 60, "ev100": 14, "pixel_snap": True},
    "camera_follow": {"target": "Hero", "offset": [2, 2], "dead_zone": [3, 2], "smoothing": 0.15, "bounds": [-0.5, -3.5, W2 - 0.5, H2 - 0.5]}})
entity("Sky", (0, 0, -10), dict(sprite(sky_sheet, layer=-3), parallax={"factor": [0, 0], "anchor": [0, 0]}), scale=(60, 30, 1))
# The cave's back wall: dark brick, dimmed, behind everything, no collision.
back = [" ".join(str(T["DARK_BRICK"]) if 1 <= x <= W2 - 2 and 2 <= y <= H2 - 2 else "." for x in range(W2)) for y in range(H2 - 1, -1, -1)]
entity("Back wall", (0, 0, -1), {"tilemap": {"tileset": TILESET, "rows": back, "unlit": True, "collision": False, "color": "#8F86B0", "layer": -1}})
entity("Level", (0, 0, 0), {"tilemap": {"tileset": TILESET, "rows": rows2, "unlit": True}})
COINS2 = [(13, 4.0), (20.5, 4.6), (28, 4.0), (35, 4.6), (45, 4.0), (49, 2.6)]
for i, (x, y) in enumerate(COINS2):
    entity(f"Coin {i + 1}", (x, y, 0.05), dict(sprite(coin_sheet, animation="spin", order=1),
                                               collider={"shape": "rectangle", "size": [0.6, 0.8], "trigger": True}), tags=["coin"])
entity("Spikes 1", (20.5, 2.2, 0), {"collider": {"shape": "rectangle", "size": [2.8, 0.5], "trigger": True}}, tags=["spikes"])
checkpoint("Checkpoint 1", 24)
checkpoint("Checkpoint 2", 40)
entity("Exit", (53, 2, 0), {"collider": {"shape": "rectangle", "size": [0.8, 1], "trigger": True}})
hero_and_game(START2)
write("Scenes/Level2.noorscene", json.dumps({"noor_scene": 2, "id": gid("scene 2"), "name": "Level2", "entities": ents}, indent=2) + "\n")

write("Scripts/Hero.luau", r'''-- NoorPlatformer: the run, on the hero. The built-in `platformer` component runs and jumps (A/D or the arrows,
-- Space); this script keeps the run's coins and time, sends the hero back to the last checkpoint after spikes or a fall,
-- takes the door to the next level and saves the best time. The hero is kept between levels (its `keep` component), so
-- the run goes with it, and it arrives at each level's Start. Until a key is pressed an autopilot plays (the sample runs
-- by itself, and tests can check both levels can be finished). Pause.luau is the pause menu.
local Hero = {}

-- Where each level's door leads.
local NEXT = { ["Scenes/Level.noorscene"] = "Scenes/Level2.noorscene" }
local GRAVITY = 9.81 * 3 -- the hero's gravity_scale is 3
local JUMP_SPEED = 11.4  -- sqrt(2 * GRAVITY * 2.2): the platformer's full 2.2 m jump
local FALL_Y = -3       -- below this, the hero fell into a pit

function Hero:on_start()
    self:reset()
    self.player = false -- someone pressed a key: the autopilot stops for good
    local records = noor.load("records", false)
    self.best = records and records.best
    self.entity:on("restart", function() self:reset() end) -- the pause menu's Restart run
end

function Hero:reset()
    self.coins, self.total, self.hits, self.time = 0, 0, 0, 0
    self.won, self.new_best, self.changing = false, false, false
end

-- A level started (the first, the next through a door, or the first again: Restart run): its coins, its checkpoint,
-- its spikes.
function Hero:arrive(level)
    self.level = level
    self.changing = false
    self.checkpoint = self.entity:world_position()
    self.total += #noor.find_all("coin")
    self.spikes = {} -- where they start and end along x (the autopilot jumps them)
    for _, s in ipairs(noor.find_all("spikes")) do
        local x, half = s:world_position().x, s:get("collider").size[1] / 2
        table.insert(self.spikes, { x - half, x + half })
    end
end

function Hero:respawn()
    self.hits += 1
    self.entity:teleport(self.checkpoint)
end

-- The ground at x: the height of the first solid thing below `top` (within `depth`), looking past triggers (coins,
-- spikes, checkpoints); nil if there's nothing (a pit).
function Hero:ground(x, top, depth)
    local ignore = self.entity
    for _ = 1, 4 do
        local hit = noor.raycast(vector.create(x, top, 0), vector.create(0, -1, 0), depth, ignore)
        if not hit then return nil end
        local c = hit.entity:get("collider")
        if not (c and c.trigger) then return hit.point.y end
        ignore = hit.entity -- look again past it (the hero is behind the ray, not under it)
    end
    return nil
end

-- The autopilot runs right. On the ground it looks ahead: at the edge of a pit or a drop, or just before spikes, it
-- jumps as far as it can; at a step up it hops just high enough, slowing to a walk in the air so a short step isn't
-- jumped clean over.
function Hero:autopilot()
    local e = self.entity
    local p = e:world_position()
    if not e:is_grounded() then
        e:character_move(vector.create(self.hopping and 3 or 6.5, 0, 0))
        return
    end
    self.hopping = false
    e:character_move(vector.create(6.5, 0, 0))
    local edge = self:ground(p.x + 0.35, p.y + 2.4, 4.0)
    local step = self:ground(p.x + 0.9, p.y + 2.4, 4.0)
    local spikes = false
    for _, s in ipairs(self.spikes) do
        if s[1] > p.x and s[1] < p.x + 1.0 then spikes = true end
    end
    if spikes or not edge or edge < p.y - 1.2 then
        e:character_jump(JUMP_SPEED)
    elseif step and step > p.y + 0.3 then
        e:character_jump(math.sqrt(2 * GRAVITY * math.min(2.2, step - p.y + 0.3)))
        self.hopping = true
    end
end

function Hero:finish()
    self.won = true
    if not self.best or self.time < self.best then
        self.best, self.new_best = self.time, true
        noor.save("records", { best = self.time })
    end
end

function Hero:on_update(dt)
    -- A level started: the first, or any change finished (the next level, or the first again after Restart run: the
    -- same name, so it's the change being over that says so).
    local level, on_its_way = noor.scene()
    if on_its_way then
        self.waiting = true
    elseif self.waiting or level ~= self.level then
        self.waiting = false
        self:arrive(level)
    end
    if noor.input.axis("move_x") ~= 0 or noor.input.down("jump") then self.player = true end
    if not self.won then
        self.time += dt
        if not self.player and not self.changing then self:autopilot() end
        if self.entity:world_position().y < FALL_Y then self:respawn() end
    end
    -- The HUD: 720 units tall whatever the resolution (here 4 units a game pixel), inside the game's picture.
    noor.ui.text("Coins " .. self.coins .. " / " .. self.total, 24, 16, { size = 44 })
    noor.ui.text(string.format("%.1f s", self.time), -24, 16, { size = 44, anchor = "top_right" })
    if self.won then
        noor.ui.rect(0, 0, 760, 240, { color = "#000000B0", anchor = "center" })
        noor.ui.text("You made it!", 0, -50, { size = 64, anchor = "center", color = "#FFC857" })
        noor.ui.text(self.coins .. " coins, " .. self.hits .. " ouch", 0, 20, { size = 44, anchor = "center" })
        noor.ui.text(self.new_best and string.format("New best: %.1f s", self.best) or string.format("Best: %.1f s", self.best),
            0, 80, { size = 40, anchor = "center", color = self.new_best and "#5FD3A8" or "#EDE8F7" })
    elseif self.time < 4 and not self.player then
        noor.ui.text("A / D or arrows to run, Space to jump, Esc to pause", 0, -24, { size = 36, anchor = "bottom" })
    end
end

function Hero:on_trigger_enter(other)
    local name = other:name()
    if string.sub(name, 1, 4) == "Coin" then
        other:destroy()
        self.coins += 1
    elseif string.sub(name, 1, 6) == "Spikes" then
        self:respawn()
    elseif string.sub(name, 1, 10) == "Checkpoint" then
        self.checkpoint = vector.create(other:world_position().x, 1.51, 0.1)
    elseif name == "Door" and not self.changing then
        self.changing = true
        noor.change_scene(NEXT[self.level], { fade = 0.4, spawn = "Start" })
    elseif name == "Exit" and not self.won then
        self:finish()
    end
end

return Hero
''')

write("Scripts/Pause.luau", r'''-- NoorPlatformer's pause menu (UI/pause.noorui). Escape or the pad's Start opens it and pauses the game: its clock,
-- physics and the hero's script stop. This script runs while paused ("pause": "always" on its script component).
-- Resume (or Escape / Start again) carries on; Restart run goes back to the first level with nothing collected.
local Pause = {}

function Pause:on_start()
    self.menu = noor.ui.open("UI/pause.noorui")
    self.menu:hide()
    self.menu:on("click", "resume", function() self:close() end)
    self.menu:on("click", "restart", function()
        self:close()
        noor.find("Hero"):emit("restart")
        noor.change_scene("Scenes/Level.noorscene", { fade = 0.3, spawn = "Start" })
    end)
end

function Pause:open()
    noor.set_paused(true)
    local records = noor.load("records", false)
    self.menu:set_text("best", records and string.format("Best run: %.1f s", records.best) or "No best run yet")
    self.menu:show()
    self.menu:focus("resume")
end

function Pause:close()
    self.menu:hide()
    noor.set_paused(false)
end

function Pause:on_update()
    if noor.input.pressed("pause") then
        if self.menu:visible() then self:close() else self:open() end
    end
end

return Pause
''')

write("UI/pause.noorui", """<rml>
<head>
    <title>Paused</title>
    <style>
        body { width: 100%; height: 100%; display: flex; justify-content: center; align-items: center; background-color: #0000008C; }
        #menu { width: 300dp; padding: 20dp; background-color: #191623F2; border-radius: 10dp; }
        h1 { font-size: 36dp; color: #FFC857; text-align: center; }
        p { text-align: center; color: #B8B0D8; margin-top: 6dp; }
        .button { display: block; margin-top: 12dp; padding: 10dp; text-align: center; background-color: #2A2140; border-radius: 8dp;
                  tab-index: auto; focus: auto; nav: auto; }
        .button:focus, .button:hover { background-color: #4B1AF2; }
    </style>
</head>
<body>
    <div id="menu">
        <h1>Paused</h1>
        <p id="best">No best run yet</p>
        <div id="resume" class="button">Resume</div>
        <div id="restart" class="button">Restart run</div>
    </div>
</body>
</rml>
""")

write("Settings/display.json", json.dumps({"window": {"width": 1280, "height": 720, "mode": "windowed"},
                                           "base_resolution": [320, 180], "stretch": "viewport", "aspect": "keep",
                                           "integer_scale": True}, indent=2) + "\n")
write("NoorPlatformer.noorproj", json.dumps({"noor_project": 1, "id": gid("project"), "name": "NoorPlatformer",
                                             "engine": "0.0.1", "created": "2026-11-21T12:00:00Z"}, indent=2) + "\n")
write(".gitignore", "# Derived data, rebuilt on demand\n.noor/\n*.tmp\n")
write("README.md", """# NoorPlatformer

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
""")

print("NoorPlatformer written to", PROJECT)
