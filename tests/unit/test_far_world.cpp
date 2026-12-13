// 9A part 2a (ADR-013): the moving origin's shift, prototyped. What a shift costs with a streamed world's worth of
// things (10,000 entities, 2,000 bodies, characters), and a shifted world going on as an unshifted twin does.
#include "noor/foundation/file_io.h"
#include "noor/fx/particle_system.h"
#include "noor/game/navigation.h"
#include "noor/game/water.h"
#include "noor/render/shadows.h"
#include "noor/physics/physics.h"
#include "noor/runtime/persist.h"
#include "noor/runtime/script_api.h"
#include "noor/runtime/world.h"
#include "noor/scene/scene.h"

#include <ostream>
#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>

using namespace noor;
using asset::Json;
using physics::PhysicsSystem;

namespace {

scene::Entity thing(std::string name, math::Vec3 pos, Json components = Json::object()) {
    scene::Entity e;
    e.id = Guid::generate();
    e.name = std::move(name);
    e.transform.position = pos;
    for (auto& [k, v] : components.items()) e.components[k] = v;
    return e;
}

Json box_body(float size, const char* type, float mass = 1) {
    Json rb{{"type", type}};
    if (std::string(type) == "dynamic") rb["mass"] = mass;
    return {{"collider", {{"shape", "box"}, {"size", {size, size, size}}}}, {"rigidbody", rb}};
}

struct Sim {
    runtime::World world;
    PhysicsSystem* physics;
    explicit Sim(scene::Scene s) : world(std::move(s)) {
        auto p = std::make_unique<PhysicsSystem>(PhysicsSystem::Options{});
        physics = p.get();
        world.add_system(std::move(p));
    }
    void run(int frames) {
        for (int i = 0; i < frames; ++i) world.frame(1.0 / 60.0, {});
    }
    // The shift as ADR-013 proposes it: root entities and physics, together, between frames.
    void shift(math::Vec3 by) {
        for (auto& e : world.scene().entities)
            if (!e.parent) e.transform.position = e.transform.position - by;
        physics->shift_origin(by);
    }
};

} // namespace

TEST_CASE("far world: a shift of 10,000 entities and 2,000 bodies, timed") {
    scene::Scene s;
    s.entities.push_back(thing("Floor", {0, -0.5f, 0}, {{"collider", {{"shape", "box"}, {"size", {400, 1, 400}}}}}));
    for (int i = 0; i < 1000; ++i)  // resting crates
        s.entities.push_back(thing("Crate", {-150.0f + static_cast<float>(i % 40) * 7.5f, 0.5f, -150.0f + static_cast<float>(i / 40) * 7.5f},
                                   box_body(1, "dynamic", 10)));
    for (int i = 0; i < 1000; ++i)  // static rocks
        s.entities.push_back(thing("Rock", {-148.0f + static_cast<float>(i % 40) * 7.5f, 0.5f, -146.0f + static_cast<float>(i / 40) * 7.5f},
                                   box_body(1, "static")));
    for (int i = 0; i < 20; ++i)
        s.entities.push_back(thing("Walker", {-140.0f + static_cast<float>(i) * 9.0f, 0.05f, 150.0f},
                                   {{"character", {{"radius", 0.3}, {"height", 1.8}}}}));
    for (int i = 0; i < 7979; ++i)  // decoration: lights, markers, empties
        s.entities.push_back(thing("Prop", {static_cast<float>(i % 100) * 3.0f - 150.0f, 1.0f, static_cast<float>(i / 100) * 3.0f - 150.0f}));
    REQUIRE(s.entities.size() == 10000);
    Sim sim(std::move(s));
    sim.run(30);  // started, settling
    std::vector<double> ms;
    for (int i = 0; i < 7; ++i) {
        const math::Vec3 by = i % 2 ? math::Vec3{-1024, 0, -1024} : math::Vec3{1024, 0, 1024};  // back and forth
        const auto t0 = std::chrono::steady_clock::now();
        sim.shift(by);
        ms.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        sim.run(2);
    }
    std::sort(ms.begin(), ms.end());
    MESSAGE("a shift of 10,000 entities, 2,000 bodies and 20 characters: median " << ms[ms.size() / 2] << " ms, worst " << ms.back()
                                                                                 << " ms (target under 2 ms)");
    CHECK(ms[ms.size() / 2] < 20.0);  // a guard against something gone badly wrong; the target is in the ADR
    // Nothing woke or fell: the crates are still resting where they were (the shifts went back and forth: +1 at the end).
    const auto& crate = *std::find_if(sim.world.scene().entities.begin(), sim.world.scene().entities.end(),
                                      [](const scene::Entity& e) { return e.name == "Crate"; });
    CHECK(crate.transform.position.y == doctest::Approx(0.5f).epsilon(0.01));
}

