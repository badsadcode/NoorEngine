// Saving and loading (gameplay foundations part 7a): slot names, saves written and read back to the bit, the save
// before kept as a backup, a crash at every step of a save losing nothing (simulated: fs::SafeWrite stops where a crash
// would), a broken save falling back to its backup, a save of every format there has been still loading
// (tests/data/saves), newer formats refused, saves listed newest first and deleted, the player's settings kept apart,
// and the same through the scripts' request (api::saves). A 1 MB save's time is printed: saving waits for the disk.
#include "noor/foundation/file_io.h"
#include "noor/foundation/guid.h"
#include "noor/runtime/saves.h"
#include "noor/runtime/script_api.h"
#include "noor/runtime/world.h"

#include <ostream>
#include <doctest/doctest.h>

#include <chrono>
#include <filesystem>
#include <format>
#include <limits>

using namespace noor;
using namespace noor::runtime;
using asset::Json;
namespace stdfs = std::filesystem;
using Crash = fs::SafeWrite::Crash;

namespace {

struct TempDir {
    stdfs::path path = stdfs::temp_directory_path() / ("noor_saves_" + Guid::generate().to_string());
    TempDir() { stdfs::create_directories(path); }
    ~TempDir() {
        std::error_code ec;
        stdfs::remove_all(path, ec);
    }
};

Json sample(int coins) {
    return Json{{"coins", coins},
                {"name", "Alden Wayfarer \xE2\x80\x94 \xC3\xA5\xC3\xA4\xC3\xB6"},  // a dash and Nordic letters
                {"third", 1.0 / 3.0},
                {"tiny", 1e-300},
                {"big", 9007199254740993LL},  // above 2^53: an integer, kept whole
                {"min", std::numeric_limits<double>::denorm_min()},
                {"list", Json::array({0.1, 0.2, 0.30000000000000004})},
                {"nested", {{"ok", true}, {"nothing", nullptr}}}};
}

void put(const stdfs::path& file, std::string_view text) { REQUIRE(fs::write_file_atomic(file, text, false)); }

} // namespace

TEST_CASE("saves: slot names") {
    for (const char* ok : {"slot1", "Auto save", "quick-save_2", "a", "COM10"}) CHECK_MESSAGE(!saves::slot_problem(ok), ok);
    for (const char* bad : {"", " leading", "trailing ", "../escape", "a/b", "a\\b", "dot.json", "con", "NUL", "Com1", "lpt9",
                            "\xC3\xA5sa"}) {
        CHECK_MESSAGE(saves::slot_problem(bad).has_value(), bad);
    }
    CHECK(saves::slot_problem(std::string(64, 'x')) == std::nullopt);
    CHECK(saves::slot_problem(std::string(65, 'x')).has_value());
}

TEST_CASE("saves: written and read back to the bit, the one before kept as a backup") {
    TempDir dir;
    REQUIRE(saves::write(dir.path, "slot1", "Test game", 2, sample(1)));
    auto loaded = saves::read(dir.path, "slot1");
    REQUIRE(loaded);
    CHECK(loaded->data == sample(1));  // doubles compare exactly: what was saved is what comes back
    CHECK(loaded->data["third"].get<double>() == 1.0 / 3.0);
    CHECK(loaded->info.game == "Test game");
    CHECK(loaded->info.version == 2);
    CHECK(loaded->info.saved.size() == 20);  // 2026-12-11T20:15:03Z
    CHECK_FALSE(loaded->info.from_backup);
    CHECK(loaded->migrations.empty());
    CHECK_FALSE(stdfs::exists(saves::save_file(dir.path, "slot1").string() + ".bak"));  // nothing to keep the first time

    REQUIRE(saves::write(dir.path, "slot1", "Test game", 2, sample(2)));
    CHECK(saves::read(dir.path, "slot1")->data["coins"] == 2);
    auto bak = fs::read_file(saves::save_file(dir.path, "slot1").string() + ".bak");
    REQUIRE(bak);
    CHECK(Json::parse(*bak)["data"]["coins"] == 1);
    CHECK_FALSE(stdfs::exists(saves::save_file(dir.path, "slot1").string() + ".tmp"));

    CHECK(saves::read(dir.path, "never").error().code == ErrorCode::NotFound);
    CHECK(saves::write(dir.path, "../x", "g", 1, 1).error().code == ErrorCode::InvalidArgument);
    CHECK(saves::write({}, "slot1", "g", 1, 1).error().code == ErrorCode::Unsupported);
}

