-- Door (a NoorEngine template): interact() opens it, and again closes it. The entity is the hinge, a kinematic
-- body, so tweening it turns its collider too (and pushes what's in the way). Params: open_angle (degrees), seconds.
local Door = {}

function Door:on_start()
    self.closed = self.entity:euler().y
    self.open = false
end

function Door:interact(by)
    self.open = not self.open
    local p = self.params
    local e = self.entity:euler()
    self.entity:tween("euler", vector.create(e.x, self.closed + (self.open and (p.open_angle or 100) or 0), e.z), p.seconds or 0.6, "ease_out")
end

return Door
