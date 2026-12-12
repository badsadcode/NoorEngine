-- A slime: it finds its way to Coth across the room's cells (noor.nav.grid_path: round pillars and walls, and through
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