TEST_CASE("saves: a crash at any step of saving loses nothing") {
    for (const auto crash : {Crash::WhileWriting, Crash::AfterWriting, Crash::AfterBackup}) {
        CAPTURE(static_cast<int>(crash));
        TempDir dir;
        REQUIRE(saves::write(dir.path, "slot1", "g", 1, sample(1)));
        REQUIRE(saves::write(dir.path, "slot1", "g", 1, sample(2)));
        // The third save "crashes": the second must still be the save, whole.
        auto s = saves::write(dir.path, "slot1", "g", 1, sample(3), nullptr, crash);
        REQUIRE_FALSE(s);
        CHECK(s.error().code == ErrorCode::Cancelled);
        auto loaded = saves::read(dir.path, "slot1");
        REQUIRE(loaded);
        CHECK(loaded->data == sample(2));
        CHECK_FALSE(loaded->info.from_backup);
        // The game starts again and saves: the leftover .tmp is no trouble.
        REQUIRE(saves::write(dir.path, "slot1", "g", 1, sample(4)));
        CHECK(saves::read(dir.path, "slot1")->data == sample(4));
        CHECK(Json::parse(*fs::read_file(saves::save_file(dir.path, "slot1").string() + ".bak"))["data"] == sample(2));
    }
}

TEST_CASE("saves: a broken or missing save falls back to the one before it") {
    TempDir dir;
    REQUIRE(saves::write(dir.path, "slot1", "g", 1, sample(1)));
    REQUIRE(saves::write(dir.path, "slot1", "g", 1, sample(2)));
    const auto file = saves::save_file(dir.path, "slot1");

    SUBCASE("cut short (a disk that lied about having written it)") {
        const auto text = *fs::read_file(file);
        put(file, text.substr(0, text.size() / 2));
    }
    SUBCASE("garbage") { put(file, std::string(100, '\0')); }
    SUBCASE("not a save") { put(file, "{\"hello\": 1}"); }
    SUBCASE("gone") { stdfs::remove(file); }

    auto loaded = saves::read(dir.path, "slot1");
    REQUIRE(loaded);
    CHECK(loaded->data == sample(1));
    CHECK(loaded->info.from_backup);
    // Both broken: the reason, not a crash and not a silent empty save.
    put(file.string() + ".bak", "{");
    if (!stdfs::exists(file)) put(file, "{");
    auto none = saves::read(dir.path, "slot1");
    REQUIRE_FALSE(none);
    CHECK(none.error().code == ErrorCode::ParseError);
}

TEST_CASE("saves: every save format there has been still loads, newer ones are refused") {
    TempDir dir;
    // Format 1 (2026-12, part 7a). When the format changes, the old fixture stays and a new one joins it.
    stdfs::create_directories(dir.path / "saves");
    stdfs::copy_file(stdfs::path(NOOR_TEST_DATA_DIR) / "saves" / "format1.json", saves::save_file(dir.path, "old"));
    auto loaded = saves::read(dir.path, "old");
    REQUIRE(loaded);
    CHECK(loaded->data["coins"] == 42);
    CHECK(loaded->data["player"]["position"] == Json::array({12.5, 1.5, -3.25}));
    CHECK(loaded->info.version == 3);
    CHECK(loaded->info.game == "Format 1 fixture");
    CHECK(loaded->info.saved == "2026-12-11T12:00:00Z");

    put(saves::save_file(dir.path, "future"), R"({"noor_save": 99, "version": 1, "data": {}})");
    auto future = saves::read(dir.path, "future");
    REQUIRE_FALSE(future);
    CHECK(future.error().code == ErrorCode::VersionMismatch);
    CHECK(future.error().message.find("newer NoorEngine") != std::string::npos);
}

TEST_CASE("saves: listed newest first, deleted with their backups") {
    TempDir dir;
    CHECK(saves::list(dir.path).empty());
    CHECK(saves::list({}).empty());
    put(saves::save_file(dir.path, "older"), R"({"noor_save": 1, "game": "g", "version": 1, "saved": "2026-01-01T00:00:00Z", "data": 1})");
    put(saves::save_file(dir.path, "newer"), R"({"noor_save": 1, "game": "g", "version": 4, "saved": "2026-06-01T00:00:00Z", "data": 2})");
    put(saves::save_file(dir.path, "broken"), "{");
    put(dir.path / "saves" / "notes.txt", "not a save");
    const auto all = saves::list(dir.path);
    REQUIRE(all.size() == 2);
    CHECK(all[0].slot == "newer");
    CHECK(all[0].version == 4);
    CHECK(all[1].slot == "older");

    REQUIRE(saves::write(dir.path, "newer", "g", 1, 3));  // now there's a backup too
    CHECK(saves::remove(dir.path, "newer"));
    CHECK_FALSE(stdfs::exists(saves::save_file(dir.path, "newer")));
    CHECK_FALSE(stdfs::exists(saves::save_file(dir.path, "newer").string() + ".bak"));
    CHECK_FALSE(saves::remove(dir.path, "newer"));
    CHECK(saves::read(dir.path, "newer").error().code == ErrorCode::NotFound);
}

