#pragma once
// A running scene (ADR-027). Hosts call frame(dt, input) once per frame; the World runs its systems
// in a fixed order:
//
//   input -> start (entities new since last frame) -> update(dt)
//         -> fixed_update(fixed_dt) x N (60 Hz accumulator, N <= max_fixed_steps)
//         -> late_update(dt) -> destroy queued entities
//
// Systems (behaviours, scripts, physics, audio...) plug in without the World knowing them.

#include "noor/runtime/input.h"
#include "noor/runtime/tween.h"
#include "noor/runtime/ui_documents.h"
#include "noor/scene/scene.h"


namespace noor::scene {
struct Prefab;
}

#include <cstdint>
#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <optional>
#include <string_view>
#include <utility>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>

namespace noor::runtime {

class World;

// Something that happened this frame, for scripts (collisions and triggers from physics, a sprite animation that
// ended, ...). Events are cleared at the end of each frame, after late_update.
struct Event {
    enum class Kind : std::uint8_t { CollisionEnter, CollisionExit, TriggerEnter, TriggerExit, AnimationEnd, AnimationEvent, Water };
    Kind kind;
    Guid entity;       // the entity the event is for
    Guid other;        // the other entity involved (AnimationEnd, AnimationEvent, Water: the entity itself)
    std::string name;  // AnimationEnd: the animation; AnimationEvent (8C part 4): the event's name; Water (8D part 5): the
                       // character's new state in the water ("dry", "wading", "swimming", "under")
};

// A HUD element a script draws this frame (noor.ui.* in Lua, Ui.* in C#). Positions and sizes are
// in UI units: the screen is kUiHeight (720) units tall and as many wide as its shape gives, so a
// HUD looks the same at any window size. `anchor` is both the point of the screen the position is
// measured from and the point of the element that goes there (Center: centred on screen centre +
// position; BottomRight with position (-20, -20): 20 units in from the corner). +x right, +y down.
enum class UiAnchor : std::uint8_t { TopLeft, Top, TopRight, Left, Center, Right, BottomLeft, Bottom, BottomRight };
inline constexpr float kUiHeight = 720.0f;
struct UiCommand {
    enum class Kind : std::uint8_t { Rect, Text } kind = Kind::Rect;
    UiAnchor anchor = UiAnchor::TopLeft;
    math::Vec2 position{0, 0};
    math::Vec2 size{0, 0};          // Rect
    float text_size = 24.0f;        // Text: line height
    math::Vec4 color{1, 1, 1, 1};   // linear RGB, straight alpha
    std::string text;               // UTF-8; '\n' starts a new line
    bool runs_while_paused = false; // drawn by a script that runs while paused (gameplay foundations, part 2)
};

class System {
public:
    virtual ~System() = default;
    [[nodiscard]] virtual std::string_view name() const = 0;
    // An entity becomes active (scene start, or spawned last frame). Called once per entity.
    virtual void entity_started(World&, scene::Entity&) {}
    // Script systems start entities after the engine's own systems (physics bodies, sounds...)
    // have prepared them, so a script's on_start can use them.
    [[nodiscard]] virtual bool starts_late() const { return false; }
    // Added to a world (World::add_system): a system offering commands to scripts registers them here.
    virtual void attached(World&) {}
    virtual void update(World&, double /*dt*/) {}
    virtual void fixed_update(World&, double /*fixed_dt*/) {}
    virtual void late_update(World&, double /*dt*/) {}
    // Called before the entity is removed (for each entity of a destroyed subtree).
    virtual void entity_destroyed(World&, const scene::Entity&) {}
    // The world's origin moved by `by` (9A part 2c, ADR-013): everything this system keeps in positions (bodies,
    // particles, caches) moves by -by now, at the start of a frame, before anything updates. Root entities' transforms
    // have already been moved by the World.
    virtual void origin_shifted(World&, math::Vec3 /*by*/) {}
    // The World is shutting down (Stop).
    virtual void shutdown(World&) {}
    // Messages (gameplay foundations, part 3): a message one of this system's listeners waits for (World::listen).
    virtual void deliver(World&, std::uint64_t /*handle*/, const std::optional<Guid>& /*sender*/, std::string_view /*name*/,
                         const asset::Json& /*data*/) {}
    // Calls `function` on the entity's script, if this system runs it: true and its result (null if none), or false.
    virtual bool invoke(World&, const Guid& /*entity*/, std::string_view /*function*/, const asset::Json& /*args*/,
                        asset::Json& /*result*/) {
        return false;
    }
};

class World {
public:
    // A level that starts far from the world's zero (its player, or else its first camera, more than 2,048 m out) gets
    // its origin there, snapped to whole kilometres (1,024 m), so what's near the player is near (0, 0, 0) in floats
    // (ADR-013). Every other scene keeps (0, 0, 0) and nothing changes for it.
    explicit World(scene::Scene scene, InputMap input_map = InputMap::defaults());
    ~World();
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    void add_system(std::unique_ptr<System> system);
    template <class T>
    [[nodiscard]] T* system() const {
        for (const auto& s : systems_)
            if (auto* t = dynamic_cast<T*>(s.get())) return t;
        return nullptr;
    }

