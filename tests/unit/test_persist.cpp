// Saved levels (gameplay foundations part 7b), without scripts or physics (a recording system stands in for both):
// a level saved to a file through the scripts' request, played on (things picked up, moved, spawned, changed), loaded,
// and back to the bit: what was gone is gone, what was moved is where it was, what was spawned is back with its id,
// what was spawned later is gone and the next spawn gets the same id again; "only these components"; scripts' state
// handed back after the entities started; bodies' motion put back; a save of another scene not restored.
#include "noor/foundation/guid.h"
#include "noor/runtime/persist.h"
#include "noor/runtime/script_api.h"
#include "noor/runtime/world.h"

#include <ostream>
#include <doctest/doctest.h>

#include <filesystem>
#include <format>

using namespace noor;
using namespace noor::runtime;
using asset::Json;
namespace stdfs = std::filesystem;

namespace {

struct TempDir {
    stdfs::path path = stdfs::temp_directory_path() / ("noor_persist_" + Guid::generate().to_string());
    TempDir() { stdfs::create_directories(path); }
    ~TempDir() {
        std::error_code ec;
        stdfs::remove_all(path, ec);
    }
};

Guid id(int n) { return *Guid::parse(std::format("7e5d0000-0007-4b00-8000-{:012}", n)); }

scene::Entity entity(int n, std::string name, Json components = Json::object(), std::optional<int> parent = std::nullopt) {
    scene::Entity e;
    e.id = id(n);
    e.name = std::move(name);
    e.components = std::move(components);
    if (parent) e.parent = id(*parent);
    return e;
}

// Stands in for scripts (on_save / on_load) and remembers the order things happen in.
class Recorder final : public System {
public:
    std::vector<std::string> log;
    bool door_open = false;
    std::string_view name() const override { return "recorder"; }
    void entity_started(World&, scene::Entity& e) override { log.push_back("start " + e.name); }
    bool invoke(World& w, const Guid& e, std::string_view function, const Json& args, Json& result) override {
        const auto* x = w.find(e);
        if (!x || !x->components.contains("door_script")) return false;
        if (function == "on_save") {
            result = Json{{"open", door_open}};
            return true;
        }
        if (function == "on_load") {
            log.push_back(std::format("load {} {} v{}", x->name, args[0].dump(), args[1].get<int>()));
            door_open = args[0]["open"].get<bool>();
            return true;
        }
        return false;
    }
};

scene::Scene level() {
    scene::Scene s;
    s.id = id(1);
    s.entities.push_back(entity(10, "Coin A", {{"persist", Json::object()}, {"pickup", {{"value", 1}}}}));
    s.entities.push_back(entity(11, "Coin B", {{"persist", Json::object()}, {"pickup", {{"value", 5}}}}));
    s.entities.push_back(entity(20, "Crate", {{"persist", Json::object()}, {"rigidbody", {{"type", "dynamic"}}}}));
    s.entities.push_back(entity(21, "Label", {{"text", "fragile"}}, 20));  // under the crate: saved with it
    s.entities.push_back(entity(30, "Door", {{"persist", {{"components", {"light"}}}}, {"light", {{"intensity", 10}}},
                                             {"door_script", true}, {"note", "not saved"}}));
    s.entities.push_back(entity(40, "Rock", {{"primitive", {{"shape", "box"}}}}));  // doesn't persist
    return s;
}

Json record_of(const Json& captured, std::string_view name) {
    for (const auto& r : captured["entities"])
        if (r["entity"]["name"] == std::string(name)) return r;
    return nullptr;
}

} // namespace

TEST_CASE("persist: nothing persists, nothing captured") {
    scene::Scene s;
    s.entities.push_back(entity(40, "Rock"));
    World w{std::move(s)};
    CHECK(persist::capture(w).is_null());
}