TEST_CASE("far world: a shifted world goes on as an unshifted twin does") {
    // The same stack and rolling ball: A at the origin all along; B starting 2 km out, shifted home after a second
    // (what the moving origin does as you travel), then both run on.
    const math::Vec3 far{2048, 0, 2048};
    const auto make = [](math::Vec3 at) {
        scene::Scene s;
        s.entities.push_back(thing("Floor", at + math::Vec3{0, -0.5f, 0}, {{"collider", {{"shape", "box"}, {"size", {60, 1, 60}}}}}));
        for (int i = 0; i < 6; ++i) s.entities.push_back(thing("Box", at + math::Vec3{0, 0.25f + 0.5f * static_cast<float>(i), 0}, box_body(0.5f, "dynamic", 5)));
        auto ball = thing("Ball", at + math::Vec3{-6, 2, 0}, {{"collider", {{"shape", "sphere"}, {"radius", 0.3}}}, {"rigidbody", {{"type", "dynamic"}, {"mass", 1}}}});
        s.entities.push_back(ball);
        s.entities.push_back(thing("Ramp", at + math::Vec3{-6, 0.5f, 0},
                                   {{"collider", {{"shape", "box"}, {"size", {3, 0.2, 2}}}}}));
        s.entities.back().transform.rotation = math::Quat::from_axis_angle({0, 0, 1}, -20.0f * 3.14159265f / 180.0f);
        return s;
    };
    // The shift itself: two copies 2 km out, one shifted home after a second. At that moment every position has moved
    // by exactly the shift (subtracting 2,048 from a float near 2,048 is exact) and every velocity is untouched.
    Sim far_a(make(far));
    Sim far_b(make(far));
    far_a.run(60);
    far_b.run(60);
    far_b.shift(far);
    float moved = 0, sped = 0;
    for (std::size_t i = 0; i < far_a.world.scene().entities.size(); ++i) {
        const auto& ea = far_a.world.scene().entities[i];
        const auto& eb = far_b.world.scene().entities[i];
        moved = std::max(moved, math::length((ea.transform.position - far) - eb.transform.position));
        const auto va = far_a.physics->velocity(ea.id), vb = far_b.physics->velocity(eb.id);
        if (va && vb) sped = std::max(sped, math::length(*va - *vb));
    }
    CHECK(moved == 0.0f);
    CHECK(sped == 0.0f);
    // And afterwards: the shifted copy goes on like one that was at the origin all along. The stack is chaotic (a
    // fraction of a millimetre at the start grows), so this compares the ball and the box at the bottom.
    Sim a(make({0, 0, 0}));
    a.run(60);
    far_b.run(120);
    a.run(120);
    std::string worst_name;
    float worst = 0;
    for (std::size_t i = 0; i < a.world.scene().entities.size(); ++i) {
        const auto& ea = a.world.scene().entities[i];
        const auto& eb = far_b.world.scene().entities[i];
        const float d = math::length(ea.transform.position - eb.transform.position);
        MESSAGE(ea.name << ": " << d * 1000 << " mm from the twin that never left");
        if (ea.name != "Box" || i == 1) {  // the ball, the ramp, the floor, the bottom box
            if (d > worst) worst_name = ea.name;
            worst = std::max(worst, d);
        }
    }
    MESSAGE("worst (not counting the stack's upper boxes): " << worst_name << ", " << worst * 1000 << " mm");
    CHECK(worst < 0.005f);
}

// ---- 9A part 2b: the origin and the files ----

