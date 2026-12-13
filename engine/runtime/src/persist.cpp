#include "noor/runtime/persist.h"

#include "noor/foundation/log.h"
#include "noor/runtime/world.h"
#include "noor/scene/scene.h"

#include <format>
#include <unordered_map>
#include <unordered_set>

namespace noor::runtime::persist {

using asset::Json;

namespace {

// The entities that persist in the world now: each with a persist component, and everything under one. Scene order
// (parents before children), so a parent is always in the set before its children are looked at.
std::vector<const scene::Entity*> persisted(World& w, bool without_kept = false) {
    std::vector<const scene::Entity*> out;
    std::unordered_set<Guid> in, kept;
    for (const auto& e : w.scene().entities) {
        if (e.has("keep") || (e.parent && kept.contains(*e.parent))) {
            kept.insert(e.id);
            if (without_kept) continue;
        }
        if (e.has("persist") || (e.parent && in.contains(*e.parent))) {
            if (w.being_destroyed(e.id)) continue;  // picked up this frame: gone, as far as a save is concerned
            in.insert(e.id);
            out.push_back(&e);
        }
    }
    return out;
}

// Calls a script function by its Lua name or its C# name (on_save / OnSave).
std::optional<Json> call_script(World& w, const Guid& e, std::string_view lua, std::string_view csharp, const Json& args) {
    if (auto r = w.invoke(e, lua, args)) return r;
    return w.invoke(e, csharp, args);
}

// The components a restore may put back on an entity that's still there: all (nullopt), or the ones its nearest
// persist component (its own or an ancestor's, as saved) lists.
std::optional<std::unordered_set<std::string>> restorable(const Json& entity, const std::unordered_map<std::string, const Json*>& saved) {
    for (const Json* e = &entity; e;) {
        const auto& c = (*e)["components"];
        if (c.is_object() && c.contains("persist")) {
            const auto& p = c["persist"];
            if (!p.is_object() || !p.contains("components") || !p["components"].is_array()) return std::nullopt;
            std::unordered_set<std::string> names{"persist"};
            for (const auto& n : p["components"])
                if (n.is_string()) names.insert(n.get<std::string>());
            return names;
        }
        const auto& parent = (*e)["parent"];
        const auto it = parent.is_string() ? saved.find(parent.get<std::string>()) : saved.end();
        e = it == saved.end() ? nullptr : it->second;
    }
    return std::nullopt;
}

} // namespace

// The rooms in the level now (part 8b): saved by which scene and where, their contents made again from it.
Json rooms_of(World& w, bool without_kept) {
    Json rooms = Json::array();
    std::unordered_set<Guid> kept;
    for (const auto& e : w.scene().entities) {
        if (e.has("keep") || (e.parent && kept.contains(*e.parent))) {
            kept.insert(e.id);
            if (without_kept) continue;
        }
        if (e.has("room") && !w.being_destroyed(e.id)) rooms.push_back(scene::entity_to_json(e, w.origin()));
    }
    return rooms;
}

Json capture(World& w, bool leaving) {
    const auto list = persisted(w, leaving);
    Json rooms = rooms_of(w, leaving);
    if (list.empty() && rooms.empty() && !leaving) return nullptr;
    // Copies first: scripts' on_save may do anything, even spawn (the list points into the scene).
    std::vector<scene::Entity> copies;
    copies.reserve(list.size());
    for (const auto* e : list) copies.push_back(*e);
    Json entities = Json::array();
    for (const auto& e : copies) {
        Json record{{"entity", scene::entity_to_json(e, w.origin())}};  // absolute positions (ADR-013)
        if (Json m = w.motion(e.id); !m.is_null()) record["motion"] = std::move(m);
        if (auto state = call_script(w, e.id, "on_save", "OnSave", Json::array()); state && !state->is_null())
            record["state"] = std::move(*state);
        entities.push_back(std::move(record));
    }
    return Json{{"scene", w.scene().id.to_string()}, {"path", w.scene_path()}, {"spawned", w.spawned_count()},
                {"entities", std::move(entities)}, {"rooms", std::move(rooms)}};
}

std::optional<std::string> restore_problem(const World& w, const Json& captured) {
    if (!captured.is_object() || !captured.contains("entities") || !captured["entities"].is_array() || !captured.contains("scene"))
        return std::string("the save's level is damaged (no entities)");
    if (!captured["scene"].is_string()) return std::string("the save's level is damaged (no scene)");
    const auto scene = Guid::parse(captured["scene"].get<std::string>());
    if (!scene) return std::string("the save's level is damaged (no scene)");
    if (*scene != w.scene().id)
        return std::format("the save's level is of another scene ({}): load that scene first", scene->to_string());
    for (const auto& r : captured["entities"])
        if (!r.is_object() || !r.contains("entity") || !r["entity"].is_object())
            return std::string("the save's level is damaged (an entity without its data)");
    return std::nullopt;
}

void restore_entities(World& w, const Json& captured) {
    if (auto why = restore_problem(w, captured)) {
        NOOR_LOG_WARN("Save", "Not restored: {}", *why);
        return;
    }
    const auto& records = captured["entities"];
    std::unordered_map<std::string, const Json*> saved;
    for (const auto& r : records) saved[r["entity"].value("id", std::string())] = &r["entity"];

    // 0. Rooms (part 8b): the ones there then are there again (made from their scenes), the ones added since go. Before
    // the rest, so what persists inside a room is found where the save expects it.
    if (captured.contains("rooms") && captured["rooms"].is_array()) {
        std::unordered_set<Guid> saved_rooms;
        for (const auto& r : captured["rooms"]) {
            auto room = scene::entity_from_json(r, "save", w.origin());
            if (!room) continue;
            saved_rooms.insert(room->id);
            if (auto* have = w.find(room->id)) {
                have->transform = room->transform;
                continue;
            }
            const std::string path = room->components.contains("room") ? room->components["room"].value("scene", std::string()) : std::string();
            auto made = w.add_scene(path, room->transform.position, room->transform.rotation, room->parent, room->id);
            if (!made) {
                NOOR_LOG_WARN("Save", "room '{}': {}", room->name, made.error().describe());
                continue;
            }
            if (auto* e = w.find(*made)) e->transform = room->transform;  // its scale too, exactly
        }
        std::unordered_set<Guid> kept;
        std::vector<Guid> gone;
        for (const auto& e : w.scene().entities) {
            if (e.has("keep") || (e.parent && kept.contains(*e.parent))) {
                kept.insert(e.id);
                continue;
            }
            if (e.has("room") && !saved_rooms.contains(e.id)) gone.push_back(e.id);
        }
        for (const auto& id : gone) w.destroy(id);
    }

    // 1. What persists now but didn't then: gone (the frame flushes it before anything starts). Kept entities (part 8)
    // are the player's, not the level's: a level's memory never removes them.
    for (const auto* e : persisted(w, /*without_kept=*/true))
        if (!saved.contains(e->id.to_string())) w.destroy(e->id);

    // 2, 3. What was saved: set back, or made again.
    for (const auto& r : records) {
        auto parsed = scene::entity_from_json(r["entity"], "save", w.origin());
        if (!parsed) {
            NOOR_LOG_WARN("Save", "{}", parsed.error().describe());
            continue;
        }
        scene::Entity& want = *parsed;
        if (want.parent && !w.find(*want.parent)) {
            NOOR_LOG_WARN("Save", "'{}': its parent isn't in the level any more; it comes back without one", want.name);
            want.parent.reset();
        }
        scene::Entity* have = w.find(want.id);
        if (!have) {
            w.spawn(std::move(want));
            continue;
        }
        have->name = want.name;
        have->layer = want.layer;
        have->tags = want.tags;
        have->parent = want.parent;
        have->transform = want.transform;
        if (const auto only = restorable(r["entity"], saved)) {
            for (const auto& name : *only) {
                if (want.components.contains(name)) have->components[name] = want.components[name];
                else have->components.erase(name);
            }
        } else if (have->components != want.components) {
            have->components = std::move(want.components);
        }
    }
    // 4. What's spawned next gets the ids it got the first time.
    if (captured.contains("spawned") && captured["spawned"].is_number_unsigned())
        w.set_spawned_count(captured["spawned"].get<std::uint64_t>());
}

void restore_motion_and_state(World& w, const Json& captured, int version) {
    if (restore_problem(w, captured)) return;
    for (const auto& r : captured["entities"]) {
        const auto id = Guid::parse(r["entity"].value("id", std::string()));
        if (!id || !w.find(*id)) continue;
        if (r.contains("motion")) w.set_motion(*id, r["motion"]);
    }
    // Scripts last, so each one's on_load finds every body where it was saved.
    for (const auto& r : captured["entities"]) {
        if (!r.contains("state")) continue;
        const auto id = Guid::parse(r["entity"].value("id", std::string()));
        if (id && w.find(*id)) (void)call_script(w, *id, "on_load", "OnLoad", Json::array({r["state"], version}));
    }
}

} // namespace noor::runtime::persist
