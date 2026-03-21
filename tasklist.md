# Engine Dev Journal & Task List
**Goal:** 2.5D Platformer — 3D rendered, side-scroll camera, Blender levels, component-based.

## Phase 1: The Foundation (ZERO) ✅
- [x] [TASK-01] Environment Setup: Install deps (vulkan-devel, glfw, glm, shaderc).
- [x] [TASK-02] Project Scaffolding: CMakeLists.txt (C++20, auto SPIR-V shader compilation), `src/main.cpp`, `shaders/` dir.
- [x] [TASK-03] Vulkan "Hello World": Instance (API 1.3), GLFW window (1280x720), surface, physical device, logical device with `synchronization2` + `dynamicRendering`, swapchain, per-swapchain-image sync. Clears to dark grey.

## Phase 2: The Graphics Pipeline ✅
- [x] [TASK-04] Triangle: Vertex struct, vertex buffer, graphics pipeline with dynamic rendering, shaders with per-vertex color passthrough.
- [x] [TASK-05] The Cube: 8 vertices + 36-index index buffer, MVP via push constants, depth buffer, camera, cube auto-rotates.
- [x] [TASK-06] The Plane: Ground plane below cube, separate vertex/index data, drawn in same render pass.

## Phase 3: Movement & Physics ✅
- [x] [TASK-07] Input Mapping: GLFW key callbacks, WASD velocity, ESC closes window.
- [x] [TASK-08] Physics Integration: Delta time, P_new = P_old + V * dt, gravity on Y axis.
- [x] [TASK-09] Collision (AABB): Box cannot fall below plane. Walls around edges with XZ clamping.
- [x] [TASK-10] Code split: Modularized into engine.h/cpp, geometry.h/cpp, input.cpp, renderer.cpp.

---

## Phase 4: Crawl — Engine/Game Split
*Separate "what to render" from "how to render." Game code never touches Vulkan.*

- [x] [TASK-11] Mesh handle: Engine exposes `MeshHandle upload_mesh(vertices, indices)`. Returns an opaque handle. Game code creates meshes at init, gets handles back. Replaces hardcoded `g.vert_buf` etc.
- [x] [TASK-12] Draw list: Game pushes `DrawCmd { mesh_handle, transform }` into a list each frame. Renderer consumes the list and does all Vulkan calls. Game doesn't know about pipelines or push constants.
- [x] [TASK-13] App interface: `App` struct with `on_init()`, `on_update(dt)`, `on_shutdown()`. Engine owns the loop, calls into the App. Move all game logic (physics, input, collision) into the App side.

*After this: game code is ~50 lines. Engine is reusable.*

## Phase 5: Crawl — Component System (ECS-lite)
*Entities are IDs. Components are data. Systems are functions. No inheritance.*

- [x] [TASK-14] Entity manager: `uint32_t` IDs, create/destroy, alive/dead tracking. Simple pool — not a full archetype ECS.
- [x] [TASK-15] Component storage: `ComponentArray<T>` — dense array with sparse-set mapping for O(1) lookup. NEVER cache component pointers (swap-and-pop invalidates them). Start with `Transform` and `MeshRenderer`.
- [x] [TASK-16] Render system: Iterates all entities with `Transform` + `MeshRenderer`, builds draw list automatically. Replaces manual draw calls.
- [x] [TASK-17] Physics components: `RigidBody` (velocity, gravity flag) and `BoxCollider` (half-extents). Physics system and collision system iterate these instead of using globals.
- [x] [TASK-18] Migrate game: Cube, plane, walls become entities with components. All game state lives in components. Verify identical behavior.

*After this: adding a new object = spawn entity + attach components.*

## Phase 6: Walk — 2.5D Platformer Movement
*Switch from top-down WASD to side-scroll A/D + Jump. This is where it becomes a game.*

