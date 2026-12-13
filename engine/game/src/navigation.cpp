// A level's navmesh: navigation.h says what and when.
#include "noor/game/navigation.h"

#include "noor/asset/tileset_asset.h"
#include "noor/foundation/file_io.h"
#include "noor/game/tilemap.h"
#include "noor/nav/grid.h"
#include "noor/foundation/log.h"
#include "noor/physics/physics.h"
#include "noor/runtime/script_api.h"

#include <cmath>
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

nav::Geometry nav_geometry(runtime::World& world, std::vector<std::string>* kinds) {
    nav::Geometry g;
    if (const auto* physics = world.system<physics::PhysicsSystem>()) {
        auto t = physics->static_triangles();
        g.positions = std::move(t.positions);
        g.indices = std::move(t.indices);
    }
    // Links (part 9b): from each nav_link entity to its "end", in its own space.
    std::vector<Guid> ids;
    for (const auto& e : world.scene().entities)
        if (e.has("nav_link")) ids.push_back(e.id);
    for (const auto& id : ids) {
        const auto* e = world.find(id);
        const auto& c = e->components.at("nav_link");
        const auto m = runtime::api::world_matrix(world, id);
        if (!m || !c.is_object()) continue;
        const auto& end = c.value("end", Json::array({0, 0, 1}));
        if (!end.is_array() || end.size() != 3) continue;
        nav::Link link;
        link.start = m->transform_point({0, 0, 0});
        link.end = m->transform_point({end[0].get<float>(), end[1].get<float>(), end[2].get<float>()});
        link.radius = c.value("radius", 0.5f);
        link.both_ways = c.value("both_ways", true);
        link.id = static_cast<std::uint32_t>(g.links.size());
        g.links.push_back(link);
        if (kinds) kinds->push_back(c.value("kind", std::string("link")));
    }
    return g;
}

NavigationSystem::NavigationSystem(stdfs::path project_root, AssetFile tileset) : root_(std::move(project_root)), tileset_file_(std::move(tileset)) {}
NavigationSystem::~NavigationSystem() = default;

void NavigationSystem::entity_started(runtime::World&, scene::Entity& entity) {
    if (entity.has("nav_agent")) waiting_.push_back(entity.id);
}

void NavigationSystem::entity_destroyed(runtime::World&, const scene::Entity& entity) {
    const auto it = agents_.find(entity.id);
    if (it == agents_.end()) return;
    if (crowd_) crowd_->remove(it->second.index);
    agents_.erase(it);
}

void NavigationSystem::join(runtime::World& world, const Guid& id) {
    const auto* e = world.find(id);
    if (!e || !e->has("nav_agent") || agents_.contains(id) || !crowd_ || !mesh_) return;
    const auto& c = e->components.at("nav_agent").is_object() ? e->components.at("nav_agent") : Json::object();
    if (e->has("character") || e->has("character_controller"))
        NOOR_LOG_WARN("Nav", "{}: a nav_agent moves its entity itself; with a character controller too, they'd fight", e->name);
    const auto p = runtime::api::world_position(world, id);
    if (!p) return;
    nav::AgentParams params;
    if (const auto s = level_nav_settings(root_, world.scene()); s && *s) {
        params.radius = (*s)->agent_radius;
        params.height = (*s)->agent_height;
    }
    params.speed = c.value("speed", params.speed);
    params.acceleration = c.value("acceleration", params.acceleration);
    params.radius = c.value("radius", params.radius);
    params.height = c.value("height", params.height);
    params.avoidance = c.value("avoidance", params.avoidance);
    params.stopping_distance = c.value("stopping_distance", params.stopping_distance);
    const auto index = crowd_->add(to_nav(*p), params);
    if (!index) {
        NOOR_LOG_WARN("Nav", "{}: its nav_agent is nowhere near the navmesh (or the crowd is full): it won't walk", e->name);
        return;
    }
    Agent a;
    a.index = *index;
    a.height_above = p->y - crowd_->state(*index).position.y;
    a.turn = c.value("turn", true);
    agents_[id] = a;
}

