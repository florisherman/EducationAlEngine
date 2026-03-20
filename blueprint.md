# EducationAl Engine — Blueprint
**Philosophy:** KISS. Iterative. Crawl → Walk → Run. Component-based. 10-Second Rule.

## Target Game
A **2.5D platformer**: 3D rendered, gameplay on the XY plane. Side-scrolling camera follows the player. Levels designed in Blender, exported as glTF. Game logic is fully separated from the engine.

## Architecture Layers

```
┌─────────────────────────────┐
│  Game Logic                 │  objectives, scoring, state machine
├─────────────────────────────┤
│  Gameplay Systems           │  player controller, triggers, pickups
├─────────────────────────────┤
│  Scene / ECS                │  entities, components, systems
├─────────────────────────────┤
│  Resource Pipeline          │  glTF loader, textures, materials
├─────────────────────────────┤
│  Renderer                   │  pipelines, draw calls, passes
├─────────────────────────────┤
│  Vulkan Backend             │  device, swapchain, memory, sync (VMA)
└─────────────────────────────┘
```

**Rule:** Dependencies only point downward. Game logic never touches Vulkan. Renderer never knows about objectives.

## Vulkan Features
- **API:** Vulkan 1.3
- `dynamicRendering` — no VkRenderPass or VkFramebuffer.
- `synchronization2` — VkImageMemoryBarrier2 for layout transitions.
- **Per-swapchain-image sync:** Semaphores, fences, command buffers arrayed to swapchain image count.
- **Push Constants** for MVP matrix (64 bytes).
- **Depth buffer:** D32_SFLOAT, device-local.
- **Memory:** VMA (VulkanMemoryAllocator) — no manual vkAllocateMemory per resource.
- **Descriptor sets** added later for UBOs, textures, shadow maps.
- **Deletion queue:** Frame-delayed resource destruction keyed to swapchain fences.

## Data Model
- **Vertex (current):** `{ float pos[3]; float normal[3]; float uv[2]; float color[3]; }`.
- **Entity:** uint32 ID. Components attached by type.
- **Core components:** `Transform`, `MeshRenderer`, `RigidBody`, `BoxCollider`, `TriggerVolume`, `ParallaxLayer`, `SineAnimation`.
- **Mesh/Texture/Material:** Opaque handles returned by resource manager. Game code never touches raw Vulkan objects.

## ECS Rules
- **ComponentArray<T>** uses dense array + sparse-set mapping for O(1) lookup.
- **NEVER cache component pointers.** Systems hold EntityIDs and look up components every frame. Swap-and-pop invalidates raw pointers/indices.
- Systems iterate component arrays directly — cache-friendly, data-oriented.

## 2.5D Conventions
- **Gameplay plane:** XY. Player moves left/right (X), jumps (Y). Z is locked to 0 for gameplay entities.
- **Camera:** 3/4 elevated orbit view. Smoothed follow with configurable height/dist/angle/look_y. Debug mode (~) for live tuning + sun orbit controls.
- **Sun:** Spherical coordinates (azimuth + elevation). Controllable via debug keys 1-4.
- **Collision:** AABB in XY only. Z ignored for gameplay.
- **Level depth:** Background meshes at Z < 0, foreground at Z > 0 for visual parallax.

## Physics Rules
- **Fixed timestep accumulator** for physics/collision (e.g. 60Hz). Renderer runs at display rate with interpolation. Prevents variable jump heights and collision tunneling.
- **Internal edge fix:** Merge adjacent static floor colliders at level load, or use raycast-based grounding to avoid seam snagging between adjacent AABBs.

## Frame Execution Order
Strict phase order prevents camera jitter and 1-frame lag:
```
Input → Game Logic → Physics/Collision → Late Update (Camera) → Render
```

