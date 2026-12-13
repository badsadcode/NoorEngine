// The editor far from the world's start (Milestone 9A, part 2d, ADR-013): positions of root entities at the editor API
// are absolute, in double; the document measures its floats from an origin near the camera, which follows it; undo,
// redo and saving keep every place exact across the origin's moves.

#include <ostream>
#include <doctest/doctest.h>

#include "noor_editor_api.h"

#include "noor/asset/json.h"
#include "noor/foundation/file_io.h"
#include "noor/foundation/guid.h"

#include <filesystem>
#include <string>

namespace stdfs = std::filesystem;
using noor::asset::Json;

namespace {

Json json(const char* text) {
    REQUIRE(text != nullptr);
    return Json::parse(text);
}

Json entity(const char* name, Json position, Json components = Json::object(), const char* parent = nullptr) {
    const std::string id = noor::Guid::generate().to_string();
    return {{"id", id}, {"name", name}, {"layer", "default"}, {"tags", Json::array()},
            {"parent", parent ? Json(parent) : Json(nullptr)},
            {"transform", {{"position", std::move(position)}, {"rotation", {0, 0, 0, 1}}, {"scale", {1, 1, 1}}}},
            {"components", std::move(components)}};
}

struct FarDoc {
    stdfs::path dir = stdfs::temp_directory_path() / ("noor_far_doc_" + noor::Guid::generate().to_string());
    noor_doc* doc = nullptr;
    std::string crate, rock;
    FarDoc() {
        noor_doc* made = noor_doc_create_project(dir.string().c_str(), "FarEditor");
        REQUIRE(made != nullptr);
        noor_doc_close(made);
        // A yard 40 km out: a camera, a crate with a lid on it (a child), a rock nobody touches.
        Json camera = entity("Camera", {40000.25, 5, -40000.75}, {{"camera", Json::object()}});
        Json crate_e = entity("Crate", {40000.1, 1.5, -40010.3}, {{"primitive", {{"shape", "box"}}}});
        crate = crate_e["id"];
        Json lid = entity("Lid", {0, 0.5, 0}, {{"primitive", {{"shape", "box"}}}}, crate.c_str());
        Json rock_e = entity("Rock", {40020.7, 0, -39990.9}, {{"primitive", {{"shape", "sphere"}}}});
        rock = rock_e["id"];
        const Json scene{{"noor_scene", 2}, {"id", noor::Guid::generate().to_string()}, {"name", "Far"},
                         {"entities", Json::array({camera, crate_e, lid, rock_e})}};
        stdfs::create_directories(dir / "Scenes");
        REQUIRE(noor::fs::write_file_atomic(dir / "Scenes" / "Far.noorscene", scene.dump(2)));
        doc = noor_doc_open_project(dir.string().c_str());
        REQUIRE(doc != nullptr);
        REQUIRE(noor_doc_open_scene(doc, "Scenes/Far.noorscene") == 1);
    }
    ~FarDoc() {
        noor_doc_close(doc);
        std::error_code ec;
        stdfs::remove_all(dir, ec);
    }
    bool exec(const Json& cmd) const { return noor_doc_execute(doc, cmd.dump().c_str()) == 1; }
    Json scene() const { return json(noor_doc_scene(doc)); }
    Json position(std::string_view name) const {
        const Json s = scene();  // kept: a loop over scene()[...] would outlive its temporary
        for (const auto& e : s["entities"])
            if (e["name"].get<std::string>() == name) return e["transform"]["position"];
        FAIL("no entity named " << name);
        return {};
    }
    double origin_x() const {
        double o[3];
        noor_doc_origin(doc, o);
        return o[0];
    }
    void camera_at(double x, double y, double z) const {
        const double at[3] = {x, y, z};
        noor_doc_follow_camera(doc, at);
    }
};

// What the scene file says an entity's position is.
Json saved_position(const stdfs::path& file, std::string_view name) {
    auto text = noor::fs::read_file(file);
    REQUIRE(text);
    const Json s = Json::parse(*text);
    for (const auto& e : s["entities"])
        if (e["name"].get<std::string>() == name) return e["transform"]["position"];
    FAIL("no entity named " << name << " in the file");
    return {};
}

} // namespace

TEST_CASE("editor far out: absolute positions in and out, the origin near the camera") {
    FarDoc t;
    // Opened 40 km out: measured from near its camera, whole kilometres (1,024 m) of the world.
    double o[3];
    noor_doc_origin(t.doc, o);
    CHECK(o[0] == 39936.0);
    CHECK(o[1] == 0.0);
    CHECK(o[2] == -39936.0);
    // The API speaks absolute positions for roots, exactly as the file had them; a child's stays its own.
    CHECK(t.position("Crate") == Json({40000.1, 1.5, -40010.3}));
    CHECK(t.position("Rock") == Json({40020.7, 0.0, -39990.9}));
    CHECK(t.position("Lid") == Json({0.0, 0.5, 0.0}));
    CHECK(t.scene()["modified"] == false);

    // A camera close by changes nothing; one 3 km on moves the origin 3,072 m, which is not an edit.
    t.camera_at(40100, 5, -40000);
    CHECK(t.origin_x() == 39936.0);
    t.camera_at(43000, 5, -40000);
    CHECK(t.origin_x() == 43008.0);
    CHECK(t.scene()["modified"] == false);
    CHECK(t.scene()["can_undo"] == false);
    CHECK(t.position("Crate") == Json({40000.1, 1.5, -40010.3}));
}

