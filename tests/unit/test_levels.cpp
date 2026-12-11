// Changing levels (gameplay foundations part 8), without a project (scenes from memory) or scripts (a recording system
// stands in): a change's phases (fade out, swap, fade in, on real time), kept entities staying with their ids while the
// rest go, the player brought winning over the level's own, spawn points, "scene_changed" for kept listeners, levels
// remembering their persisted entities when left and found again, saves made in one level loaded from another,
// mistakes reported (no such scene, a scene that won't load, a change during a change), 100 changes leaving nothing
// behind, and spawn ids never repeating one still in use.
#include "noor/foundation/guid.h"
#include "noor/runtime/script_api.h"
#include "noor/runtime/world.h"

#include <ostream>
#include <doctest/doctest.h>

#include <filesystem>
#include <format>
#include <map>

using namespace noor;
using namespace noor::runtime;
using asset::Json;
namespace stdfs = std::filesystem;

namespace {

Guid id(int n) { return *Guid::parse(std::format("7e5d0000-0008-4b00-8000-{:012}", n)); }

scene::Entity entity(int n, std::string name, Json components = Json::object(), std::vector<std::string> tags = {}) {
    scene::Entity e;
    e.id = id(n);
    e.name = std::move(name);
    e.components = std::move(components);
    e.tags = std::move(tags);
    return e;
}

// Three levels and a start: each level has a coin that persists, a spawn point, and its own copy of the player (kept:
// so the one the player brings wins).
std::map<std::string, scene::Scene> levels() {
    std::map<std::string, scene::Scene> m;
    scene::Scene start;
    start.id = id(1000);
    start.name = "Start";
    start.entities.push_back(entity(1, "Player", {{"keep", Json::object()}}, {"player"}));
    start.entities.push_back(entity(2, "Game state", {{"keep", Json::object()}, {"score", 0}}));
    start.entities.push_back(entity(3, "Title", {{"text", "press start"}}));
    m["Scenes/Start.noorscene"] = start;
    for (int l = 1; l <= 3; ++l) {
        scene::Scene s;
        s.id = id(l * 1000 + 1000);
        s.name = std::format("Level {}", l);
        const int b = l * 100;
        s.entities.push_back(entity(b + 1, "Coin", {{"persist", Json::object()}, {"pickup", 1}}));
        s.entities.push_back(entity(b + 2, "Rock", {{"primitive", {{"shape", "box"}}}}));
        auto entry = entity(b + 3, "Entry", {{"marker", {{"kind", "spawn"}}}});
        entry.transform.position = {static_cast<float>(l) * 10.0f, 1.0f, -2.0f};
        s.entities.push_back(entry);
        s.entities.push_back(entity(b + 4, "Player", {{"keep", Json::object()}}, {"player"}));  // the level's own copy
        m[std::format("Scenes/Level{}.noorscene", l)] = s;
    }
    return m;
}

class Recorder final : public System {
public:
    std::vector<std::string> log;
    std::string_view name() const override { return "recorder"; }
    void entity_started(World&, scene::Entity& e) override { log.push_back("start " + e.name); }
    void entity_destroyed(World&, const scene::Entity& e) override { log.push_back("end " + e.name); }
    void deliver(World&, std::uint64_t, const std::optional<Guid>&, std::string_view message, const Json& data) override {
        log.push_back(std::format("{} {} {}", message, data.value("path", std::string()), data.value("spawn", std::string())));
    }
};

struct Game {
    std::map<std::string, scene::Scene> scenes = levels();
    std::unique_ptr<World> world;
    Recorder* rec = nullptr;
    int loads = 0;
    Game() {
        world = std::make_unique<World>(scenes["Scenes/Start.noorscene"]);
        auto r = std::make_unique<Recorder>();
        rec = r.get();
        world->add_system(std::move(r));
        world->set_scene_path("Scenes/Start.noorscene");
        world->set_scene_loader([this](std::string_view path) -> Result<scene::Scene> {
            ++loads;
            const auto it = scenes.find(std::string(path));
            if (it == scenes.end()) return fail(ErrorCode::NotFound, std::format("no scene {}", path));
            return it->second;
        });
        world->frame(1.0 / 60.0, {});
        // The game state listens to every change (kept: it hears them all).
        world->listen(std::nullopt, "scene_changed", id(2), rec, 1);
        world->listen(std::nullopt, "scene_change_failed", id(2), rec, 2);
        rec->log.clear();
    }
    void frames(int n) {
        for (int i = 0; i < n; ++i) world->frame(1.0 / 60.0, {});
    }
    void go(std::string path, std::string spawn = "Entry", double fade = 0.0) {
        World::SceneChange c;
        c.path = std::move(path);
        c.spawn = std::move(spawn);
        c.fade = fade;
        REQUIRE_FALSE(world->change_scene(std::move(c)).has_value());
    }
    [[nodiscard]] int count(std::string_view name) const {
        int n = 0;
        for (const auto& e : world->scene().entities) n += e.name == name;
        return n;
    }
};

} // namespace

