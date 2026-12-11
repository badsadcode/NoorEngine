-- Agents (part 9b): three nav_agents sent off by one director, which listens to what they say.
--   Ann walks round the wall's end; Ben crosses the gap between the floors by the jump link; Cy walks the far floor.
-- tests/nav_check.cmake reads the line and where they end. CsAgents.cs does the same in C#.
local Agents = {}

local goals = {
    Ann = vector.create(-2, 0.9, -6),
    Ben = vector.create(8, 0.9, 6),
    Cy = vector.create(8, 0.9, -6),
}
local order = { "Ann", "Ben", "Cy" }

function Agents:on_start()
    self.arrived = {}
    self.links = {}
    for _, name in ipairs(order) do
        local agent = noor.find(name)
        agent:on("arrived", function() table.insert(self.arrived, name) end)
        agent:on("nav_link", function(d) table.insert(self.links, name .. ":" .. d.kind) end)
        self.sent = noor.nav.move(agent, goals[name])
    end
end

function Agents:on_update()
    table.sort(self.arrived)
    local at_goals = true
    for _, name in ipairs(order) do
        local p = noor.find(name):position()
        if math.abs(p.x - goals[name].x) > 0.3 or math.abs(p.z - goals[name].z) > 0.3 then at_goals = false end
    end
    noor.ui.text(string.format("arrived %s; links %s; at their goals %s", table.concat(self.arrived, " "),
        table.concat(self.links, " "), tostring(at_goals)), 20, 20)
end

return Agents