    // One frame. dt is capped at max_dt (a stalled frame doesn't explode the simulation).
    void frame(double dt, const InputState& input);

    // ---- State ----
    [[nodiscard]] scene::Scene& scene() noexcept { return scene_; }
    [[nodiscard]] const scene::Scene& scene() const noexcept { return scene_; }
    // Where the entities' float (0, 0, 0) is in the world (ADR-013): the scene's origin.
    [[nodiscard]] const math::DVec3& origin() const noexcept { return scene_.origin; }
    // The moving origin (9A part 2c): at the start of every frame, if the focus (the player: a root entity tagged
    // "player", or else the first camera) is more than kOriginShiftDistance from the origin along X or Z, the origin
    // jumps to the focus's place snapped to kOriginStep (horizontally only: heights stay the world's own); root entities and every system move with it (origin_shifted),
    // and scripts hear the game-wide message "origin_shifted" ({by, origin}). A game that stays near its start never
    // shifts.
    static constexpr double kOriginShiftDistance = scene::kOriginShiftDistance, kOriginStep = scene::kOriginStep;
    void shift_origin(const math::DVec3& by);
    [[nodiscard]] std::uint64_t origin_shifts() const noexcept { return origin_shifts_; }
    // The longest a shift's own work has taken (milliseconds: moving the scene, the tweens and every system; not its log
    // line or the message's delivery). ADR-013's budget: 2 ms.
    [[nodiscard]] double origin_shift_worst_ms() const noexcept { return origin_shift_worst_ms_; }
    [[nodiscard]] const Input& input() const noexcept { return input_; }
    [[nodiscard]] Input& input() noexcept { return input_; }
    // Where players' own bindings are saved (part 6e: rebinding from a settings menu); empty: they can't be saved.
    void set_input_overrides(std::filesystem::path file) { input_overrides_ = std::move(file); }
    [[nodiscard]] const std::filesystem::path& input_overrides() const noexcept { return input_overrides_; }
    // The player's own folder (part 7a): saves/ and settings.json there; empty: nothing can be saved. And the game's
    // name, written into its saves.
    void set_user_dir(std::filesystem::path dir) { user_dir_ = std::move(dir); }
    [[nodiscard]] const std::filesystem::path& user_dir() const noexcept { return user_dir_; }
    void set_game_name(std::string name) { game_name_ = std::move(name); }
    [[nodiscard]] const std::string& game_name() const noexcept { return game_name_; }
    [[nodiscard]] double time() const noexcept { return time_; }           // seconds of game time

    // ---- Pause and time scale (gameplay foundations, part 2) ----
    // Paused, the game's clock stops: systems' update and late_update get dt 0, no fixed steps run, so physics,
    // animations, particles, cameras and game-time timers freeze. Scripts marked "pause": "always" keep running (their
    // hooks get the real dt): pause menus. The time scale stretches the game's clock (0.25: slow motion; physics keeps
    // its fixed step size, taking fewer of them, so it stays deterministic). Changed by a script during update, they
    // apply to the rest of that frame at once (physics, late update, the clock).
    void set_paused(bool paused) noexcept { paused_ = paused; }
    [[nodiscard]] bool paused() const noexcept { return paused_; }
    void set_time_scale(double scale) noexcept { time_scale_ = std::clamp(scale, 0.0, 10.0); }
    [[nodiscard]] double time_scale() const noexcept { return time_scale_; }
    // Seconds that really passed since play started, paused or not, and this frame's real step.
    [[nodiscard]] double real_time() const noexcept { return real_time_; }
    [[nodiscard]] double real_dt() const noexcept { return real_dt_; }
    [[nodiscard]] std::uint64_t frame_count() const noexcept { return frames_; }
    [[nodiscard]] std::uint64_t fixed_step_count() const noexcept { return fixed_steps_; }
    // How far between the last and next fixed step (0..1), for interpolating fixed-step state.
    [[nodiscard]] double fixed_alpha() const noexcept { return accumulator_ / fixed_dt; }

