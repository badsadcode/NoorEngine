-- NoorPlatformer's pause menu (UI/pause.noorui). Escape or the pad's Start opens it and pauses the game: its clock,
-- physics and the hero's script stop. This script runs while paused ("pause": "always" on its script component).
-- Resume (or Escape / Start again) carries on; Restart run goes back to the first level with nothing collected.
local Pause = {}

function Pause:on_start()
    self.menu = noor.ui.open("UI/pause.noorui")
    self.menu:hide()
    self.menu:on("click", "resume", function() self:close() end)
    self.menu:on("click", "restart", function()
        self:close()
        noor.find("Hero"):emit("restart")
        noor.change_scene("Scenes/Level.noorscene", { fade = 0.3, spawn = "Start" })
    end)
end

function Pause:open()
    noor.set_paused(true)
    local records = noor.load("records", false)
    self.menu:set_text("best", records and string.format("Best run: %.1f s", records.best) or "No best run yet")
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
