// Rooms (gameplay foundations part 8b): another scene's entities under one entity. Their ids derived (the same scene
// twice, the same ids every run), parents kept, nested rooms, a scene that would contain itself refused; rooms added
// while playing (contents start next frame, destroying the room takes them away), rooms in a level filled when it
// starts or arrives; and saves: rooms there when the game was saved come back (with what persisted in them), rooms
// added since go.
#include "noor/foundation/guid.h"
#include "noor/runtime/script_api.h"
#include "noor/runtime/world.h"
#include "noor/scene/rooms.h"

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

Guid id(int n) { return *Guid::parse(std::format("7e5d0000-0008-4b00-8000-{:012}", 50000 + n)); }

scene::Entity entity(int n, std::string name, Json components = Json::object(), std::optional<int> parent = std::nullopt) {
    scene::Entity e;
    e.id = id(n);
    e.name = std::move(name);
    e.components = std::move(components);
    if (parent) e.parent = id(*parent);
    return e;
}

std::map<std::string, scene::Scene> library() {
    std::map<std::string, scene::Scene> m;
    scene::Scene shop;  // a room: a counter with a bell on it, and a coin that persists
    shop.id = id(100);
    shop.entities.push_back(entity(1, "Counter", {{"primitive", {{"shape", "box"}}}}));
    shop.entities.push_back(entity(2, "Bell", {{"primitive", {{"shape", "sphere"}}}}, 1));
    shop.entities.push_back(entity(3, "Coin", {{"persist", Json::object()}}));
    m["Scenes/Shop.noorscene"] = shop;
    scene::Scene street;  // a room with a room in it
    street.id = id(200);
    street.entities.push_back(entity(10, "Lamp", {{"light", Json::object()}}));
    street.entities.push_back(entity(11, "Corner shop", {{"room", {{"scene", "Scenes/Shop.noorscene"}}}}));
    m["Scenes/Street.noorscene"] = street;
    scene::Scene loop;  // a room that contains itself
    loop.id = id(300);
    loop.entities.push_back(entity(20, "Again", {{"room", {{"scene", "Scenes/Loop.noorscene"}}}}));
    m["Scenes/Loop.noorscene"] = loop;
    scene::Scene town;  // a level with a street in it
    town.id = id(400);
    town.entities.push_back(entity(30, "Square", {{"primitive", {{"shape", "plane"}}}}));
    town.entities.push_back(entity(31, "Main street", {{"room", {{"scene", "Scenes/Street.noorscene"}}}}));
    m["Scenes/Town.noorscene"] = town;
    return m;
}

scene::SceneSource source(std::map<std::string, scene::Scene> lib) {
    return [lib = std::move(lib)](std::string_view path) -> Result<scene::Scene> {
        const auto it = lib.find(std::string(path));
        if (it == lib.end()) return fail(ErrorCode::NotFound, std::format("no scene {}", path));
        return it->second;
    };
}

const scene::Entity* named(const World& w, std::string_view name) {
    for (const auto& e : w.scene().entities)
        if (e.name == name) return &e;
    return nullptr;
}

} // namespace

TEST_CASE("rooms: a scene's entities under the room, ids derived, nested rooms filled") {
    std::vector<std::string> problems;
    const auto room = entity(900, "Shop A", {{"room", {{"scene", "Scenes/Shop.noorscene"}}}});
    const auto a = scene::room_contents(room, source(library()), problems);
    CHECK(problems.empty());
    REQUIRE(a.size() == 3);
    CHECK(a[0].id == Guid::derive(room.id, id(1)));
    CHECK(a[0].parent == room.id);             // a top entity: under the room
    CHECK(a[1].parent == a[0].id);             // the bell stays on the counter
    const auto again = scene::room_contents(room, source(library()), problems);
    CHECK(again[2].id == a[2].id);             // the same every time
    const auto other = entity(901, "Shop B", {{"room", {{"scene", "Scenes/Shop.noorscene"}}}});
    CHECK(scene::room_contents(other, source(library()), problems)[0].id != a[0].id);  // twice in a level: different ids

    const auto street = entity(902, "Street", {{"room", {{"scene", "Scenes/Street.noorscene"}}}});
    const auto s = scene::room_contents(street, source(library()), problems);
    REQUIRE(s.size() == 5);                    // the lamp, the corner shop, and the shop's three
    CHECK(s[1].name == "Corner shop");
    CHECK(s[2].parent == s[1].id);
    CHECK(problems.empty());

    const auto loop = entity(903, "Loop", {{"room", {{"scene", "Scenes/Loop.noorscene"}}}});
    (void)scene::room_contents(loop, source(library()), problems);
    REQUIRE(problems.size() == 1);
    CHECK(problems[0].find("contain itself") != std::string::npos);
    problems.clear();
    const auto missing = entity(904, "Nowhere", {{"room", {{"scene", "Scenes/Nowhere.noorscene"}}}});
    CHECK(scene::room_contents(missing, source(library()), problems).empty());
    CHECK(problems.size() == 1);
}

