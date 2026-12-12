-- Lamp (a NoorEngine template): interact() switches its light off and on.
local Lamp = {}

function Lamp:on_start()
    self.on = true
    self.intensity = self.entity:get("light").intensity
end

function Lamp:interact(by)
    self.on = not self.on
    local light = self.entity:get("light")
    light.intensity = self.on and self.intensity or 0
    self.entity:set("light", light)
end

return Lamp