namespace {

// A level 30 km out: its camera (the focus) and a few things, one of them a child; positions with more digits than a
// float holds out there.
constexpr const char* kFarScene = R"({
  "noor_scene": 2, "id": "2b2b0000-0000-4000-8000-000000000001", "name": "Far",
  "entities": [
    {"id": "2b2b0000-0000-4000-8000-000000000002", "name": "Camera", "layer": "default", "tags": [], "parent": null,
     "transform": {"position": [30000.1234567, 4.25, -45000.0000012], "rotation": [0, 0, 0, 1], "scale": [1, 1, 1]},
     "components": {"camera": {}}},
    {"id": "2b2b0000-0000-4000-8000-000000000003", "name": "Rock", "layer": "default", "tags": [], "parent": null,
     "transform": {"position": [30012.987654321, 0.5, -45007.25], "rotation": [0, 0, 0, 1], "scale": [1, 1, 1]},
     "components": {}},
    {"id": "2b2b0000-0000-4000-8000-000000000004", "name": "Moss", "layer": "default", "tags": [], "parent": "2b2b0000-0000-4000-8000-000000000003",
     "transform": {"position": [0.1234567, 0.5, -0.25], "rotation": [0, 0, 0, 1], "scale": [1, 1, 1]},
     "components": {}}
  ]
})";

} // namespace

TEST_CASE("far world: a scene saved, loaded with the origin 30 km away and saved again is the same text") {
    auto scene = scene::Scene::from_text(kFarScene, "far");
    REQUIRE(scene);
    const std::string first = scene->to_text();
    scene->set_origin({29696, 0, -45056});  // 30 km out, snapped to 1,024 m
    CHECK(std::abs(scene->entities[1].transform.position.x - 316.987654321f) < 1e-3f);  // small floats near the origin
    CHECK(scene->to_text() == first);  // unmoved: exactly the digits read
    CHECK(scene->absolute_position(1) == math::DVec3{30012.987654321, 0.5, -45007.25});
    // Moved: only that entity's position changes, and it's measured from the origin (a float near it).
    scene->entities[1].transform.position.x += 1.0f;
    const auto moved = scene::Scene::from_text(scene->to_text(), "moved");
    REQUIRE(moved);
    CHECK(std::abs(moved->entities[1].stored_position->x - 30013.987654321) < 1e-4);  // a float's step at 300 m is 0.03 mm
    CHECK(moved->entities[0].stored_position == scene->entities[0].stored_position);  // the camera exactly as it was
    CHECK(moved->entities[2].stored_position == scene->entities[2].stored_position);  // the child too
}

TEST_CASE("far world: every scene in the repository keeps its positions exactly through a load and save") {
    // Files written before 9A part 2b hold float values; read as doubles and written back, they're the same numbers.
    const std::filesystem::path root = std::filesystem::path(NOOR_TEST_DATA_DIR).parent_path().parent_path();
    int files = 0, positions = 0;
    for (const auto& dir : {root / "samples", root / "tests" / "data", root / "templates"}) {
        for (const auto& f : std::filesystem::recursive_directory_iterator(dir)) {
            if (f.path().extension() != ".noorscene") continue;
            const auto text = fs::read_file(f.path(), 64u << 20);
            REQUIRE(text);
            auto scene = scene::Scene::from_text(*text, f.path().filename().string());
            if (!scene) continue;  // validation tests keep broken scenes on purpose
            const auto original = asset::Json::parse(*text);
            const auto again = asset::Json::parse(scene->to_text());
            ++files;
            for (std::size_t i = 0; i < original["entities"].size(); ++i) {
                const auto& t = original["entities"][i];
                if (!t.contains("transform") || !t["transform"].contains("position")) continue;
                for (int k = 0; k < 3; ++k)
                    if (t["transform"]["position"][k].get<double>() != again["entities"][i]["transform"]["position"][k].get<double>()) {
                        FAIL_CHECK(f.path().string() << ": " << t.value("name", std::string()) << " moved");
                    }
                ++positions;
            }
        }
    }
    MESSAGE(files << " scenes, " << positions << " positions, every one written back as it was read");
    CHECK(files > 100);
}

