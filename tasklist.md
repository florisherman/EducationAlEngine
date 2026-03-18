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

- [ ] [TASK-11] Mesh handle: Engine exposes `MeshHandle upload_mesh(vertices, indices)`. Returns an opaque handle. Game code creates meshes at init, gets handles back. Replaces hardcoded `g.vert_buf` etc.
- [ ] [TASK-12] Draw list: Game pushes `DrawCmd { mesh_handle, transform }` into a list each frame. Renderer consumes the list and does all Vulkan calls. Game doesn't know about pipelines or push constants.
- [ ] [TASK-13] App interface: `App` struct with `on_init()`, `on_update(dt)`, `on_shutdown()`. Engine owns the loop, calls into the App. Move all game logic (physics, input, collision) into the App side.

*After this: game code is ~50 lines. Engine is reusable.*

## Phase 5: Crawl — Component System (ECS-lite)
*Entities are IDs. Components are data. Systems are functions. No inheritance.*

- [ ] [TASK-14] Entity manager: `uint32_t` IDs, create/destroy, alive/dead tracking. Simple pool — not a full archetype ECS.
- [ ] [TASK-15] Component storage: `ComponentArray<T>` — dense array keyed by entity ID. Start with `Transform` (position, rotation, scale) and `MeshRenderer` (mesh_handle).
- [ ] [TASK-16] Render system: Iterates all entities with `Transform` + `MeshRenderer`, builds draw list automatically. Replaces manual draw calls.
- [ ] [TASK-17] Physics components: `RigidBody` (velocity, gravity flag) and `BoxCollider` (half-extents). Physics system and collision system iterate these instead of using globals.
- [ ] [TASK-18] Migrate game: Cube, plane, walls become entities with components. All game state lives in components. Verify identical behavior.

*After this: adding a new object = spawn entity + attach components.*

## Phase 6: Walk — 2.5D Platformer Movement
*Switch from top-down WASD to side-scroll A/D + Jump. This is where it becomes a game.*

