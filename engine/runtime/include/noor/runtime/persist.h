#pragma once
// Saved levels (gameplay foundations, part 7b): the `persist` component.
//
// An entity with "persist": {} is saved with the game, and so is everything under it: a picked-up coin stays picked up,
// a crate stays where it was pushed, an enemy spawned while playing comes back, a door's script remembers it's open.
//
//   "persist": {}                                   everything about it: transform, tags, components, motion, script
//   "persist": {"components": ["light", "sprite"]}  only these components are put back on it and the entities under
//                                                   it that still exist (entities that come back get all theirs)
//
// noor.save (part 7a) captures them into the save's "world"; noor.load brings them back at the start of the next frame,
// if the save is of the scene being played:
//   1. persisted entities that weren't there when the game was saved are destroyed (the coin that was picked up);
//   2. saved entities that are there are set back as they were: name, layer, tags, parent, transform, components;
//   3. saved entities that aren't there are made again, with the same ids (the enemy spawned while playing);
//   4. the spawn counter is set back too, so what's spawned next gets the same ids it got the first time;
//   then, after the new entities have started (their scripts' on_start), bodies get their motion back (teleported to
//   where they were, velocities as they were) and scripts their own state: on_load(state, version) gets what
//   on_save() returned when the game was saved (C#: OnSave / OnLoad).
//
// Generated content (9B-9E) follows the same rule (ADR-039 to come): what can be made again isn't saved, only what
// changed, and only if it's marked to persist.

#include "noor/asset/json.h"

#include <optional>
#include <string>

namespace noor::runtime {
class World;
}

namespace noor::runtime::persist {

// Every persisted entity (and everything under each), in scene order, with its motion and script state:
//   {"scene": "<scene id>", "path": "Scenes/...", "spawned": n,
//    "entities": [{"entity": {scene format}, "motion"?: {...}, "state"?: ...}],
//    "rooms": [{the room entity, scene format}]}   (part 8b: rooms are put back from their scenes, then what persists)
// Null if nothing in the world persists. `leaving` (part 8: a change of level remembers the level left): kept entities
// (the keep component) are left out, they travel; and an empty capture is still one (everything persisted is gone).
[[nodiscard]] asset::Json capture(World& w, bool leaving = false);

// Why a captured world can't be restored in `w` (another scene, a damaged capture), or nothing.
[[nodiscard]] std::optional<std::string> restore_problem(const World& w, const asset::Json& captured);

// The two halves of a restore, called by the World at the start of a frame (World::restore schedules it): the
// entities before the frame's new entities start, then motion and scripts after.
void restore_entities(World& w, const asset::Json& captured);
void restore_motion_and_state(World& w, const asset::Json& captured, int version);

} // namespace noor::runtime::persist
