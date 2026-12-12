# Architecture Decision Records

Template: [ADR-000](ADR-000-template.md). IDs follow the decision register in the
[master spec, section 33](../NoorEngine_Design_Package/NOORENGINE_MASTER_SPEC.md).

| ADR | Decision | Status |
|---|---|---|
| [001](ADR-001-core-language-and-toolchain.md) | C++23 subset, CMake, MSVC first | Accepted |
| [002](ADR-002-graphics-backend.md) | Vulkan 1.3, single backend, own thin RHI | Accepted |
| [003](ADR-003-editor-gui-framework.md) | Avalonia (C#) + Dock for NoorEditor | Accepted after spike (open verification items) |
| [004](ADR-004-scene-model.md) | Entities + typed components, JSON scenes, unknown components kept | Accepted |
| [005](ADR-005-project-serialization.md) | Deterministic JSON, atomic saves with backup, path rules | Accepted |
| [006](ADR-006-asset-registry.md) | `.noormeta` sidecar GUIDs, move repair by content hash | Accepted |
| [008](ADR-008-dotnet-hosting.md) | .NET 10 CoreCLR for C# scripts: in-process in the editor (collectible load context), hostfxr in the player | Accepted |
| [009](ADR-009-lua-integration.md) | Lua: Luau (sandboxing, types) over Lua 5.4 / LuaJIT | Accepted |
| [010](ADR-010-physics.md) | Physics: Jolt (MIT), fixed 60 Hz tick, `CharacterVirtual` controller | Accepted |
| [011](ADR-011-audio.md) | Audio: miniaudio (public domain / MIT-0), buses, 3D sources | Accepted |
| [012](ADR-012-pbr-shading-and-render-path.md) | PBR: metallic-roughness GGX, forward path, photometric units, HDR, PBR Neutral (AgX pending a licence check), IBL, bindless textures | Accepted (Milestone 5) |
| [013](ADR-013-world-coordinates.md) | World coordinates: one moving origin for the whole runtime (float near the focus, jumping by whole kilometres), doubles only where positions are kept (files, saves, an absolute API) | Proposed (9A part 2; decided by part 2a's measurements) |
| [014](ADR-014-procedural-graph.md) | Procedural graph: `.noorgraph` assets, registered typed nodes, pure evaluation cached by content hash (per tile for tiled data), override layers never written by graphs, headless `noor_cli generate` | Accepted (Milestone 7) |
| [016](ADR-016-csg-kernel.md) | CSG: brushes as entities, Manifold booleans (spike first), materials/UVs follow source faces, cooked meshes for runtime | Accepted (Milestone 6, part 1) |
| [019](ADR-019-licensing.md) | MIT license | Accepted |
| [021](ADR-021-platform-layer-and-dependencies.md) | SDL3 platform layer, pinned-dependency policy | Accepted |
| [022](ADR-022-math-and-coordinate-conventions.md) | Right-handed, +Y up, meters, column-major, reverse-Z | Accepted |
| [023](ADR-023-noor-interchange.md) | Noor Interchange: GLB + `extras.noor` markers + `.noor.json` manifest for all Noor tools | Proposed (spec v0.4; BadBuilding exports v0.2; NoorMD's NoorEngine export mode planned) |
| [024](ADR-024-prefabs.md) | Prefabs: instance + overrides stored, expanded on load with derived ids | Accepted |
| [025](ADR-025-editor-engine-boundary.md) | Editor/engine boundary: the engine owns the document, the editor sends commands (C API, JSON) | Accepted |
| [026](ADR-026-play-mode.md) | Play mode: a runtime copy of the scene, built-in behaviours until scripting, edits refused while playing | Accepted |
| [027](ADR-027-runtime-and-scripting-api.md) | Runtime module: `World`, frame order, fixed step, input actions, one `noor_rt_*` API for C# and Lua | Accepted |
| [028](ADR-028-player-and-builds.md) | The `game` module shared by Play and `noor_player`; `noor_cli build` (player + project content + game.json) | Accepted |
| [029](ADR-029-textures.md) | Textures: stb_image, colour-space kinds in `.noormeta`, linear-light mips, BC7/BC5 compression, cache | Accepted (Milestone 5; .exr/BC6H open) |
| [030](ADR-030-materials.md) | Materials: `.noormat` (glTF metallic-roughness channels) + instances; the future graph outputs the same channels | Accepted (Milestone 5; graph future) |
| [031](ADR-031-terrain-heightfields.md) | Terrain: tiled heightfields (257² samples), base + sparse sculpt + weight layers, deterministic generation, Jolt height fields | Accepted (Milestone 6, part 5) |
| [032](ADR-032-instancing-and-lod.md) | Instanced drawing (the renderer culls and batches draw items itself) and levels of detail per placed model, by distance | Accepted (Milestone 7) |
| [033](ADR-033-environments-and-atmosphere.md) | Environments and atmosphere: sky modes (atmosphere, hdri, gradient, space), a physically based atmosphere that colours the sun, `.noorenv` assets | Proposed (Milestone 8A; part 1 done on the CPU) |
| [034](ADR-034-volumetric-cloud-layers.md) | Volumetric cloud layers: a layer's coverage map extruded into a ray-marched slab, per layer beside the flat layers; deterministic, no temporal accumulation in v1 | Accepted (Milestone 8A, part 7b) |
| [035](ADR-035-particles-and-sprites.md) | Particles and sprites: effect particles simulated on the CPU from a seed, weather particles worked out in the vertex shader, sprites as an asset and a billboard component | Accepted (Milestone 8B, done) |
| [036](ADR-036-skeletal-animation.md) | Skeletal animation: bones are entities (sockets for free), clips sampled and blended on the CPU from game time, linear blend skinning on the GPU (skin data and palettes read by buffer address), an `animator` component and `.nooranim` controllers, root motion, retargeting through a humanoid bone map with Rigify/Mixamo/Unreal/metarig presets | Accepted (Milestone 8C, done) |
| [037](ADR-037-water.md) | Water: a `water` component (box, endless sea, river) with `.noorwater` presets, the scene's colour and depth copied once a frame (absorption, refraction, shorelines), sky plus screen-space reflections, Gerstner waves as one formula on GPU and CPU, underwater in the environment, buoyancy at the fixed step | Accepted (Milestone 8D, planned) |
| [040](ADR-040-2d-and-isometric.md) | 2D, 2.5D and isometric games as the XY plane of the 3D engine: Jolt locked to the plane, sprites and tilemaps ordered by layer or depth, a 2D view in the editor | Accepted (2D foundations, done) |
| [041](ADR-041-game-ui.md) | Game UI: RmlUi behind our own API (`noor.ui`, `Ui`, `.noorui`), chosen from a spike of the same pause menu both ways | Accepted (gameplay foundations, part 6) |
| [042](ADR-042-navigation.md) | Navigation: Recast/Detour behind `noor::nav`, tiled navmeshes (64-bit references) baked from physics' static world, cooked ahead and checked by key, opt-in per level | Accepted (gameplay foundations, part 9) |

Still open from the register: 007 plugin ABI, 013 world coordinates,
015 geo pipeline, 017 networking, 018 build/distribution, 020 branding.
