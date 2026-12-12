-- NoorIsometric: Coth's side of the game. W A S D or the arrows walk on screen (up is up), only onto floor cells; the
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
