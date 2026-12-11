#include "noor/runtime/saves.h"

#include "noor/asset/migration.h"
#include "noor/asset/project.h"
#include "noor/foundation/log.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <system_error>

namespace noor::runtime::saves {

namespace stdfs = std::filesystem;
using asset::Json;

namespace {

constexpr std::uint64_t kMaxSaveBytes = 256ull << 20;  // a save is untrusted input too (it may have been edited)

// The save format's upgrades. Format 1 is the first: when it changes, add a step here (from 1 to 2: what changed) and
// keep tests/data/saves/format1.json loading (test_saves.cpp), so every save ever written still loads.
const asset::Migrations& migrations() {
    static const asset::Migrations m("noor_save", kFormat);
    return m;
}

std::string lower(std::string_view s) {
    std::string out(s);
    for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

stdfs::path with_suffix(stdfs::path p, std::string_view suffix) {
    p += std::string(suffix);
    return p;
}

// One file, checked: valid JSON, a save, a format this engine reads (upgraded if older).
Result<Loaded> read_one(const stdfs::path& file, std::string_view slot) {
    auto text = fs::read_file(file, kMaxSaveBytes);
    if (!text) return std::unexpected(text.error());
    auto json = asset::parse_json(*text, file.generic_string());
    if (!json) return std::unexpected(json.error());
    auto applied = migrations().upgrade(*json, file.generic_string());
    if (!applied) return std::unexpected(applied.error());
    if (!json->contains("data")) return fail(ErrorCode::ParseError, std::format("{}: no \"data\"", file.generic_string()));
    Loaded out;
    out.data = std::move((*json)["data"]);
    if (json->contains("world")) out.world = std::move((*json)["world"]);
    out.info.slot = std::string(slot);
    out.info.game = json->value("game", std::string{});
    out.info.version = (*json)["version"].is_number_integer() ? (*json)["version"].get<int>() : 1;
    out.info.saved = json->value("saved", std::string{});
    out.migrations = std::move(*applied);
    return out;
}

} // namespace

std::optional<std::string> slot_problem(std::string_view slot) {
    if (slot.empty() || slot.size() > 64) return std::format("a save slot's name is 1 to 64 characters (\"{}\")", slot);
    for (const char c : slot) {
        const auto u = static_cast<unsigned char>(c);
        if (!std::isalnum(u) && c != '_' && c != '-' && c != ' ')
            return std::format("a save slot's name is letters, digits, '_', '-' and spaces (\"{}\")", slot);
    }
    if (slot.front() == ' ' || slot.back() == ' ') return std::format("a save slot's name can't start or end with a space (\"{}\")", slot);
    static constexpr std::array<std::string_view, 22> kReserved = {
        "con", "prn", "aux", "nul", "com1", "com2", "com3", "com4", "com5", "com6", "com7",
        "com8", "com9", "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9"};
    const std::string l = lower(slot);
    if (std::ranges::find(kReserved, l) != kReserved.end())
        return std::format("\"{}\" is a name Windows keeps for itself: choose another save slot name", slot);
    return std::nullopt;
}

stdfs::path save_file(const stdfs::path& user_dir, std::string_view slot) {
    return user_dir / "saves" / (std::string(slot) + ".json");
}

Status write(const stdfs::path& user_dir, std::string_view slot, std::string_view game, int version, const Json& data,
             const Json& world, fs::SafeWrite::Crash crash) {
    if (auto why = slot_problem(slot)) return fail(ErrorCode::InvalidArgument, *why);
    if (user_dir.empty()) return fail(ErrorCode::Unsupported, "this game has no folder to save in");
    Json file = Json::object();
    file["noor_save"] = kFormat;
    file["game"] = std::string(game);
    file["version"] = version;
    file["saved"] = asset::utc_now_iso8601();
    file["data"] = data;
    if (!world.is_null()) file["world"] = world;
    fs::SafeWrite options;
    options.crash = crash;
    return fs::write_file_safely(save_file(user_dir, slot), asset::to_text(file), options);
}

Result<Loaded> read(const stdfs::path& user_dir, std::string_view slot) {
    if (auto why = slot_problem(slot)) return fail(ErrorCode::InvalidArgument, *why);
    const auto file = save_file(user_dir, slot);
    auto main = read_one(file, slot);
    if (main) return main;
    // The save itself is missing or broken: the one before it, if there is one.
    auto backup = read_one(with_suffix(file, ".bak"), slot);
    if (!backup) return main;  // no backup either: the save's own problem is the one to report (NotFound: never saved)
    if (main.error().code != ErrorCode::NotFound)
        NOOR_LOG_WARN("Save", "{} (the save before it is loaded instead)", main.error().describe());
    else
        NOOR_LOG_WARN("Save", "{}: missing (the save before it is loaded instead)", file.generic_string());
    backup->info.from_backup = true;
    return backup;
}

std::vector<Info> list(const stdfs::path& user_dir) {
    std::vector<Info> out;
    std::error_code ec;
    const auto dir = user_dir / "saves";
    if (user_dir.empty() || !stdfs::is_directory(dir, ec)) return out;
    for (const auto& entry : stdfs::directory_iterator(dir, ec)) {
        const auto& p = entry.path();
        if (p.extension() != ".json") continue;  // .json.bak and .json.tmp end otherwise
        const auto slot = p.stem().string();
        if (slot_problem(slot)) continue;
        auto loaded = read(user_dir, slot);
        if (!loaded) {
            NOOR_LOG_WARN("Save", "{}", loaded.error().describe());
            continue;
        }
        out.push_back(std::move(loaded->info));
    }
    // Newest first (ISO times sort as text); the same time: by name, so the order is always the same.
    std::ranges::sort(out, [](const Info& a, const Info& b) { return a.saved != b.saved ? a.saved > b.saved : a.slot < b.slot; });
    return out;
}

bool remove(const stdfs::path& user_dir, std::string_view slot) {
    if (slot_problem(slot) || user_dir.empty()) return false;
    std::error_code ec;
    const auto file = save_file(user_dir, slot);
    const bool had = stdfs::exists(file, ec) || stdfs::exists(with_suffix(file, ".bak"), ec);
    stdfs::remove(file, ec);
    stdfs::remove(with_suffix(file, ".bak"), ec);
    stdfs::remove(with_suffix(file, ".tmp"), ec);
    return had;
}

Json read_settings(const stdfs::path& user_dir) {
    if (user_dir.empty()) return Json::object();
    const auto file = user_dir / "settings.json";
    for (const auto& f : {file, with_suffix(file, ".bak")}) {
        auto text = fs::read_file(f, kMaxSaveBytes);
        if (!text) {
            if (text.error().code != ErrorCode::NotFound) NOOR_LOG_WARN("Save", "{}", text.error().describe());
            continue;
        }
        auto json = asset::parse_json(*text, f.generic_string());
        if (json && json->is_object()) {
            if (f != file) NOOR_LOG_WARN("Save", "{}: broken (the settings before it are used)", file.generic_string());
            return std::move(*json);
        }
        NOOR_LOG_WARN("Save", "{}", json ? f.generic_string() + ": not an object" : json.error().describe());
    }
    return Json::object();
}

Status write_settings(const stdfs::path& user_dir, const Json& settings) {
    if (user_dir.empty()) return fail(ErrorCode::Unsupported, "this game has no folder to keep settings in");
    if (!settings.is_object()) return fail(ErrorCode::InvalidArgument, "settings are a table of names and values");
    return fs::write_file_safely(user_dir / "settings.json", asset::to_text(settings));
}

} // namespace noor::runtime::saves