void NavigationSystem::attached(runtime::World& world) {
    world.set_navigation([this](runtime::World& w, const Json& request) { return answer(w, request); });
}

void NavigationSystem::update(runtime::World& world, double) {
    if (level_ != world.scene().id) prepare(world);
    if (mesh_ && !crowd_) {
        // Up to 512 agents of up to 2 m across: room for crowds, a few hundred kB.
        if (auto c = nav::Crowd::create(*mesh_, 512, 2.0f)) crowd_ = std::move(*c);
        else NOOR_LOG_ERROR("Nav", "{}", c.error().describe());
    }
    if (!crowd_) {
        waiting_.clear();  // no navmesh here: they can't walk (move says why)
        return;
    }
    for (const auto& id : std::exchange(waiting_, {})) join(world, id);
}

void NavigationSystem::fixed_update(runtime::World& world, double fixed_dt) {
    if (!crowd_ || agents_.empty()) return;
    crowd_->step(static_cast<float>(fixed_dt));
    using Goal = nav::AgentState::Goal;
    std::vector<std::tuple<Guid, std::string, Json>> heard;  // sent after every agent has moved: the same order every run
    for (auto& [id, a] : agents_) {
        const auto s = crowd_->state(a.index);
        if (!world.find(id)) continue;
        const math::Vec3 here = from_nav(s.position);
        const math::Vec3 at{here.x, here.y + a.height_above, here.z};
        auto rotation = runtime::api::world_rotation(world, id).value_or(math::Quat{});
        if (a.turn && std::hypot(s.velocity.x, s.velocity.z) > 0.1f)
            rotation = math::Quat::from_axis_angle({0, 1, 0}, std::atan2(-s.velocity.x, -s.velocity.z));  // facing -Z: forward
        runtime::api::set_world_pose(world, id, at, rotation);
        const Json where = Json::array({at.x, at.y, at.z});
        if (s.goal != a.goal) {
            if (s.goal == Goal::Arrived) heard.emplace_back(id, "arrived", Json{{"position", where}});
            else if (s.goal == Goal::Unreachable) heard.emplace_back(id, "unreachable", Json{{"position", where}});
            else if (s.goal == Goal::Blocked) heard.emplace_back(id, "blocked", Json{{"position", where}});
            a.goal = s.goal;
        }
        if (s.link && s.link != a.link) {
            const std::string kind = *s.link < link_kinds_.size() ? link_kinds_[*s.link] : std::string("link");
            heard.emplace_back(id, "nav_link", Json{{"kind", kind}, {"id", *s.link}});
        }
        a.link = s.link;
    }
    for (auto& [id, name, data] : heard) world.emit(id, name, data);
}