TEST_CASE("persist: a level saved, played on and loaded comes back to the bit") {
    TempDir dir;
    World w{level()};
    auto recorder = std::make_unique<Recorder>();
    Recorder& rec = *recorder;
    w.add_system(std::move(recorder));
    w.set_user_dir(dir.path);
    w.set_game_name("Persist test");
    // Motion as physics would give it: the crate moves.
    std::vector<std::string> motion_set;
    w.set_motion_access(
        [](World& world, const Guid& e) -> Json {
            const auto* x = world.find(e);
            return x && x->components.contains("rigidbody") ? Json{{"body", "moving"}, {"velocity", {0.1f, -9.81f, 1.0f / 3.0f}}}
                                                            : Json(nullptr);
        },
        [&motion_set](World& world, const Guid& e, const Json& m) {
            motion_set.push_back(world.find(e)->name + " " + m["velocity"].dump());
        });
    w.frame(1.0 / 60.0, {});

    // Played: coin A picked up, the crate pushed somewhere awkward, an enemy spawned, the door opened and dimmed.
    w.destroy(id(10));
    auto* crate = w.find(id(20));
    crate->transform.position = {0.1f, 1.0f / 3.0f, -7.000001f};
    crate->transform.rotation = math::normalize_quat(math::Quat{0.1f, 0.7f, -0.2f, 0.69f});
    w.find(id(21))->tags = {"scuffed"};
    scene::Entity enemy = entity(0, "Enemy", {{"persist", Json::object()}, {"health", 3}});
    enemy.id = w.next_spawn_id();
    const Guid enemy_id = enemy.id;
    w.spawn(std::move(enemy));
    rec.door_open = true;
    w.find(id(30))->components["light"]["intensity"] = 2.5;
    w.frame(1.0 / 60.0, {});

    auto saved = api::saves(w, {{"op", "save"}, {"slot", "level"}, {"data", {{"score", 7}}}, {"version", 4}});
    REQUIRE(std::holds_alternative<Json>(saved));
    const Json at_save = persist::capture(w);
    REQUIRE(at_save["entities"].size() == 5);  // coin B, crate, label, door, enemy; not coin A (gone), not the rock
    CHECK(record_of(at_save, "Rock").is_null());
    CHECK(record_of(at_save, "Coin A").is_null());
    CHECK(record_of(at_save, "Door")["state"] == Json{{"open", true}});
    CHECK(record_of(at_save, "Crate")["motion"]["body"] == "moving");
    const std::uint64_t spawned_at_save = w.spawned_count();

    // Played on: coin B picked up, the enemy killed, the crate moved again, a second enemy, the door shut and
    // changed, the rock (not persisted) moved.
    w.destroy(id(11));
    w.destroy(enemy_id);
    w.find(id(20))->transform.position = {50, 50, 50};
    scene::Entity late = entity(0, "Late enemy", {{"persist", Json::object()}});
    late.id = w.next_spawn_id();
    const Guid late_id = late.id;
    w.spawn(std::move(late));
    rec.door_open = false;
    w.find(id(30))->components["light"]["intensity"] = 99;
    w.find(id(30))->components["note"] = "changed after";
    w.find(id(40))->transform.position = {9, 9, 9};
    w.frame(1.0 / 60.0, {});
    rec.log.clear();

    auto loaded = api::saves(w, {{"op", "load"}, {"slot", "level"}});
    REQUIRE(std::holds_alternative<Json>(loaded));
    const Json& l = std::get<Json>(loaded);
    CHECK(l["data"]["score"] == 7);
    CHECK(l["info"]["restored"] == true);
    CHECK(w.find(id(11)) == nullptr);  // nothing yet: the level comes back at the start of the next frame
    w.frame(1.0 / 60.0, {});

    // Back as saved, every persisted entity's data equal to the bit (crate's floats, the label's tags, the enemy).
    const Json after = persist::capture(w);
    for (const char* name : {"Coin B", "Crate", "Label", "Enemy"}) {
        CAPTURE(name);
        CHECK(record_of(after, name)["entity"] == record_of(at_save, name)["entity"]);
    }
    CHECK(w.find(id(20))->transform.position.y == 1.0f / 3.0f);
    CHECK(w.find(id(20))->transform.position.z == -7.000001f);
    CHECK(w.find(enemy_id) != nullptr);
    CHECK(w.find(late_id) == nullptr);   // spawned after the save: gone
    CHECK(w.find(id(10)) == nullptr);    // picked up before the save: still gone
    CHECK(w.find(id(40))->transform.position == math::Vec3{9, 9, 9});  // not persisted: left as it is
    // The door: only its light comes back (its persist says so), and its script's state.
    CHECK(w.find(id(30))->components["light"]["intensity"] == 2.5);
    CHECK(w.find(id(30))->components["note"] == "changed after");
    CHECK(rec.door_open);
    // Coin B (picked up after the save) and the enemy came back and started like spawned entities, in the saved order,
    // before scripts heard about the load; v4 is the save's data version.
    std::string all;
    for (const auto& line : rec.log) all += line + "; ";
    CHECK(all == "start Coin B; start Enemy; load Door {\"open\":true} v4; ");
    REQUIRE(motion_set.size() == 1);
    CHECK(motion_set[0].starts_with("Crate [0.10000000149011612,-9.8100004196167,0.3333333432674408]"));
    // What's spawned next gets the id the late enemy got the first time.
    CHECK(w.spawned_count() == spawned_at_save);
    CHECK(w.next_spawn_id() == late_id);
}

TEST_CASE("persist: read without restoring, and a save of another scene") {
    TempDir dir;
    World w{level()};
    w.set_user_dir(dir.path);
    w.frame(1.0 / 60.0, {});
    REQUIRE(std::holds_alternative<Json>(api::saves(w, {{"op", "save"}, {"slot", "s"}})));
    w.destroy(id(11));
    w.frame(1.0 / 60.0, {});

    // A save menu looking: nothing comes back.
    auto peek = api::saves(w, {{"op", "load"}, {"slot", "s"}, {"restore", false}});
    CHECK(std::get<Json>(peek)["info"]["restored"] == false);
    w.frame(1.0 / 60.0, {});
    CHECK(w.find(id(11)) == nullptr);

    // Another scene: the data loads, the level doesn't come back, and why is said.
    scene::Scene other = level();
    other.id = id(2);
    World w2{std::move(other)};
    w2.set_user_dir(dir.path);
    w2.frame(1.0 / 60.0, {});
    w2.destroy(id(11));
    w2.frame(1.0 / 60.0, {});
    auto elsewhere = api::saves(w2, {{"op", "load"}, {"slot", "s"}});
    const Json& e = std::get<Json>(elsewhere);
    CHECK(e["info"]["restored"] == false);
    CHECK(e["info"]["level_problem"].get<std::string>().find("another scene") != std::string::npos);
    w2.frame(1.0 / 60.0, {});
    CHECK(w2.find(id(11)) == nullptr);

    // Damaged captures are refused, never half-applied.
    CHECK(persist::restore_problem(w, Json::object()).has_value());
    CHECK(persist::restore_problem(w, {{"scene", "nope"}, {"entities", Json::array()}}).has_value());
    CHECK(persist::restore_problem(w, {{"scene", id(1).to_string()}, {"entities", {1}}}).has_value());
    CHECK_FALSE(persist::restore_problem(w, {{"scene", id(1).to_string()}, {"entities", Json::array()}}).has_value());
}
