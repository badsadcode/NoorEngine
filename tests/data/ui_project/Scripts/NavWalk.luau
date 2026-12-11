-- Navigation (part 9a): a walker asks the level's navmesh for the way to the far side of a wall and follows it.
-- The wall runs across the floor and ends at z 6, so the way goes round its end. tests/nav_check.cmake reads the line
-- and where the walker ends. CsNavWalk.cs does the same in C#.
local Walk = {}
local SPEED = 8

function Walk:on_start()
    self.goal = vector.create(5, 0, 0)
    local points, complete = noor.nav.path(self.entity:position(), self.goal)
    self.points = points or {}
    self.complete = complete == true
    self.around = false
    for _, p in ipairs(self.points) do
        if p.z > 6 then self.around = true end
    end
    self.cooked = noor.nav.info().cooked
    self.next = 2
end

function Walk:on_update(dt)
    local target = self.points[self.next]
    if target then
        local here = self.entity:position()
        local to = target - here
        local distance = vector.magnitude(to)
        local step = SPEED * dt
        if distance <= step then
            self.entity:set_position(target)
            self.next += 1
        else
            self.entity:set_position(here + to * (step / distance))
        end
    end
    local arrived = self.next > #self.points and vector.magnitude(self.entity:position() - self.goal) < 0.3
    noor.ui.text(string.format("complete %s, corners %d, round the wall %s, arrived %s, cooked %s", tostring(self.complete),
        #self.points - 2, tostring(self.around), tostring(arrived), tostring(self.cooked)), 20, 20)
end

return Walk