void NavigationSystem::prepare(runtime::World& world) {
    level_ = world.scene().id;
    // Agents of the level before (kept ones still here) join this level's crowd again, below.
    for (const auto& [id, a] : agents_) waiting_.push_back(id);
    agents_.clear();
    crowd_.reset();
    mesh_.reset();
    nav_offset_ = {0, 0, 0};  // made from the positions as they are now
    link_kinds_.clear();
    stats_ = {};
    auto settings = level_nav_settings(root_, world.scene());
    uses_navigation_ = settings.has_value();
    if (!settings) return;  // this level doesn't use navigation: nothing gathered, nothing made
    if (!*settings) {
        NOOR_LOG_ERROR("Nav", "{}: {}", world.scene().name, settings->error().describe());
        return;
    }
    const auto geometry = nav_geometry(world, &link_kinds_);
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
    if (request.value("op", std::string()) == "grid_path") return grid_path(world, request);  // no navmesh needed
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
        const auto c = mesh_->closest(to_nav(*p), reach);
        if (!c) return Json(nullptr);
        const auto local = from_nav(*c);
        return Json::array({local.x, local.y, local.z});
    }
    // Agents (part 9b): {"op": "move", "entity", "to"}, {"op": "stop", "entity"}, {"op": "agent", "entity"}.
    if (op == "move" || op == "stop" || op == "agent") {
        const auto id = request.contains("entity") && request["entity"].is_string() ? Guid::parse(request["entity"].get<std::string>())
                                                                                     : Result<Guid>(std::unexpected(Error{ErrorCode::InvalidArgument, ""}));
        if (!id) return std::format("{}: \"entity\" is an entity", op);
        if (std::ranges::find(waiting_, *id) != waiting_.end()) update(world, 0.0);  // started this frame: it joins now
        const auto a = agents_.find(*id);
        if (a == agents_.end()) {
            const auto* e = world.find(*id);
            return e && !e->has("nav_agent") ? std::format("{} has no nav_agent component", e->name)
                                             : std::format("{} isn't walking the navmesh (it's nowhere near it)", e ? e->name : id->to_string());
        }
        if (op == "stop") {
            crowd_->stop(a->second.index);
            a->second.goal = nav::AgentState::Goal::Idle;
            return Json(nullptr);
        }
        if (op == "agent") {
            const auto s = crowd_->state(a->second.index);
            static constexpr const char* kGoals[] = {"idle", "moving", "arrived", "unreachable", "blocked"};
            return Json{{"state", kGoals[static_cast<int>(s.goal)]}, {"velocity", {s.velocity.x, s.velocity.y, s.velocity.z}},
                        {"link", s.link ? Json(*s.link) : Json(nullptr)}};
        }
        const auto to = vec("to");
        if (!to) return std::string("move: \"to\" is [x, y, z]");
        const bool ok = crowd_->move(a->second.index, to_nav(*to));
        a->second.goal = ok ? nav::AgentState::Goal::Moving : nav::AgentState::Goal::Unreachable;
        return Json(ok);
    }
    if (op == "path") {
        const auto from = vec("from"), to = vec("to");
        if (!from || !to) return std::string("path: \"from\" and \"to\" are [x, y, z]");
        const auto path = mesh_->path(to_nav(*from), to_nav(*to), reach);
        if (!path) return Json(nullptr);
        Json points = Json::array();
        for (const auto& p : path->points) {
            const auto local = from_nav(p);
            points.push_back({local.x, local.y, local.z});
        }
        return Json{{"points", std::move(points)}, {"complete", path->complete}};
    }
    return std::format("navigation: no op \"{}\" (path, closest, info, move, stop, agent, grid_path)", op);
}

