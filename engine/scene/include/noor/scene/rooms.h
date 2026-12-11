#pragma once
// Rooms (gameplay foundations, part 8b): another scene added into a level, under one entity.
//
// A room is an entity with a `room` component, {"scene": "Scenes/Shop.noorscene"}. Its contents are that scene's
// entities, placed under it: the scene's top entities become the room entity's children, so moving or turning the room
// moves its contents, and destroying it takes them away. Their ids are derived from the room's and their own
// (Guid::derive), so the same scene can be a room twice and every run gives the same ids. A room's scene may have
// rooms of its own (up to 8 deep; a scene that contains itself is refused).
//
// Rooms are placed in a level in the editor (Inspector ▸ Add component ▸ Room), or added while playing
// (noor.add_scene). Their contents are never saved in the level's file: they're made from the room's scene each time.

#include "noor/scene/scene.h"

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace noor::scene {

// A scene by its project path, with its prefabs expanded (the host's loader).
using SceneSource = std::function<Result<Scene>(std::string_view path)>;

inline constexpr int kMaxRoomDepth = 8;

// The room's scene path, or empty if `e` isn't a room.
[[nodiscard]] std::string room_scene(const Entity& e);

// The entities a room holds, in scene order (parents first), ready to add after it: ids derived, top entities under
// the room, rooms inside it filled too. Problems (a scene that won't load, a room inside itself) go to `problems`;
// what could be made is returned.
[[nodiscard]] std::vector<Entity> room_contents(const Entity& room, const SceneSource& load, std::vector<std::string>& problems,
                                                int depth = 0);

// Fills every room in a scene as loaded from its file (a level's rooms, as the editor shows them or a game starts
// them; a scene file never holds a room's contents). Returns the problems.
std::vector<std::string> expand_rooms(Scene& scene, const SceneSource& load);

} // namespace noor::scene
