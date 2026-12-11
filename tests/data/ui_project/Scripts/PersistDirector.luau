-- Saved levels (part 7b), played twice with the same player's folder (tests/persist_check.cmake):
--   first run (no save yet): coin A is picked up, the door opened 3 times, the game saved at update 30 while the crate
--     falls, then coin B is picked up and the door opened again (after the save: loading undoes them); paused 20
--     physics steps after the save.
--   second run: loads at the start (the level comes back at the start of the next frame); paused 20 physics steps after
--     that.
-- Both show the level as it was saved, and the crate (falling all along) must be in the same place to the bit.
-- CsPersistDirector.cs does the same in C#.
local Director = {}

local function describe()
    local function here(name) return noor.find(name) and "here" or "gone" end
    return string.format("coin A %s, coin B %s, door opened %d", here("Coin A"), here("Coin B"), noor.find("Door"):call("count"))
end

function Director:on_start()
    self.n = 0
    local data, info = noor.load("level")
    if data then
        self.mode = "loaded"
        self.stop = 22 -- restored at the start of update 2, then 20 steps
        self.restored = info.restored
    else
        self.mode = "fresh"
        self.stop = 50 -- saved at update 30, then 20 steps
    end
    self.text = "?"
end

function Director:on_update()
    self.n += 1
    if self.mode == "fresh" then
        if self.n == 10 then noor.find("Coin A"):destroy() end
        if self.n == 12 then
            for _ = 1, 3 do noor.find("Door"):call("open") end
        end
        if self.n == 30 then
            self.text = "saved: " .. describe()
            noor.save("level", { note = "hello" })
        end
        if self.n == 35 then
            noor.find("Coin B"):destroy()
            noor.find("Door"):call("open")
        end
    elseif self.n == 2 then
        self.text = string.format("loaded (%s): %s", tostring(self.restored), describe())
    end
    if self.n == self.stop then noor.set_paused(true) end
    noor.ui.text(self.text, 20, 20)
end

return Director
