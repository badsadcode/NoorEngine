-- Changing levels (part 8), driven by one kept entity (tests/levels_check.cmake). From Start it walks through
-- Level1 > Level2 > Level3 > Level1 > Level2, then loads the save it made in Level3 (which goes back there):
--   Level1, the first time: the coin (it persists) is picked up.
--   Level2, the first time: arrived through a fade and a loading page; the level's own page (its ui_document) is open.
--   Level1 has a room (part 8b): its shop's counter is there.
--   Level3: a second shop added as a room, its gem picked up, saved.
--   Level1 again: the coin is still gone (levels remember what persisted in them).
--   Level2 again: the save made in Level3 is loaded, and the game goes back there: the added shop is back, its gem
--   still picked up.
-- Every time, the player brought along is the only one (each level has its own copy, kept: the one brought wins), at
-- the level's "Entry"; it persists too, so loading the save puts it back where it stood in Level3. CsTour.cs does the
-- same in C#.
local Tour = {}

local steps = {
    { path = "Scenes/Level1.noorscene" },
    { path = "Scenes/Level2.noorscene", fade = 0.1, loading = "UI/loading.noorui" },
    { path = "Scenes/Level3.noorscene" },
    { path = "Scenes/Level1.noorscene" },
    { path = "Scenes/Level2.noorscene" },
}

local function short(path)
    return path:match("([^/]+)%.noorscene$") or path
end

function Tour:on_start()
    self.visited = { short(noor.scene()) }
    self.coins = 0
    self.players = 1
    self.step = 0
    self.wait = 3
    noor.on("scene_changed", function(d) self:arrived(d) end)
end

function Tour:arrived(d)
    local here = short(d.path)
    table.insert(self.visited, here)
    self.players = math.max(self.players, #noor.find_all("player"))
    if here == "Level1" and self.coins == 0 then
        noor.find("Coin"):destroy()
        self.coins = 1
        self.level_room = noor.find("Counter") ~= nil
    elseif here == "Level1" then
        self.remembered = noor.find("Coin") == nil
    elseif here == "Level2" and self.page == nil then
        self.page = noor.ui.find("UI/level.noorui") ~= nil
    elseif here == "Level3" and not self.saved then
        local shop = noor.add_scene("Scenes/Shop.noorscene", vector.create(0, 0, -4))
        noor.find("Gem"):destroy()
        self.shop = shop:name()
        noor.save("tour", { coins = self.coins })
        self.saved = true
    elseif here == "Level3" then
        self.rooms = self.level_room and noor.find(self.shop) ~= nil and noor.find("Gem") == nil
    end
    self.wait = 3
end

function Tour:next()
    self.step += 1
    local s = steps[self.step]
    if s then
        local ok, why = noor.change_scene(s.path, { spawn = "Entry", fade = s.fade, loading = s.loading })
        if not ok then self.text = "couldn't change: " .. why end
    elseif not self.loaded then
        local data, info = noor.load("tour")
        self.coins = data.coins
        self.loaded = info.scene or "here"
    else
        self.text = string.format("%s; coins %d; level 1 remembered %s; level page %s; players %d; loaded into %s; rooms %s",
            table.concat(self.visited, ">"), self.coins, tostring(self.remembered), tostring(self.page), self.players,
            short(self.loaded), tostring(self.rooms))
    end
end

function Tour:on_update()
    if self.wait > 0 then
        self.wait -= 1
        if self.wait == 0 then self:next() end
    end
    noor.ui.text(self.text or "touring", 20, 20)
end

return Tour
