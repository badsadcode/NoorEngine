// 9A part 2a (ADR-013): the moving origin's shift, prototyped. What a shift costs with a streamed world's worth of
// things (10,000 entities, 2,000 bodies, characters), and a shifted world going on as an unshifted twin does.
#include "noor/foundation/file_io.h"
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