TEST_CASE("rooms: added while playing, started next frame, taken away with their entity") {
    World w{library()["Scenes/Town.noorscene"]};
    w.set_scene_loader(source(library()));
    w.frame(1.0 / 60.0, {});
    auto room = w.add_scene("Scenes/Shop.noorscene", {5, 0, 2}, api::quat_from_euler({0, 90, 0}));
    REQUIRE(room);
    const auto* r = w.find(*room);
    REQUIRE(r);
    CHECK(r->name == "Room Shop");
    CHECK(r->transform.position == math::Vec3{5, 0, 2});
    const auto* bell = named(w, "Bell");
    REQUIRE(bell);
    // The bell is on the counter, the counter in the room: the room's place and turn carry it.
    const auto p = api::world_position(w, bell->id);
    CHECK(p->x == doctest::Approx(5.0f));
    const std::size_t with = w.scene().entities.size();
    w.destroy(*room);
    w.frame(1.0 / 60.0, {});
    CHECK(w.scene().entities.size() == with - 4);  // the room and its three
    CHECK_FALSE(w.add_scene("Scenes/Nowhere.noorscene"));
}

TEST_CASE("rooms: a level's rooms are filled when it arrives") {
    auto lib = library();
    scene::Scene start;
    start.id = id(500);
    World w{start};
    w.set_scene_loader(source(lib));
    w.frame(1.0 / 60.0, {});
    World::SceneChange c;
    c.path = "Scenes/Town.noorscene";
    REQUIRE_FALSE(w.change_scene(c).has_value());
    w.frame(1.0 / 60.0, {});
    CHECK(named(w, "Lamp") != nullptr);
    CHECK(named(w, "Bell") != nullptr);  // the street's corner shop too
}

TEST_CASE("rooms: a saved level brings back its rooms and what persisted in them") {
    const auto dir = stdfs::temp_directory_path() / ("noor_rooms_" + Guid::generate().to_string());
    auto town = library()["Scenes/Town.noorscene"];
    REQUIRE(scene::expand_rooms(town, source(library())).empty());  // as a game starts it (game::make_world)
    World w{town};
    w.set_scene_loader(source(library()));
    w.set_user_dir(dir);
    w.frame(1.0 / 60.0, {});
    auto shop = w.add_scene("Scenes/Shop.noorscene", {10, 0, 0});
    REQUIRE(shop);
    w.frame(1.0 / 60.0, {});
    // The added shop's coin is picked up; the street's corner shop keeps its coin. Saved.
    const Guid added_coin = Guid::derive(*shop, id(3));
    w.destroy(added_coin);
    REQUIRE(std::holds_alternative<Json>(api::saves(w, {{"op", "save"}, {"slot", "s"}})));
    w.frame(1.0 / 60.0, {});
    // Played on: the added shop is taken away, another room is added.
    w.destroy(*shop);
    auto late = w.add_scene("Scenes/Shop.noorscene", {20, 0, 0});
    REQUIRE(late);
    w.frame(1.0 / 60.0, {});
    REQUIRE(std::holds_alternative<Json>(api::saves(w, {{"op", "load"}, {"slot", "s"}})));
    w.frame(1.0 / 60.0, {});
    CHECK(w.find(*shop) != nullptr);                 // back, with its id
    CHECK(w.find(*shop)->transform.position == math::Vec3{10, 0, 0});
    CHECK(w.find(Guid::derive(*shop, id(1))) != nullptr);  // its counter, made again from its scene
    CHECK(w.find(added_coin) == nullptr);            // its coin: still picked up
    CHECK(w.find(*late) == nullptr);                 // the room added after the save: gone
    CHECK(named(w, "Lamp") != nullptr);              // the level's own rooms: untouched
    std::error_code ec;
    stdfs::remove_all(dir, ec);
}