    // ---- HUD ----
    // What scripts drew on the HUD this frame, in order (later on top). Cleared at frame start, so
    // scripts draw every frame they want something shown (immediate mode).
    void ui(UiCommand command) {
        command.runs_while_paused = drawing_while_paused_;
        if (ui_.size() < kMaxUiCommands) ui_.push_back(std::move(command));
    }
    // Script systems say whether the script drawing now runs while paused. While the game is paused, what the paused
    // scripts drew last stays on screen (the score under a pause menu) and the running ones draw over it.
    void set_drawing_while_paused(bool on) noexcept { drawing_while_paused_ = on; }
    [[nodiscard]] const std::vector<UiCommand>& ui_commands() const noexcept { return ui_; }
    static constexpr std::size_t kMaxUiCommands = 20000;  // a runaway loop can't eat the memory

    // ---- Drawing between fixed steps ----
    // Systems that move entities in fixed steps (physics) say where to *draw* them this frame:
    // blended between their last two steps by fixed_alpha(), so motion is smooth whatever the frame
    // rate. Only drawing uses these (World matrices); the simulation and scripts keep the real
    // transforms. Cleared at the start of every frame.
    void set_render_pose(const Guid& id, const math::Mat4& world_matrix) { render_poses_[id] = world_matrix; }
    [[nodiscard]] const std::unordered_map<Guid, math::Mat4>& render_poses() const noexcept { return render_poses_; }

    double fixed_dt = 1.0 / 60.0;
    int max_fixed_steps = 5;
    double max_dt = 0.1;

    // ---- Mouse capture (FPS look) ----
    // Scripts ask; the host decides (it captures on the next frame, and always releases on Escape,
    // focus loss and Stop). input().state().mouse_captured tells what actually happened.
    void request_mouse_capture(bool capture) { mouse_capture_request_ = capture; }
    [[nodiscard]] std::optional<bool> take_mouse_capture_request() { return std::exchange(mouse_capture_request_, std::nullopt); }

    // ---- Events ----
    void post(const Event& event) { events_.push_back(event); }
    [[nodiscard]] const std::vector<Event>& events() const noexcept { return events_; }

    // ---- Commands ----
    // Services systems offer to scripts by name ("emitter.burst", ...), so the script API (which knows the World,
    // not the systems) can reach them. A system registers its commands when attached; a command for a system that
    // isn't there does nothing and returns false.
    using CommandHandler = std::function<void(World&, const Guid& entity, const asset::Json& args)>;
    void handle(std::string name, CommandHandler handler) { commands_[std::move(name)] = std::move(handler); }
    bool command(std::string_view name, const Guid& entity, const asset::Json& args);

    // ---- Water (Milestone 8D, part 2) ----
    // The water surface at world (x, z) now, from whoever keeps the water (game::WaterSystem); nothing without one or
    // where there's no water.
    struct WaterSample {
        float height = 0.0f;  // world y
        math::Vec3 normal{0, 1, 0};
        Guid entity;          // the water body's entity
        math::Vec3 flow{0, 0, 0};  // the water's own velocity there (m/s; a river's current, 8D part 6)
    };
    using WaterQuery = std::function<std::optional<WaterSample>(const World&, float x, float z)>;
    void set_water_query(WaterQuery query) { water_query_ = std::move(query); }
    [[nodiscard]] std::optional<WaterSample> water_at(float x, float z) const {
        return water_query_ ? water_query_(*this, x, z) : std::nullopt;
    }

    // ---- Navigation (gameplay foundations, part 9; game::NavigationSystem answers) ----
    // Questions about where things can walk, as JSON requests (api::navigation lists them): an answer, or why not.
    using NavigationQuery = std::function<std::variant<asset::Json, std::string>(World&, const asset::Json& request)>;
    void set_navigation(NavigationQuery query) { navigation_ = std::move(query); }
    [[nodiscard]] std::variant<asset::Json, std::string> navigation(const asset::Json& request) {
        if (!navigation_) return std::string("navigation isn't available here");
        return navigation_(*this, request);
    }

