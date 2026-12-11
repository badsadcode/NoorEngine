-- Saving and loading (part 7a), the game's first version: it saves the journey (its data version 1, where money was
-- called "gold") and the player's volume. SaveV2.luau is the next version of the game. CsSaveV1.cs does the same in C#.
local SaveV1 = {}

function SaveV1:on_start()
    local ok, why = noor.save("journey", {
        gold = 12,
        name = "Alden",
        pos = { 1.5, 2.25, -0.125 },
        third = 1 / 3,
    }, 1)
    local settings = noor.settings()
    settings.volume = 0.7
    noor.save_settings(settings)
    self.text = ok and "saved v1" or ("not saved: " .. tostring(why))
end

function SaveV1:on_update()
    noor.ui.text(self.text, 20, 20)
end

return SaveV1
