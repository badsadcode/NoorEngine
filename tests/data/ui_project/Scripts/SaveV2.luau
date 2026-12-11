-- Saving and loading (part 7a), the game's next version: its data version 2 calls money "coins". It loads the journey
-- whichever version saved it, upgrades version 1's data, and saves it as version 2. CsSaveV2.cs does the same in C#.
local SaveV2 = {}

function SaveV2:on_start()
    local missing = noor.load("never saved")
    local ok = pcall(noor.save, "con", {})  -- a name Windows keeps for itself: a mistake in the script
    local data, info = noor.load("journey")
    if not data then
        self.text = "no save"
        return
    end
    local from = info.version
    if from < 2 then
        data.coins = data.gold -- version 2 renamed gold to coins
        data.gold = nil
    end
    local exact = data.third == 1 / 3 and data.pos[3] == -0.125
    local volume = noor.settings().volume == 0.7
    self.text = string.format("loaded v%d: coins %d, exact %s, volume %s, missing %s, bad slot %s, saves %d", from,
        data.coins, tostring(exact), tostring(volume), tostring(missing == nil), tostring(not ok), #noor.saves())
    noor.save("journey", data, 2)
end

function SaveV2:on_update()
    noor.ui.text(self.text, 20, 20)
end

return SaveV2