TEST_CASE("saves: the player's settings, apart from saves") {
    TempDir dir;
    CHECK(saves::read_settings(dir.path) == Json::object());
    REQUIRE(saves::write_settings(dir.path, Json{{"volume", 0.8}, {"fullscreen", true}}));
    CHECK(saves::read_settings(dir.path) == Json{{"volume", 0.8}, {"fullscreen", true}});
    REQUIRE(saves::write_settings(dir.path, Json{{"volume", 0.5}}));
    CHECK(saves::read_settings(dir.path)["volume"] == 0.5);
    CHECK(saves::list(dir.path).empty());  // settings are not a save
    put(dir.path / "settings.json", "{broken");
    CHECK(saves::read_settings(dir.path)["volume"] == 0.8);  // the ones before
    put(dir.path / "settings.json.bak", "[]");
    CHECK(saves::read_settings(dir.path) == Json::object());  // nothing usable: defaults, never a crash
    CHECK(saves::write_settings(dir.path, Json::array()).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("saves: the scripts' request, api::saves") {
    TempDir dir;
    World w{scene::Scene{}};
    w.set_user_dir(dir.path);
    w.set_game_name("Request game");
    const auto ok = [&](const Json& request) {
        auto r = api::saves(w, request);
        REQUIRE_MESSAGE(std::holds_alternative<Json>(r), request.dump());
        return std::get<Json>(r);
    };
    const auto why = [&](const Json& request) {
        auto r = api::saves(w, request);
        REQUIRE(std::holds_alternative<std::string>(r));
        return std::get<std::string>(r);
    };
    CHECK(ok({{"op", "load"}, {"slot", "slot1"}}).is_null());
    CHECK(ok({{"op", "save"}, {"slot", "slot1"}, {"data", sample(5)}, {"version", 2}}) == true);
    const Json loaded = ok({{"op", "load"}, {"slot", "slot1"}});
    CHECK(loaded["data"] == sample(5));
    CHECK(loaded["info"]["slot"] == "slot1");
    CHECK(loaded["info"]["game"] == "Request game");
    CHECK(loaded["info"]["version"] == 2);
    CHECK(loaded["info"]["from_backup"] == false);
    CHECK(ok({{"op", "save"}, {"slot", "slot2"}}) == true);  // no data: null
    CHECK(ok({{"op", "load"}, {"slot", "slot2"}})["data"].is_null());
    CHECK(ok({{"op", "list"}}).size() == 2);
    CHECK(ok({{"op", "delete"}, {"slot", "slot2"}}) == true);
    CHECK(ok({{"op", "settings"}}) == Json::object());
    CHECK(ok({{"op", "save_settings"}, {"settings", {{"music", 0.3}}}}) == true);
    CHECK(ok({{"op", "settings"}})["music"] == 0.3);

    CHECK(why({{"op", "save"}, {"slot", "con"}}).find("Windows") != std::string::npos);
    CHECK(why({{"op", "save"}, {"slot", "s"}, {"version", 0}}).find("version") != std::string::npos);
    CHECK(why({{"op", "save"}, {"slot", "s"}, {"version", 1.5}}).find("version") != std::string::npos);
    CHECK(why({{"op", "nope"}, {"slot", "s"}}).find("no op") != std::string::npos);
    CHECK(why(Json::array()).find("op") != std::string::npos);
    World nowhere{scene::Scene{}};
    auto r = api::saves(nowhere, {{"op", "save"}, {"slot", "s"}});
    REQUIRE(std::holds_alternative<std::string>(r));
    CHECK(std::get<std::string>(r).find("no folder") != std::string::npos);
}

TEST_CASE("saves: how long a 1 MB save takes (it waits for the disk)") {
    TempDir dir;
    Json big = Json::array();
    for (int i = 0; i < 20000; ++i) big.push_back({{"id", i}, {"x", i * 0.5}, {"name", std::format("thing number {}", i)}});
    const auto text_size = asset::to_text(big).size();
    const auto t0 = std::chrono::steady_clock::now();
    REQUIRE(saves::write(dir.path, "big", "g", 1, big));
    const auto t1 = std::chrono::steady_clock::now();
    REQUIRE(saves::read(dir.path, "big"));
    const auto t2 = std::chrono::steady_clock::now();
    const auto ms = [](auto d) { return std::chrono::duration<double, std::milli>(d).count(); };
    MESSAGE(std::format("{:.1f} MB: saved in {:.1f} ms, loaded in {:.1f} ms", text_size / 1e6, ms(t1 - t0), ms(t2 - t1)));
    CHECK(text_size > 1'000'000);
    // A typical save (a few KB): the disk's own wait is most of it. The slowest of 20, saved one after another.
    double slowest = 0;
    for (int i = 0; i < 20; ++i) {
        const auto a = std::chrono::steady_clock::now();
        REQUIRE(saves::write(dir.path, "small", "g", 1, sample(i)));
        slowest = std::max(slowest, ms(std::chrono::steady_clock::now() - a));
    }
    MESSAGE(std::format("a {} byte save: {:.2f} ms at most (20 saves)", asset::to_text(sample(1)).size(), slowest));
}
