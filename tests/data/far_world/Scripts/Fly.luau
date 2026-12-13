-- The far world's flight (9A part 2c-2): flies east from `start` (an absolute place) at `metres_per_frame`, counted in
-- frames so every run takes the same path. Kept as an absolute distance, turned into a position each frame: the
-- origin moving underneath doesn't disturb it.
local Fly = {}

function Fly:on_start()
    self.frame = 0
end

function Fly:on_update()
    local p = self.params
    self.frame += 1
    self.entity:set_position(noor.to_local(p.start[1] + self.frame * p.metres_per_frame, p.start[2], p.start[3]))
end

return Fly