TEST_CASE("far world: a level 30 km out gets its origin there, one near the start keeps zero") {
    auto far = scene::Scene::from_text(kFarScene, "far");
    REQUIRE(far);
    runtime::World w(std::move(*far));
    CHECK(w.origin() == math::DVec3{29696, 0, -45056});  // the camera's place, snapped to 1,024 m
    CHECK(math::length(w.find(Guid::parse("2b2b0000-0000-4000-8000-000000000002").value())->transform.position) < 1100.0f);
    CHECK(w.scene().absolute_position(1) == math::DVec3{30012.987654321, 0.5, -45007.25});
    scene::Scene near;
    near.entities.push_back(thing("Camera", {100, 2, 300}, {{"camera", Json::object()}}));
    runtime::World n(std::move(near));
    CHECK(n.origin() == math::DVec3{});
    CHECK(n.scene().entities[0].transform.position == math::Vec3{100, 2, 300});
}

TEST_CASE("far world: a save made with one origin restores with another, every place the same") {
    auto a_scene = scene::Scene::from_text(kFarScene, "far");
    REQUIRE(a_scene);
    for (auto& e : a_scene->entities)
        if (e.name == "Rock") e.components["persist"] = Json::object();
    auto b_scene = *a_scene;
    runtime::World a(std::move(*a_scene));
    a.find(Guid::parse("2b2b0000-0000-4000-8000-000000000003").value())->transform.position.x += 2.0f;  // the rock pushed 2 m
    const auto saved = runtime::persist::capture(a);
    const auto rock_abs = a.scene().absolute_position(1);
    runtime::World b(std::move(b_scene));
    b.scene().set_origin({28672, 0, -44032});  // another origin: a kilometre off on both axes
    runtime::persist::restore_entities(b, saved);
    const auto& list = b.scene().entities;
    for (std::size_t i = 0; i < list.size(); ++i)
        if (list[i].name == "Rock") {
            const auto abs = b.scene().absolute_position(i);
            CHECK(std::abs(abs.x - rock_abs.x) < 1e-3);
            CHECK(std::abs(abs.z - rock_abs.z) < 1e-3);
        }
}

TEST_CASE("far world: scripts' origin requests") {
    auto far = scene::Scene::from_text(kFarScene, "far");
    REQUIRE(far);
    runtime::World w(std::move(*far));
    const auto get = [&](const Json& r) { return std::get<Json>(runtime::api::world(w, r)); };
    CHECK(get({{"op", "origin"}}) == Json::array({29696.0, 0.0, -45056.0}));
    CHECK(get({{"op", "absolute"}, {"entity", "2b2b0000-0000-4000-8000-000000000003"}}) == Json::array({30012.987654321, 0.5, -45007.25}));
    const auto local = get({{"op", "to_local"}, {"position", {30000.5, 1, -45000.5}}});
    CHECK(local[0].get<double>() == doctest::Approx(304.5));
    CHECK(get({{"op", "to_absolute"}, {"position", local}}) == Json::array({30000.5, 1.0, -45000.5}));
    CHECK(get({{"op", "absolute"}, {"entity", "2b2b0000-0000-4000-8000-0000000000ff"}}).is_null());
    CHECK(std::holds_alternative<std::string>(runtime::api::world(w, Json{{"op", "teleport"}})));
}

// ---- 9A part 2c: the moving origin ----

namespace {

// Listens to the game-wide "origin_shifted" message as a script's noor.on would.
struct Listener final : runtime::System {
    std::vector<asset::Json> heard;
    std::string_view name() const override { return "listener"; }
    void deliver(runtime::World&, std::uint64_t, const std::optional<Guid>&, std::string_view name, const asset::Json& data) override {
        if (name == "origin_shifted") heard.push_back(data);
    }
};

} // namespace