- [ ] [TASK-19] 2.5D input: A/D for left/right (X axis), Space for jump (apply Y impulse, only when grounded). Remove W/S. Lock Z to 0.
- [ ] [TASK-20] Jump physics: Upward velocity impulse on Space. Gravity pulls down. Grounded check = collider touching platform below. No double-jump (for now).
- [ ] [TASK-21] Side-scroll camera: Camera follows player on X/Y with smoothing (lerp). Fixed Z distance. No rotation. `pos = (player.x, player.y + 1, 10)`, `target = (player.x, player.y + 1, 0)`.
- [ ] [TASK-22] Platform collision: Multiple platforms at different heights. Player lands on whichever is below. Horizontal collision with walls (can't walk through). Still AABB, still XY only.
- [ ] [TASK-23] Test level: Hardcoded platforms (5-6 boxes at various positions) to test jumping between them. Still using colored boxes — no textures yet.

*After this: you have a playable platformer with colored boxes. Ugly but functional.*

## Phase 7: Walk — Asset Pipeline
*Load real meshes and textures from disk instead of hardcoding.*

- [ ] [TASK-24] Staging buffers: Move geometry from host-visible to device-local memory via staging copy. Needed for performance and textures.
- [ ] [TASK-25] Image loading: Integrate `stb_image.h`. Load PNG/JPG → Vulkan image + image view + sampler. Return `TextureHandle`.
- [ ] [TASK-26] glTF loader: Integrate `cgltf.h`. Parse `.glb` files — extract meshes (positions, normals, UVs, indices) and node transforms. Create entities from nodes.
- [ ] [TASK-27] Blender test: Model a simple platform level in Blender (ground + 5 platforms + walls). Export as `.glb`. Load in engine. Verify meshes appear at correct transforms.

*After this: levels come from Blender files.*

## Phase 8: Walk — Textures & Materials
*Things stop looking like colored boxes.*

- [ ] [TASK-28] Vertex upgrade: Add `normal[3]` and `uv[2]` to Vertex. Update shaders and pipeline vertex input.
- [ ] [TASK-29] Descriptor sets: Create per-material descriptor set layout (combined image sampler for diffuse texture). Descriptor pool allocation.
- [ ] [TASK-30] Material system: `Material` = texture handle + pipeline reference. `MeshRenderer` component gets a `MaterialHandle`. Renderer binds material before drawing.
- [ ] [TASK-31] Textured level: Apply grass texture to ground, stone/brick to platforms and walls. Load textures referenced by glTF materials.

*After this: the game has textured surfaces. Looks like an actual game.*

## Phase 9: Run — Lighting
*Sun + diffuse shading. Everything looks 3D instead of flat.*

- [ ] [TASK-32] Scene UBO: Global uniform buffer with `sun_direction`, `sun_color`, `ambient_color`. Descriptor set 0, updated per frame.
- [ ] [TASK-33] Diffuse lighting: Fragment shader computes `max(dot(normal, sunDir), 0) * sun_color + ambient`. Meshes have depth and form.
- [ ] [TASK-34] Light direction: Sun comes from top-right at an angle. Tweak until platforms cast visible shade differences on their faces.

*After this: geometry has shading and depth. Big visual upgrade.*

## Phase 10: Run — Shadows
*The cube and platforms cast shadows on the ground.*

- [ ] [TASK-35] Shadow map: Depth-only image (2048x2048). Orthographic projection from sun's POV covering the play area.
- [ ] [TASK-36] Shadow pass: Second draw pass — minimal depth-only pipeline, render all opaque geometry from light's perspective into shadow map.
- [ ] [TASK-37] Shadow sampling: Main fragment shader samples shadow map in light-space coordinates. Apply shadow darkening factor.
- [ ] [TASK-38] Shadow polish: PCF 3x3 for soft edges. Depth bias to fix shadow acne. Test with player moving across platforms.

*After this: real-time shadows. Looks professional.*

## Phase 11: Run — Sky & Polish
- [ ] [TASK-39] Procedural sky: Fullscreen quad behind everything. Fragment shader generates gradient (horizon → zenith) + sun disk based on sun direction. No textures needed.
- [ ] [TASK-40] Background parallax: Background meshes at Z < 0 move slower than foreground (camera offset multiplier). Gives depth to the 2.5D scene.

## Phase 12: Gameplay — Framework
*The plumbing that lets you build any game on top.*

- [ ] [TASK-41] Game state machine: States: `Menu`, `Playing`, `Paused`, `GameOver`. Each has `enter()`, `update(dt)`, `exit()`. Engine calls active state.
- [ ] [TASK-42] Event bus: Publish/subscribe. `publish(Event)`, `subscribe<EventType>(callback)`. Collision system publishes `TriggerEnter`. Game logic subscribes. Fully decoupled.
- [ ] [TASK-43] Trigger volumes: `TriggerVolume` component (AABB). System detects player overlap → fires `TriggerEnter`/`TriggerExit` events. Used for pickups, death zones, checkpoints, win zones.
- [ ] [TASK-44] Game timer: Pauseable game clock, separate from engine time. `set_timer(seconds, callback)` for countdowns, delays, respawns.

## Phase 13: Gameplay — The Game
*An actual playable 2.5D platformer.*

- [ ] [TASK-45] Player actor: Load a simple mesh from Blender as the player character (can be a simple shape — capsule, robot, whatever). Replaces the colored cube.
- [ ] [TASK-46] Level loading: A level = `.glb` file. Blender naming convention: `platform_*` → collider, `spawn_player` → start pos, `trigger_exit` → win zone, `pickup_coin_*` → collectible.
- [ ] [TASK-47] Collectibles: Coin entities that rotate slowly. Player overlap → `TriggerEnter` → increment score → despawn coin. Simple particle burst on collect (optional).
- [ ] [TASK-48] Win/lose: Reach the exit trigger → level complete. Fall below Y threshold → respawn at last checkpoint. 3 lives or infinite — your call.
- [ ] [TASK-49] HUD: Draw score and lives as 2D overlay. Simple quad + texture rendering on top of the 3D scene.
- [ ] [TASK-50] Three levels: Design 3 levels in Blender with increasing difficulty. Level 1: flat with coins. Level 2: gaps and platforms. Level 3: moving platforms (bonus).

---

## Dev Journal
- 2026-03-18: Project initialized. CachyOS + RTX 3060 Ti.
- 2026-03-18: Phase 1 complete. Phase 2: TASK-04 (triangle) and TASK-05 (spinning cube with depth) done. Zero validation errors.
- 2026-03-18: TASK-06 done. Ground plane (10x10, y=-0.4, green), separate buffers, drawn in same dynamic render pass. Fixed Vulkan Y-flip (proj[1][1] *= -1) and front face (CW) to match.
- 2026-03-18: TASK-07/08/09 done. WASD input, gravity (9.81), AABB ground collision. Box lands on plane and slides with WASD.
- 2026-03-18: Added walls around plane edges with XZ collision clamping.
- 2026-03-18: TASK-10 done. Code split into engine.h/cpp, geometry.h/cpp, input.cpp, renderer.cpp.
- 2026-03-18: Blueprint updated — target game is a 2.5D platformer. Phases 4-13 mapped out (40 tasks).