TEST_CASE("levels: a change keeps what's kept, ends the rest and starts the new level") {
    Game g;
    g.go("Scenes/Level1.noorscene");
    CHECK(g.world->changing_scene());
    CHECK(g.world->find(id(3)) != nullptr);  // nothing happens until the next frame
    g.frames(1);
    CHECK_FALSE(g.world->changing_scene());
    CHECK(g.world->scene_path() == "Scenes/Level1.noorscene");
    CHECK(g.world->scene().id == id(2000));
    CHECK(g.world->find(id(3)) == nullptr);   // the title: gone
    CHECK(g.world->find(id(1)) != nullptr);   // the player: kept, the same entity
    CHECK(g.world->find(id(2)) != nullptr);   // the game state too
    CHECK(g.count("Player") == 1);            // the level's own copy wasn't made: the one brought wins
    CHECK(g.world->find(id(104)) == nullptr);
    CHECK(g.world->find(id(101)) != nullptr);  // the level's coin
    // The player is at the spawn point; the kept game state heard about it after the level's entities started.
    CHECK(g.world->find(id(1))->transform.position == math::Vec3{10, 1, -2});
    std::string all;
    for (const auto& l : g.rec->log) all += l + "; ";
    CHECK(all == "end Title; start Coin; start Rock; start Entry; scene_changed Scenes/Level1.noorscene Entry; ");
    CHECK(g.world->level_stats().changes == 1);
    CHECK(g.world->level_stats().last_swap_ms >= 0.0);
}

TEST_CASE("levels: the fade goes to black on real time, swaps, and comes back, even while paused") {
    Game g;
    g.world->set_paused(true);
    g.go("Scenes/Level2.noorscene", "Entry", 0.5);
    float last = 0.0f;
    int frames = 0;
    while (g.world->scene_path() != "Scenes/Level2.noorscene" && frames < 200) {
        g.frames(1);
        ++frames;
        CHECK(g.world->fade_alpha() >= last);  // darker and darker
        last = g.world->fade_alpha();
    }
    CHECK(frames == 32);  // 30 frames of 1/60 s to black, the black frame, then the swap
    CHECK(g.world->fade_alpha() == 1.0f);
    bool drawn = false;
    for (const auto& c : g.world->ui_commands()) drawn |= c.kind == UiCommand::Kind::Rect && c.color.w == 1.0f;
    CHECK(drawn);  // the black rectangle, over what scripts drew
    g.frames(31);
    CHECK(g.world->fade_alpha() == 0.0f);
    CHECK_FALSE(g.world->changing_scene());
}

TEST_CASE("levels: a level left remembers what persisted in it") {
    Game g;
    g.go("Scenes/Level1.noorscene");
    g.frames(1);
    g.world->destroy(id(101));  // coin picked up
    g.frames(1);
    g.go("Scenes/Level2.noorscene");
    g.frames(1);
    CHECK(g.world->find(id(201)) != nullptr);  // level 2's coin: there
    g.go("Scenes/Level1.noorscene");
    g.frames(1);
    CHECK(g.world->find(id(101)) == nullptr);  // level 1's coin: still picked up
    CHECK(g.world->find(id(102)) != nullptr);  // its rock, which doesn't persist: back as the scene has it
    CHECK(g.world->find(id(1)) != nullptr);    // a level's memory never removes kept entities
    CHECK(g.world->level_memory().size() == 3);  // start, level 1, level 2
}

TEST_CASE("levels: a save made in one level, loaded in another, goes back there") {
    const auto dir = stdfs::temp_directory_path() / ("noor_levels_" + Guid::generate().to_string());
    Game g;
    g.world->set_user_dir(dir);
    g.go("Scenes/Level1.noorscene");
    g.frames(1);
    g.world->destroy(id(101));
    g.go("Scenes/Level2.noorscene");
    g.frames(1);
    g.world->destroy(id(201));
    g.frames(1);
    REQUIRE(std::holds_alternative<Json>(api::saves(*g.world, {{"op", "save"}, {"slot", "tour"}})));
    // Played on: to level 3, and back to level 1, where the coin is picked up anyway; then the save is loaded.
    g.go("Scenes/Level3.noorscene");
    g.frames(1);
    g.go("Scenes/Level1.noorscene");
    g.frames(1);
    auto loaded = api::saves(*g.world, {{"op", "load"}, {"slot", "tour"}});
    REQUIRE(std::holds_alternative<Json>(loaded));
    CHECK(std::get<Json>(loaded)["info"]["restored"] == true);
    CHECK(std::get<Json>(loaded)["info"]["scene"] == "Scenes/Level2.noorscene");
    g.frames(1);
    CHECK(g.world->scene_path() == "Scenes/Level2.noorscene");
    CHECK(g.world->find(id(201)) == nullptr);  // level 2 as saved
    CHECK(g.world->level_memory().contains(id(2000).to_string()));  // level 1 as the save remembered it
    CHECK_FALSE(g.world->level_memory().contains(id(4000).to_string()));  // level 3 wasn't visited when it was saved
    g.go("Scenes/Level1.noorscene");
    g.frames(1);
    CHECK(g.world->find(id(101)) == nullptr);
    std::error_code ec;
    stdfs::remove_all(dir, ec);
}