    // ---- Spawning prefabs (gameplay foundations, part 1) ----
    // The host (game::make_world) says how to find prefabs: by asset id, and an asset path ("Assets/Bullet.noorprefab")
    // to its id. Without them nothing can be spawned.
    using PrefabLookup = std::function<const scene::Prefab*(const Guid&)>;
    using AssetIdLookup = std::function<std::optional<Guid>(std::string_view path)>;
    void set_prefabs(PrefabLookup prefabs, AssetIdLookup asset_ids) {
        prefabs_ = std::move(prefabs);
        asset_ids_ = std::move(asset_ids);
    }
    [[nodiscard]] const scene::Prefab* prefab(const Guid& id) const { return prefabs_ ? prefabs_(id) : nullptr; }
    [[nodiscard]] std::optional<Guid> asset_id(std::string_view path) const { return asset_ids_ ? asset_ids_(path) : std::nullopt; }
    // The id the next spawned instance gets: the same in every run of the same game (the scene's id and a count),
    // so built games stay identical to the bit (a random id would change the order systems meet entities in).
    [[nodiscard]] Guid next_spawn_id();
    // Who moves bodies and characters at once (the physics system, when attached): true if it handled the entity.
    using Teleporter = std::function<bool(World&, const Guid&, math::Vec3, std::optional<math::Quat>)>;
    void set_teleporter(Teleporter t) { teleporter_ = std::move(t); }
    [[nodiscard]] const Teleporter& teleporter() const noexcept { return teleporter_; }

    // ---- Saved levels (gameplay foundations, part 7b; persist.h) ----
    // Bodies' motion for saves, from whoever keeps bodies (physics registers itself): an entity's motion as JSON (null:
    // it has no body or character), and putting it back (the body to the entity's transform, its velocities as saved).
    using MotionGetter = std::function<asset::Json(World&, const Guid&)>;
    using MotionSetter = std::function<void(World&, const Guid&, const asset::Json&)>;
    void set_motion_access(MotionGetter get, MotionSetter set) {
        motion_get_ = std::move(get);
        motion_set_ = std::move(set);
    }
    [[nodiscard]] asset::Json motion(const Guid& e) { return motion_get_ ? motion_get_(*this, e) : asset::Json(nullptr); }
    void set_motion(const Guid& e, const asset::Json& m) {
        if (motion_set_) motion_set_(*this, e, m);
    }
    // A captured world (persist::capture) brought back at the start of the next frame, before anything runs; `version`:
    // the game's data version of the save, given to scripts' on_load. A second call before then replaces the first.
    void restore(asset::Json captured, int version) {
        pending_restore_ = std::move(captured);
        pending_restore_version_ = version;
    }
    // How many entities have been spawned (next_spawn_id's count): saved and set back with a level.
    [[nodiscard]] std::uint64_t spawned_count() const noexcept { return spawned_; }
    void set_spawned_count(std::uint64_t n) noexcept { spawned_ = n; }

