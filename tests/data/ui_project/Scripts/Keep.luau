-- Grid paths (part 9c) in The Flooded Keep, Sparky's Ashen Depths demo map. The cleric in the smelter asks the way to
-- the spider in the vault. With the iron gate shut it's the long way: up a ladder, across the crypt, through the chapel.
-- Then the director opens the gate (one tile changed) and asks again: now it's through the gate. The cleric walks that.
-- And off to the side, an isometric yard and a hexagonal patch, each with a wall to go round.
-- tests/nav_check.cmake reads the line; tools/samples/make_flooded_keep.py works the answers out apart. CsKeep.cs: C#.
local Keep = {}

local GATE = { 12, 5 }
local DOOR_OPEN, LADDER = 81, 89
local SPEED = 6 -- cells a second

local function has(cells, x, y)
    for _, c in ipairs(cells) do
        if c[1] == x and c[2] == y then return true end
    end
    return false
end

function Keep:on_start()
    self.ground, self.props, self.cleric = noor.find("Ground"), noor.find("Props"), noor.find("Cleric")
    local maps = { self.ground, self.props }
    local spider = noor.find("Spider"):position()

    local shut = noor.nav.grid_path(maps, self.cleric:position(), spider)
    local ladder, dry = false, true
    for _, c in ipairs(shut.cells) do
        if self.props:tile(c[1], c[2]) == LADDER then ladder = true end
        local t = self.ground:tile(c[1], c[2])
        if t >= 40 and t <= 79 and t ~= 57 and t ~= 59 then dry = false end -- water and lava (not shallows or the bridge)
    end

    self.props:set_tile(GATE[1], GATE[2], DOOR_OPEN)
    local open = noor.nav.grid_path(maps, self.cleric:position(), spider)

    self.line = string.format("gate shut: complete %s, %d steps, cost %.2f, by a ladder %s, dry %s; gate open: %d steps, cost %.2f, through the gate %s",
        tostring(shut.complete), #shut.cells - 1, shut.cost, tostring(ladder), tostring(dry),
        #open.cells - 1, open.cost, tostring(has(open.cells, GATE[1], GATE[2])))
    -- The isometric yard and the hexagonal patch (off to the side): round their walls, from marker to marker.
    for _, name in ipairs({ "Yard", "Hexes" }) do
        local goal = noor.find(name .. "Goal"):position()
        local r = noor.nav.grid_path(noor.find(name), noor.find(name .. "Start"):position(), goal)
        local last = r.points[#r.points]
        local on = math.abs(last.x - goal.x) < 0.01 and math.abs(last.y - goal.y) < 0.01
        self.line ..= string.format("; %s cost %.2f, on the goal %s", string.lower(name), r.cost, tostring(on))
    end
    self.route, self.leg, self.t = open.points, 1, 0
end

function Keep:on_update(dt)
    -- Along the route, a cell at a time.
    self.t += dt * SPEED
    while self.t >= 1 and self.leg < #self.route do
        self.t -= 1
        self.leg += 1
    end
    local there = self.leg >= #self.route
    local a = self.route[self.leg]
    local p = there and a or a + (self.route[self.leg + 1] - a) * self.t
    self.cleric:set_position(vector.create(p.x, p.y, 0.1))
    noor.ui.text(self.line .. "; there " .. tostring(there), 20, 20)
end

return Keep
