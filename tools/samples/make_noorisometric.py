"""NoorIsometric: the 2D foundations' isometric sample (2D part 7).

    python tools/samples/make_noorisometric.py      (needs Pillow)

Writes samples/NoorIsometric: a small torch-lit dungeon room in the classic 2:1 isometric view, built only from public
engine features: an isometric tilemap (floor diamonds and tall wall blocks, drawn here), Coth from The Uncounted walking
in eight directions ("facing") and passing behind pillars and in front of them ("y_depth"), a follow camera, point
lights, and display settings for smooth (not pixel) art. Part 10b made it a game: slimes that find their way to Coth
with grid paths, a key that opens a door in the wall, a second room (the cellar) with a chest, hearts, and an autopilot
that plays with grid paths too.

  NoorIsometric.noorproj, .gitignore, README.md
  Settings/display.json             canvas stretch at 1280 x 720 (sharp at any size)
  Assets/Sprites/dungeon.png        floor diamonds and wall blocks, 128 x 192 pixels each, drawn here (ours)
  Assets/Sprites/coth.png           Coth: 8 directions, idle and walk (Tom's own art for The Uncounted)
  Assets/Tiles/dungeon.noortileset
  Assets/Sprites/slime.png, key.png, chest.png   drawn here (ours)
  Scripts/Walker.luau               Coth: walking, facing, hearts, the key, the door, the chest, the autopilot
  Scripts/Slime.luau                a slime: grid paths to Coth
  Scenes/Room.noorscene, Cellar.noorscene   the rooms
"""
import hashlib
import json
import math
import pathlib
import random
import shutil
import uuid

from PIL import Image, ImageDraw

ROOT = pathlib.Path(__file__).resolve().parents[2]
PROJECT = ROOT / "samples" / "NoorIsometric"
NS = uuid.UUID("9a07e000-0000-4000-8000-0000000150fe")
PPM = 64
CW, CH = 2.0, 1.0  # the cell: a 2 m x 1 m diamond (128 x 64 pixels)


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


def texture(rel, img=None):
    p = PROJECT / rel
    p.parent.mkdir(parents=True, exist_ok=True)
    if img is not None:
        img.save(p)
    meta(p, gid(rel), "texture", {"kind": "color", "max_size": 4096, "mips": True, "normal_convention": "opengl"})
    return gid(rel)


def sheet(rel, tex, columns, rows, pivot, ppm, filt, animations=None, directions=None):
    s = {"noor_sprite": 1, "name": pathlib.Path(rel).stem, "texture": tex,
         "grid": {"columns": columns, "rows": rows, "margin": 0, "spacing": 0},
         "pivot": pivot, "pixels_per_metre": ppm, "filter": filt, "animations": animations or {}}
    if directions:
        s["directions"] = directions
    p = write(rel, json.dumps(s, indent=2) + "\n")
    meta(p, gid(rel), "sprite", {})
    return gid(rel)


# ---- The tiles: 128 x 192 frames; the 128 x 64 diamond at the bottom, walls rising 128 pixels above it ----------------
FW, FH = 128, 192
rnd = random.Random(7)


def shade(c, k):
    return tuple(max(0, min(255, int(v * k))) for v in c[:3]) + (255,)


def stone_noise(img, box_poly, base, amount=0.10, count=900):
    """Speckles of lighter and darker stone inside a polygon (a mask), for texture."""
    mask = Image.new("L", img.size, 0)
    ImageDraw.Draw(mask).polygon(box_poly, fill=255)
    px = img.load()
    m = mask.load()
    xs = [p[0] for p in box_poly]
    ys = [p[1] for p in box_poly]
    for _ in range(count):
        x = rnd.randint(int(min(xs)), int(max(xs)) - 1)
        y = rnd.randint(int(min(ys)), int(max(ys)) - 1)
        if m[x, y]:
            k = 1.0 + rnd.uniform(-amount, amount)
            px[x, y] = shade(base, k)


