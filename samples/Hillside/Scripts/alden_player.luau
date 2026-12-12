-- Alden's lost map (gameplay foundations part 10c): Alden Wayfarer, played. W A S D walk, Shift runs, Space jumps;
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