## Renderer Rules
- **Sort draw list by MaterialHandle** before drawing. Bind pipeline + descriptor set once per material, issue all draw calls for that material. Prevents descriptor set thrashing.
- **No backface culling** (`VK_CULL_MODE_NONE`) — required for flat meshes (flags, signs) and asset pack models.
- **Alpha blending** (`SRC_ALPHA / ONE_MINUS_SRC_ALPHA`) + `discard` for alpha < 0.1 — enables transparent cloud sprites.
- **Distance fog:** SceneData UBO carries `camera_pos`, `fog_color`, `fog_params` (start/end). Fragment shader blends to sky-blue horizon with quadratic falloff.
- **Deletion queue:** When game code frees a resource handle, push Vulkan objects into a per-frame queue. Only call vkDestroy once the corresponding swapchain fence has signaled.

## Blender → Engine Pipeline
```
Blender (.blend) → export glTF 2.0 (.glb) → cgltf.h loads meshes/transforms/materials → spawn entities
```
- **Scene loading:** `load_glb(path, world)` — loads full glTF scene, creates entities from nodes
- **Tile loading:** `load_glb_tile(path, world, position, is_static)` — loads single GLB as a reusable tile at a position. Mesh, material, and half-extents cached globally for reuse across instances.
- **Asset loading:** `load_glb_asset(path)` — returns `TileAsset{mesh, material}` without creating an entity. Used for player model and reusable props.
- **Texture priority:** glTF PBR base color texture first (embedded or external), then name-based procedural, then default grey
- **Global texture cache:** External textures cached by resolved path — same colormap.png shared across all tiles
- **Name-based object recognition:** `ground` (grass), `platform` (brick), `wall` (wall brick), `tree` (bark scenery)
- **Procedural levels:** Game code places tiles programmatically using `load_glb_tile()` — Mario-style level design from individual asset pieces
- Adjacent static platforms → step-up threshold (0.15) resolves edge snagging

## Git Strategy
```
main              ← stable, only merged into when a phase is complete
  └── dev         ← daily work, merge feature branches here
       └── feature/phase-N-description  ← one branch per phase
```
- **main** = always builds and runs. Tag each phase completion (e.g. `v0.4-engine-split`).
- **dev** = working integration branch. Merge feature branches into dev.
- **feature/*** = one per phase (e.g. `feature/phase-4-engine-split`). Short-lived — merge to dev and delete.
- Never commit directly to main.
- Merge dev → main at phase completion, tag it.

## Tech Stack
- **OS:** CachyOS (Linux/Arch)
- **GPU:** NVIDIA RTX 3060 Ti (8GB)
- **API:** Vulkan 1.3
- **Memory:** VMA (VulkanMemoryAllocator)
- **Math:** GLM (radians, depth zero-to-one)
- **Audio:** Miniaudio (single-header)
- **Build:** CMake 3.20+, C++20, glslc for SPIR-V
- **Asset loading:** cgltf.h (glTF), stb_image.h (textures)
- **Shaders:** GLSL 450, compiled to SPIR-V via glslc

## Phases Overview
| Phase | Name | What you learn |
|-------|------|----------------|
| 1-3 | Foundation ✅ | Vulkan basics, window, pipeline, geometry |
| 4 | Crawl: Engine/Game Split ✅ | Architecture, abstraction |
| 5 | Crawl: Components ✅ | ECS-lite, sparse sets, data-oriented thinking |
| 6 | Walk: 2.5D Movement ✅ | Fixed timestep, platformer physics, side-scroll camera |
| 7 | Walk: Asset Pipeline ✅ | VMA, staging buffers, glTF, deletion queue |
| 8 | Walk: Textures & Materials ✅ | Descriptor sets, samplers, UBOs, draw sorting |
| 9 | Run: Lighting ✅ | Normals, diffuse shading, sun |
| 10 | Run: Shadows ✅ | Multi-pass rendering, depth sampling |
| 11 | Run: Sky & Polish ✅ | Skybox/procedural sky, parallax |
| 11.5 | Optimizations & Polish ✅ | Mesh dedup, camera refinement, glTF texture loading |
| 12 | Run: Audio ✅ | Miniaudio, procedural sounds, background music |
| 13 | Gameplay: Framework ✅ | State machine, events, triggers, timers |
| 14 | Gameplay: The Game ✅ | Objectives, lives, win/lose, HUD |
| 15 | Scenery & Billboards ✅ | Billboard quads, cloud sprites, parallax layers, static props |
| 16 | Animations & LODs ✅ | Sine animation, distance fog, alpha blending |