def floor_tile(ox, base, cracks=0):
    img = Image.new("RGBA", (FW, FH), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    cy = FH - 32
    dia = [(0, cy), (64, cy - 32), (127, cy), (64, cy + 31)]
    d.polygon(dia, fill=base)
    stone_noise(img, dia, base)
    # flagstone seams: two lines across the diamond
    seam = shade(base, 0.72)
    d.line([(32, cy - 16), (96, cy + 16)], fill=seam, width=1)
    d.line([(32, cy + 16), (96, cy - 16)], fill=seam, width=1)
    for _ in range(cracks):
        x, y = rnd.randint(40, 88), cy + rnd.randint(-10, 10)
        d.line([(x, y), (x + rnd.randint(-10, 10), y + rnd.randint(-6, 6))], fill=shade(base, 0.6))
    d.line(dia + [dia[0]], fill=shade(base, 0.8), width=1)
    return img


def wall_tile(base, height=128):
    img = Image.new("RGBA", (FW, FH), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    cy = FH - 32
    top = cy - height
    left = [(0, cy), (64, cy + 31), (64, cy + 31 - height), (0, cy - height)]
    right = [(64, cy + 31), (127, cy), (127, cy - height), (64, cy + 31 - height)]
    lid = [(0, top), (64, top - 32), (127, top), (64, top + 31)]
    d.polygon(left, fill=shade(base, 0.85))
    d.polygon(right, fill=shade(base, 0.62))
    d.polygon(lid, fill=shade(base, 1.15))
    stone_noise(img, left, shade(base, 0.85), count=700)
    stone_noise(img, right, shade(base, 0.62), count=700)
    # brick courses on the faces: 16 pixels high, staggered
    for row in range(height // 16):
        y0 = cy - 16 * (row + 1)
        d.line([(0, y0), (64, y0 + 32)], fill=shade(base, 0.6))
        d.line([(64, y0 + 32), (127, y0)], fill=shade(base, 0.45))
        off = 16 if row % 2 else 0
        for bx in range(off, 64, 32):
            d.line([(bx, y0 + bx // 2), (bx, y0 + bx // 2 + 16)], fill=shade(base, 0.6))
        for bx in range(64 + off, 128, 32):
            yy = y0 + 32 - (bx - 64) // 2
            d.line([(bx, yy), (bx, yy + 16)], fill=shade(base, 0.45))
    d.line(lid + [lid[0]], fill=shade(base, 0.7))
    return img


def door_tile(base):
    """A wall block with a wooden door in the face that looks into the room (the lower-left one)."""
    img = wall_tile(base)
    d = ImageDraw.Draw(img)
    cy = FH - 32
    edge = lambda x: cy + 31 * x / 64  # the face's bottom edge
    x0, x1, h = 16, 48, 84
    door = [(x0, edge(x0)), (x1, edge(x1)), (x1, edge(x1) - h), (x0, edge(x0) - h)]
    d.polygon(door, fill=(92, 58, 34, 255))
    for i in range(1, 4):  # planks
        x = x0 + (x1 - x0) * i / 4
        d.line([(x, edge(x)), (x, edge(x) - h)], fill=(64, 40, 24, 255))
    for k in (0.3, 0.75):  # iron bands
        d.line([(x0, edge(x0) - h * k), (x1, edge(x1) - h * k)], fill=(54, 52, 58, 255), width=3)
    d.ellipse([x1 - 9, edge(x1) - h * 0.5 - 3, x1 - 4, edge(x1) - h * 0.5 + 2], fill=(200, 170, 90, 255))
    d.line(door + [door[0]], fill=(48, 30, 18, 255), width=2)
    return img


FLOOR, FLOOR2, FLOOR3, WALL, PILLAR, LOW, DOOR = range(7)
frames = [floor_tile(0, (112, 104, 96, 255)), floor_tile(0, (104, 98, 92, 255), cracks=3), floor_tile(0, (96, 92, 90, 255), cracks=1),
          wall_tile((120, 100, 88, 255)), wall_tile((132, 116, 104, 255), height=112), wall_tile((120, 100, 88, 255), height=40),
          door_tile((120, 100, 88, 255))]
atlas = Image.new("RGBA", (FW * len(frames), FH), (0, 0, 0, 0))
for i, f in enumerate(frames):
    atlas.paste(f, (i * FW, 0))
dungeon_sheet = sheet("Assets/Sprites/dungeon.noorsprite", texture("Assets/Sprites/dungeon.png", atlas), len(frames), 1,
                      [0.5, 32 / FH], PPM, "linear")
# Isometric maps don't collide: "blocked" is what grid paths (gameplay part 9c) walk round.
tileset = {"noor_tileset": 1, "name": "Dungeon", "sheet": dungeon_sheet, "solid": [], "one_way": [], "floor": [FLOOR, FLOOR2, FLOOR3],
           "blocked": [WALL, PILLAR, LOW, DOOR]}
p = write("Assets/Tiles/dungeon.noortileset", json.dumps(tileset, indent=2) + "\n")
meta(p, gid("Assets/Tiles/dungeon.noortileset"), "tileset", {})
TILESET = gid("Assets/Tiles/dungeon.noortileset")

# Coth (The Uncounted, Tom's art; cleared for publishing): the test data's sheet.
src = ROOT / "tests" / "data" / "render_scenes" / "Assets" / "Sprites" / "coth.png"
(PROJECT / "Assets" / "Sprites").mkdir(parents=True, exist_ok=True)
shutil.copyfile(src, PROJECT / "Assets" / "Sprites" / "coth.png")
coth_sheet = sheet("Assets/Sprites/coth.noorsprite", texture("Assets/Sprites/coth.png"), 8, 6, [0.5, 0.078125], 64, "linear", {
    "idle": {"frames": [0], "fps": 2, "loop": True},
    "walk": {"frames": [8, 16], "fps": 6, "loop": True}}, directions=8)

# ---- Slimes, the key and the chest (ours, drawn here at four times the size and scaled down, for smooth edges) -------
def smooth(size, draw):
    big = Image.new("RGBA", (size[0] * 4, size[1] * 4), (0, 0, 0, 0))
    draw(ImageDraw.Draw(big), 4)
    return big.resize(size, Image.LANCZOS)


def slime_frame(w, h):
    def draw(d, k):
        cx, bottom = 48 * k, 90 * k
        body = [cx - w / 2 * k, bottom - h * k, cx + w / 2 * k, bottom]
        d.ellipse([cx - w / 2 * k, bottom - 8 * k, cx + w / 2 * k, bottom + 4 * k], fill=(10, 30, 16, 110))  # shadow
        d.ellipse(body, fill=(86, 200, 118, 225), outline=(30, 110, 60, 255), width=2 * k)
        d.ellipse([cx - w * 0.28 * k, bottom - h * 0.92 * k, cx - w * 0.02 * k, bottom - h * 0.68 * k], fill=(235, 255, 240, 150))
        for ex in (-0.16, 0.16):  # eyes
            ecx, ecy = cx + w * ex * k, bottom - h * 0.48 * k
            d.ellipse([ecx - 5 * k, ecy - 7 * k, ecx + 5 * k, ecy + 7 * k], fill=(20, 40, 30, 255))
            d.ellipse([ecx - 2 * k, ecy - 5 * k, ecx + 1 * k, ecy - 2 * k], fill=(255, 255, 255, 230))
    return smooth((96, 96), draw)


slime_atlas = Image.new("RGBA", (96 * 4, 96), (0, 0, 0, 0))
for i, (w, h) in enumerate([(66, 50), (72, 44), (62, 56), (68, 48)]):
    slime_atlas.paste(slime_frame(w, h), (i * 96, 0))
slime_sheet = sheet("Assets/Sprites/slime.noorsprite", texture("Assets/Sprites/slime.png", slime_atlas), 4, 1, [0.5, 6 / 96], PPM, "linear",
                    {"bounce": {"frames": [0, 1, 2, 3], "fps": 6, "loop": True}})


def key_draw(d, k):
    gold, dark = (240, 196, 80, 255), (150, 110, 30, 255)
    d.ellipse([6 * k, 10 * k, 26 * k, 30 * k], outline=gold, width=5 * k)
    d.rectangle([24 * k, 18 * k, 58 * k, 22 * k], fill=gold, outline=dark)
    d.rectangle([46 * k, 22 * k, 50 * k, 30 * k], fill=gold)
    d.rectangle([53 * k, 22 * k, 57 * k, 28 * k], fill=gold)


key_sheet = sheet("Assets/Sprites/key.noorsprite", texture("Assets/Sprites/key.png", smooth((64, 40), key_draw)), 1, 1, [0.5, 0.5], PPM, "linear")


def chest_draw(d, k):
    cy, hw, hh, h = 90, 40, 20, 36  # a small block: a 80 x 40 diamond, 36 high
    left = [(64 - hw, cy - h), (64, cy + hh - h), (64, cy + hh), (64 - hw, cy)]
    right = [(64, cy + hh - h), (64 + hw, cy - h), (64 + hw, cy), (64, cy + hh)]
    lid = [(64 - hw, cy - h), (64, cy - hh - h), (64 + hw, cy - h), (64, cy + hh - h)]
    sc = lambda pts: [(x * k, y * k) for x, y in pts]
    d.polygon(sc(left), fill=(120, 74, 40, 255))
    d.polygon(sc(right), fill=(88, 52, 28, 255))
    d.polygon(sc(lid), fill=(150, 96, 52, 255), outline=(60, 36, 18, 255))
    band = (226, 184, 80, 255)
    d.line(sc([(64 - hw, cy - h + 10), (64, cy + hh - h + 10), (64 + hw, cy - h + 10)]), fill=band, width=4 * k)
    d.line(sc([(64 - hw / 2, cy - hh / 2 - h), (64 + hw / 2, cy + hh / 2 - h)]), fill=band, width=3 * k)
    d.rectangle(sc([(60, cy + hh - h + 4), (68, cy + hh - h + 14)]), fill=band)


chest_sheet = sheet("Assets/Sprites/chest.noorsprite", texture("Assets/Sprites/chest.png", smooth((128, 128), chest_draw)), 1, 1,
                    [0.5, 30 / 128], PPM, "linear")

# ---- The rooms: 12 x 12 cells, walls along the far edges --------------------------------------------------------------
N = 12
DOOR_CELL = (11, 5)  # in the Room's far wall (x = 11): the key opens it


def make_grid(pillars, low, door=False):
    grid = {}
    for x in range(N):
        for y in range(N):
            grid[(x, y)] = rnd.choice([FLOOR, FLOOR, FLOOR, FLOOR2, FLOOR3])
    for i in range(N):
        grid[(N - 1, i)] = WALL
        grid[(i, N - 1)] = WALL
    for c in pillars:
        grid[c] = PILLAR
    for c in low:
        grid[c] = LOW
    if door:
        grid[DOOR_CELL] = DOOR
    return [" ".join(str(grid[(x, y)]) for x in range(N)) for y in range(N - 1, -1, -1)]


def centre(x, y):
    return ((x - y) * CW * 0.5, (x + y) * CH * 0.5)


ents = []
PREFIX = ""


def entity(name, pos, comps, parent=None, tags=()):
    e = {"id": gid(PREFIX + "e " + name), "name": name, "layer": "default", "tags": list(tags), "parent": parent,
         "transform": {"position": list(pos), "rotation": [0, 0, 0, 1], "scale": [1, 1, 1]}, "components": comps}
    ents.append(e)
    return e


def room(scene, rows, start, torches, torch_color, slimes, extra):
    """A room scene: its camera, moonlight, the map (named Floor), torches, Coth (kept between rooms, tagged player, so
    he arrives at the next room's Start), the slimes, and what `extra` adds."""
    global ents
    ents = []
    sx, sy = centre(*start)
    entity("Camera", (sx, sy + 1, 20), {
        "camera": {"projection": "orthographic", "height": 9, "near": 0.1, "far": 60, "ev100": 6},
        "camera_follow": {"target": "Coth", "offset": [0, 1], "dead_zone": [2, 1], "smoothing": 0.25}})
    entity("Moonlight", (0, 0, 30), {"light": {"type": "directional", "color": "#8090C0", "illuminance": 700, "shadows": False,
                                               "sky_color": "#202030", "sky_luminance": 1}})
    entity("Floor", (0, 0, 0), {"tilemap": {"tileset": TILESET, "rows": rows, "layout": "isometric", "cell": [CW, CH]}})
    for i, (x, y) in enumerate(torches):
        cx, cy = centre(x, y)
        entity(f"Torch {i + 1}", (cx, cy + 1.6, 1.5), {"light": {"type": "point", "color": torch_color, "intensity": 6000, "range": 9}})
    entity("Start", (sx, sy, 0), {"marker": {"kind": "spawn"}})
    walker = entity("Coth", (sx, sy, 0), {
        "sprite": {"sheet": coth_sheet, "animation": "idle", "billboard": "none", "cast_shadows": False, "y_depth": True},
        "script": {"file": "Scripts/Walker.luau"}, "keep": {}}, tags=["player"])
    entity("Lantern", (0, 1.2, 1.2), {"light": {"type": "point", "color": "#FFD9A0", "intensity": 2500, "range": 6}}, parent=walker["id"])
    for i, (x, y) in enumerate(slimes):
        cx, cy = centre(x, y)
        entity(f"Slime {i + 1}", (cx, cy, 0), {
            "sprite": {"sheet": slime_sheet, "animation": "bounce", "billboard": "none", "cast_shadows": False, "y_depth": True},
            "script": {"file": "Scripts/Slime.luau"}}, tags=["slime"])
    extra()
    write(f"Scenes/{scene}.noorscene", json.dumps({"noor_scene": 2, "id": gid("scene" if scene == "Room" else "scene " + scene),
                                                   "name": scene, "entities": ents}, indent=2) + "\n")


def room_extra():
    kx, ky = centre(9, 9)
    entity("Key", (kx, ky + 0.4, 0), {"sprite": {"sheet": key_sheet, "billboard": "none", "cast_shadows": False, "y_depth": True},
                                      "light": {"type": "point", "color": "#FFD27A", "intensity": 400, "range": 2.5}})


def cellar_extra():
    cx, cy = centre(9, 10)
    entity("Chest", (cx, cy, 0), {"sprite": {"sheet": chest_sheet, "billboard": "none", "cast_shadows": False, "y_depth": True},
                                  "light": {"type": "point", "color": "#FFC860", "intensity": 900, "range": 3.5}})


# The Room: four pillars and a low wall; the key in the far corner, the door in the right-hand wall.
room("Room", make_grid([(4, 4), (4, 7), (7, 4), (7, 7)], [(2, 9), (3, 9)], door=True), (2, 2),
     [(10, 3), (10, 8), (3, 10), (8, 10)], "#FFB060", [(2, 7), (8, 2), (5, 10)], room_extra)
# The Cellar: a crooked row of pillars to find a way round, more slimes, the chest at the far end. Blue-green torches.
PREFIX = "cellar "
room("Cellar", make_grid([(3, 3), (3, 4), (3, 5), (6, 6), (6, 7), (6, 8), (8, 2), (8, 3), (9, 7), (5, 10)], [(10, 5), (10, 6)]),
     (1, 2), [(10, 3), (10, 9), (3, 10), (8, 10)], "#7FD8C8", [(8, 9), (9, 4), (2, 9), (6, 3)], cellar_extra)

write("Scripts/Walker.luau", r'''-- NoorIsometric: Coth's side of the game. W A S D or the arrows walk on screen (up is up), only onto floor cells; the
-- sprite's "facing" picks which of his eight views shows. The key opens the door in the far wall (one tile changes, and
-- the slimes' paths go through it from then on); the door leads to the cellar (Coth is kept between rooms: he arrives at
-- its Start with his hearts); the chest there is the end. A slime's touch costs a heart (Slime.luau keeps chasing);
-- with none left, back to the start. Until a key is pressed an autopilot plays, finding its way with the same grid
-- paths the slimes use.
local Walker = {}

local SPEED = 3.0
local CW, CH = 2.0, 1.0 -- the map's cell: a 2 x 1 m diamond
local WALKABLE = { [0] = true, [1] = true, [2] = true } -- floor tiles; walls, pillars and the door aren't
local FLOOR = 0
local DOOR = { 11, 5 } -- the door's cell in the Room
local ROOM, CELLAR = "Scenes/Room.noorscene", "Scenes/Cellar.noorscene"
local HEARTS = 3

-- The cell under a point (the inverse of where the map puts cells: x - y across, x + y up).
local function cell_at(px, py)
    local fx = px / CW + py / CH
    local fy = py / CH - px / CW
    return math.floor(fx + 0.5), math.floor(fy + 0.5)
end

local function cell_centre(x, y)
    return vector.create((x - y) * CW * 0.5, (x + y) * CH * 0.5, 0)
end

local function flat(v) return vector.create(v.x, v.y, 0) end

function Walker:on_start()
    self.player = false -- someone pressed a key: the autopilot stops for good
    self.walking = false
    self:reset()
end

function Walker:reset()
    self.hearts, self.has_key, self.won = HEARTS, false, false
    self.caught, self.safe_until, self.changing = nil, 0, false
    self.message, self.message_until = nil, 0
end

-- A room started (the first, or Coth just came through the door): its map, a new route.
function Walker:arrive(room)
    self.room = room
    self.map = noor.find("Floor")
    self.route, self.next_route = nil, 0
    self.changing = false
end

function Walker:walkable(p)
    if not self.map then return true end
    local x, y = cell_at(p.x, p.y)
    local t = self.map:tile(x, y)
    return t ~= nil and WALKABLE[t] == true
end

-- Where the autopilot is going: the key, then the door; in the cellar, the chest.
function Walker:goal()
    local target = self.room == CELLAR and noor.find("Chest") or (not self.has_key and noor.find("Key"))
    if target then return flat(target:position()) end
    if self.room == ROOM then return cell_centre(DOOR[1], DOOR[2]) end
    return nil
end

-- The autopilot: a grid path to the goal twice a second (the slimes move), walked a cell centre at a time.
function Walker:autopilot()
    local p = self.entity:position()
    local goal = self:goal()
    if not goal then return vector.create(0, 0, 0) end
    if not self.route or noor.time() >= self.next_route then
        local r = noor.nav.grid_path(self.map, p, goal)
        self.route, self.leg, self.next_route = r and r.points, 2, noor.time() + 0.5
    end
    while self.route and self.leg <= #self.route do
        local to = flat(self.route[self.leg] - p)
        if vector.magnitude(to) > 0.15 then return to end
        self.leg += 1
    end
    return flat(goal - p)
end

function Walker:walk(dir, dt)
    local e = self.entity
    local moving = vector.magnitude(dir) > 0.01
    if moving then
        dir = vector.normalize(dir)
        local here = e:position()
        local step = dir * SPEED * dt
        -- Slide along walls: try the whole step, then each axis on its own.
        for _, s in ipairs({ step, vector.create(step.x, 0, 0), vector.create(0, step.y, 0) }) do
            if self:walkable(here + s) then
                e:set_position(here + s)
                break
            end
        end
        local sprite = e:get("sprite")
        sprite.facing = { dir.x, dir.y }
        e:set("sprite", sprite)
    end
    if moving ~= self.walking then
        e:play_animation(moving and "walk" or "idle")
        self.walking = moving
    end
end

function Walker:say(text)
    self.message, self.message_until = text, noor.time() + 3
end

-- What Coth walked into: the key, the door, the chest, a slime.
function Walker:touch()
    local e = self.entity
    local p = flat(e:position())
    local near = function(other, d) return other and vector.magnitude(flat(other:position()) - p) < d end
    if self.room == ROOM and not self.has_key and near(noor.find("Key"), 0.6) then
        noor.find("Key"):destroy()
        self.has_key = true
        self.map:set_tile(DOOR[1], DOOR[2], FLOOR) -- the door opens: walkable, for Coth and the slimes' paths
        self:say("Click. The door in the wall is open.")
    end
    if self.room == ROOM and self.has_key and not self.changing then
        local x, y = cell_at(p.x, p.y)
        if x == DOOR[1] and y == DOOR[2] then
            self.changing = true
            noor.change_scene(CELLAR, { fade = 0.5, spawn = "Start" })
        end
    end
    if self.room == CELLAR and near(noor.find("Chest"), 0.8) then self.won = true end
    if noor.time() >= self.safe_until then
        for _, s in ipairs(noor.find_all("slime")) do
            if near(s, 0.7) then
                self.hearts -= 1
                self.safe_until = noor.time() + 1.5 -- a moment to get away
                s:emit("bounce")
                if self.hearts <= 0 then self.caught = noor.time() else self:say("Ouch! Slimy.") end
                break
            end
        end
    end
end

function Walker:on_update(dt)
    -- A room started: the first, or any change finished (another room, or the same one again after being caught: the
    -- same name, so it's the change being over that says so).
    local room, on_its_way = noor.scene()
    if on_its_way then
        self.waiting = true
    elseif self.waiting or room ~= self.room then
        self.waiting = false
        self:arrive(room)
    end
    local dir = vector.create(noor.input.axis("move_x"), noor.input.axis("move_y"), 0)
    if dir.x ~= 0 or dir.y ~= 0 then self.player = true end
    local playing = not self.won and not self.caught and not self.changing
    if playing and not self.player then dir = self:autopilot() end
    self:walk(playing and dir or vector.create(0, 0, 0), dt)
    if playing then self:touch() end
    -- Caught: a moment to read it, then the first room again, from scratch.
    if self.caught and noor.time() > self.caught + 1.5 and not self.changing then
        self:reset()
        self.changing = true
        noor.change_scene(ROOM, { fade = 0.5, spawn = "Start" })
    end
    -- The HUD.
    noor.ui.text(string.format("Hearts %d / %d", math.max(0, self.hearts), HEARTS), 24, 16, { size = 36 })
    noor.ui.text(self.has_key and "Key: yes" or "Key: not yet", -24, 16, { size = 36, anchor = "top_right" })
    if self.won then
        noor.ui.rect(0, 0, 700, 160, { color = "#000000B0", anchor = "center" })
        noor.ui.text("You found the treasure!", 0, -20, { size = 56, anchor = "center", color = "#FFC857" })
        noor.ui.text(string.format("with %d heart%s left", self.hearts, self.hearts == 1 and "" or "s"), 0, 40, { size = 36, anchor = "center" })
    elseif self.caught then
        noor.ui.text("Caught! Back to the start...", 0, 0, { size = 56, anchor = "center", color = "#FF6B6B" })
    elseif self.message and noor.time() < self.message_until then
        noor.ui.text(self.message, 0, -40, { size = 36, anchor = "bottom" })
    elseif not self.player and noor.time() < 4 then
        noor.ui.text("W A S D or arrows to walk. Find the key, mind the slimes.", 0, -40, { size = 32, anchor = "bottom" })
    end
end

return Walker
''')

write("Scripts/Slime.luau", r'''-- A slime: it finds its way to Coth across the room's cells (noor.nav.grid_path: round pillars and walls, and through
-- the door once it's open), a new path twice a second, and creeps along it, slower than he walks. When it touches him
-- (Walker.luau counts the heart and says "bounce") it sits still for a moment.
local Slime = {}

local SPEED = 1.3

local function flat(v) return vector.create(v.x, v.y, 0) end

function Slime:on_start()
    self.map = noor.find("Floor")
    self.coth = noor.find("Coth")
    self.next_path, self.still_until = 0, 0
    self.entity:on("bounce", function()
        self.still_until = noor.time() + 1.5
        self.route = nil
    end)
end

function Slime:on_update(dt)
    local t = noor.time()
    if t < self.still_until or not self.coth or not self.map then return end
    local p = self.entity:position()
    local target = flat(self.coth:position())
    if not self.route or t >= self.next_path then
        local r = noor.nav.grid_path(self.map, p, target)
        self.route, self.leg, self.next_path = r and r.points, 2, t + 0.5
    end
    local to = flat(target - p)
    while self.route and self.leg <= #self.route do
        local step = flat(self.route[self.leg] - p)
        if vector.magnitude(step) > 0.1 then
            to = step
            break
        end
        self.leg += 1
    end
    if vector.magnitude(to) > 0.05 then
        self.entity:set_position(p + vector.normalize(to) * math.min(SPEED * dt, vector.magnitude(to)))
    end
end

return Slime
''')

write("Settings/display.json", json.dumps({"window": {"width": 1280, "height": 720, "mode": "windowed"},
                                           "base_resolution": [1280, 720], "stretch": "canvas", "aspect": "keep"}, indent=2) + "\n")
write("NoorIsometric.noorproj", json.dumps({"noor_project": 1, "id": gid("project"), "name": "NoorIsometric",
                                            "engine": "0.0.1", "created": "2026-11-21T12:00:00Z"}, indent=2) + "\n")
write(".gitignore", "# Derived data, rebuilt on demand\n.noor/\n*.tmp\n")
write("README.md", """# NoorIsometric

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
""")

print("NoorIsometric written to", PROJECT)
