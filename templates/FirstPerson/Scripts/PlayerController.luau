-- PlayerController: first-person walking, looking and jumping (a NoorEngine template).
-- Click into the game view to capture the mouse for looking; Esc gives it back.
-- Params (Inspector): speed, sprint (multiplier), jump_speed, look_sensitivity.
-- API: docs/scripting/LUA_API.md

local Player = {}

function Player:on_start()
    self.yaw = self.entity:euler().y
    self.pitch = 0
    self.camera = self.entity:child("Camera")
end

function Player:on_update(dt)
    local p = self.params

    -- Looking: only while the mouse is captured.
    if noor.input.pressed("fire") and not noor.input.mouse_captured() then
        noor.input.capture_mouse(true)
    end
    if noor.input.mouse_captured() then
        local look = p.look_sensitivity or 0.12
        self.yaw -= noor.input.axis("look_x") * look
        self.pitch = math.clamp(self.pitch - noor.input.axis("look_y") * look, -85, 85)
        -- HUD: a small crosshair in the middle of the screen.
        noor.ui.rect(0, 0, 4, 4, { color = "#FFFFFFC0", anchor = "center" })
    else
        noor.ui.text("Click to look around · Esc gives the mouse back", 0, -40, { size = 20, anchor = "bottom", color = "#FFFFFFB0" })
    end
    self.entity:set_euler(vector.create(0, self.yaw, 0))
    if self.camera then
        self.camera:set_euler(vector.create(self.pitch, 0, 0))
    end

    -- Walking: W/S forward and back, A/D sideways, Shift to sprint.
    local move = self.entity:forward() * noor.input.axis("move_y") + self.entity:right() * noor.input.axis("move_x")
    if vector.magnitude(move) > 1 then
        move = vector.normalize(move)
    end
    local speed = (p.speed or 5) * (if noor.input.down("sprint") then (p.sprint or 1.8) else 1)
    self.entity:character_move(move * speed)

    if noor.input.pressed("jump") then
        self.entity:character_jump(p.jump_speed or 5)
    end
end

return Player
