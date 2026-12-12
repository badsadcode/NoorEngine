"""Alden's lost map: a small third-person adventure on Hillside (gameplay foundations, part 10c).

    python tools/samples/add_hillside_adventure.py

Writes into samples/Hillside:
  Scenes/Hillside_Adventure.noorscene   the valley in fair weather (from Hillside_Alden), with
      - Alden Wayfarer (make_alden.py's Alden on a character controller) to play: W A S D, Shift runs, Space jumps, the
        mouse turns the camera (Scripts/alden_player.luau); until a key is pressed an autopilot walks him to each page
        by navmesh paths;
      - Coth (The Uncounted's 8-direction sprite, on a character controller), his companion, who follows him by navmesh
        paths and catches up if he's left far behind (Scripts/coth_follow.luau);
      - three lost map pages (glowing parchment, trigger colliders, `persist`: a page picked up stays picked up in a
        save);
      - a navmesh component (the level's navmesh, baked from the terrain, the house, trees and rocks);
      - the pause menu (Scripts/adventure_pause.luau, UI/adventure_pause.noorui): Esc or Start; Resume, Save, Load.
  Scripts/alden_player.luau, coth_follow.luau, adventure_pause.luau, UI/adventure_pause.noorui

Needs a build (the ground probe runs noor_player) and the Alden scene (add_hillside_alden.py).
"""
import json
import pathlib
import sys
import uuid

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import add_hillside_storm as storm  # noqa: E402  (its ground probe)

PROJECT = storm.PROJECT
NAMESPACE = uuid.UUID('9c10c000-0000-4000-8000-0000000a1de9')
SCENE = 'Scenes/Hillside_Adventure.noorscene'
BASE = 'Scenes/Hillside_Alden.noorscene'
START = (22.0, -18.0)   # Alden, on the path south of the house
COTH = (24.0, -19.5)    # Coth beside him
PAGES = [(31.0, -9.0), (12.0, 7.0), (6.0, -24.0)]  # east of the path; behind the house, to the west; the west meadow


def gid(name):
    return str(uuid.uuid5(NAMESPACE, name))


def entity(name, pos, comps, parent=None, tags=(), rotation=(0, 0, 0, 1)):
    return {'id': gid(name), 'name': name, 'layer': 'default', 'tags': list(tags), 'parent': parent,
            'transform': {'position': [round(v, 4) for v in pos], 'rotation': list(rotation), 'scale': [1, 1, 1]},
            'components': comps}


def write(rel, text):
    p = PROJECT / rel
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(text, encoding='utf-8', newline='\n')


