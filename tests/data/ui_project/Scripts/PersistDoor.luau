-- A door that remembers how often it was opened (part 7b): on_save hands the engine what to keep, on_load gets it back.
-- CsPersistDoor.cs is its C# twin.
local Door = {}

function Door:on_start()
    self.opens = 0
end

function Door:open()
    self.opens += 1
end

function Door:count()
    return self.opens
end

function Door:on_save()
    return { opens = self.opens }
end

function Door:on_load(state, version)
    self.opens = state.opens
end

return Door
