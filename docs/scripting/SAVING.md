# Saving and loading

A game remembers two kinds of things, kept apart:

- **Saved games** (slots): where the player is in the game. Any table (Lua) or object (C#), one file per slot.
- **Settings**: the player's volume, screen, language... One table, kept whatever happens to the saves (a new game or a
  deleted save never resets them). Changed bindings already have their own place ([Input](INPUT.md#rebinding)).

```lua
-- Saving: any table of numbers, strings, booleans, lists and tables.
local ok, why = noor.save("slot1", { coins = 12, level = "Scenes/Cave.noorscene", pos = { 1.5, 2, -3 } })

-- Loading: the table, and details about the save; nil if there's no such save.
local data, info = noor.load("slot1")
if data then
    noor.log("saved at " .. info.saved .. ", " .. data.coins .. " coins")
end

-- A save-slot menu: every save, newest first ({slot, saved, version, game, from_backup}).
for _, s in ipairs(noor.saves()) do ... end
noor.delete_save("slot1")

-- Settings: read at the start, saved when the player changes them.
local settings = noor.settings()          -- {} the first time
settings.volume = 0.7
noor.save_settings(settings)
```

```csharp
Saves.Save("slot1", new JsonObject { ["coins"] = 12 });  // or any object of your own: its public properties
var game = Saves.Load("slot1");                           // null if there's no such save
if (game != null) Log($"saved at {game.Info.Saved}");
var progress = game?.As<Progress>();                      // the data read into your own class
foreach (var s in Saves.List()) { ... }                   // newest first
Saves.Delete("slot1");
var settings = Saves.Settings();                          // a JsonObject, empty the first time
settings["volume"] = 0.7;
Saves.SaveSettings(settings);
```

**Slot names** are 1 to 64 letters (a to z), digits, `_`, `-` and spaces: `"slot1"`, `"Auto save"`, `"quick"`. A name
outside that is a mistake in the script (an error), as is one of the names Windows keeps for itself (`con`, `nul`,
`com1`...). To let players name their saves, keep the name they type in the data and give the slot a plain name.

## When something goes wrong

Saving and loading never crash the game, and never lose a save:

- **A crash or a power cut while saving** leaves the previous save as it was. The new save is written beside the old
  one and flushed to the disk itself before one atomic step swaps them (tested by stopping a save at every step).
- **The save before it is kept** as a backup (`slot1.json.bak`). If a save is damaged anyway (cut short, edited by
  hand), `load` reads the backup instead, says so in the log, and `info.from_backup` is `true`: you may want to tell
  the player "your last save was damaged; the one before it was loaded".
- **Problems are reported, not thrown** in Lua: `noor.save` returns `false` and the reason (a full disk), `noor.load`
  returns `nil` and the reason (a damaged save with no backup). In C# they're an `InvalidOperationException`.

## Versions: a save from an older game

Games change. Version 2 of your game may call `gold` what version 1 saved as `coins`, but your players still have
version 1's saves. Give each save your game's **data version**, and upgrade old data when you load it:

```lua
local SAVE_VERSION = 2

function save_game(data) noor.save("slot1", data, SAVE_VERSION) end

function load_game()
    local data, info = noor.load("slot1")
    if not data then return nil end
    if info.version < 2 then          -- version 1 called it gold
        data.coins = data.gold
        data.gold = nil
    end
    -- if info.version < 3 then ... (each upgrade in turn)
    return data
end
```

The engine's own file format has a version too (`noor_save`), and the engine upgrades it itself: a save written by any
earlier NoorEngine loads in a later one (a save of every format there has been is kept in the tests). A save from a
*newer* NoorEngine is refused with a reason, never half-read.

## Where saves live

| Running | Folder |
|---|---|
| A built game (Windows) | `%APPDATA%\NoorEngine\<game>\` |
| The editor's Play | the project's `.noor\user\` (never committed; delete it to start fresh) |
| `noor_player` | the built game's, or `--user-dir <folder>` (tests) |

In that folder: `saves\<slot>.json` (and its `.bak`), `settings.json`, and `input.json` (changed bindings). A save is
readable JSON:

```json
{"noor_save": 1, "game": "NoorPlatformer", "version": 2, "saved": "2026-12-11T20:15:03Z", "data": {"coins": 12}}
```

## What a save can and can't hold

- **Data**, not running code: numbers (kept exactly: what you save is what you load, to the last bit), strings,
  booleans, lists and tables. A waiting coroutine, a timer or a tween can't be saved: save what they were for (the
  door opens in 3 seconds: save `door_opens_at`) and start them again after loading.
- **Entities** are saved as their id's text (a string); they don't come back as entities. Save names, or let 7b's
  `persist` component bring the level itself back (coming next: which coins were picked up, where things were moved).
- **Size and time:** saving waits until the disk says it has the save (that's what makes it safe). On the test machine
  a small save (a few hundred bytes) took 3 to 5 ms, almost all of it that wait, and a 1.5 MB one 16 to 18 ms (about a
  frame at 60 fps); loading 1.5 MB took 25 ms. So save at a quiet moment (a checkpoint, a menu, a level's end), never
  every frame. Saves are capped at 256 MB.
