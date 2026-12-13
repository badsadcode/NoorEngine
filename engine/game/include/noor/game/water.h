#pragma once
// Water's waves and surface for gameplay (Milestone 8D, part 2, ADR-037): one formula, evaluated here on the CPU for
// scripts, buoyancy and swimming, and in water.hlsl's vertex shader for drawing. Gameplay only ever reads this one.
//
// Four Gerstner waves (GPU Gems 1, ch. 1). The main one has the look's height (crest to trough), length and direction;
// three smaller, shorter ones come with it at fixed proportions (kWaveLength, kWaveTurn, kWaveAmplitude below: the
// shader has the same table, keep them in step). Each wave i, with k = 2 pi / length, w = sqrt(g k) (deep water) and
// a phase p = w t worked out in double precision (so it doesn't drift after hours), moves a point of the level surface
// at rest position x (on the plane, metres) to
//   x + Q a d cos(k d.x - p)  (sideways: crests sharpen as `choppiness` grows),   a sin(k d.x - p)  (up)
// with a = half its height, d its direction and Q chosen so the four together reach `choppiness` (at most 0.9: the
// surface never loops over itself). The height *at* a world point is found by stepping back from the sideways
// motion (a fixed-point search, 12 steps: exact to well under a millimetre for choppiness up to 0.9).
//
// It's a pure function of position and game time, with the same sines on every machine (fx::det_sin), so a built game
// agrees with the editor to the bit. The wind (the same ground wind particles feel, game::effect_wind) raises the
// waves by `wind` x the fully developed sea's height for that wind (0.21 U^2 / g); it leaves their lengths and
// directions alone, so a storm rolling in grows the waves without making them jump.
//
// Shallows (part 3): each body has a depth map (the water level minus the ground's height, from the scene's terrains
// under it). A wave feels the bottom where the water is shallow for its length: what's left of it is tanh(k depth) (a
// Pade fit, shoal() below), so long waves calm first, and nothing moves where the ground is above the water. The
// depth is read at the point at rest, bilinearly between samples, with the same arithmetic in the shader. Waves keep
// their deep-water pace and direction (they don't slow or turn towards the shore: disclosed in WATER.md).

#include "noor/asset/water_asset.h"
#include "noor/foundation/math.h"
#include "noor/game/particle_ground.h"
#include "noor/render/renderer.h"
#include "noor/runtime/world.h"
#include "noor/scene/scene.h"

#include <array>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace noor::game {

inline constexpr int kWaveCount = 4;
inline constexpr float kGravity = 9.81f;
// The three smaller waves, as fractions of the main one's length and height, and turned from its direction (radians).
inline constexpr std::array<float, kWaveCount> kWaveLength{1.0f, 0.62f, 0.38f, 0.24f};
inline constexpr std::array<float, kWaveCount> kWaveAmplitude{1.0f, 0.5f, 0.28f, 0.16f};
inline constexpr std::array<float, kWaveCount> kWaveTurn{0.0f, 0.42f, -0.55f, 0.95f};
inline constexpr float kDeepWater = 1000.0f;  // off a depth map (or without one): deep (water.hlsl kDeep)

// How much of a wave is left where the water is `kh` deep (its wavenumber times the depth): tanh(kh), as a Pade fit
// that is exactly 0 at 0 and 1 (with no slope) from 3 on; `slope` its derivative.
[[nodiscard]] float shoal(float kh, float* slope = nullptr) noexcept;

// How deep the water is at world (x, z) on a depth map (bilinear; kDeepWater off it or without one), and its slope.
[[nodiscard]] float depth_at(const render::WaterDepthMap* map, math::Vec2 xz, math::Vec2* gradient = nullptr) noexcept;

// One water body's waves: what the look and the wind make of them.
struct Waves {
    float height = 0.0f;      // the main wave, crest to trough (metres), the wind's share included
    float length = 8.0f;      // the main wave's length (metres)
    float direction = 0.0f;   // radians, towards which they travel (0 = -Z, pi/2 = +X)
    float choppiness = 0.5f;  // 0..0.9

    [[nodiscard]] bool flat() const noexcept { return height <= 0.0f; }
    // Each wave's phase at `time` (radians, in [0, 2 pi)).
    // `origin_x`, `origin_z` (9A part 2c-2): the world's origin. Positions are measured from it, so the phases carry
    // k (d . origin), worked out in double: the waves stay where they are in the world when the origin moves.
    [[nodiscard]] std::array<float, kWaveCount> phases(double time, double origin_x = 0, double origin_z = 0) const noexcept;
    // How a point of the surface at rest at `rest` (x, z) moves: {sideways x, up, sideways z}, calmed by the depth there
    // (no map: deep water).
    [[nodiscard]] math::Vec3 offset(math::Vec2 rest, const std::array<float, kWaveCount>& phases,
                                    const render::WaterDepthMap* depth = nullptr) const noexcept;
    // The surface's height above the water level at world (x, z), and its normal there.
    [[nodiscard]] float height_at(math::Vec2 xz, const std::array<float, kWaveCount>& phases, math::Vec3* normal = nullptr,
                                  const render::WaterDepthMap* depth = nullptr) const noexcept;
};