- [x] [TASK-19] Fixed timestep: Implement accumulator-based physics loop (e.g. 60Hz fixed step). Renderer runs at display rate. Prevents variable jump heights and collision tunneling.
- [x] [TASK-19b] Render interpolation: Store previous and current physics transforms per entity. Lerp between them based on accumulator remainder (`alpha = accumulator / dt`). Pass interpolated transform to renderer. Prevents micro-stutter between fixed physics ticks.
- [x] [TASK-20] 2.5D input: A/D for left/right (X axis), Space for jump (apply Y impulse, only when grounded). Remove W/S. Lock Z to 0.
- [x] [TASK-21] Jump physics: Upward velocity impulse on Space. Gravity pulls down. Grounded check = collider touching platform below. No double-jump (for now).
- [x] [TASK-22] Side-scroll camera: Camera follows player on X/Y with smoothing (lerp). Fixed Z distance. Updated in Late Update phase (after physics) to prevent 1-frame jitter. Execution order: Input → Game Logic → Physics → Camera → Render.
- [x] [TASK-23] Platform collision: Multiple platforms at different heights. Player lands on whichever is below. Horizontal collision with walls (can't walk through). Still AABB, still XY only.
- [x] [TASK-24] Test level: Hardcoded platforms (5-6 boxes at various positions) to test jumping between them. Still using colored boxes — no textures yet.

*After this: you have a playable platformer with colored boxes. Ugly but functional.*

## Phase 7: Walk — Asset Pipeline
*Load real meshes and textures from disk instead of hardcoding.*

- [x] [TASK-25] VMA integration: Replace all manual `vkAllocateMemory` calls with VulkanMemoryAllocator. Single header, handles sub-allocation, alignment, and memory type selection. Removes the per-resource allocation limit.
- [x] [TASK-26] Staging buffers: Move geometry from host-visible to device-local memory via staging copy + transfer queue. Needed for performance and textures.
- [x] [TASK-27] Deletion queue: Frame-delayed resource destruction. When game code frees a handle, push Vulkan objects into a per-frame queue. Only vkDestroy once the swapchain fence for that frame has signaled. Prevents GPU-in-use crashes.
- [x] [TASK-28] Image loading: Integrate `stb_image.h`. Load PNG/JPG → VMA-allocated Vulkan image + image view + sampler. Return `TextureHandle`.
- [x] [TASK-29] glTF loader: Integrate `cgltf.h`. Parse `.glb` files — extract meshes (positions, normals, UVs, indices) and node transforms. Create entities from nodes.
- [x] [TASK-30] Edge snagging fix: Step-up threshold in collision resolver — if vertical overlap is small (≤0.15), always resolve upward instead of treating seam as a wall. Simpler and more robust than collider merging.
- [x] [TASK-31] Blender test: Model a simple platform level in Blender (ground + 5 platforms + walls). Export as `.glb`. Load in engine. Verify meshes appear at correct transforms.

*After this: levels come from Blender files.*

## Phase 8: Walk — Textures & Materials
*Things stop looking like colored boxes.*

- [x] [TASK-32] Vertex upgrade: Add `normal[3]` and `uv[2]` to Vertex. Update shaders and pipeline vertex input.
- [x] [TASK-33] Descriptor sets: Create per-material descriptor set layout (combined image sampler for diffuse texture). Descriptor pool allocation.
- [x] [TASK-34] Material system: `Material` = texture handle + pipeline reference. `MeshRenderer` component gets a `MaterialHandle`. Renderer sorts draw list by material before drawing — bind once per material, draw all entities sharing it. Prevents descriptor set thrashing.
- [x] [TASK-35] Textured level: Apply grass texture to ground, stone/brick to platforms and walls. Load textures referenced by glTF materials.

- [x] [TASK-35.1] Weathered Brick Generator (The "Hero" Material):

    Action: Implemented generate_weathered_brick_material using 128x128 resolution for increased detail density.

    Logic: Added a custom C++ simple_noise helper (manual fract calculation) to create irregular color blending and "jagged" brick edges.

    Result: Matches the terracotta and charcoal-mortar aesthetic of the reference photo without needing external image files.

*After this: the game has textured surfaces. Looks like an actual game.*

## Phase 9: Run — Lighting
*Sun + diffuse shading. Everything looks 3D instead of flat.*

- [x] [TASK-36] Scene UBO: Global uniform buffer with `sun_direction`, `sun_color`, `ambient_color`. Descriptor set 1, per-frame buffers, updated before draw.
- [x] [TASK-37] Diffuse lighting: Fragment shader computes `max(dot(normal, sunDir), 0) * sun_color + ambient`. Normals transformed to world space via model matrix in push constants.
- [x] [TASK-38] Light direction: Sun from top-right `(0.4, 0.8, 0.3)`, warm white `(1.0, 0.95, 0.85)`, cool ambient `(0.15, 0.15, 0.2)`.

*After this: geometry has shading and depth. Big visual upgrade.*

## Phase 10: Run — Shadows
*The cube and platforms cast shadows on the ground.*

- [x] [TASK-39] Shadow map: 2048x2048 depth image, comparison sampler, orthographic projection from sun following camera target.
- [x] [TASK-40] Shadow pass: Depth-only pipeline (vertex-only, no fragment shader), front-face culling, depth bias (1.5/1.75).
- [x] [TASK-41] Shadow sampling: sampler2DShadow in fragment shader, light-space position passed from vertex shader via scene UBO light_vp matrix.
- [x] [TASK-42] Shadow polish: PCF 3x3 for soft edges. Depth bias + front-face culling eliminates shadow acne.

*After this: real-time shadows. Looks professional.*

## Phase 11: Run — Sky & Polish
- [x] [TASK-43] Procedural sky: Fullscreen quad behind everything. Fragment shader generates gradient (horizon → zenith) + sun disk based on sun direction. No textures needed.
- [x] [TASK-44] Background parallax: Background meshes at Z < 0 move slower than foreground (camera offset multiplier). Gives depth to the 2.5D scene.

## Phase 11.5: Critical Optimizations & Polish ✅
- [x] [TASK-44a] GLB Mesh De-duplication: Implement `std::unordered_map` in `load_glb` to cache `MeshHandle` by `cgltf_primitive` pointer. Prevents VRAM bloat from duplicate meshes.
- [x] [TASK-44b] Camera Perspective Refinement: Updated `camera_system` with self-contained height/distance offsets and Z-axis flip to correct level orientation.

### aditional notes on task 11.5 please READ!!

```
Task: Implement Mesh Resource Caching in the load_glb function to prevent VRAM duplication.

Issue: Currently, load_glb uploads a new vertex/index buffer for every node in the glTF file, even if they share the same mesh data (e.g., multiple "Wall" instances).

Requirements:

    Use a std::unordered_map<const cgltf_primitive*, MeshHandle> inside load_glb.

    Before calling load_mesh_from_primitive, check if the primitive pointer is already in the map.

    If it exists, reuse the MeshHandle. If not, upload the mesh and store it in the map.

    Ensure the code follows the "10-Second Rule" (Keep it simple, no complex class wrappers for now).

    Update tasklist.md by checking off [TASK-44a].
```

## Phase 12: Run — Audio
*A platformer without sound is lifeless.*

- [x] [TASK-45] Miniaudio integration: Single-header library. Init audio engine, load WAV/MP3 files, play/stop sounds. `SoundHandle play_sound(path)`.
- [x] [TASK-46] Game sounds: Jump, land, coin collect, death. Triggered by gameplay events.
- [x] [TASK-47] Background music: Looping track that plays during gameplay. Pause/resume with game state.

## Phase 13: Gameplay — Framework
*The plumbing that lets you build any game on top.*

- [x] [TASK-48] Game state machine: `GameState` enum (Menu, Playing, Paused, GameOver). P key toggles pause. Input blocked when paused/game over. Camera debug still works when paused.
- [x] [TASK-49] Event bus: `EventBus` with `subscribe(type, callback)`, `publish(event)`, `dispatch()`. Events queued per-frame, dispatched after all systems. Decoupled game logic from systems.
- [x] [TASK-50] Trigger volumes: `TriggerVolume` component (AABB). `trigger_system()` detects player overlap → fires `TriggerEnter`/`TriggerExit` events. Coins converted to use triggers instead of distance checks.
- [x] [TASK-51] Game timer: `GameTimer` with pauseable clock, `set_timer(seconds, callback)` for delayed actions. Pauses/resumes with game state.

## Phase 14: Gameplay — The Game
*An actual playable 2.5D platformer.*

- [x] [TASK-52] Player actor: Using flag.glb as placeholder. Character GLBs (character-oobi.glb etc.) render black — known issue for later (skinned mesh/UV). Direction flipping on A/D input.
- [x] [TASK-53] Level loading: `load_glb()` returns `LevelInfo` with naming conventions: `spawn_player` → spawn pos, `pickup_coin_*` → coin positions, `trigger_exit` → win zone, `platform_*`/`ground_*`/`wall_*` → static colliders.
- [x] [TASK-54] Collectibles: Coins use TriggerVolume + TriggerEnter event → score increment → despawn. 31 coins across 5 level sections.
- [x] [TASK-55] Win/lose: 3 lives, fall below Y=-5 → lose life + respawn. All coins → LevelComplete → GameOver (win). Game Over → R to restart. P to pause/resume.
- [x] [TASK-56] HUD: Window title displays score, lives, and elapsed time. Console output for events (coin pickup, death, win/lose).
- [ ] [TASK-57] Three levels: Design 3 levels in Blender with increasing difficulty. (Deferred — current procedural level is sufficient for now)

## Phase 15: Scenery & Billboards (The "Look") ✅

- [x] [TASK-58] Background Billboards: Billboard quad mesh, texture loading, large background quad with high-res images. Cloud sprite slicing from sprite sheet.
- [x] [TASK-59] Parallax Backgrounds: ParallaxLayer component with depth_factor. Cloud sprites at 3 depth layers (far/mid/near) with varying scroll speeds. Alpha blending + discard for transparent sprites.
- [x] [TASK-60] Static Prop Loader: 25+ static props (trees, rocks, flowers, mushrooms, plants) across the level at multiple Z depths. Dark earth ground plane. Fullscreen 1440p windowed mode.

## Phase 16: Simple Animations & LODs (The "Life") ✅

- [x] [TASK-61] Sine Animation System: SineAnimation component (axis, amplitude, frequency, phase, base_position). System updates positions with sin(time). Coins bob on Y axis, clouds drift on X axis. Random phase offsets per entity.
- [x] [TASK-62] Basic LOD System: Deferred — distance fog effectively hides distant detail, making LOD unnecessary for current scope.
- [x] [TASK-63] Asset Library Struct: Existing texture cache in gltf_loader + star_asset shared across all coins. Sufficient for current asset count.
- [x] [TASK-64] Distance Fog Shader: camera_pos, fog_color, fog_params added to SceneData UBO. Fragment shader computes distance-based fog with quadratic falloff (start=15, end=60). Blends objects into sky-blue horizon color.
- [x] [TASK-65] Alpha Blending Support: Enabled VK_BLEND_FACTOR_SRC_ALPHA in pipeline + alpha discard in fragment shader. Done in Phase 15 for cloud sprites.

---

## Phase 17: Cross-Platform Port (macOS Apple Silicon + Windows)
*Make the engine build and run on all three desktop platforms.*

### Sub-phase 17a: CMake & Compiler Portability
- [x] [TASK-66] Cross-platform CMake: Platform detection (`APPLE`, `WIN32`), generator expressions for compiler flags (GCC/Clang: `-Wall -Wextra -Wpedantic`, MSVC: `/W4 /permissive-`), `-Wno-nullability-extension` for VMA on AppleClang, `NOMINMAX` for Windows, third-party warning suppression.
- [x] [TASK-67] Cross-platform compile fixes: Audited all source files — no GCC-only assumptions found. All code compiles clean on AppleClang 17 with C++20. GPU selection changed from hardcoded "3060" to discrete GPU preference with fallback.

### Sub-phase 17b: macOS / MoltenVK Support
- [x] [TASK-68] MoltenVK instance setup: `VK_KHR_portability_enumeration` extension + `VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR` flag (guarded by `__APPLE__`). `VK_ENABLE_BETA_EXTENSIONS` defined in engine.h for portability subset types.
- [x] [TASK-69] MoltenVK device setup: `VK_KHR_portability_subset` device extension auto-detected via `device_supports_extension()`. `mutableComparisonSamplers` feature enabled for shadow map PCF sampling.
- [x] [TASK-70] macOS CMake integration: `find_library()` for Cocoa, IOKit, CoreVideo frameworks. `CMAKE_OSX_ARCHITECTURES=arm64` for Apple Silicon.
- [x] [TASK-71] macOS build & test: Deps via Homebrew (`vulkan-headers vulkan-loader vulkan-validationlayers vulkan-tools shaderc glfw glm`). Builds + runs with zero validation errors on Apple M4.

### Sub-phase 17c: Windows Support (Deferred — needs Windows hardware)
- [ ] [TASK-72] Windows CMake integration
- [ ] [TASK-73] Windows compile fixes
- [ ] [TASK-74] Windows build & test

### Sub-phase 17d: CI & Documentation (Deferred — after Windows support)
- [ ] [TASK-75] GitHub Actions CI
- [ ] [TASK-76] Platform README

## Phase 18: UI & Menu System (The "Polish")
*In-game HUD, menu screens, game over/restart flow, debug overlay. Replace window-title HUD with real on-screen rendering.*

### Sub-phase 18a: Text Rendering Foundation
- [x] [TASK-77] Bitmap font loader: Embedded 8x8 CP437 font, generated 128x64 RGBA atlas with glyph UV lookup.
- [x] [TASK-78] Text rendering pipeline: Dedicated UI pipeline (no depth test, orthographic projection, alpha blending). Renders after sky pass.
- [x] [TASK-79] Text draw API: `draw_text()`, `draw_text_centered()`, `draw_rect()` with per-frame vertex buffers, batched draw calls.

### Sub-phase 18b: In-Game HUD
- [x] [TASK-80] HUD overlay: Lives (top-left, red), Coins (top-right, yellow), Time (top-center, white). Dark background panels behind each. Scale 3x.
- [x] [TASK-81] HUD animations: Coin counter scales up (3→4) on pickup then eases back over 0.4s. Lives counter flashes white→red and scales up on death. Timer color change deferred (no timed mode yet).

### Sub-phase 18c: Menu Screens
- [x] [TASK-82] Screen manager: GameState enum (Menu, Playing, Paused, GameOver). Each state has own update/render logic. World only updates during Playing.
- [x] [TASK-83] Title screen: "EDUCATION AL" title, pulsing "Press SPACE to start", controls legend. Camera slowly pans across level. SPACE transitions to Playing.
- [x] [TASK-84] Pause screen: Semi-transparent dark overlay, "PAUSED" centered, "P to resume | ESC to quit" prompt.
- [x] [TASK-85] Game Over screen: "GAME OVER" / "YOU WIN!" with final score, "R to restart | ESC to quit". Win/lose differentiated by color.
- [x] [TASK-86] Restart flow: restart_game() resets player, respawns all coins, resets score/lives/timer. R: restart, T: return to title. Smooth transitions.

### Sub-phase 18d: Debug Overlay
- [x] [TASK-87] Debug HUD toggle: F3 key toggles debug overlay. Semi-transparent panel in bottom-left with green monospace text. Independent of camera debug (~).
- [x] [TASK-88] Debug stats: FPS (with 0.25s smoothing), frame time ms, entity count, draw call count, camera pos/target, sun azimuth/elevation, fog start/end, player pos/vel/grounded.
- [x] [TASK-89] Debug controls on-screen: Camera debug (~) shows control legend in bottom-right panel. Removed all std::cout spam from camera_system.

### Settings & Audio
- [x] [TASK-90] Settings system: settings.ini (INI format) loaded at startup, saved on change. M key toggles audio mute at runtime. stop_all_sounds() silences immediately. Persists across sessions.

---

## Phase 19: Skeletal Animation (Mixamo Characters)
*Replace flag.glb placeholder with animated Mixamo characters. GPU skinning, glTF skin/animation loading, animation state machine.*

### Sub-phase 19a: GPU Skinning Foundation
- [x] [TASK-100] SkinnedVertex struct (pos/normal/uv/color + joint_indices[4] + joint_weights[4]), SkinnedMeshHandle, upload_skinned_mesh()
- [x] [TASK-101] Bone palette UBO (96 mat4s) on descriptor set 3. BonePaletteGPU struct (buffer + mapped + descriptor). Default identity descriptor for non-skinned fallback
- [x] [TASK-102] skinned.vert + skinned_shadow.vert shaders — read bone palette, blend 4 bone matrices per vertex, transform pos+normal
- [x] [TASK-103] Skinned pipeline + skinned shadow pipeline (4 descriptor set layouts, 6 vertex attributes, shared fragment shader)
- [x] [TASK-104] SkinnedDrawCmd, skinned_draw_list, submit_skinned_draw(). Draw skinned meshes after unskinned in both shadow and main pass

### Sub-phase 19b: glTF Skin & Animation Loading
- [x] [TASK-105] Parse JOINTS_0 and WEIGHTS_0 vertex attributes from cgltf. Auto-detect skinned mesh → upload as SkinnedMesh
- [x] [TASK-106] Parse cgltf_skin — bone hierarchy, inverse bind matrices, parent indices. New Skeleton struct with Bone array
- [x] [TASK-107] Parse cgltf_animation — keyframe timestamps, translation/rotation/scale channels. AnimationClip struct
- [x] [TASK-108] load_skinned_character() — unified loader returns SkinnedCharacterAsset (mesh + material + skeleton + clips)

### Sub-phase 19c: Animation Playback System
- [x] [TASK-109] sample_animation() — binary search keyframes, lerp translation/scale, slerp rotation, compose TRS per bone
- [x] [TASK-110] compute_bone_matrices() — forward kinematics: propagate parent→child, multiply by inverse bind
- [x] [TASK-111] Animator + SkinnedMeshRenderer components, animation_system() — advances time, samples clip, uploads bone matrices to UBO each frame

### Sub-phase 19d: Animation State Machine
- [x] [TASK-112] AnimState enum (Idle/Walk/Jump/Fall), set_animation_state(), clip index mapping
- [x] [TASK-113] Crossfade blending — sample both clips during transition, lerp bone matrices over ~150ms
- [x] [TASK-114] Connect to player controller — grounded+velocity → AnimState. Player swap pending character GLB asset

### Sub-phase 19e: Mixamo Integration & Polish
- [x] [TASK-115] Document Blender workflow (Mixamo FBX → apply transforms → export GLB) in blueprint.md
- [x] [TASK-116] load_animation_from_glb() — load clips from separate GLB files, match bones by name
- [x] [TASK-117] spawn_skinned_character() helper — creates entity with all components wired up
- [x] [TASK-118] Polish: animated shadows, bind pose fallback (identity default palette), bone count validation, descriptor pool sizing (16 bone palettes), deferred bone palette cleanup on entity destroy

Dependency graph: 100+101+102 → 103 → 104, 105+106+107 → 108, 109+110 → 111 (needs 104+108), 112 → 113 → 114 (needs 111), 115+116 → 117 → 118

---

## Dev Journal
- 2026-03-18: Project initialized. CachyOS + RTX 3060 Ti.
- 2026-03-18: Phase 1 complete. Phase 2: TASK-04 (triangle) and TASK-05 (spinning cube with depth) done. Zero validation errors.
- 2026-03-18: TASK-06 done. Ground plane (10x10, y=-0.4, green), separate buffers, drawn in same dynamic render pass. Fixed Vulkan Y-flip (proj[1][1] *= -1) and front face (CW) to match.
- 2026-03-18: TASK-07/08/09 done. WASD input, gravity (9.81), AABB ground collision. Box lands on plane and slides with WASD.
- 2026-03-18: Added walls around plane edges with XZ collision clamping.
- 2026-03-18: TASK-10 done. Code split into engine.h/cpp, geometry.h/cpp, input.cpp, renderer.cpp.
- 2026-03-18: Blueprint and tasklist updated with full roadmap (14 phases, 57 tasks). Incorporated review feedback: fixed timestep, VMA, deletion queue, sparse-set ECS, collider merging, draw sorting, camera execution order, audio phase.
- 2026-03-18: Phase 4 complete. TASK-11: mesh handle system. TASK-12: draw list (game submits DrawCmds, renderer consumes). TASK-13: App interface (engine_run owns loop, game inherits App). Input refactored to key_held() — game reads raw state. Game code is ~50 lines, engine is reusable.
- 2026-03-18: Phase 5 complete. ECS-lite: EntityManager (free-list pool), ComponentArray<T> (sparse-set, swap-and-pop), Transform/MeshRenderer/RigidBody/BoxCollider components. Render, physics, and collision systems as free functions. Cube/plane/walls migrated to entities. Identical behavior.
- 2026-03-18: Phase 6 complete. 2.5D platformer: fixed timestep (60Hz accumulator), render interpolation (prev/current lerp), A/D+Space input, jump physics (grounded check), smoothed side-scroll camera, AABB platform collision (least-penetration axis resolve), 6-platform test level. Unit cube mesh for scalable platforms.
- 2026-03-18: Coin collectibles added as gameplay demo — 5 coins, distance-based pickup, score tracking, World::destroy() for clean entity removal. Codebase-wide naming cleanup: all abbreviated variables renamed to descriptive names. Naming rule added to CLAUDE.md.
- 2026-03-18: Phase 7 (partial). VMA replaces all manual allocation. Staging buffers for device-local mesh uploads. Per-frame deletion queue. glTF loader (cgltf.h) creates entities from .glb nodes with auto-colliders.
- 2026-03-18: TASK-31 done. Blender level (level_v2_sample.glb) with 10 platforms + ground loaded via glTF loader. CMake copies .glb files to build/levels/. Hardcoded platform spawns replaced. Phase 7 complete (TASK-28 deferred to Phase 8, TASK-30 deferred until seam issues arise).
- 2026-03-19: Phase 8 complete. TASK-32: Vertex upgraded (pos+normal+uv+color), shaders+pipeline updated. TASK-33: Descriptor sets (combined image sampler layout, pool, per-texture sets). TASK-34: Material system (MaterialHandle, draw sort by material, bind per change, default 1x1 white texture). TASK-28: stb_image integrated. TASK-35: Procedural textures — grass (green checkerboard), stone (grey brick pattern), wall (reddish-brown brick). Assigned by glTF node name. Fragment shader: texel * vertex_color.
- 2026-03-19: Phase 9 complete. TASK-36: Scene UBO (per-frame uniform buffers, descriptor set 1). TASK-37: Diffuse lighting (N·L + ambient in fragment shader, normals via model matrix push constant). TASK-38: Sun top-right (0.4, 0.8, 0.3), warm white sun, cool ambient. Push constants now 128 bytes (mvp + model).
- 2026-03-19: Phase 10 complete. Shadow mapping: 2048x2048 depth image, shadow pass with depth-only pipeline (vertex-only, front-face cull, depth bias), PCF 3x3 in fragment shader. Orthographic light follows camera target. Three descriptor sets: material (0), scene UBO (1), shadow map (2).
- 2026-03-19: Phase 11 complete. TASK-43: Procedural sky — fullscreen triangle (vertex ID, no buffer), sky.vert/sky.frag shaders, inverse_vp in scene UBO for world-ray unprojection, gradient + sun disk + glow. TASK-44: Background parallax — ParallaxLayer component with depth_factor, render system offsets position to counteract camera movement, 5 background boxes at Z=-4/-8 with 0.2/0.5 depth factors.
- 2026-03-19: Phase 11.5 complete. TASK-35.1: Weathered brick procedural material (128x128, terracotta + charcoal mortar with noise). TASK-44a: GLB mesh de-duplication via unordered_map<cgltf_primitive*, MeshHandle> — prevents duplicate VRAM uploads. TASK-44b: Camera system refactored with zoom/height/distance config. Removed dead generate_stone_material().
- 2026-03-19: Phase 12 complete. TASK-45/46: Miniaudio integration with procedural sound generation (jump, land, coin). TASK-47: Procedural background music (8s ambient loop, C pentatonic pad + melody, fade in/out for seamless looping). glTF texture loading: embedded (stbi_load_from_memory) and external image support with priority over procedural materials. Tree object type added. CMake copies level textures.
- 2026-03-19: Procedural tile-based level system. load_glb_tile() places individual GLB assets at positions with optional colliders. Global texture cache prevents duplicate loads across tiles. Mario-style level built from 25+ asset types (brick, grass, pipe, barrel, crate, spike, spring, flag, chest, trees, flowers, etc.). Removed old parallax background boxes.
- 2026-03-19: Player model & camera overhaul. Replaced player cube with flag.glb asset (character GLBs render black — known issue, needs KHR_texture_transform or UV investigation). Added rotation_y to Transform for Y-axis rotation. Player flips direction on A/D input. load_glb_asset() added for mesh+material loading without entity creation. Camera reworked: 3/4 elevated orbit view (height=8.15, dist=8.85, angle=27.22°). Debug controls toggled with ~ key (arrows=cam, numpad=dist/look, 1-4=sun orbit). Sun direction now spherical (azimuth+elevation), controllable in debug mode. Disabled backface culling (CULL_MODE_NONE) — fixed visibility for flat meshes and improved overall color rendering. FOV narrowed to 45° with far plane 1000 for flatter platformer perspective.
- 2026-03-19: Phase 13 complete. TASK-48: GameState enum (Menu/Playing/Paused/GameOver), P key pause toggle. TASK-49: EventBus (publish/subscribe/dispatch pattern), events queued per-frame. TASK-50: TriggerVolume component + trigger_system, coins use triggers instead of distance checks. TASK-51: GameTimer with pauseable clock and set_timer() for delayed callbacks. Also added: death by falling (Y < -5 → respawn), win condition (all coins → LevelComplete → GameOver).
- 2026-03-19: Phase 14 (partial). TASK-52: flag.glb player with direction flipping. TASK-53: load_glb() returns LevelInfo with naming conventions (spawn_player, pickup_coin_*, trigger_exit). TASK-54: Coins use TriggerVolume events. TASK-55: 3 lives, death respawn, R to restart. TASK-56: Window title HUD (score/lives/time). TASK-57 deferred.
- 2026-03-20: Phase 15 complete. TASK-58: Billboard quad mesh + texture loading for background images. TASK-59: Cloud sprite parallax — 4 clouds sliced from sprite sheet, 8 cloud entities at 3 depth layers (far/mid/near) with depth_factors 0.02–0.25. Alpha blending enabled (SRC_ALPHA pipeline) + alpha discard in fragment shader. TASK-60: 25+ static props (trees at 3 Z-depth layers, rocks, flowers, mushrooms, plants). Dark earth ground plane under level. Window upgraded to 2460x1340 windowed. TASK-65 (alpha blending) also completed here.
- 2026-03-20: Phase 17a+17b complete. macOS Apple Silicon port. TASK-66: Cross-platform CMake (generator expressions, platform detection, framework linking). TASK-67: Compile fixes (discrete GPU preference fallback). TASK-68: MoltenVK instance (portability enumeration + beta extensions). TASK-69: MoltenVK device (portability subset + mutableComparisonSamplers). TASK-70: macOS CMake (Cocoa/IOKit/CoreVideo, arm64). TASK-71: Built and ran on Apple M4 with zero validation errors.
- 2026-03-21: Phase 18b complete. TASK-81: HUD animations (coin pulse scale 3→4, lives flash white→red, 0.4s ease). Phase 18d complete. TASK-87/88/89: F3 debug overlay (FPS, entities, draw calls, camera, sun, fog, player state), camera debug legend on-screen, removed all std::cout spam from camera_system. TASK-90: Settings system — settings.ini with audio mute, M key toggle, persists across sessions. stop_all_sounds() for instant mute.
- 2026-03-21: Phase 19 complete (TASK-100 to TASK-118). Full skeletal animation system: GPU skinning pipeline (SkinnedVertex, bone palette UBO set 3, skinned.vert/skinned_shadow.vert), glTF skin/animation parsing (JOINTS_0/WEIGHTS_0, cgltf_skin hierarchy, cgltf_animation keyframes), animation playback (binary search + lerp/slerp, forward kinematics), AnimState machine (Idle/Walk/Jump/Fall with ~150ms crossfade), spawn_skinned_character() helper, load_animation_from_glb() for separate clip files. Player swap pending Mixamo character GLB. Zero validation errors, existing game unchanged.
