# ADR-013: World coordinates (large worlds)

**Status:** Accepted (2026-12-13), on 9A part 2a's measurements (below). Proposed 2026-12-12.
**Date:** 2026-12-13

## Context

Every position in NoorEngine is a 32-bit float (ADR-004, ADR-022): scene transforms, physics (Jolt in its single
precision build), the renderer's matrices, navmeshes, particles, Luau's `vector` and C#'s `Vector3`. A float's spacing
grows with distance from the origin:

| Distance from the origin | Spacing of a float | What it means |
|---|---|---|
| 1–2 km | 0.12 mm | invisible |
| 8–16 km | 0.98 mm | a still camera starts to shimmer, shadows swim |
| 16–32 km | 1.95 mm | visible shake, physics contacts noisy |
| 32–64 km | 3.9 mm | the spec's biggest comfortable world: not usable as is |
| 2,000 km (Baltic Drive's scale) | 125 mm | unusable |

The spec (9.5) wants a 32 × 32 km or 64 × 64 km world to be comfortable, much larger worlds as an expansion goal, and
asks for rendering, physics, networking, navmesh and serialization to be specified together, not by one precision
choice. **Principle 0** (M9_PLAN): a small game must pay nothing for it.

## Options

- **A: double positions with camera-relative rendering** (Unreal 5's large world coordinates). Root transforms,
  scripts' positions and files in double; each draw's matrix made relative to the camera in double, then float on the
  GPU; physics in a moving origin or Jolt's double build.
  *Benefits:* no jumps anywhere; absolute positions everywhere. *Costs:* every API that takes or returns a position
  changes (about 180 places in the engine today, plus the scripting APIs); **Luau's `vector` and C#'s `Vector3` are
  float**, so scripts would need a double vector type of their own and lose the built-in one; three different
  answers (renderer, physics, scripts) to keep consistent; double maths on every root transform every frame, which
  small games pay for too.
- **B: one moving origin for the whole runtime** (Baltic Drive's D3; Unity's floating origin). Absolute positions are
  doubles only where they're **kept**: scene and world files, saves, the world index, an explicit "absolute
  position" API. At run time everything is float, measured from a **world origin** (double) that stays near the
  focus (the player, the camera, a streaming source): when the focus is more than 2,048 m from it, the origin jumps
  to the nearest 1,024 m at a frame boundary, and everything that holds a position is shifted by the same amount in
  that one step (root entities, physics bodies and characters, terrain tiles, water, particles, navmeshes, audio,
  caches). Scripts hear `origin_shifted` with the delta. Shaders with patterns tied to the world (terrain, water,
  clouds) get the origin modulo their pattern's size, so nothing visibly jumps.
  *Benefits:* every API stays as it is (float, local); precision is always best where you are; renderer and physics
  untouched except the shift; **a small game never moves its origin and pays nothing**; proven in Tom's own Baltic
  Drive (Godot, Jolt) at Baltic scale. *Costs:* the shift must reach every system that holds positions (a system that
  misses it is a bug, so each needs a test); scripts that keep absolute positions across frames must listen for the
  shift or keep them in the double API; a shift costs a frame's work proportional to what's loaded (measured in 2a).
- **C: Jolt's double-precision build** (`DOUBLE_PRECISION`), with A or B. Only physics; Jolt's docs put its cost at
  some speed and memory. A reference measurement, not an answer on its own.

## Decision

**B: one moving origin**, with doubles only where positions are kept (files, saves, the world index, the absolute
position API). 9A part 2a measured what it needed to: the problem is real where it hurts (near the camera, and in
physics), a shift costs a fifth of the budget set for it, and it moves everything exactly. Jolt's double build (C)
turned out to cost nothing measurable, so it stays available for what one origin can't serve (below), not as the
answer.

## Consequences

- `noor::math` gains double vectors (`DVec3`) for absolute positions; nothing else changes type.
- **The origin moves horizontally only** (decided in 9A part 2c): fog, clouds' altitude and the atmosphere compare
  against real heights, and a float is still 0.24 mm at 3 km up. Worlds far higher (space) would need the vertical too.
- The `World` owns the origin (double) and the shift; systems register what they hold; each system's shift is tested.
- Scene files keep absolute positions for root entities (JSON numbers are already doubles); loading subtracts the
  origin, saving adds it back. Children stay relative to their parents, as now.
- Scripts: positions stay `vector` / `Vector3`, local to the origin; `noor.origin()` and absolute positions as plain
  numbers (Lua) / doubles (C#) for anything that must survive a shift (a quest marker 40 km away); the
  `origin_shifted` message.
- The editor keeps its own origin near its camera, so gizmos, the grid and picking work far out; the Inspector shows
  root entities' absolute positions.
- Networking (ADR-017, later) sends absolute positions or cell-relative ones; navmeshes are baked in local space per
  tile and shifted with everything else; GIS (later) maps its projection onto absolute positions.
- **What one origin can't serve:** a server simulating players far apart (one origin can't be near all of them). That
  is ADR-017's to decide; Jolt's double build is the likely tool there, and 2a measured it as free in speed.

## Evidence / benchmark

Baltic Drive's D3 (`Game/World/WorldOrigin.cs`): origin snapped to 1,024 m, a jump when the focus is 2,048 m away,
streamed nodes anchored and repositioned, physics told by a `Shifted(dx, dz)` event, the car warped keeping its
velocity, shaders given `world_offset` = origin mod 65,536 m.

**9A part 2a (2026-12-13, RTX 3080, Windows 10)**, on `tests/data/far_world` (`tools/samples/make_far_world.py`: the same
yard at the origin and 30 km out) and `tests/unit/test_far_world.cpp`:

| Measured | Result |
|---|---|
| The far yard's picture against the origin's, the camera orbiting | 16–35% of pixels differ slightly, 0.1–0.3% visibly (> 12/255): every edge shifted a fraction of a pixel (the vertices' 2 mm) |
| A still camera, frame to frame | no shake from far away: the same 0.09% (shadows) at 30 km as at the origin |
| A lantern held 0.6 m in front of the orbiting camera | at the origin: the same pixels in six frames; at 30 km: jumps 2–4 pixels every frame and changes size. **This is the shake**: anything near the camera (a first-person hand or weapon) |
| Physics after 4 s, 30 km out against the origin | a stack of ten boxes up to 16 mm apart (it can't lean by less than 2 mm out there), a rolling ball 8.7 mm |
| **A shift**: 10,000 entities, 2,000 bodies (1,000 dynamic, resting), 20 characters | **0.40 ms** median, 0.48 ms worst (target was 2 ms); nothing woke or fell |
| The shift's exactness | every position moved by exactly the shift and every velocity untouched, to the bit; afterwards the shifted copy runs on like one that never left (a ball 0.13 mm after 2 s; a chaotic stack's top grows to 6 mm from the first second's rounding at 2 km, as chaos does) |
| Jolt's own performance test, single vs double precision, 4 threads (steps/s) | pyramid 241/241 vs 242/230; convex vs mesh 722/775 vs 746/794; characters 472/474 vs 470/473: **the same within noise**, identical simulation hashes |


## Migration or reversal strategy

The absolute-position API and the files' doubles are the same under A and B, so if B fails its measurements (a shift
too slow, a system that can't be shifted cleanly), A can be built on the same files and script APIs; only the
runtime's inside changes. Until a world goes 2 km from its start, B and today's engine behave identically, so
existing games are unaffected either way.

## Reviewed by

Sage (proposed 2026-12-12, measured and accepted 2026-12-13). Tom approved the 9A part 2 plan (2026-12-12).
