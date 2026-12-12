-- Interact (a NoorEngine template): what you look at, within reach, is interactable when it has the tag
-- "interactable" and its script has an interact() function. A dot in the middle of the screen; looking at something
-- you can use shows "E: <its name>"; E (or a pad's West button) calls its interact(player).
-- Params: reach (metres). On the camera, so it looks where you look.
local Interact = {}

function Interact:on_update()
    local from = self.entity:world_position()
    local hit = noor.raycast(from, self.entity:forward(), self.params.reach or 3, self.entity:parent())
    local target = hit and hit.entity
    if target and not target:has_tag("interactable") then target = target:parent() end  -- a part of something usable
    if target and not target:has_tag("interactable") then target = nil end
    noor.ui.rect(0, 0, 6, 6, { color = target and "#FFC857" or "#FFFFFFB0", anchor = "center" })
    if target then
        noor.ui.text("E: " .. target:name(), 0, 40, { size = 28, anchor = "center" })
        if noor.input.pressed("interact") then target:call("interact", self.entity:parent()) end
    end
end

return Interact