TEST_CASE("far world: the origin follows the player, everything keeps its place") {
    // A player (no body, moved by the test like a script would) walks east, 3 m a frame; a crate rests, a box slides
    // along a long floor beside the route.
    scene::Scene s;
    auto player = thing("Player", {0, 1, 0});
    player.tags = {"player"};
    s.entities.push_back(player);
    s.entities.push_back(thing("Floor", {0, -0.5f, 0}, {{"collider", {{"shape", "box"}, {"size", {8000, 1, 40}}}}}));
    s.entities.push_back(thing("Crate", {10, 0.5f, 5}, box_body(1, "dynamic", 10)));
    s.entities.push_back(thing("Rock", {2500, 0.5f, -5}, {{"collider", {{"shape", "box"}, {"size", {1, 1, 1}}}}}));
    Sim sim(s);
    auto* listener_ptr = new Listener;
    sim.world.add_system(std::unique_ptr<runtime::System>(listener_ptr));
    sim.world.listen(std::nullopt, "origin_shifted", player.id, listener_ptr, 1);
    const auto index_of = [&](const char* name) {
        const auto& list = sim.world.scene().entities;
        return static_cast<std::size_t>(std::find_if(list.begin(), list.end(), [&](const scene::Entity& e) { return e.name == name; }) - list.begin());
    };
    sim.run(30);
    const auto rock_before = sim.world.scene().absolute_position(index_of("Rock"));
    const auto crate_before = sim.world.scene().absolute_position(index_of("Crate"));
    for (int i = 0; i < 1100; ++i) {  // 3.3 km
        sim.world.scene().entities[index_of("Player")].transform.position.x += 3.0f;
        sim.world.frame(1.0 / 60.0, {});
    }
    const auto& w = sim.world;
    CHECK(w.origin_shifts() >= 1);
    CHECK(w.origin_shifts() == 1);
    CHECK(w.origin().x == 2048.0);  // the jump came as the player passed 2,048 m (snapped there); at 3,300 m it's 1,252 m on
    CHECK(w.origin().x == std::round(w.origin().x / 1024) * 1024);
    // Everything in the same absolute place: the rock (static), the crate (resting), the player (moved by the test).
    CHECK(w.scene().absolute_position(index_of("Rock")) == rock_before);
    const auto crate_after = w.scene().absolute_position(index_of("Crate"));
    CHECK(std::abs(crate_after.x - crate_before.x) < 1e-3);
    CHECK(std::abs(crate_after.y - crate_before.y) < 1e-3);
    CHECK(std::abs(w.scene().absolute_position(index_of("Player")).x - 3300.0) < 0.01);
    // Near the player, floats are small again.
    CHECK(std::abs(w.scene().entities[index_of("Player")].transform.position.x) < 2100.0f);
    // Scripts heard each jump, with how far and where to.
    REQUIRE(listener_ptr->heard.size() == w.origin_shifts());
    CHECK(listener_ptr->heard.back()["origin"][0].get<double>() == w.origin().x);
}

TEST_CASE("far world: a sliding box carries on through a shift as its unshifted twin does") {
    // The same box pushed along a floor in two worlds; one shifts its origin by 1 km mid-slide (the World's shift, the
    // way the moving origin does it), the other doesn't. They agree to the rounding of positions near 1 km.
    const auto make = [] {
        scene::Scene s;
        s.entities.push_back(thing("Floor", {0, -0.5f, 0}, {{"collider", {{"shape", "box"}, {"size", {200, 1, 20}}}}}));
        s.entities.push_back(thing("Box", {0, 0.25f, 0}, box_body(0.5f, "dynamic", 5)));
        return s;
    };
    Sim a(make());
    Sim b(make());
    a.run(30);
    b.run(30);
    for (auto* sim : {&a, &b}) sim->physics->set_velocity(sim->world.scene().entities[1].id, {6, 0, 0});
    a.run(20);
    b.run(20);
    b.world.shift_origin({1024, 0, 0});
    a.run(60);
    b.run(60);
    const double xa = a.world.scene().absolute_position(1).x, xb = b.world.scene().absolute_position(1).x;
    MESSAGE("box after the slide: " << xa << " m (never shifted), " << xb << " m (shifted mid-slide)");
    CHECK(std::abs(xa - xb) < 0.002);
    CHECK(xa > 3.0);  // it did slide
}

