-- The far scene's camera (9A part 2a): orbits `centre` at `radius` and `height`, `degrees_per_second`, looking at it;
-- from frame `still_after` on it stands still (a still camera must give the same picture every frame). Counted in
-- frames so the origin's run and the far run take the same views.
local Orbit = {}

function Orbit:on_start()
    self.frame = 0
end

function Orbit:on_update()
    local p = self.params
    if self.frame < p.still_after then self.frame += 1 end
    local a = math.rad(self.frame / 60 * p.degrees_per_second)
    -- The centre is an absolute place (30 km out in the far scene): positions are measured from the world's origin.
    local c = noor.to_local(p.centre[1], p.centre[2], p.centre[3])
    local eye = c + vector.create(math.sin(a) * p.radius, p.height, math.cos(a) * p.radius)
    self.entity:set_position(eye)
    local d = c - eye
    local yaw = math.deg(math.atan2(-d.x, -d.z))
    local pitch = math.deg(math.atan2(d.y, math.sqrt(d.x * d.x + d.z * d.z)))
    self.entity:set_euler(vector.create(pitch, yaw, 0))
end

return Orbit
