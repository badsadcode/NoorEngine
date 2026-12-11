-- Changing levels (part 8): back and forth between Level1 and Level2 every frame, for as long as the test runs
-- (tests/levels_check.cmake compares a short run with a long one: nothing may pile up). Level2 opens a UI page each
-- time, Level1's coin is remembered each time.
local Cycle = {}

function Cycle:on_start()
    self.flip = false
end

function Cycle:on_update()
    self.flip = not self.flip
    noor.change_scene(self.flip and "Scenes/Level1.noorscene" or "Scenes/Level2.noorscene")
end

return Cycle