TEST_CASE("levels: a save of only the game's data doesn't move the game") {
    // Nothing persists in the start scene and no level is remembered yet: the save is the game's data alone (part 7a's
    // kind), and loading it in another level leaves the game there (the game decides where loading goes).
    const auto dir = stdfs::temp_directory_path() / ("noor_levels_" + Guid::generate().to_string());
    Game g;
    g.world->set_user_dir(dir);
    REQUIRE(std::holds_alternative<Json>(api::saves(*g.world, {{"op", "save"}, {"slot", "data"}, {"data", {{"coins", 3}}}})));
    g.go("Scenes/Level1.noorscene");
    g.frames(1);
    auto loaded = api::saves(*g.world, {{"op", "load"}, {"slot", "data"}});
    REQUIRE(std::holds_alternative<Json>(loaded));
    CHECK(std::get<Json>(loaded)["data"]["coins"] == 3);
    CHECK(std::get<Json>(loaded)["info"]["restored"] == false);
    g.frames(2);
    CHECK(g.world->scene_path() == "Scenes/Level1.noorscene");
    std::error_code ec;
    stdfs::remove_all(dir, ec);
}

TEST_CASE("levels: mistakes are reported, and the game stays where it was") {
    Game g;
    World::SceneChange none;
    CHECK(g.world->change_scene(none).has_value());  // no path
    // No such scene: found out when the swap tries to load it (no project here to check the path against first).
    World::SceneChange missing;
    missing.path = "Scenes/Nowhere.noorscene";
    REQUIRE_FALSE(g.world->change_scene(missing).has_value());
    World::SceneChange twice;
    twice.path = "Scenes/Level1.noorscene";
    CHECK(g.world->change_scene(twice).value_or("").find("already changing") != std::string::npos);
    g.frames(1);
    CHECK(g.world->scene_path() == "Scenes/Start.noorscene");
    CHECK(g.world->find(id(3)) != nullptr);  // the title is still there: nothing was ended
    CHECK(g.rec->log.back() == "scene_change_failed Scenes/Nowhere.noorscene ");
    // When the host can tell which scenes exist, a typo is caught at once.
    auto scenes = g.scenes;
    g.world->set_scene_loader([scenes](std::string_view path) -> Result<scene::Scene> { return scenes.at(std::string(path)); },
                              [scenes](std::string_view path) { return scenes.contains(std::string(path)); });
    CHECK(g.world->change_scene(missing).value_or("").find("no scene") != std::string::npos);
    World::SceneChange no_loader;
    no_loader.path = "Scenes/Level1.noorscene";
    World bare{scene::Scene{}};
    CHECK(bare.change_scene(no_loader).has_value());
}

TEST_CASE("levels: 100 changes leave nothing behind") {
    Game g;
    std::size_t entities_after_10 = 0, listeners_after_10 = 0, memory_after_10 = 0;
    for (int i = 1; i <= 100; ++i) {
        g.go(i % 2 ? "Scenes/Level1.noorscene" : "Scenes/Level2.noorscene");
        g.frames(1);
        if (i == 10) {
            entities_after_10 = g.world->scene().entities.size();
            listeners_after_10 = g.world->listener_count();
            memory_after_10 = g.world->level_memory().size();
        }
    }
    CHECK(g.world->level_stats().changes == 100);
    CHECK(g.world->scene().entities.size() == entities_after_10);
    CHECK(g.world->listener_count() == listeners_after_10);
    CHECK(g.world->level_memory().size() == memory_after_10);
    CHECK(g.count("Player") == 1);
    CHECK(g.loads == 100);
}

TEST_CASE("levels: spawn ids never repeat one still in use") {
    scene::Scene s;
    s.id = id(1);
    World w{s};
    const Guid first = w.next_spawn_id();
    scene::Entity e;
    e.id = first;
    w.spawn(std::move(e));
    w.set_spawned_count(0);  // as after a level returns or starts
    const Guid next = w.next_spawn_id();
    CHECK(next != first);
    CHECK(w.spawned_count() == 2);
}