TEST_CASE("editor far out: moves, undo and redo across the origin's moves, delete and restore, save exactly") {
    FarDoc t;
    // A move to an absolute place: kept as given (40,012.5 is a float's neighbour of nothing in particular out here).
    REQUIRE(t.exec({{"op", "set_transform"}, {"entity", t.crate}, {"transform", {{"position", {40012.5, 1.5, -40010.3}}}}}));
    CHECK(t.position("Crate") == Json({40012.5, 1.5, -40010.3}));
    REQUIRE(t.exec({{"op", "set_transform"}, {"entity", t.crate}, {"transform", {{"position", {40001.37, 1.5, -40010.3}}}}}));
    CHECK(t.position("Crate") == Json({40001.37, 1.5, -40010.3}));
    // A gizmo drag along X reports Y and Z back as origin + float: an axis whose float didn't change keeps its exact value.
    double o[3];
    noor_doc_origin(t.doc, o);
    const double z_as_float = o[2] + static_cast<double>(static_cast<float>(-40010.3 - o[2]));
    REQUIRE(z_as_float != -40010.3);
    REQUIRE(t.exec({{"op", "set_transform"}, {"entity", t.crate}, {"transform", {{"position", {40001.37, 1.5, z_as_float}}}}}));
    CHECK(t.position("Crate") == Json({40001.37, 1.5, -40010.3}));
    REQUIRE(noor_doc_undo(t.doc) == 1);  // that step changed nothing: off the stack, the two moves stay the ones to undo

    // The camera travels: the origin moves twice; undo and redo still land on the exact places.
    t.camera_at(43000, 5, -40000);
    REQUIRE(t.origin_x() == 43008.0);
    REQUIRE(noor_doc_undo(t.doc) == 1);
    CHECK(t.position("Crate") == Json({40012.5, 1.5, -40010.3}));
    t.camera_at(36000, 5, -40000);
    REQUIRE(t.origin_x() == 35840.0);
    REQUIRE(noor_doc_undo(t.doc) == 1);
    CHECK(t.position("Crate") == Json({40000.1, 1.5, -40010.3}));
    REQUIRE(noor_doc_redo(t.doc) == 1);
    CHECK(t.position("Crate") == Json({40012.5, 1.5, -40010.3}));
    REQUIRE(noor_doc_redo(t.doc) == 1);
    CHECK(t.position("Crate") == Json({40001.37, 1.5, -40010.3}));

    // Deleted, the origin moved, the delete undone: the rock is back where it was, to the bit.
    REQUIRE(t.exec({{"op", "remove"}, {"entity", t.rock}}));
    t.camera_at(40000, 5, -40000);
    REQUIRE(t.origin_x() == 39936.0);
    REQUIRE(noor_doc_undo(t.doc) == 1);
    CHECK(t.position("Rock") == Json({40020.7, 0.0, -39990.9}));

    // Created far out, at an absolute place.
    REQUIRE(t.exec({{"op", "create"}, {"name", "Barrel"}, {"transform", {{"position", {40003.3, 0.5, -40004.4}}}}}));
    CHECK(t.position("Barrel") == Json({40003.3, 0.5, -40004.4}));

    // Saved: every number exactly as given or read, whatever the origin was meanwhile; and reopened the same.
    REQUIRE(noor_doc_save_scene(t.doc) == 1);
    const auto file = t.dir / "Scenes" / "Far.noorscene";
    CHECK(saved_position(file, "Crate") == Json({40001.37, 1.5, -40010.3}));
    CHECK(saved_position(file, "Rock") == Json({40020.7, 0.0, -39990.9}));
    CHECK(saved_position(file, "Camera") == Json({40000.25, 5.0, -40000.75}));
    CHECK(saved_position(file, "Barrel") == Json({40003.3, 0.5, -40004.4}));
    CHECK(saved_position(file, "Lid") == Json({0.0, 0.5, 0.0}));
    // The origin following the camera after saving doesn't make the scene modified.
    t.camera_at(45000, 5, -40000);
    CHECK(t.scene()["modified"] == false);

    noor_doc* again = noor_doc_open_project(t.dir.string().c_str());
    REQUIRE(again);
    REQUIRE(noor_doc_open_scene(again, "Scenes/Far.noorscene") == 1);
    const Json reopened = json(noor_doc_scene(again));
    for (const auto& e : reopened["entities"])
        if (e["name"] == "Crate") CHECK(e["transform"]["position"] == Json({40001.37, 1.5, -40010.3}));
    noor_doc_close(again);
}
