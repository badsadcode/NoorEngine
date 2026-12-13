#pragma once
// The scripting API (ADR-027): everything a script may do to the world, in one place.
// Lua (engine/scripting) binds these functions; C# (Milestone 4, part 4) wraps the same list as
// noor_rt_* C functions. A feature exists for scripts once it exists here, for both languages.
//
// Conventions: positions in metres, angles in degrees, Euler angles as the editor shows them
// (pitch X, yaw Y, roll Z; q = yaw * pitch * roll). Transforms are local (relative to the parent)
// unless a function says "world". Functions taking an entity id do nothing / return nothing for
// ids that no longer exist (an entity may be destroyed while a script still holds it).

#include "noor/runtime/world.h"

#include <optional>
#include <string>
#include <string_view>

namespace noor::runtime::api {

// ---- Entities ----
[[nodiscard]] bool exists(World& w, const Guid& e);
[[nodiscard]] std::optional<std::string> name(World& w, const Guid& e);
[[nodiscard]] std::optional<Guid> find(World& w, std::string_view name);  // first match
[[nodiscard]] std::optional<Guid> parent(World& w, const Guid& e);
[[nodiscard]] std::optional<Guid> child(World& w, const Guid& e, std::string_view name);  // first direct child
// The first entity of that name anywhere below e (a model's bone, 8C part 4: attach props to it, read where it is).
[[nodiscard]] std::optional<Guid> bone(World& w, const Guid& e, std::string_view name);
void destroy(World& w, const Guid& e);  // at the end of the frame, with its children

// ---- Spawning (gameplay foundations, part 1) ----
// A new instance of a prefab (its asset id, or its path like "Assets/Bullet.noorprefab") at `position`, turned by
// `rotation` (world, or local to `parent` if given). Returns the prefab's root entity (the bullet itself: destroying it
// takes everything spawned with it); its entities start next frame, like everything spawned (scripts' on_start, bodies,
// sprites, sounds). Ids are deterministic. Nothing if the prefab can't be found or is empty.
[[nodiscard]] std::optional<Guid> spawn(World& w, std::string_view prefab, math::Vec3 position, math::Quat rotation = {},
                                        std::optional<Guid> parent = std::nullopt);
// Moves an entity at once, without physics in between: a character or body via the physics system (its velocity and
// jump state reset), anything else by its transform. `rotation`: keep the current one if not given.
bool teleport(World& w, const Guid& e, math::Vec3 position, std::optional<math::Quat> rotation = std::nullopt);

// ---- Tweens (gameplay foundations, part 4; runtime/tween.h) ----
// A tween of the entity's property to `to` over `seconds`: its id, or why not.
[[nodiscard]] std::variant<std::uint64_t, std::string> tween(World& w, const Guid& e, std::string_view property, const asset::Json& to,
                                                             double seconds, std::string_view ease = "linear", TweenOptions options = {});
void tween_cancel(World& w, std::uint64_t id);
[[nodiscard]] bool tween_active(World& w, std::uint64_t id);

// ---- Timelines (gameplay foundations, part 5; game/timeline.h plays them) ----
// Plays the entity's animation_player timeline `name` from its start (false: no player or no such timeline); stops it;
// what it's playing.
bool play_timeline(World& w, const Guid& e, std::string_view name, float speed = 1.0f);
void stop_timeline(World& w, const Guid& e);
[[nodiscard]] std::optional<std::string> current_timeline(World& w, const Guid& e);

// ---- Groups: entity tags (gameplay foundations, part 1; Godot's groups) ----
[[nodiscard]] bool has_tag(World& w, const Guid& e, std::string_view tag);
void add_tag(World& w, const Guid& e, std::string_view tag);
void remove_tag(World& w, const Guid& e, std::string_view tag);
[[nodiscard]] std::vector<Guid> find_all(World& w, std::string_view tag);  // in scene order

// ---- Transform (local) ----
[[nodiscard]] std::optional<math::Vec3> position(World& w, const Guid& e);
void set_position(World& w, const Guid& e, math::Vec3 p);
void translate(World& w, const Guid& e, math::Vec3 delta, bool in_own_space);  // own space: along the entity's axes
[[nodiscard]] std::optional<math::Vec3> euler(World& w, const Guid& e);
void set_euler(World& w, const Guid& e, math::Vec3 degrees);
void rotate(World& w, const Guid& e, math::Vec3 axis, float degrees);  // about an axis in parent space
[[nodiscard]] std::optional<math::Vec3> scale(World& w, const Guid& e);
void set_scale(World& w, const Guid& e, math::Vec3 s);

// ---- World space ----
[[nodiscard]] std::optional<math::Mat4> world_matrix(World& w, const Guid& e);
[[nodiscard]] std::optional<math::Quat> world_rotation(World& w, const Guid& e);
// Sets the entity's local transform so that its world position/rotation become these.
void set_world_pose(World& w, const Guid& e, math::Vec3 position, math::Quat rotation);

// ---- Directions (world space) ----
[[nodiscard]] std::optional<math::Vec3> world_position(World& w, const Guid& e);
[[nodiscard]] std::optional<math::Vec3> forward(World& w, const Guid& e);  // the entity's -Z
[[nodiscard]] std::optional<math::Vec3> right(World& w, const Guid& e);    // +X
[[nodiscard]] std::optional<math::Vec3> up(World& w, const Guid& e);       // +Y

// ---- Components (JSON data) ----
[[nodiscard]] const asset::Json* component(World& w, const Guid& e, std::string_view type);
void set_component(World& w, const Guid& e, std::string_view type, asset::Json value);  // null removes

// ---- Tilemaps (2D part 4): a `tilemap` component's cells, (0, 0) its bottom-left ----
// The tile at (x, y): -1 if empty or outside; nullopt if the entity has no tilemap.
[[nodiscard]] std::optional<std::int32_t> tile(World& w, const Guid& e, int x, int y);
// Sets (x, y) (-1 empties it); false outside the map or without a tilemap. Drawing and collision follow at once.
bool set_tile(World& w, const Guid& e, int x, int y, std::int32_t tile);

// ---- Animations: sprites (Milestone 8B, part 6) and skeletal animators (8C, part 2) ----
// They work on the entity's "animator" component (a model's clips), or else its "sprite" (a sheet's animations); both
// keep the same fields. An animator running a controller: play goes to a state of its base layer, speed and stop scale
// its time, and current_animation is its base layer's state. Plays an animation from its start at `speed` ("animation", "started" and "speed"); a
// non-looping one sends on_animation_end(name) when it has finished. False if the entity has neither component.
bool play_animation(World& w, const Guid& e, std::string_view animation, float speed = 1.0f);
void stop_animation(World& w, const Guid& e);                // freezes it where it is
void set_animation_speed(World& w, const Guid& e, float speed);  // from here on, without jumping (0 freezes it)
[[nodiscard]] std::optional<std::string> current_animation(World& w, const Guid& e);  // what it's playing (or showing)
// Part 3: from what's playing to `animation` over `seconds` (a sprite just plays it). With a controller, `animation`
// is a state of its base layer, as for play_animation.
bool cross_fade(World& w, const Guid& e, std::string_view animation, float seconds, float speed = 1.0f);
// A controller's parameter (a number, or a bool: triggers are bools a transition resets). False without an animator.
bool set_animation_parameter(World& w, const Guid& e, std::string_view name, const asset::Json& value);

// ---- Effects (Milestone 8B, part 6) ----
// `count` particles from the entity's emitter at the next fixed step. False if nothing handles emitters.
// (An emitter's settings are changed with set_component: its particles carry on.)
bool emitter_burst(World& w, const Guid& e, int count);

// ---- Input, time ----
// `player` 1 to 4 (part 6e): 1 is the keyboard, mouse and first pad; 2 to 4 the other pads.
[[nodiscard]] bool input_down(World& w, std::string_view action, int player = 1);
[[nodiscard]] bool input_pressed(World& w, std::string_view action, int player = 1);
[[nodiscard]] bool input_released(World& w, std::string_view action, int player = 1);
[[nodiscard]] float input_axis(World& w, std::string_view axis, int player = 1);
// Gamepads and rebinding (part 6e), Lua's and C#'s alike, as one request:
//   {"op": "pads"}                               -> [{"player", "name", "connected"}] (the four players' pads)
//   {"op": "bindings", "name"}                   -> ["Space", "Pad.South"]  (an action, or an axis side: "move_x+")
//   {"op": "rebind", "name", "old"?, "new"?}     -> the bindings now: replaces old with new (no old: adds new; no new:
//                                                   removes old); a binding taken from another action moves here
//   {"op": "reset", "name"?}                     -> the game's own bindings back (for one name, or all)
//   {"op": "save"}                               -> the player's changes written to their settings (read at the next start)
//   {"op": "last_pressed", "player"?}            -> what was pressed this frame ("J", "Pad.North"...), or null
[[nodiscard]] std::variant<asset::Json, std::string> input(World& w, const asset::Json& request);
[[nodiscard]] double time(World& w);

// ---- Saving and loading (gameplay foundations, part 7a; saves.h) ----
// Saved games and the player's settings, Lua's and C#'s alike, as one request:
//   {"op": "save", "slot", "data", "version"?}  -> true         (version: the game's data version, 1 if not given)
//   {"op": "load", "slot", "restore"?}         -> {"data", "info"}, or null if there's no such save; the level's persisted
//                                                  entities (part 7b, persist.h) come back at the start of the next frame,
//                                                  unless "restore" is false (info.restored says whether they will)
//   {"op": "list"}                              -> [info...], newest first
//   {"op": "delete", "slot"}                    -> true if there was a save
//   {"op": "settings"}                          -> the player's settings (an object, empty at first)
//   {"op": "save_settings", "settings"}         -> true
// info: {"slot", "game", "version", "saved" (ISO 8601 UTC), "from_backup" (the save was broken: the one before it)};
// a load's also "restored", and "level_problem" when the level couldn't come back (a save of another scene).
// A slot name that isn't allowed, a broken save without a backup, a disk that refuses: the reason.
[[nodiscard]] std::variant<asset::Json, std::string> saves(World& w, const asset::Json& request);

// ---- Navigation (gameplay foundations, part 9) ----
// Where things can walk, on the level's navmesh (an entity with a `navmesh` component bakes it), Lua's and C#'s alike:
//   {"op": "path", "from", "to", "reach"?}  -> {"points": [[x, y, z]...], "complete"} (complete false: the goal can't be
//                                             reached; the points end as near as they get), or null if an end is nowhere
//                                             near the navmesh
//   {"op": "closest", "point", "reach"?}    -> [x, y, z], the nearest point on the navmesh, or null
//   {"op": "info"}                          -> {"tiles", "polygons", "baked_ms", "cooked"}
// Agents (part 9b; an entity with a nav_agent component):
//   {"op": "move", "entity", "to"}          -> true: it walks there by itself; false: nowhere near the navmesh
//   {"op": "stop", "entity"}
//   {"op": "agent", "entity"}               -> {"state": idle / moving / arrived / unreachable / blocked, "velocity", "link"}
// Messages from the agent's entity: "arrived", "unreachable", "blocked" ({position}), "nav_link" ({kind, id}).
// Grid paths (part 9c; no navmesh needed: game/navigation.h says how tiles count):
//   {"op": "grid_path", "map": <entity> or [ground, layers...], "from", "to" (or "from_cell", "to_cell": [x, y]),
//    "diagonal"?}                          -> {"cells": [[x, y]...], "points": [[x, y, z]...], "cost", "complete"}, or
//                                             null if "from" can't be walked on
// No navmesh in this level (for the others): the reason.
[[nodiscard]] std::variant<asset::Json, std::string> navigation(World& w, const asset::Json& request);

// ---- The world's origin (9A part 2b, ADR-013) ----
// Entities' positions are floats measured from the world's origin, which is (0, 0, 0) unless the level is far from the
// world's start (later: it moves with the player). Absolute positions are doubles:
//   {"op": "origin"}                        -> [x, y, z]
//   {"op": "absolute", "entity"}            -> [x, y, z], the entity's absolute position, or null if there's no such entity
//   {"op": "to_local", "position": [x, y, z]}    -> [x, y, z], an absolute position as the floats measure it
//   {"op": "to_absolute", "position": [x, y, z]} -> [x, y, z], a float position as an absolute one
[[nodiscard]] std::variant<asset::Json, std::string> world(World& w, const asset::Json& request);

// ---- Levels (gameplay foundations, part 8; World::change_scene) ----
//   {"op": "change", "path", "fade"?, "loading"?, "spawn"?}  -> true (the change happens over the next frames)
//   {"op": "current"}                                      -> {"path", "name", "changing"}
//   {"op": "add", "path", "position"?, "euler"?, "parent"?} -> {"entity"}: a room (part 8b; World::add_scene)
// No such scene, already changing: the reason.
[[nodiscard]] std::variant<asset::Json, std::string> levels(World& w, const asset::Json& request);
void capture_mouse(World& w, bool capture);
[[nodiscard]] bool mouse_captured(World& w);

// ---- Water (Milestone 8D, part 2) ----
// The water surface's height (world y) at world (x, z) now, waves included; nothing where there's no water.
[[nodiscard]] std::optional<float> water_height(World& w, float x, float z);
// Its normal there (up, tilted by the waves).
[[nodiscard]] std::optional<math::Vec3> water_normal(World& w, float x, float z);

// ---- HUD (UI units: the screen is 720 tall; see UiCommand) ----
// "top_left", "top", "top_right", "left", "center", "right", "bottom_left", "bottom", "bottom_right".
[[nodiscard]] std::optional<UiAnchor> parse_anchor(std::string_view name);
// "#RRGGBB" or "#RRGGBBAA" (sRGB, as colour pickers show it) -> linear RGBA.
[[nodiscard]] std::optional<math::Vec4> parse_color(std::string_view hex);
void ui_text(World& w, std::string text, math::Vec2 position, float size, math::Vec4 color, UiAnchor anchor);
void ui_rect(World& w, math::Vec2 position, math::Vec2 size, math::Vec4 color, UiAnchor anchor);

// ---- Game UI documents (gameplay foundations part 6b; ui_documents.h) ----
// Every UI operation scripts have, Lua's and C#'s alike, as one request: {"op": ..., ...}. `caller` is the script's
// entity (a document it opens belongs to it). Returns the result (null when there's none to give) or why not.
//   {"op": "open", "path"}                  -> {"document": n, "emitter": "<guid>"}   (opened and shown)
//   {"op": "find", "path"}                  -> the same, for one already open, or null
//   {"op": "close" | "show" | "hide", "document"}
//   {"op": "visible", "document"}           -> true / false
//   {"op": "set_text" | "set_rml", "document", "element", "text"}
//   {"op": "set_class", "document", "element", "name", "on"}
//   {"op": "set_attribute", "document", "element", "name", "value"}   (null value: removed)
//   {"op": "set_style", "document", "element", "property", "value"}
//   {"op": "value", "document", "element"}  -> the value
//   {"op": "set_value", "document", "element", "value"}
//   {"op": "focus" | "click", "document", "element"}
// An element that isn't there is an error naming it (a typo shouldn't pass in silence).
[[nodiscard]] std::variant<asset::Json, std::string> ui(World& w, const Guid& caller, const asset::Json& request);

// ---- Euler helpers (shared with the editor's convention) ----
[[nodiscard]] math::Quat quat_from_euler(math::Vec3 degrees);
[[nodiscard]] math::Vec3 euler_from_quat(math::Quat q);

} // namespace noor::runtime::api
