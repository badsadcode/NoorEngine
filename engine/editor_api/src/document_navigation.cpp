// The level's navmesh in the editor (gameplay foundations part 9d, ADR-042): baking it from the Inspector's Navmesh card
// (the open scene as it is now, the same way noor_cli bake-nav does, written where games read it) and showing it in the
// viewport (read from that cooked file, so what's shown is what games get, until the level changes and it's baked again).
#include "document.h"

#include "noor/foundation/file_io.h"
#include "noor/foundation/log.h"
#include "noor/game/navigation.h"
#include "noor/nav/navmesh.h"

#include <format>

namespace noor::editor {
namespace {
using asset::Json;
} // namespace

void Document::load_nav_view() {
    nav_view_.reset();
    nav_stats_ = {};
    nav_view_scene_ = scene_ ? std::optional(scene_->id) : std::nullopt;
    if (!scene_) return;
    const auto file = game::cooked_nav_path(project_.root(), scene_->id);
    auto bytes = fs::read_file(file);
    if (!bytes) return;  // not baked yet
    auto cooked = nav::deserialize(std::span(reinterpret_cast<const std::uint8_t*>(bytes->data()), bytes->size()), file.generic_string());
    if (!cooked) {
        NOOR_LOG_WARN("Editor", "{}", cooked.error().describe());
        return;
    }
    auto mesh = nav::NavMesh::create(*cooked);
    if (!mesh) {
        NOOR_LOG_WARN("Editor", "{}", mesh.error().describe());
        return;
    }
    auto view = std::make_shared<RenderSnapshot::NavView>();
    view->origin = scene_->starting_origin();  // the game cooks it measured from there (ADR-013)
    const auto g = (*mesh)->triangles(&view->polygon);
    view->positions.reserve(g.indices.size());
    for (const auto i : g.indices) view->positions.push_back(g.positions[i]);
    for (const auto& l : g.links) view->links.emplace_back(l.start, l.end);
    nav_stats_ = {true, (*mesh)->tile_count(), (*mesh)->polygon_count(), view->polygon.size(), view->links.size()};
    nav_view_ = std::move(view);
}

Result<Json> Document::navigation(const Json& command) {
    if (!command.is_object()) return fail(ErrorCode::InvalidArgument, "navigation: a command is an object");
    if (!scene_) return fail(ErrorCode::InvalidArgument, "navigation: no scene is open");
    const std::string op = command.value("op", std::string());
    const bool uses = std::ranges::any_of(scene_->entities, [](const scene::Entity& e) { return e.has("navmesh"); });
    const auto info = [&] {
        if (nav_view_scene_ != scene_->id) load_nav_view();
        return Json{{"uses", uses}, {"cooked", nav_stats_.cooked}, {"tiles", nav_stats_.tiles}, {"polygons", nav_stats_.polygons},
                    {"triangles", nav_stats_.triangles}, {"links", nav_stats_.links}, {"shown", show_nav_}};
    };
    if (op == "info") return info();
    if (op == "show") {
        show_nav_ = command.value("on", true);
        if (show_nav_) load_nav_view();
        republish();
        return info();
    }
    if (op == "bake") {
        if (auto s = require_editable(); !s) return std::unexpected(s.error());  // not while playing
        if (!uses) return fail(ErrorCode::InvalidArgument, "this scene has no navmesh component: add one (Add component ▸ Navigation)");
        cook_csg();  // the level as a game builds it: cooked CSG models collide
        finish_stroke();
        game::WorldOptions options;
        options.audio_device = false;
        options.scripts = false;     // the level as it's authored: nothing has run yet
        options.navigation = false;  // baked here, once
        if (!scene_file_.empty())
            if (auto rel = project_.relative(scene_file_)) options.scene_path = *rel;
        options.terrain_heights = [this](const Json& component, const terrain::Settings&) -> std::shared_ptr<const terrain::Heights> {
            const auto id = asset::guid_field(component, "sculpt");
            if (!id) return nullptr;
            for (auto& [entity, edit] : terrain_edits_)  // sculpting not saved yet counts, as in Play
                if (edit->sculpt_active && edit->sculpt_asset == id) return edit->snapshot();
            return nullptr;
        };
        auto world = game::make_world(project_, registry_, prefabs_, *scene_, options);
        if (!world) return std::unexpected(world.error());
        (*world)->frame(0.0, {});  // bodies, terrain tiles and scatter made, nothing moved
        auto stats = game::cook_navigation(**world, project_.root());
        if (!stats) return std::unexpected(stats.error());
        if (!*stats) return fail(ErrorCode::InvalidArgument, "this scene has no navmesh component");
        NOOR_LOG_INFO("Editor", "{}: navmesh baked from {} triangles: {} tiles, {} polygons in {:.0f} ms", scene_->name, (*stats)->triangles,
                      (*stats)->tiles, (*stats)->polygons, (*stats)->ms);
        load_nav_view();
        republish();
        Json out = info();
        out["baked_ms"] = (*stats)->ms;
        out["from_triangles"] = (*stats)->triangles;
        return out;
    }
    return fail(ErrorCode::InvalidArgument, std::format("navigation: no op \"{}\" (info, show, bake)", op));
}

} // namespace noor::editor
