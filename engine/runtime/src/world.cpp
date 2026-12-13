#include "noor/runtime/world.h"
#include "noor/runtime/persist.h"

#include "noor/foundation/log.h"

#include <chrono>
#include <algorithm>
#include <cmath>
#include <format>

namespace noor::runtime {

namespace {

// The moving origin's focus (ADR-013): the player (a root entity tagged "player"), or else the first camera.
std::optional<std::size_t> focus_of(const scene::Scene& s) {
    for (std::size_t i = 0; i < s.entities.size(); ++i)
        if (!s.entities[i].parent && std::ranges::find(s.entities[i].tags, "player") != s.entities[i].tags.end()) return i;
    for (std::size_t i = 0; i < s.entities.size(); ++i)
        if (s.entities[i].has("camera")) return i;
    return std::nullopt;
}

// A place snapped to the origin's step, if it's farther than the shift distance from zero along X or Z; else zero.
// Horizontal only: heights stay the world's own (fog, clouds' altitude and the atmosphere compare against them, and a
// float is still 0.24 mm at 3 km up).
math::DVec3 snapped_if_far(const math::DVec3& at) {
    constexpr double kFar = World::kOriginShiftDistance, kStep = World::kOriginStep;
    if (std::abs(at.x) <= kFar && std::abs(at.z) <= kFar) return {};
    const auto snap = [](double v) { return std::round(v / kStep) * kStep; };
    return {snap(at.x), 0.0, snap(at.z)};
}

// Where a level's floats should be measured from (ADR-013): its focus's place snapped to 1,024 m when that's more than
// 2,048 m from the world's zero; else zero.
math::DVec3 initial_origin(const scene::Scene& s) {
    const auto focus = focus_of(s);
    return focus ? snapped_if_far(s.absolute_position(*focus)) : math::DVec3{};
}

} // namespace

World::World(scene::Scene scene, InputMap input_map)
    : scene_(std::move(scene)), input_(std::move(input_map)), session_id_(scene_.id) {
    if (const math::DVec3 o = initial_origin(scene_); o != scene_.origin) scene_.set_origin(o);
    reindex();
}

void World::follow_focus() {
    const auto focus = focus_of(scene_);
    if (!focus) return;
    const math::Mat4 m = scene_.world_matrix(*focus);
    const math::DVec3 by = snapped_if_far(math::DVec3(m.transform_point({0, 0, 0})));  // the focus's place from the origin
    if (by != math::DVec3{}) shift_origin(by);
}

void World::shift_origin(const math::DVec3& by) {
    const auto started = std::chrono::steady_clock::now();
    const math::Vec3 f = by.to_vec3();  // whole kilometres: exact in float
    scene_.set_origin(scene_.origin + by);
    tweens_.shift(*this, f);
    for (auto& s : systems_) s->origin_shifted(*this, f);
    ++origin_shifts_;
    origin_shift_worst_ms_ = std::max(origin_shift_worst_ms_,
                                      std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
    NOOR_LOG_INFO("World", "origin moved by ({:.0f}, {:.0f}, {:.0f}) to ({:.0f}, {:.0f}, {:.0f})", by.x, by.y, by.z, scene_.origin.x,
                  scene_.origin.y, scene_.origin.z);
    emit(std::nullopt, "origin_shifted",
         {{"by", {by.x, by.y, by.z}}, {"origin", {scene_.origin.x, scene_.origin.y, scene_.origin.z}}});
}

World::~World() {
    for (auto& s : systems_) s->shutdown(*this);
}

void World::add_system(std::unique_ptr<System> system) {
    systems_.push_back(std::move(system));
    systems_.back()->attached(*this);
}

bool World::command(std::string_view name, const Guid& entity, const asset::Json& args) {
    const auto it = commands_.find(name);
    if (it == commands_.end()) return false;
    it->second(*this, entity, args);
    return true;
}

void World::reindex() {
    index_.clear();
    for (std::size_t i = 0; i < scene_.entities.size(); ++i) index_.emplace(scene_.entities[i].id, i);
}

scene::Entity* World::find(const Guid& id) {
    const auto it = index_.find(id);
    return it == index_.end() ? nullptr : &scene_.entities[it->second];
}

scene::Entity& World::spawn(scene::Entity entity) {
    scene_.entities.push_back(std::move(entity));
    index_[scene_.entities.back().id] = scene_.entities.size() - 1;
    return scene_.entities.back();
}

void World::destroy(const Guid& id) { destroy_queue_.push_back(id); }

bool World::being_destroyed(const Guid& id) {
    if (destroy_queue_.empty()) return false;
    for (std::optional<Guid> at = id; at;) {
        if (std::ranges::find(destroy_queue_, *at) != destroy_queue_.end()) return true;
        const auto* e = find(*at);
        at = e ? e->parent : std::nullopt;
    }
    return false;
}

std::uint64_t World::listen(std::optional<Guid> emitter, std::string name, const Guid& owner, System* system, std::uint64_t handle) {
    const std::uint64_t id = next_listener_++;
    ++listened_names_[name];
    listeners_[id] = {emitter, std::move(name), owner, system, handle};
    return id;
}

void World::unlisten(std::uint64_t id) {
    const auto it = listeners_.find(id);
    if (it == listeners_.end()) return;
    if (--listened_names_[it->second.name] <= 0) listened_names_.erase(it->second.name);
    listeners_.erase(it);
}

int World::emit(std::optional<Guid> emitter, std::string_view name, const asset::Json& data) {
    if (!listened_names_.contains(std::string(name))) return 0;
    if (emit_depth_ >= 32) {
        message_errors_.push_back(std::format("the message '{}' was sent from its own listeners 32 deep (a loop?): stopped", name));
        NOOR_LOG_ERROR("Script", "{}", message_errors_.back());
        return 0;
    }
    // Who hears it, decided now: listeners added while it's delivered wait for the next one, ones removed don't hear it.
    std::vector<std::uint64_t> ids;
    for (const auto& [id, l] : listeners_)
        if (l.name == name && l.emitter == emitter) ids.push_back(id);
    ++emit_depth_;
    int heard = 0;
    for (const auto id : ids) {
        const auto it = listeners_.find(id);
        if (it == listeners_.end()) continue;
        const Listener l = it->second;
        l.system->deliver(*this, l.handle, emitter, name, data);
        ++heard;
    }
    --emit_depth_;
    return heard;
}

std::optional<asset::Json> World::invoke(const Guid& entity, std::string_view function, const asset::Json& args) {
    asset::Json result;
    for (auto& s : systems_)
        if (s->invoke(*this, entity, function, args, result)) return result;
    return std::nullopt;
}

// Engine events (collisions, triggers, animations ending, water) are messages too, from the entity they happened to,
// so another entity's script can listen: a door listening to a pressure plate's "trigger_enter".
void World::emit_events_as_messages() {
    if (listeners_.empty()) return;
    static constexpr const char* kNames[] = {"collision_enter", "collision_exit", "trigger_enter", "trigger_exit",
                                             "animation_end", "animation_event", "water"};
    for (const Event& e : std::vector<Event>(events_)) {
        const char* name = kNames[static_cast<int>(e.kind)];
        if (!has_listeners(name)) continue;
        asset::Json data = {{"other", e.other.to_string()}};
        if (!e.name.empty()) data["name"] = e.name;
        emit(e.entity, name, data);
    }
}

Guid World::ui_emitter(std::uint32_t document) const {
    Guid tag;  // "ui" and the number: never an entity's id (those are random, or derived from a count without this)
    tag.bytes[0] = 'u';
    tag.bytes[1] = 'i';
    for (int i = 0; i < 4; ++i) tag.bytes[static_cast<std::size_t>(15 - i)] = static_cast<std::uint8_t>(document >> (8 * i));
    return Guid::derive(session_id_, tag);  // the session's, not the level's: a page kept across levels keeps its id
}

Guid World::next_spawn_id() {
    // The scene's id and a count: the same in every run. An id still in use is skipped (part 7b/8: the count goes back
    // when a saved level returns or a new level starts, and a bullet or a kept entity may still have one of its ids).
    for (;;) {
        Guid count;
        const std::uint64_t n = ++spawned_;
        for (int i = 0; i < 8; ++i) count.bytes[static_cast<std::size_t>(15 - i)] = static_cast<std::uint8_t>(n >> (8 * i));
        const Guid id = Guid::derive(scene_.id, count);
        if (!find(id)) return id;
    }
}

void World::start_new_entities() {
    // Entities may be spawned while starting others: iterate by index, re-reading the size.
    for (std::size_t i = 0; i < scene_.entities.size(); ++i) {
        const Guid id = scene_.entities[i].id;
        if (!started_.insert(id).second) continue;
        for (const bool late : {false, true}) {
            for (auto& s : systems_) {
                if (s->starts_late() != late) continue;
                scene::Entity* e = find(id);  // a system may have spawned entities (reallocation)
                if (!e) break;
                s->entity_started(*this, *e);
            }
        }
        // Its UI page (a level's or a spawned prefab's ui_document; part 8): the host's UI opens it.
        if (ui_documents_)
            if (scene::Entity* e = find(id)) ui_documents_->entity_started(*this, *e);
    }
}

void World::flush_destroyed() {
    if (destroy_queue_.empty()) return;
    // Expand to whole subtrees.
    std::unordered_set<Guid> doomed(destroy_queue_.begin(), destroy_queue_.end());
    destroy_queue_.clear();
    for (bool grew = true; grew;) {
        grew = false;
        for (const auto& e : scene_.entities) {
            if (e.parent && doomed.contains(*e.parent) && doomed.insert(e.id).second) grew = true;
        }
    }
    for (const auto& e : scene_.entities) {
        if (!doomed.contains(e.id)) continue;
        for (auto& s : systems_) s->entity_destroyed(*this, e);
    }
    // Listeners of or on a destroyed entity go with it.
    std::vector<std::uint64_t> gone;
    for (const auto& [id, l] : listeners_)
        if (doomed.contains(l.owner) || (l.emitter && doomed.contains(*l.emitter))) gone.push_back(id);
    for (const auto id : gone) unlisten(id);
    // UI documents of a destroyed entity close with it.
    for (auto it = ui_owners_.begin(); it != ui_owners_.end();) {
        if (doomed.contains(it->second)) {
            if (ui_documents_) ui_documents_->close(it->first);
            it = ui_owners_.erase(it);
        } else {
            ++it;
        }
    }
    if (ui_documents_)
        for (const Guid& id : doomed) ui_documents_->entity_destroyed(id);
    std::erase_if(scene_.entities, [&](const scene::Entity& e) { return doomed.contains(e.id); });
    for (const Guid& id : doomed) started_.erase(id);
    reindex();
}

void World::frame(double dt, const InputState& input) {
    real_dt_ = std::clamp(dt, 0.0, max_dt);
    dt = paused_ ? 0.0 : real_dt_ * time_scale_;  // the game's clock (gameplay foundations, part 2)
    render_poses_.clear();
    // Paused: the HUD the paused scripts drew last frame stays (they don't run to draw it again); the scripts that run
    // while paused draw over it afresh.
    if (paused_) {
        if (frozen_ui_.empty())
            for (const auto& c : ui_)
                if (!c.runs_while_paused) frozen_ui_.push_back(c);
        ui_ = frozen_ui_;
    } else {
        frozen_ui_.clear();
        ui_.clear();
    }
    input_.begin_frame(input);
    // A saved level coming back (part 7b): its entities first (destroyed ones gone at once), then the new ones start
    // like any spawned entity, then bodies' motion and scripts' state, all before anything runs this frame.
    // A change of level (part 8): a fade's step, or the swap itself, which may bring a level's memory back (below).
    step_scene_change();
    asset::Json restoring = std::exchange(pending_restore_, nullptr);
    if (!restoring.is_null()) {
        persist::restore_entities(*this, restoring);
        flush_destroyed();
    }
    start_new_entities();
    if (!restoring.is_null()) persist::restore_motion_and_state(*this, restoring, pending_restore_version_);
    arrive();  // after a swap: players to the spawn point, "scene_changed" (the new level's scripts have started)
    follow_focus();  // the moving origin (9A part 2c): before anything moves this frame
    // Messages queued since last frame (UI events): before anything runs, so scripts see them this frame.
    for (auto& q : std::exchange(queued_, {})) emit(q.emitter, q.name, q.data);
    // Gamepads plugged in or out (part 6e): game-wide messages {player, name}.
    for (const int p : input_.pads_connected())
        emit(std::nullopt, "pad_connected", {{"player", p}, {"name", input_.state().pads[static_cast<std::size_t>(p - 1)].name}});
    for (const int p : input_.pads_disconnected()) emit(std::nullopt, "pad_disconnected", {{"player", p}});
    for (auto& s : systems_) s->update(*this, dt);
    // A script paused, unpaused or changed the time scale just now: the rest of the frame (physics, late update, the
    // clock) already goes by it, so a pause freezes the world at once, not a physics step later.
    dt = paused_ ? 0.0 : real_dt_ * time_scale_;
    tweens_.step(*this, dt, real_dt_);

    accumulator_ += dt;
    int steps = 0;
    while (accumulator_ >= fixed_dt && steps < max_fixed_steps) {
        for (auto& s : systems_) s->fixed_update(*this, fixed_dt);
        accumulator_ -= fixed_dt;
        ++steps;
        ++fixed_steps_;
    }
    if (steps == max_fixed_steps && accumulator_ >= fixed_dt) accumulator_ = 0.0;  // too slow: drop, don't spiral

    emit_events_as_messages();
    for (auto& s : systems_) s->late_update(*this, dt);
    // The fade of a change of level, over everything the scripts drew (the game UI's pages still draw above it: a
    // loading page shows on the black).
    if (fade_alpha_ > 0.0f) {
        UiCommand black;
        black.kind = UiCommand::Kind::Rect;
        black.anchor = UiAnchor::Center;
        black.size = {100000.0f, kUiHeight * 2.0f};
        black.color = {0.0f, 0.0f, 0.0f, fade_alpha_};
        black.runs_while_paused = true;
        ui_.push_back(black);
    }
    events_.clear();
    flush_destroyed();
    time_ += dt;
    real_time_ += real_dt_;
    ++frames_;
}

} // namespace noor::runtime