// The waves of a look in a wind (m/s, the ground wind's speed).
[[nodiscard]] Waves make_waves(const asset::WaterLook& look, float wind_speed);

// A water body as gameplay sees it.
struct WaterBody {
    Guid entity;
    bool endless = false;              // a sea: everywhere
    math::Vec3 center;                 // its level is center.y
    math::Vec2 half_size{5.0f, 5.0f};  // a box's footprint, along its own axes
    float yaw = 0.0f;
    Waves waves;
    std::shared_ptr<const render::WaterDepthMap> depth;  // over the terrains under it (null: deep everywhere)
    std::shared_ptr<const render::WaterPath> river;      // a river's course (8D part 6; then no waves, no depth map)
    [[nodiscard]] bool covers(math::Vec2 xz) const noexcept;
};

// A river (Milestone 8D, part 6): {"shape": "river", "points": [[x, y, z] or [x, y, z, width], ...], "width": 4,
// "speed": 1.5}. The points (in the entity's space, at least two) are the surface's centre line, each at the water's
// height there; a smooth curve (Catmull-Rom) through them is sampled about every metre (at most 512 samples). The
// surface is level across, follows the points' heights along, and the water runs downstream (first point to last) at
// `speed` m/s everywhere on it: drawn ripples and foam move with it, floating things are carried along, swimmers drift.
// Where the river meets a lake, end it inside the lake a little under the lake's level (the lake is drawn over it and
// gameplay reads the highest surface).
[[nodiscard]] std::shared_ptr<const render::WaterPath> river_path(const asset::Json& component, const math::Mat4& world);
// Where (x, z) is on a river: its surface height, the way the water runs, and the slope; nullopt off it.
struct RiverPoint {
    float height = 0.0f;
    math::Vec2 tangent{1.0f, 0.0f};
    float slope = 0.0f;
    float along = 0.0f;
    float across = 0.0f;  // metres from the centre line (+: to the left looking downstream)
};
[[nodiscard]] std::optional<RiverPoint> river_at(const render::WaterPath& path, math::Vec2 xz) noexcept;

// A body's depth map over the ground's terrains (the highest one at each point, as ParticleGround): a box's samples
// cover its footprint, a sea's the terrains (beyond them it is deep). At most 256 samples a side, at least 0.25 m
// apart. Null when no terrain is under it. The same footprint and ground give the same map, bit for bit (gameplay and
// drawing each build it); recent ones are kept, so asking again every frame is cheap.
[[nodiscard]] std::shared_ptr<const render::WaterDepthMap> water_depth_map(bool endless, math::Vec3 center, math::Vec2 half_size, float yaw,
                                                                           std::span<const ParticleGround::Piece> ground);
// The renderer's water draws' depth maps over this ground.
void set_water_depths(std::span<render::WaterDraw> draws, std::span<const ParticleGround::Piece> ground);

using AssetPath = std::function<std::optional<std::filesystem::path>(const Guid&)>;

// A `water` component's look: its preset, then its asset, then its own fields (as drawing reads it).
[[nodiscard]] asset::WaterLook water_look(const asset::Json& component, const AssetPath& asset_path);

// A `water` component's body: its footprint from "size", "shape" and the entity's world matrix, with these waves.
[[nodiscard]] WaterBody water_body(const asset::Json& component, const math::Mat4& world, const Waves& waves);
// What the renderer draws for it (time and phases left for set_water_time).
[[nodiscard]] render::WaterDraw water_draw(const WaterBody& body, const asset::WaterLook& look);

// The surface at a world point: the highest water body covering it.
struct WaterSurface {
    float height = 0.0f;  // world y
    math::Vec3 normal{0, 1, 0};
    Guid entity;
    math::Vec3 flow{0, 0, 0};  // the water's velocity (a river's current)
};
[[nodiscard]] std::optional<WaterSurface> water_surface(const std::vector<WaterBody>& bodies, math::Vec2 xz, double time,
                                                       const math::DVec3& origin = {});

// The renderer's water draws at `time`: their phases (and time, for the ripples) set.
void set_water_time(std::span<render::WaterDraw> draws, double time, const math::DVec3& origin = {});

// Water for gameplay: keeps the scene's water bodies (once a frame) and answers the World's water queries
// (runtime::api::water_height, Lua noor.water_height, C# Water.Height) at the world's time.
class WaterSystem final : public runtime::System {
public:
    // `ground`: the scene's terrains this frame (game.cpp shares them with the particles); none: deep everywhere.
    using Ground = std::function<std::vector<ParticleGround::Piece>(runtime::World&)>;
    explicit WaterSystem(AssetPath asset_path, Ground ground = {}) : asset_path_(std::move(asset_path)), ground_(std::move(ground)) {}
    [[nodiscard]] std::string_view name() const override { return "water"; }
    void attached(runtime::World& world) override;
    void update(runtime::World& world, double dt) override;
    [[nodiscard]] const std::vector<WaterBody>& bodies() const noexcept { return bodies_; }
    // Rebuilds the bodies from the scene now (update does it every frame).
    void refresh(runtime::World& world);

private:
    AssetPath asset_path_;
    Ground ground_;
    std::vector<WaterBody> bodies_;
};

} // namespace noor::game
