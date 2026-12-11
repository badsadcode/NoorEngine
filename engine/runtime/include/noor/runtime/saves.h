#pragma once
// Saved games and the player's settings (gameplay foundations, part 7a).
//
// A save is one JSON file per slot in the player's folder: <user dir>/saves/<slot>.json, written by
// fs::write_file_safely (a crash or a power cut leaves the old save or the new one, never half of one), with the
// previous save kept beside it as <slot>.json.bak. Reading a broken save falls back to that backup, with a warning.
//
//   {"noor_save": 1, "game": "NoorPlatformer", "version": 2, "saved": "2026-12-11T20:15:03Z", "data": {...},
//    "world": {...}}   (part 7b: the level's persisted entities, persist.h; only when there are some)
//
// Two versions: `noor_save` is the file's format, the engine's to upgrade (asset::Migrations: a save from any earlier
// engine loads in a later one); `version` is the game's own, for the game's data (a script reads it and upgrades its
// data itself: "gold" became "coins" in version 2). Settings (volume, screen, language...) live apart from saves, in
// <user dir>/settings.json, so starting a new game or deleting a save never touches them.

#include "noor/asset/json.h"
#include "noor/foundation/error.h"
#include "noor/foundation/file_io.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace noor::runtime::saves {

inline constexpr int kFormat = 1;  // "noor_save"

// Why a slot name isn't allowed, or nothing if it is: 1 to 64 letters, digits, '_', '-' or spaces (not at the ends),
// and none of Windows' reserved device names (con, nul, com1...: they'd fail on Windows only).
[[nodiscard]] std::optional<std::string> slot_problem(std::string_view slot);

[[nodiscard]] std::filesystem::path save_file(const std::filesystem::path& user_dir, std::string_view slot);

struct Info {
    std::string slot;
    std::string game;
    int version = 1;          // the game's data version
    std::string saved;        // when, ISO 8601 UTC
    bool from_backup = false; // the save itself was broken: this is the one before it
};

struct Loaded {
    asset::Json data;
    asset::Json world;  // the persisted entities (persist.h, part 7b), null if the game has none
    Info info;
    std::vector<std::string> migrations;  // format upgrades applied (none for a current save)
};

// Writes `data` (and `world`, the persisted entities: persist::capture) to the slot. `crash`: tests only (fs::SafeWrite).
[[nodiscard]] Status write(const std::filesystem::path& user_dir, std::string_view slot, std::string_view game, int version,
                           const asset::Json& data, const asset::Json& world = nullptr,
                           fs::SafeWrite::Crash crash = fs::SafeWrite::Crash::None);
// Reads the slot (its backup if the save itself is missing or broken). NotFound if there's neither.
[[nodiscard]] Result<Loaded> read(const std::filesystem::path& user_dir, std::string_view slot);
// Every save there is, newest first (unreadable ones are left out, with a warning).
[[nodiscard]] std::vector<Info> list(const std::filesystem::path& user_dir);
// Deletes the slot and its backup (a player deleting a save means it). True if there was one.
bool remove(const std::filesystem::path& user_dir, std::string_view slot);

// The player's settings: an object (empty if there are none yet or the file is broken; a warning says so).
[[nodiscard]] asset::Json read_settings(const std::filesystem::path& user_dir);
[[nodiscard]] Status write_settings(const std::filesystem::path& user_dir, const asset::Json& settings);

} // namespace noor::runtime::saves