    // ---- Levels (gameplay foundations, part 8; levels.cpp) ----
    // A change of level happens inside this World: its systems (scripts, physics, sound, UI) stay, the level's entities
    // go and the new level's come. Entities with a `keep` component (and everything under them) stay through it, their
    // scripts and all (Godot's autoload). Over the frames after change_scene: a fade to black (`fade` seconds, real
    // time, so it runs while paused), a frame of the `loading` UI page, the swap at the start of a frame, the fade back.
    // The swap: the level left remembers its persisted entities (level_memory: coming back finds them as they were
    // left), everything not kept goes, the new level's entities come (one whose id is a kept entity's, or with `keep`
    // and a kept entity's name, isn't made: the Player you brought wins over the level's own), the new level's memory
    // (or a save's level) comes back, kept entities tagged "player" go to the spawn point (an entity of that name), and
    // the game-wide message "scene_changed" {path, from, spawn} is sent once the new entities have started.
    struct SceneChange {
        std::string path;           // "Scenes/Cave.noorscene"
        double fade = 0.0;          // seconds to black, and as many back (0: at the start of the next frame)
        std::string loading;        // a UI page shown during the swap (over the black)
        std::string spawn;          // where kept "player"s arrive: an entity's name in the new level
        asset::Json restore;        // a save's level to put back after the swap (part 7b), with its data version
        int restore_version = 1;
    };
    // The host says how to load a scene (game::make_world: from the project, prefabs expanded) and where it started.
    // `exists` answers at once whether there's such a scene (so a typo is caught before the fade, not after).
    using SceneLoader = std::function<Result<scene::Scene>(std::string_view path)>;
    using SceneExists = std::function<bool(std::string_view path)>;
    void set_scene_loader(SceneLoader loader, SceneExists exists = nullptr) {
        scene_loader_ = std::move(loader);
        scene_exists_ = std::move(exists);
    }
    void set_scene_path(std::string path) { scene_path_ = std::move(path); }
    [[nodiscard]] const std::string& scene_path() const noexcept { return scene_path_; }
    // Starts a change: why not (no such scene, already changing), or nothing.
    [[nodiscard]] std::optional<std::string> change_scene(SceneChange change);
    [[nodiscard]] bool changing_scene() const noexcept { return level_phase_ != LevelPhase::None && level_phase_ != LevelPhase::FadingIn; }
    // The levels visited and left this session, by scene id: their persisted entities as left ({"entities", ...,
    // "version"}). Saves carry them (part 8), so a save made in level 3 remembers levels 1 and 2 too.
    [[nodiscard]] std::map<std::string, asset::Json>& level_memory() noexcept { return level_memory_; }
    struct LevelStats {
        int changes = 0;          // swaps done
        double last_swap_ms = 0;  // what the last one cost (loading the scene, ending the old level, starting the new)
    };
    [[nodiscard]] const LevelStats& level_stats() const noexcept { return level_stats_; }
    // Rooms (part 8b; scene/rooms.h): another scene added into this level, under a new entity at `position`, turned by
    // `rotation` (local to `parent` if given). Returns the room entity (destroy it to take the room away); its contents
    // start next frame. `id`: the room's own id (a saved level putting a room back); none: the next spawn id.
    [[nodiscard]] Result<Guid> add_scene(std::string_view path, math::Vec3 position = {}, math::Quat rotation = {},
                                         std::optional<Guid> parent = std::nullopt, std::optional<Guid> id = std::nullopt);
    // How black the screen is now (0..1): the fade's rectangle, drawn over the HUD.
    [[nodiscard]] float fade_alpha() const noexcept { return fade_alpha_; }

    // ---- Messages (gameplay foundations, part 3; Godot's signals) ----
    // A listener waits for messages called `name` from one entity (`emitter`) or game-wide (nullopt). It belongs to the
    // entity `owner` (the listening script's), and goes when either is destroyed. `system` gets it (System::deliver),
    // with its own `handle`. Returns an id for unlisten.
    std::uint64_t listen(std::optional<Guid> emitter, std::string name, const Guid& owner, System* system, std::uint64_t handle);
    void unlisten(std::uint64_t id);
    // Sends a message at once to its listeners, in the order they started listening (deterministic). `emitter`: the
    // entity sending (its listeners hear it), or nullopt for a game-wide one. Messages sent from listeners are
    // delivered in turn; too deep a chain (a loop) is stopped with an error. Returns how many listeners heard it.
    int emit(std::optional<Guid> emitter, std::string_view name, const asset::Json& data = nullptr);
    // Calls a function of the entity's script by name (whichever language it's in): its result, or nothing if the
    // entity has no script with that function.
    [[nodiscard]] std::optional<asset::Json> invoke(const Guid& entity, std::string_view function, const asset::Json& args = nullptr);
    [[nodiscard]] bool has_listeners(std::string_view name) const { return listened_names_.contains(std::string(name)); }
    [[nodiscard]] std::size_t listener_count() const noexcept { return listeners_.size(); }
    [[nodiscard]] const std::vector<std::string>& message_errors() const noexcept { return message_errors_; }

    // A message sent at the start of the next frame (before the systems' update), in the order queued: events that
    // happen outside the frame, like a click on a UI document.
    void queue_message(std::optional<Guid> emitter, std::string name, asset::Json data = nullptr) {
        if (queued_.size() < 4096) queued_.push_back({emitter, std::move(name), std::move(data)});
    }

