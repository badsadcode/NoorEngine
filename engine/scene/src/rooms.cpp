// Rooms: another scene's entities under one entity (rooms.h).
#include "noor/scene/rooms.h"

#include <algorithm>
#include <format>
#include <unordered_map>
#include <unordered_set>

namespace noor::scene {

std::string room_scene(const Entity& e) {
    if (!e.has("room")) return {};
    const auto& c = e.components.at("room");
    return c.is_object() ? c.value("scene", std::string()) : std::string();
}

namespace {

void collect(const Entity& room, const SceneSource& load, std::vector<std::string>& problems, int depth,
             std::vector<std::string>& chain, std::vector<Entity>& out) {
    const std::string path = room_scene(room);
    if (path.empty()) {
        problems.push_back(std::format("room '{}': no scene (its room component needs \"scene\")", room.name));
        return;
    }
    if (depth >= kMaxRoomDepth) {
        problems.push_back(std::format("room '{}': rooms inside rooms go {} deep at most", room.name, kMaxRoomDepth));
        return;
    }
    if (std::ranges::find(chain, path) != chain.end()) {
        problems.push_back(std::format("room '{}': {} would contain itself", room.name, path));
        return;
    }
    auto loaded = load(path);
    if (!loaded) {
        problems.push_back(std::format("room '{}': {}", room.name, loaded.error().describe()));
        return;
    }
    chain.push_back(path);
    std::unordered_map<Guid, Guid> ids;
    for (const auto& e : loaded->entities) ids[e.id] = Guid::derive(room.id, e.id);
    for (auto& e : loaded->entities) {
        Entity made = std::move(e);
        const Guid original = made.id;
        made.id = ids.at(original);
        made.parent = made.parent && ids.contains(*made.parent) ? ids.at(*made.parent) : room.id;
        made.components.erase("keep");  // a room's things belong to the level it's in
        out.push_back(made);
        if (made.has("room")) collect(made, load, problems, depth + 1, chain, out);
    }
    chain.pop_back();
}

} // namespace

std::vector<Entity> room_contents(const Entity& room, const SceneSource& load, std::vector<std::string>& problems, int depth) {
    std::vector<Entity> out;
    std::vector<std::string> chain;
    collect(room, load, problems, depth, chain, out);
    return out;
}

std::vector<std::string> expand_rooms(Scene& scene, const SceneSource& load) {
    std::vector<std::string> problems;
    std::vector<Entity> out;
    out.reserve(scene.entities.size());
    for (auto& e : scene.entities) {
        const bool room = e.has("room");
        out.push_back(std::move(e));
        if (room) {
            auto contents = room_contents(out.back(), load, problems);
            for (auto& c : contents) out.push_back(std::move(c));
        }
    }
    scene.entities = std::move(out);
    return problems;
}

} // namespace noor::scene
