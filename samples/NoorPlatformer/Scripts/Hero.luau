-- NoorPlatformer: the run, on the hero. The built-in `platformer` component runs and jumps (A/D or the arrows,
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
