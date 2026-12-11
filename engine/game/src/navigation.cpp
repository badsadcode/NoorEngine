// A level's navmesh: navigation.h says what and when.
#include "noor/game/navigation.h"

#include "noor/foundation/file_io.h"
#include "noor/foundation/log.h"
#include "noor/physics/physics.h"

#include <format>

namespace noor::game {

namespace stdfs = std::filesystem;
using asset::Json;

stdfs::path cooked_nav_path(const stdfs::path& project_root, const Guid& scene) {
    return project_root / ".noor" / "cooked" / "nav" / (scene.to_string() + ".noornav");
}

std::optional<Result<nav::Settings>> level_nav_settings(const stdfs::path& project_root, const scene::Scene& scene) {
    const scene::Entity* holder = nullptr;
    for (const auto& e : scene.entities)
        if (e.has("navmesh")) {
            holder = &e;
            break;
        }
    if (!holder) return std::nullopt;
    Json merged = Json::object();
    const auto file = project_root / "Settings" / "navigation.json";
    if (std::error_code ec; stdfs::exists(file, ec)) {
        auto text = fs::read_file(file, 1u << 20);
        if (!text) return std::unexpected(text.error());
        auto json = asset::parse_json(*text, file.generic_string());
        if (!json) return std::unexpected(json.error());
        if (json->is_object()) merged = std::move(*json);
    }
    if (const auto& c = holder->components.at("navmesh"); c.is_object())
        for (const auto& [k, v] : c.items()) merged[k] = v;
    return nav::settings_from_json(merged);
}

nav::Geometry nav_geometry(runtime::World& world) {
    nav::Geometry g;
    if (const auto* physics = world.system<physics::PhysicsSystem>()) {
        auto t = physics->static_triangles();
        g.positions = std::move(t.positions);
        g.indices = std::move(t.indices);
    }
    return g;
}

void NavigationSystem::attached(runtime::World& world) {
    world.set_navigation([this](runtime::World& w, const Json& request) { return answer(w, request); });
}

void NavigationSystem::update(runtime::World& world, double) {
    if (level_ != world.scene().id) prepare(world);
}

void NavigationSystem::prepare(runtime::World& world) {
    level_ = world.scene().id;
    mesh_.reset();
    stats_ = {};
    auto settings = level_nav_settings(root_, world.scene());
    uses_navigation_ = settings.has_value();
    if (!settings) return;  // this level doesn't use navigation: nothing gathered, nothing made
    if (!*settings) {
        NOOR_LOG_ERROR("Nav", "{}: {}", world.scene().name, settings->error().describe());
        return;
    }
    const auto geometry = nav_geometry(world);
    const std::string key = nav::bake_key(geometry, **settings);
    const auto file = cooked_nav_path(root_, world.scene().id);
    if (auto bytes = fs::read_file(file)) {
        auto cooked = nav::deserialize(std::span(reinterpret_cast<const std::uint8_t*>(bytes->data()), bytes->size()), file.generic_string());
        if (cooked && cooked->key == key) {
            if (auto m = nav::NavMesh::create(*cooked)) {
                mesh_ = std::move(*m);
                stats_ = {true, 0, mesh_->tile_count(), mesh_->polygon_count()};
                return;
            }
        }
    }
    nav::BakeStats bs;
    auto baked = nav::bake(geometry, **settings, &bs);
    if (!baked) {
        NOOR_LOG_ERROR("Nav", "{}: {}", world.scene().name, baked.error().describe());
        return;
    }
    auto m = nav::NavMesh::create(*baked);
    if (!m) {
        NOOR_LOG_ERROR("Nav", "{}: {}", world.scene().name, m.error().describe());
        return;
    }
    mesh_ = std::move(*m);
    stats_ = {false, bs.ms, bs.tiles, bs.polygons};
    NOOR_LOG_WARN("Nav", "{}: navmesh baked as the level started ({:.0f} ms, {} tiles): cook it ahead (noor_cli bake-nav, or the editor) "
                         "so the level starts at once", world.scene().name, bs.ms, bs.tiles);
}

std::variant<Json, std::string> NavigationSystem::answer(runtime::World& world, const Json& request) {
    if (level_ != world.scene().id) prepare(world);  // asked before this level's first update
    if (!uses_navigation_) return std::string("this level has no navmesh: add a navmesh component to an entity in it");
    if (!mesh_) return std::string("this level's navmesh couldn't be made (the log says why)");
    const std::string op = request.value("op", std::string());
    const auto vec = [&request](const char* key) -> std::optional<math::Vec3> {
        if (!request.contains(key) || !request[key].is_array() || request[key].size() != 3) return std::nullopt;
        const auto& a = request[key];
        if (!a[0].is_number() || !a[1].is_number() || !a[2].is_number()) return std::nullopt;
        return math::Vec3{a[0].get<float>(), a[1].get<float>(), a[2].get<float>()};
    };
    const float reach = request.contains("reach") && request["reach"].is_number() ? std::max(0.01f, request["reach"].get<float>()) : 2.0f;
    if (op == "info")
        return Json{{"tiles", stats_.tiles}, {"polygons", stats_.polygons}, {"baked_ms", stats_.baked_ms}, {"cooked", stats_.cooked}};
    if (op == "closest") {
        const auto p = vec("point");
        if (!p) return std::string("closest: \"point\" is [x, y, z]");
        const auto c = mesh_->closest(*p, reach);
        return c ? Json::array({c->x, c->y, c->z}) : Json(nullptr);
    }
    if (op == "path") {
        const auto from = vec("from"), to = vec("to");
        if (!from || !to) return std::string("path: \"from\" and \"to\" are [x, y, z]");
        const auto path = mesh_->path(*from, *to, reach);
        if (!path) return Json(nullptr);
        Json points = Json::array();
        for (const auto& p : path->points) points.push_back({p.x, p.y, p.z});
        return Json{{"points", std::move(points)}, {"complete", path->complete}};
    }
    return std::format("navigation: no op \"{}\" (path, closest, info)", op);
}

Result<std::optional<nav::BakeStats>> cook_navigation(runtime::World& world, const stdfs::path& project_root) {
    auto settings = level_nav_settings(project_root, world.scene());
    if (!settings) return std::optional<nav::BakeStats>{};
    if (!*settings) return std::unexpected(settings->error());
    nav::BakeStats stats;
    auto baked = nav::bake(nav_geometry(world), **settings, &stats);
    if (!baked) return std::unexpected(baked.error());
    const auto bytes = nav::serialize(*baked);
    if (auto w = fs::write_file_atomic(cooked_nav_path(project_root, world.scene().id),
                                       std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()), false);
        !w)
        return std::unexpected(w.error());
    return std::optional<nav::BakeStats>{stats};
}

} // namespace noor::game