def main():
    heights = storm.ground_heights([START, COTH] + PAGES)
    scene = json.loads((PROJECT / BASE).read_text(encoding='utf-8'))
    scene['name'] = 'Hillside_Adventure'
    scene['id'] = gid('scene')
    ents = []
    alden_id = None
    for e in scene['entities']:
        if 'camera' in e['components'] and e.get('parent') is None:
            continue  # the camera rides on Alden now
        if e['name'] == 'Alden Wayfarer':
            alden_id = e['id']
            e['tags'] = ['player']
            e['transform']['position'] = [START[0], round(heights[START] + 0.05, 4), START[1]]
            e['components']['script'] = {'file': 'Scripts/alden_player.luau', 'params': {
                'walk_speed': 1.6, 'run_speed': 4.0, 'jump_speed': 5, 'look_sensitivity': 0.12}}
        # His animator keeps root motion (as in Hillside_Alden): his walk and run clips move him, through his character
        # controller; the player script steers and sets the pace. (Moving him by script with root motion off would play
        # the clips' own forward motion on the model too, and it would snap back each cycle: rubber-banding.)
        ents.append(e)
    if not alden_id:
        sys.exit(f'{BASE} has no Alden Wayfarer: run add_hillside_alden.py first')

    rig = entity('CameraRig', (0, 1.6, 0), {}, parent=alden_id)
    ents.append(rig)
    ents.append(entity('Camera', (0, 0.4, 4.5), {'camera': {'fov': 60, 'near': 0.1, 'ev100': 14.5}, 'audio_listener': {}},
                       parent=rig['id']))
    sheet = json.loads((PROJECT / 'Assets' / 'Sprites' / 'coth.noorsprite.noormeta').read_text(encoding='utf-8'))['guid']
    coth = entity('Coth', (COTH[0], heights[COTH] + 0.05, COTH[1]), {
        'character': {'radius': 0.3, 'height': 1.75, 'step_height': 0.35, 'max_slope': 50},
        'script': {'file': 'Scripts/coth_follow.luau', 'params': {'walk_speed': 2.0, 'run_speed': 4.5, 'near': 2.2}}})
    ents.append(coth)
    ents.append(entity('Coth sprite', (0, 0, 0), {'sprite': {'sheet': sheet, 'animation': 'idle'}}, parent=coth['id']))
    for i, xz in enumerate(PAGES):
        y = heights[xz] + 0.9
        ents.append(entity(f'Map page {i + 1}', (xz[0], y, xz[1]), {
            'primitive': {'shape': 'box', 'size': [0.42, 0.02, 0.56], 'color': '#EFE2C0', 'roughness': 0.8},
            'light': {'type': 'point', 'color': '#FFE6A0', 'intensity': 900, 'range': 4},
            'collider': {'shape': 'sphere', 'radius': 1.4, 'trigger': True},
            'persist': {}}, tags=['page'], rotation=(0.2588, 0, 0, 0.9659)))  # tilted 30 degrees, catching the light
    ents.append(entity('Navmesh', (0, 0, 0), {'navmesh': {}}))
    ents.append(entity('Game', (0, 0, 0), {'script': {'file': 'Scripts/adventure_pause.luau', 'pause': 'always'}}))
    scene['entities'] = ents
    write(SCENE, json.dumps(scene, indent=2) + '\n')

    write('Scripts/alden_player.luau', r'''-- Alden's lost map (gameplay foundations part 10c): Alden Wayfarer, played. W A S D walk, Shift runs, Space jumps;
-- his animator has root motion: his walk and run clips move him (through his character controller: walls stop him,
-- slopes lift him), this script turns him and sets the pace (the controller's "speed", in m/s).
-- click to turn the camera with the mouse (Esc gives it back). He looks for the three map pages he lost in the valley
-- (trigger spheres tagged "page"); Coth follows him (coth_follow.luau). Until a key is pressed an autopilot walks him
-- to the nearest page left, by navmesh paths (noor.nav.path), and the camera turns to look where he goes.
-- The pause menu (adventure_pause.luau) saves and loads: it calls state() for what to keep and loaded(data) after a load.
local Alden = {}

local PAGES = 3

function Alden:on_start()
    self.rig = self.entity:child("CameraRig")
    self.model = self.entity:child("Alden")
    self.yaw, self.pitch, self.facing = 180, -12, 180
    self.found, self.player, self.message, self.message_until = 0, false, nil, 0
    self.route, self.next_route = nil, 0
end

-- What a save keeps of him (the pages themselves persist: picked up, they stay gone).
function Alden:state()
    local p = self.entity:world_position()
    return { found = self.found, position = { p.x, p.y, p.z }, facing = self.facing }
end

function Alden:loaded(data)
    self.found = data.found or 0
    if data.position then
        self.entity:teleport(vector.create(data.position[1], data.position[2], data.position[3]))
    end
    self.facing, self.yaw = data.facing or self.facing, data.facing or self.yaw
    self.route = nil
    self:say("Loaded.")
end

function Alden:say(text)
    self.message, self.message_until = text, noor.time() + 3
end

-- The autopilot: a path to the nearest page left (again each second), walked point by point.
function Alden:autopilot()
    local here = self.entity:world_position()
    local best, best_d = nil, math.huge
    for _, page in ipairs(noor.find_all("page")) do
        local d = vector.magnitude(page:world_position() - here)
        if d < best_d then best, best_d = page, d end
    end
    if not best then return vector.create(0, 0, 0) end
    if not self.route or noor.time() >= self.next_route then
        self.route, self.leg, self.next_route = noor.nav.path(here, best:world_position(), 4), 2, noor.time() + 1
    end
    local target = best:world_position()
    while self.route and self.leg <= #self.route do
        local to = self.route[self.leg] - here
        if vector.magnitude(vector.create(to.x, 0, to.z)) > 0.6 then
            target = self.route[self.leg]
            break
        end
        self.leg += 1
    end
    local to = target - here
    to = vector.create(to.x, 0, to.z)
    return vector.magnitude(to) > 0.05 and vector.normalize(to) or to
end

function Alden:on_update(dt)
    local p = self.params
    if noor.input.axis("move_x") ~= 0 or noor.input.axis("move_y") ~= 0 or noor.input.down("jump") then self.player = true end

    -- The camera orbits while the mouse is captured; for the autopilot it swings round behind him.
    if noor.input.pressed("fire") and not noor.input.mouse_captured() then noor.input.capture_mouse(true) end
    if noor.input.mouse_captured() then
        local look = p.look_sensitivity or 0.12
        self.yaw -= noor.input.axis("look_x") * look
        self.pitch = math.clamp(self.pitch - noor.input.axis("look_y") * look, -60, 30)
    elseif not self.player then
        local d = (self.facing - self.yaw + 540) % 360 - 180
        self.yaw += d * math.min(1, dt * 1.5)
    end
    if self.rig then self.rig:set_euler(vector.create(self.pitch, self.yaw, 0)) end

    local move, speed
    if self.player then
        local yaw = math.rad(self.yaw)
        local forward = vector.create(-math.sin(yaw), 0, -math.cos(yaw))
        local right = vector.create(math.cos(yaw), 0, -math.sin(yaw))
        move = forward * noor.input.axis("move_y") + right * noor.input.axis("move_x")
        if vector.magnitude(move) > 1 then move = vector.normalize(move) end
        speed = noor.input.down("sprint") and (p.run_speed or 4) or (p.walk_speed or 1.6)
        if noor.input.pressed("jump") then self.entity:character_jump(p.jump_speed or 5) end
    else
        move, speed = self:autopilot(), p.run_speed or 4
    end
    if self.found >= PAGES then move = vector.create(0, 0, 0) end

    -- The model faces where he goes (it faces +Z); its walk and run keep pace.
    local moving = vector.magnitude(move)
    if moving > 0.01 then self.facing = math.deg(math.atan2(move.x, move.z)) end
    if self.model then
        self.model:set_euler(vector.create(0, self.facing, 0))
        self.model:set_animation_parameter("speed", moving * speed)
    end

    -- The HUD.
    noor.ui.text(string.format("Map pages %d / %d", self.found, PAGES), 24, 16, { size = 36 })
    if self.found >= PAGES then
        noor.ui.rect(0, 0, 820, 150, { color = "#000000A0", anchor = "center" })
        noor.ui.text("The map is whole again!", 0, -22, { size = 56, anchor = "center", color = "#FFC857" })
        noor.ui.text("Alden and Coth can find their way home.", 0, 38, { size = 32, anchor = "center" })
    elseif self.message and noor.time() < self.message_until then
        noor.ui.text(self.message, 0, -40, { size = 32, anchor = "bottom" })
    elseif not self.player and noor.time() < 5 then
        noor.ui.text("Alden lost three pages of his map. W A S D to walk, Shift to run, Esc for the menu.", 0, -40,
            { size = 28, anchor = "bottom" })
    end
end

function Alden:on_trigger_enter(other)
    if other:has_tag("page") then
        other:destroy()
        self.found += 1
        self.route = nil
        self:say(self.found < PAGES and string.format("A page! %d to go.", PAGES - self.found) or "The last page!")
    end
end

return Alden
''')

    write('Scripts/coth_follow.luau', r'''-- Coth, Alden's companion (gameplay foundations part 10c). His entity is a character controller, so he walks the
-- hillside; his sprite is the child "Coth sprite", an 8-direction sheet that shows the view for the camera's angle, and
-- he faces the way he walks. He follows Alden by navmesh paths (noor.nav.path, again twice a second) to a spot beside
-- him, walks when Alden is near and runs to catch up; left far behind (25 m) or stuck, he catches up out of sight. After a
-- save is loaded the menu calls beside(): he's put back next to Alden.
-- params: walk_speed, run_speed (m/s), near (m: close enough to stop)
local Coth = {}

function Coth:on_start()
    self.sprite = self.entity:child("Coth sprite")
    self.alden = noor.find("Alden Wayfarer")
    self.route, self.next_route, self.walking = nil, 0, false
    self.last, self.stuck = self.entity:world_position(), 0
end

-- Right behind Alden's right shoulder.
function Coth:spot()
    local a = self.alden:world_position()
    local here = self.entity:world_position()
    local away = vector.create(here.x - a.x, 0, here.z - a.z)
    if vector.magnitude(away) < 0.01 then away = vector.create(1, 0, 0) end
    return a + vector.normalize(away) * 1.6
end

function Coth:beside()
    self.entity:teleport(self:spot() + vector.create(0, 0.3, 0))
    self.route, self.stuck = nil, 0
end

function Coth:on_update(dt)
    if not self.alden then return end
    local p = self.params
    local here = self.entity:world_position()
    local a = self.alden:world_position()
    local gap = vector.magnitude(vector.create(a.x - here.x, 0, a.z - here.z))
    local move = vector.create(0, 0, 0)
    if gap > 25 or self.stuck > 3 then
        self:beside()
    elseif gap > (p.near or 2.2) then
        if not self.route or noor.time() >= self.next_route then
            self.route, self.leg, self.next_route = noor.nav.path(here, self:spot(), 4), 2, noor.time() + 0.5
        end
        local target = a
        while self.route and self.leg <= #self.route do
            local to = self.route[self.leg] - here
            if vector.magnitude(vector.create(to.x, 0, to.z)) > 0.5 then
                target = self.route[self.leg]
                break
            end
            self.leg += 1
        end
        move = vector.create(target.x - here.x, 0, target.z - here.z)
        if vector.magnitude(move) > 0.01 then move = vector.normalize(move) end
        move = move * (gap > 6 and (p.run_speed or 4.5) or (p.walk_speed or 2))
        -- Stuck: hardly moved for a second while trying to.
        if vector.magnitude(here - self.last) < 0.3 * dt then self.stuck += dt else self.stuck = 0 end
    else
        self.stuck = 0
    end
    self.last = here
    self.entity:character_move(move)
    local moving = vector.magnitude(move) > 0.1
    if moving then self.entity:set_euler(vector.create(0, math.deg(math.atan2(-move.x, -move.z)), 0)) end
    if self.sprite and moving ~= self.walking then
        self.sprite:play_animation(moving and "walk" or "idle")
        self.walking = moving
    end
end

return Coth
''')

    write('Scripts/adventure_pause.luau', r'''-- The pause menu of Alden's lost map (UI/adventure_pause.noorui): Esc or a pad's Start opens it and pauses the game.
-- Runs while paused ("pause": "always"). Save keeps the game in slot "adventure": the pages (they persist) and what
-- Alden says to keep (his pages and where he stands); Load brings it back: the pages as they were, Alden where he was,
-- Coth beside him.
local Pause = {}

local SLOT = "adventure"

function Pause:on_start()
    self.menu = noor.ui.open("UI/adventure_pause.noorui")
    self.menu:hide()
    self.alden = noor.find("Alden Wayfarer")
    self.menu:on("click", "resume", function() self:close() end)
    self.menu:on("click", "save", function()
        local ok, why = noor.save(SLOT, self.alden and self.alden:call("state") or {})
        self.menu:set_text("status", ok and "Saved." or ("Couldn't save: " .. tostring(why)))
    end)
    self.menu:on("click", "load", function()
        local data = noor.load(SLOT)
        if not data then
            self.menu:set_text("status", "Nothing saved yet.")
            return
        end
        self:close()
        if self.alden then self.alden:call("loaded", data) end
        local coth = noor.find("Coth")
        if coth then coth:call("beside") end
    end)
end

function Pause:open()
    noor.set_paused(true)
    local data, info = noor.load(SLOT, false)
    self.menu:set_text("status", data and string.format("Last saved: %d page%s found", data.found or 0, data.found == 1 and "" or "s")
        or "Nothing saved yet.")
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

    write('UI/adventure_pause.noorui', '''<rml>
<head>
    <title>Paused</title>
    <style>
        body { width: 100%; height: 100%; display: flex; justify-content: center; align-items: center; background-color: #00000070; }
        #menu { width: 340dp; padding: 22dp; background-color: #191623EE; border-radius: 12dp; }
        h1 { font-size: 38dp; color: #FFC857; text-align: center; }
        p { text-align: center; color: #B8B0D8; margin-top: 6dp; }
        .button { display: block; margin-top: 12dp; padding: 10dp; text-align: center; background-color: #2A2140; border-radius: 8dp;
                  tab-index: auto; focus: auto; nav: auto; }
        .button:focus, .button:hover { background-color: #4B1AF2; }
    </style>
</head>
<body>
    <div id="menu">
        <h1>Alden's lost map</h1>
        <p id="status">Nothing saved yet.</p>
        <div id="resume" class="button">Resume</div>
        <div id="save" class="button">Save</div>
        <div id="load" class="button">Load</div>
    </div>
</body>
</rml>
''')
    print('wrote', SCENE)


if __name__ == '__main__':
    main()