std::variant<Json, std::string> NavigationSystem::grid_path(runtime::World& world, const Json& request) {
    // The maps: one entity, or the ground and its layers.
    std::vector<Guid> ids;
    const auto add_id = [&ids](const Json& v) {
        if (!v.is_string()) return false;
        auto id = Guid::parse(v.get<std::string>());
        if (id) ids.push_back(*id);
        return id.has_value();
    };
    bool ok = request.contains("map");
    if (ok && request["map"].is_array())
        for (const auto& v : request["map"]) ok = ok && add_id(v);
    else if (ok)
        ok = add_id(request["map"]);
    if (!ok || ids.empty()) return std::string("grid_path: \"map\" is a tilemap entity, or a list of them (the ground first)");
    if (!tileset_file_) return std::string("grid_path: tilesets can't be found here");
    struct Layer {
        const scene::Entity* entity = nullptr;
        std::shared_ptr<const asset::TileGrid> tiles;
        asset::Tileset tileset;
    };
    std::vector<Layer> layers;
    std::string name;
    std::uint64_t key = 1469598103934665603ull;
    const auto mix = [&key](std::uint64_t v) { key = (key ^ v) * 1099511628211ull; };
    for (const auto& id : ids) {
        const auto* e = world.find(id);
        if (!e) return std::format("grid_path: no entity {}", id.to_string());
        if (!e->has("tilemap")) return std::format("grid_path: {} has no tilemap component", e->name);
        const Json& c = e->components.at("tilemap");
        const auto ts = asset::guid_field(c, "tileset");
        const auto file = ts ? tileset_file_(*ts) : std::nullopt;
        if (!file) return std::format("grid_path: {}'s tileset can't be found", e->name);
        auto tileset = asset::load_tileset_file(*file);
        if (!tileset) return std::format("grid_path: {}", tileset.error().message);
        Layer l{e, tile_grid(c), std::move(*tileset)};
        if (!l.tiles) return std::format("grid_path: {}'s rows can't be read", e->name);
        mix(l.tiles->hash);
        mix(std::hash<std::string>{}(c.value("layout", std::string("square"))));
        mix(std::hash<std::string>{}(asset::tileset_file_json(l.tileset).dump()));
        name += id.to_string();
        layers.push_back(std::move(l));
    }
    const auto& ground = layers.front();
    const TilemapSettings settings = tilemap_settings(ground.entity->components.at("tilemap"));
    auto& cache = grids_[name];
    if (cache.key != key || cache.grid.cost.empty()) {
        nav::Grid g;
        g.shape = settings.layout == TileLayout::Hexagonal ? nav::Grid::Shape::Hexagonal : nav::Grid::Shape::Square;
        g.width = ground.tiles->width;
        g.height = ground.tiles->height;
        g.cost.assign(static_cast<std::size_t>(g.width) * static_cast<std::size_t>(g.height), 1.0f);
        for (int y = 0; y < g.height; ++y)
            for (int x = 0; x < g.width; ++x) {
                float& cost = g.cost[static_cast<std::size_t>(y) * static_cast<std::size_t>(g.width) + static_cast<std::size_t>(x)];
                if (ground.tiles->at(x, y) < 0) cost = -1.0f;  // nothing to stand on
                for (const auto& l : layers) {
                    const int t = l.tiles->at(x, y);
                    if (t < 0 || cost < 0) continue;
                    if (l.tileset.solid.contains(t) || l.tileset.blocked.contains(t)) cost = -1.0f;
                    else if (const auto it = l.tileset.costs.find(t); it != l.tileset.costs.end()) cost = std::max(cost, it->second);
                }
            }
        cache = {key, std::move(g)};
    }
    const nav::Grid& grid = cache.grid;
    // Where the ground map is in the world: cells to points and back.
    math::Mat4 world_m = math::Mat4::identity();
    for (std::size_t i = 0; i < world.scene().entities.size(); ++i)
        if (world.scene().entities[i].id == ground.entity->id) world_m = world.scene().world_matrix(i);
    const math::Mat4 local_m = math::inverse(world_m);
    const auto cell_of = [&](const char* point_key, const char* cell_key) -> std::optional<nav::GridCell> {
        if (const auto it = request.find(cell_key); it != request.end()) {
            if (!it->is_array() || it->size() != 2 || !(*it)[0].is_number_integer() || !(*it)[1].is_number_integer()) return std::nullopt;
            return nav::GridCell{(*it)[0].get<int>(), (*it)[1].get<int>()};
        }
        const auto it = request.find(point_key);
        if (it == request.end() || !it->is_array() || it->size() != 3) return std::nullopt;
        for (const auto& v : *it)
            if (!v.is_number()) return std::nullopt;
        const math::Vec3 p = local_m.transform_point({(*it)[0].get<float>(), (*it)[1].get<float>(), (*it)[2].get<float>()});
        const Cell c = cell_at(settings.layout, settings.cell, {p.x, p.y});
        return nav::GridCell{c.x, c.y};
    };
    const auto from = cell_of("from", "from_cell"), to = cell_of("to", "to_cell");
    if (!from || !to) return std::string("grid_path: \"from\" and \"to\" are [x, y, z] (or \"from_cell\" and \"to_cell\": [x, y])");
    nav::GridOptions options;
    options.diagonal = request.value("diagonal", true);
    const auto path = nav::grid_path(grid, *from, *to, options);
    if (!path) return Json(nullptr);  // starting on a cell that can't be walked on
    Json cells = Json::array(), points = Json::array();
    for (const auto& c : path->cells) {
        cells.push_back({c.x, c.y});
        const math::Vec2 local = cell_centre(settings.layout, settings.cell, c.x, c.y);
        const math::Vec3 p = world_m.transform_point({local.x, local.y, 0.0f});
        points.push_back({p.x, p.y, p.z});
    }
    return Json{{"cells", std::move(cells)}, {"points", std::move(points)}, {"cost", path->cost}, {"complete", path->complete}};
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
