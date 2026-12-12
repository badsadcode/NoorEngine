-- Coth, Alden's companion (gameplay foundations part 10c). His entity is a character controller, so he walks the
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