TEST_CASE("far world: particles move with the origin, world-space ones only") {
    fx::EmitterSet set;
    const Json world_space{{"rate", 200}, {"lifetime", 5}, {"speed", 1}, {"collide", {{"planes", {{{"point", {0, 0, 0}}, {"normal", {0, 1, 0}}}}}}}};
    const Json local_space{{"rate", 200}, {"lifetime", 5}, {"speed", 1}, {"space", "local"}};
    const Guid a = Guid::generate(), b = Guid::generate();
    const std::vector<fx::EmitterSet::Input> inputs{{a, &world_space, math::Mat4::identity()}, {b, &local_space, math::Mat4::identity()}};
    for (int i = 0; i < 30; ++i) set.step(inputs, 1.0f / 60.0f, {0, 0, 0});
    std::vector<math::Vec3> before_a, before_b;
    for (const auto& p : set.find(a)->particles()) before_a.push_back(p.position);
    for (const auto& p : set.find(b)->particles()) before_b.push_back(p.position);
    REQUIRE(!before_a.empty());
    set.shift({1024, 0, -2048});
    const auto pa = set.find(a)->particles();
    const auto pb = set.find(b)->particles();
    for (std::size_t i = 0; i < pa.size(); ++i) CHECK(pa[i].position == before_a[i] - math::Vec3{1024, 0, -2048});
    for (std::size_t i = 0; i < pb.size(); ++i) CHECK(pb[i].position == before_b[i]);  // their emitter's own space
    CHECK(set.find(a)->settings().collision.planes[0].point == math::Vec3{-1024, 0, 2048});
}

TEST_CASE("far world: a tween interrupted by a shift ends where it was going") {
    scene::Scene s;
    auto player = thing("Player", {0, 0, 0});
    player.tags = {"player"};
    s.entities.push_back(player);
    s.entities.push_back(thing("Lift", {2040, 0, 0}));
    runtime::World w(std::move(s));
    const Guid lift = w.scene().entities[1].id;
    REQUIRE(std::holds_alternative<std::uint64_t>(runtime::api::tween(w, lift, "position", Json::array({2060, 5, 0}), 1.0)));
    for (int i = 0; i < 30; ++i) w.frame(1.0 / 60.0, {});
    w.find(player.id)->transform.position.x = 2100;  // the player runs on: the origin follows next frame
    for (int i = 0; i < 60; ++i) w.frame(1.0 / 60.0, {});
    CHECK(w.origin_shifts() == 1);
    const auto at = w.scene().absolute_position(1);
    CHECK(std::abs(at.x - 2060) < 1e-3);
    CHECK(std::abs(at.y - 5) < 1e-3);
}

TEST_CASE("far world: navigation through a shift: the same paths, an agent still arrives") {
    const auto dir = std::filesystem::temp_directory_path() / ("noor_far_nav_" + Guid::generate().to_string());
    std::filesystem::create_directories(dir);
    scene::Scene s;
    auto player = thing("Player", {0, 1, 0});
    player.tags = {"player"};
    s.entities.push_back(player);
    s.entities.push_back(thing("Floor", {1000, -0.5f, 0}, {{"collider", {{"shape", "box"}, {"size", {2400, 1, 40}}}}}));
    s.entities.push_back(thing("Wall", {1500, 1, 4}, {{"collider", {{"shape", "box"}, {"size", {1, 2, 24}}}}}));
    s.entities.push_back(thing("Navmesh", {0, 0, 0}, {{"navmesh", Json::object()}}));
    s.entities.push_back(thing("Walker", {1490, 0.9f, 0}, {{"nav_agent", {{"speed", 4}}}}));
    runtime::World w(std::move(s));
    w.add_system(std::make_unique<PhysicsSystem>(PhysicsSystem::Options{}));
    w.add_system(std::make_unique<game::NavigationSystem>(dir));
    w.frame(1.0 / 60.0, {});
    const auto ask = [&](const Json& from, const Json& to) { return std::get<Json>(runtime::api::navigation(w, {{"op", "path"}, {"from", from}, {"to", to}})); };
    const auto before = ask({1490, 0, 0}, {1510, 0, 0});  // round the wall's end
    REQUIRE(before.is_object());
    REQUIRE(before["complete"] == true);
    const Guid walker = w.scene().entities[4].id;
    REQUIRE(std::get<Json>(runtime::api::navigation(w, {{"op", "move"}, {"entity", walker.to_string()}, {"to", {1510, 0.9, 0}}})) == true);
    w.frame(1.0 / 60.0, {});
    w.find(player.id)->transform.position.x = 2100;  // the origin follows: 2,048 m along X
    w.frame(1.0 / 60.0, {});
    REQUIRE(w.origin_shifts() == 1);
    const double ox = w.origin().x;
    const auto after = ask({1490 - ox, 0, 0}, {1510 - ox, 0, 0});  // the same places, measured from the new origin
    REQUIRE(after.is_object());
    REQUIRE(after["points"].size() == before["points"].size());
    for (std::size_t i = 0; i < after["points"].size(); ++i)
        CHECK(std::abs(after["points"][i][0].get<double>() + ox - before["points"][i][0].get<double>()) < 1e-3);
    for (int i = 0; i < 900; ++i) w.frame(1.0 / 60.0, {});  // 15 s: round the wall at 4 m/s
    const auto& list = w.scene().entities;
    const auto it = std::find_if(list.begin(), list.end(), [&](const scene::Entity& e) { return e.id == walker; });
    const auto at = w.scene().absolute_position(static_cast<std::size_t>(it - list.begin()));
    MESSAGE("the walker sent before the shift ended at " << at.x << ", " << at.z << " (its goal: 1510, 0)");
    CHECK(std::abs(at.x - 1510) < 0.5);
    CHECK(std::abs(at.z) < 0.5);
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
}