    // ---- Game UI documents (gameplay foundations, part 6b; ui_documents.h) ----
    // Whoever shows documents (the host); none: scripts' UI calls fail with a reason.
    void set_ui_documents(UiDocuments* documents) noexcept { ui_documents_ = documents; }
    [[nodiscard]] UiDocuments* ui_documents() const noexcept { return ui_documents_; }
    // The id a document's events come from (listen to it like an entity): the same in every run.
    [[nodiscard]] Guid ui_emitter(std::uint32_t document) const;
    // A document belongs to an entity (the script that opened it, or the one with the ui_document component): it's
    // closed when that entity is destroyed.
    void own_ui_document(std::uint32_t document, const Guid& owner) { ui_owners_[document] = owner; }

    // ---- Tweens (gameplay foundations, part 4): stepped right after the systems' update ----
    [[nodiscard]] Tweens& tweens() noexcept { return tweens_; }

    // ---- Entities ----
    [[nodiscard]] scene::Entity* find(const Guid& id);
    // Adds an entity; systems see it (entity_started) at the start of the next frame.
    scene::Entity& spawn(scene::Entity entity);
    // Removes the entity and its descendants at the end of this frame.
    void destroy(const Guid& id);
    // Destroyed this frame, it or a parent, and not yet gone (saves treat it as gone: part 7/8).
    [[nodiscard]] bool being_destroyed(const Guid& id);

private:
    void start_new_entities();
    void flush_destroyed();
    void reindex();

    scene::Scene scene_;
    Input input_;
    Guid session_id_;  // the first scene's id: what stays the same while levels change (UI pages' emitters)
    std::vector<std::unique_ptr<System>> systems_;
    std::unordered_map<Guid, std::size_t> index_;
    std::unordered_set<Guid> started_;
    std::vector<Guid> destroy_queue_;
    std::vector<Event> events_;
    std::map<std::string, CommandHandler, std::less<>> commands_;
    std::optional<bool> mouse_capture_request_;
    PrefabLookup prefabs_;
    AssetIdLookup asset_ids_;
    Teleporter teleporter_;
    std::uint64_t spawned_ = 0;
    WaterQuery water_query_;
    std::unordered_map<Guid, math::Mat4> render_poses_;
    std::uint64_t origin_shifts_ = 0;
    double origin_shift_worst_ms_ = 0;
    void follow_focus();  // the moving origin's check, at the start of a frame
    std::vector<UiCommand> ui_;
    double time_ = 0.0;
    bool paused_ = false;
    bool drawing_while_paused_ = false;
    std::vector<UiCommand> frozen_ui_;  // the paused scripts' HUD, kept while paused
    struct Listener {
        std::optional<Guid> emitter;
        std::string name;
        Guid owner;
        System* system = nullptr;
        std::uint64_t handle = 0;
    };
    Tweens tweens_;
    std::map<std::uint64_t, Listener> listeners_;  // by id: the order they started listening
    std::unordered_map<std::string, int> listened_names_;
    std::uint64_t next_listener_ = 1;
    int emit_depth_ = 0;
    std::vector<std::string> message_errors_;
    struct Queued {
        std::optional<Guid> emitter;
        std::string name;
        asset::Json data;
    };
    std::vector<Queued> queued_;
    UiDocuments* ui_documents_ = nullptr;
    std::filesystem::path input_overrides_;
    std::filesystem::path user_dir_;
    std::string game_name_;
    NavigationQuery navigation_;
    MotionGetter motion_get_;
    MotionSetter motion_set_;
    asset::Json pending_restore_;
    int pending_restore_version_ = 1;
    // Levels (part 8)
    enum class LevelPhase : std::uint8_t { None, FadingOut, Loading, Swap, FadingIn };
    void step_scene_change();  // at the start of a frame
    void swap_scene();
    void arrive();             // after the new entities started: the spawn point, "scene_changed"
    SceneLoader scene_loader_;
    SceneExists scene_exists_;
    std::string scene_path_;
    LevelPhase level_phase_ = LevelPhase::None;
    SceneChange pending_change_;
    double phase_time_ = 0.0;
    float fade_alpha_ = 0.0f;
    std::optional<std::uint32_t> loading_page_;
    struct Arrival {
        std::string spawn, from;
    };
    std::optional<Arrival> arrival_;
    std::map<std::string, asset::Json> level_memory_;
    LevelStats level_stats_;
    std::map<std::uint32_t, Guid> ui_owners_;
    void emit_events_as_messages();
    double time_scale_ = 1.0;
    double real_time_ = 0.0, real_dt_ = 0.0;
    double accumulator_ = 0.0;
    std::uint64_t frames_ = 0;
    std::uint64_t fixed_steps_ = 0;
};

} // namespace noor::runtime
