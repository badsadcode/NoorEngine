-- The pause menu of Alden's lost map (UI/adventure_pause.noorui): Esc or a pad's Start opens it and pauses the game.
-- Runs while paused ("pause": "always"). Save keeps the game in slot "adventure": the pages (they persist) and what
-- Alden says to keep (his pages and where he stands); Load brings it back: the pages as they were, Alden where he was,
-- Coth beside him.
local Pause = {}

local SLOT = "adventure"

function Pause:on_start()
    self.menu = noor.ui.open("UI/adventure_pause.noorui")
    self.menu:hide()
    self.alden = noor.find("Alden Wayfarer")
    self.menu:on("click", "resume", function() self:close() end)
    self.menu:on("click", "save", function()
        local ok, why = noor.save(SLOT, self.alden and self.alden:call("state") or {})
        self.menu:set_text("status", ok and "Saved." or ("Couldn't save: " .. tostring(why)))
    end)
    self.menu:on("click", "load", function()
        local data = noor.load(SLOT)
        if not data then
            self.menu:set_text("status", "Nothing saved yet.")
            return
        end
        self:close()
        if self.alden then self.alden:call("loaded", data) end
        local coth = noor.find("Coth")
        if coth then coth:call("beside") end
    end)
end

function Pause:open()
    noor.set_paused(true)
    local data, info = noor.load(SLOT, false)
    self.menu:set_text("status", data and string.format("Last saved: %d page%s found", data.found or 0, data.found == 1 and "" or "s")
        or "Nothing saved yet.")
    self.menu:show()
    self.menu:focus("resume")
end

function Pause:close()
    self.menu:hide()
    noor.set_paused(false)
end

function Pause:on_update()
    if noor.input.pressed("pause") then
        if self.menu:visible() then self:close() else self:open() end
    end
end

return Pause
