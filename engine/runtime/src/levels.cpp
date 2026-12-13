// Changing levels inside a running World (gameplay foundations, part 8; world.h says what happens and when).
#include "noor/foundation/log.h"
#include "noor/runtime/persist.h"
#include "noor/runtime/script_api.h"
#include "noor/runtime/world.h"
#include "noor/scene/rooms.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <unordered_set>

namespace noor::runtime {

namespace {

// The kept entities: each with a keep component, and everything under one (scene order: parents first).
std::unordered_set<Guid> kept_set(const scene::Scene& s) {
    std::unordered_set<Guid> kept;
    for (const auto& e : s.entities)
        if (e.has("keep") || (e.parent && kept.contains(*e.parent))) kept.insert(e.id);
    return kept;
}

} // namespace

std::optional<std::string> World::change_scene(SceneChange change) {
    if (!scene_loader_) return std::string("this game can't change scenes here (nothing loads them)");
    if (change.path.empty()) return std::string("change_scene: which scene? (a path like \"Scenes/Cave.noorscene\")");
    if (changing_scene()) return std::format("already changing to {}", pending_change_.path);
    // A typo is better caught now than after the fade.
    if (scene_exists_ && !scene_exists_(change.path)) return std::format("change_scene: there's no scene \"{}\" in the project", change.path);
    change.fade = std::clamp(change.fade, 0.0, 10.0);
    pending_change_ = std::move(change);
    phase_time_ = 0.0;
    if (pending_change_.fade > 0.0) level_phase_ = LevelPhase::FadingOut;
    else if (!pending_change_.loading.empty()) level_phase_ = LevelPhase::Loading;
    else level_phase_ = LevelPhase::Swap;
    if (level_phase_ == LevelPhase::Loading && ui_documents_) {
        if (auto page = ui_documents_->open(pending_change_.loading)) loading_page_ = *page;
        else NOOR_LOG_WARN("Level", "Loading page: {}", page.error().describe());
    }
    return std::nullopt;
}

void World::step_scene_change() {
    switch (level_phase_) {
    case LevelPhase::None: return;
    case LevelPhase::FadingOut:
        phase_time_ += real_dt_;
        fade_alpha_ = static_cast<float>(std::min(1.0, phase_time_ / pending_change_.fade));
        if (phase_time_ < pending_change_.fade) return;
        // Black: a frame of the loading page (if there is one), or the swap at the start of the next frame.
        if (!pending_change_.loading.empty()) {
            level_phase_ = LevelPhase::Loading;
            if (ui_documents_) {
                if (auto page = ui_documents_->open(pending_change_.loading)) loading_page_ = *page;
                else NOOR_LOG_WARN("Level", "Loading page: {}", page.error().describe());
            }
        } else {
            level_phase_ = LevelPhase::Swap;
        }
        return;
    case LevelPhase::Loading:  // this frame shows the loading page; the next one swaps
        level_phase_ = LevelPhase::Swap;
        return;
    case LevelPhase::Swap:
        swap_scene();
        if (loading_page_ && ui_documents_) ui_documents_->close(*loading_page_);
        loading_page_.reset();
        phase_time_ = 0.0;
        level_phase_ = pending_change_.fade > 0.0 ? LevelPhase::FadingIn : LevelPhase::None;
        fade_alpha_ = level_phase_ == LevelPhase::FadingIn ? 1.0f : 0.0f;
        return;
    case LevelPhase::FadingIn:
        phase_time_ += real_dt_;
        fade_alpha_ = static_cast<float>(std::max(0.0, 1.0 - phase_time_ / pending_change_.fade));
        if (phase_time_ >= pending_change_.fade) {
            level_phase_ = LevelPhase::None;
            fade_alpha_ = 0.0f;
        }
        return;
    }
}

void World::swap_scene() {
    const auto t0 = std::chrono::steady_clock::now();
    const SceneChange& change = pending_change_;
    auto loaded = scene_loader_(change.path);
    if (!loaded) {
        NOOR_LOG_ERROR("Level", "{}: {}", change.path, loaded.error().describe());
        emit(std::nullopt, "scene_change_failed", {{"path", change.path}, {"reason", loaded.error().message}});
        return;  // the fade comes back to the level the player is in
    }
    // The level left: what persists in it, as left (kept entities travel; they aren't the level's).
    level_memory_[scene_.id.to_string()] = persist::capture(*this, /*leaving=*/true);

    // Kept entities stay; one under an entity that goes is lifted out first, where it is in the world.
    const auto kept = kept_set(scene_);
    for (auto& e : scene_.entities) {
        if (!kept.contains(e.id) || !e.parent || kept.contains(*e.parent)) continue;
        const auto p = api::world_position(*this, e.id);
        const auto r = api::world_rotation(*this, e.id);
        if (p) e.transform.position = *p;
        if (r) e.transform.rotation = *r;
        e.parent.reset();
    }
    for (const auto& e : scene_.entities)
        if (!kept.contains(e.id)) destroy(e.id);
    flush_destroyed();

    // Its rooms (part 8b), made from their scenes.
    for (const auto& problem : scene::expand_rooms(*loaded, scene_loader_)) NOOR_LOG_WARN("Level", "{}: {}", change.path, problem);
    // Its positions measured from the world's origin as it is now (ADR-013; the origin moves with the player, not
    // with the level).
    loaded->set_origin(scene_.origin);

    // The new level.
    const std::string from = std::exchange(scene_path_, change.path);
    scene_.id = loaded->id;
    scene_.name = loaded->name;
    spawned_ = 0;  // its spawn ids start again (ones kept entities hold are skipped: next_spawn_id)
    std::unordered_set<std::string> kept_names;
    for (const auto& e : scene_.entities)
        if (e.has("keep")) kept_names.insert(e.name);
    std::unordered_set<Guid> skipped;
    for (auto& e : loaded->entities) {
        const bool under_skipped = e.parent && skipped.contains(*e.parent);
        const bool same_id = find(e.id) != nullptr;
        const bool brought = e.has("keep") && kept_names.contains(e.name);
        if (under_skipped || same_id || brought) {
            skipped.insert(e.id);
            continue;
        }
        spawn(std::move(e));
    }

    // What this level was like when the player left it (or a save's version of it).
    if (!change.restore.is_null()) {
        pending_restore_ = change.restore;
        pending_restore_version_ = change.restore_version;
    } else if (const auto m = level_memory_.find(scene_.id.to_string()); m != level_memory_.end()) {
        pending_restore_ = m->second;
        pending_restore_version_ = m->second.value("version", 1);
    }
    arrival_ = Arrival{change.spawn, from};
    ++level_stats_.changes;
    level_stats_.last_swap_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    NOOR_LOG_INFO("Level", "{} -> {} ({:.1f} ms; {} kept)", from, change.path, level_stats_.last_swap_ms, kept.size());
}

Result<Guid> World::add_scene(std::string_view path, math::Vec3 position, math::Quat rotation, std::optional<Guid> parent,
                              std::optional<Guid> id) {
    if (!scene_loader_) return fail(ErrorCode::Unsupported, "this game can't add scenes here (nothing loads them)");
    if (scene_exists_ && !scene_exists_(path)) return fail(ErrorCode::NotFound, std::format("add_scene: there's no scene \"{}\" in the project", path));
    if (parent && !find(*parent)) parent.reset();
    scene::Entity room;
    room.id = id ? *id : next_spawn_id();
    if (find(room.id)) return fail(ErrorCode::AlreadyExists, std::format("add_scene: {} is already in the level", room.id.to_string()));
    const auto slash = path.find_last_of('/');
    std::string name(slash == std::string_view::npos ? path : path.substr(slash + 1));
    if (name.ends_with(".noorscene")) name.resize(name.size() - std::string_view(".noorscene").size());
    room.name = "Room " + name;
    room.parent = parent;
    room.transform.position = position;
    room.transform.rotation = rotation;
    room.components["room"] = {{"scene", std::string(path)}};
    std::vector<std::string> problems;
    auto contents = scene::room_contents(room, scene_loader_, problems);
    if (contents.empty() && !problems.empty()) return fail(ErrorCode::NotFound, problems.front());
    for (const auto& p : problems) NOOR_LOG_WARN("Level", "{}", p);
    const Guid made = room.id;
    spawn(std::move(room));
    for (auto& e : contents) spawn(std::move(e));
    return made;
}

void World::arrive() {
    if (!arrival_) return;
    const Arrival a = *std::exchange(arrival_, std::nullopt);
    if (!a.spawn.empty()) {
        const scene::Entity* point = nullptr;
        for (const auto& e : scene_.entities)
            if (e.name == a.spawn && (!point || e.has("marker"))) point = &e;  // a marker of that name first
        if (!point) {
            NOOR_LOG_WARN("Level", "{}: no spawn point \"{}\" (the players stay where they were)", scene_path_, a.spawn);
        } else {
            const Guid at = point->id;
            const auto p = api::world_position(*this, at);
            const auto r = api::world_rotation(*this, at);
            const auto kept = kept_set(scene_);
            std::vector<Guid> players;
            for (const auto& e : scene_.entities)
                if (kept.contains(e.id) && std::ranges::find(e.tags, "player") != e.tags.end()) players.push_back(e.id);
            for (const auto& id : players)
                if (p && r) (void)api::teleport(*this, id, *p, *r);
        }
    }
    emit(std::nullopt, "scene_changed", {{"path", scene_path_}, {"from", a.from}, {"spawn", a.spawn}});
}

} // namespace noor::runtime