TEST_CASE("far world: waves stay where they are in the world whatever the origin") {
    game::Waves w;
    w.height = 2.0f;
    w.length = 30.0f;
    w.direction = 0.7f;
    w.choppiness = 0.5f;
    const math::DVec3 at{30012.3, 0, 29987.6};  // a point on a sea 30 km out
    for (const double time : {0.0, 12.5, 3600.25}) {
        double previous = 0;
        bool first = true;
        for (const math::DVec3 origin : {math::DVec3{29696, 0, 30720}, math::DVec3{30720, 0, 29696}, math::DVec3{31744, 0, 28672}}) {
            const math::Vec2 local{static_cast<float>(at.x - origin.x), static_cast<float>(at.z - origin.z)};
            const double h = w.height_at(local, w.phases(time, origin.x, origin.z));
            if (!first) CHECK(std::abs(h - previous) < 1e-3);
            previous = h;
            first = false;
        }
    }
}

TEST_CASE("far world: shadow-map texels are a grid of the world, not of the origin") {
    // The same camera and sun, measured from two origins 2 km apart: a point must land on the same spot of every
    // cascade's shadow map (to a small part of a texel), or shadow edges would shimmer when the origin moves.
    const math::DVec3 a_origin{28672, 0, 28672}, b_origin{30720, 0, 27648};
    const math::DVec3 eye{30000.4, 4.0, 29010.7}, look{30003.0, 0.5, 29000.0};
    const math::Vec3 sun = math::normalize(math::Vec3{-0.4f, -0.8f, -0.45f});
    const auto local = [](const math::DVec3& p, const math::DVec3& o) {
        return math::Vec3{static_cast<float>(p.x - o.x), static_cast<float>(p.y - o.y), static_cast<float>(p.z - o.z)};
    };
    const auto cascades = [&](const math::DVec3& origin) {
        render::Camera cam;
        cam.view = math::look_at(local(eye, origin), local(look, origin), {0, 1, 0});
        render::ShadowCascadeParams params;
        params.world_origin = origin;
        return render::compute_cascades(cam, 16.0f / 9.0f, sun, params);
    };
    const auto a = cascades(a_origin), b = cascades(b_origin);
    const math::DVec3 point{30001.25, 0.3, 29004.5};
    double worst = 0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        const auto pa = a[i].clip_from_world.transform_point(local(point, a_origin));
        const auto pb = b[i].clip_from_world.transform_point(local(point, b_origin));
        const double texels = 0.5 * 2048.0;  // clip units to texels
        worst = std::max({worst, std::abs(pa.x - pb.x) * texels, std::abs(pa.y - pb.y) * texels});
    }
    MESSAGE("a point on the shadow map, from two origins: " << worst << " texels apart at worst");
    CHECK(worst < 0.1);
}
