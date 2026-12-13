// 9A part 2a (ADR-013): the moving origin's shift, prototyped. What a shift costs with a streamed world's worth of
// things (10,000 entities, 2,000 bodies, characters), and a shifted world going on as an unshifted twin does.
#include "noor/physics/physics.h"
#include "noor/runtime/world.h"

#include <ostream>
#include <doctest/doctest.h>

#include <algorithm>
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
