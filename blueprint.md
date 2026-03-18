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
│  Vulkan Backend             │  device, swapchain, memory, sync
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
- **Descriptor sets** added later for UBOs, textures, shadow maps.

## Data Model
- **Vertex (current):** `{ float pos[3]; float color[3]; }` — upgraded later with normals + UVs.
- **Entity:** uint32 ID. Components attached by type.
- **Core components:** `Transform`, `MeshRenderer`, `RigidBody`, `BoxCollider`, `TriggerVolume`.
- **Mesh/Texture/Material:** Handles returned by resource manager. Game code never touches raw Vulkan objects.

## 2.5D Conventions
- **Gameplay plane:** XY. Player moves left/right (X), jumps (Y). Z is locked to 0 for gameplay entities.
- **Camera:** Fixed side-view. `pos = (player.x, player.y + offset_y, cam_distance)`, `target = (player.x, player.y + offset_y, 0)`.
- **Collision:** AABB in XY only. Z ignored for gameplay.
- **Level depth:** Background meshes at Z < 0, foreground at Z > 0 for visual parallax.

## Blender → Engine Pipeline
```
Blender (.blend) → export glTF 2.0 (.glb) → cgltf.h loads meshes/transforms/materials → spawn entities
```
- Mesh objects → `MeshRenderer` + `Transform` + optional `BoxCollider`
- Empties named `spawn_*` → player/enemy spawn points
- Empties named `trigger_*` → trigger volumes (win zone, death zone, pickup)
- Materials → map to engine materials by name

## Tech Stack
- **OS:** CachyOS (Linux/Arch)
- **GPU:** NVIDIA RTX 3060 Ti (8GB)
- **API:** Vulkan 1.3
- **Math:** GLM (radians, depth zero-to-one)
- **Build:** CMake 3.20+, C++20, glslc for SPIR-V
- **Asset loading:** cgltf.h (glTF), stb_image.h (textures)
- **Shaders:** GLSL 450, compiled to SPIR-V via glslc

## Phases Overview
| Phase | Name | What you learn |
|-------|------|----------------|
| 1-3 | Foundation ✅ | Vulkan basics, window, pipeline, geometry |
| 4 | Crawl: Engine/Game Split | Architecture, abstraction |
| 5 | Crawl: Components | ECS-lite, data-oriented thinking |
| 6 | Walk: 2.5D Movement | Platformer physics, side-scroll camera |
| 7 | Walk: Asset Pipeline | Staging buffers, glTF, loading from disk |
| 8 | Walk: Textures & Materials | Descriptor sets, samplers, UBOs |
| 9 | Run: Lighting | Normals, diffuse shading, sun |
| 10 | Run: Shadows | Multi-pass rendering, depth sampling |
| 11 | Run: Sky & Polish | Skybox/procedural sky |
| 12 | Gameplay: Framework | State machine, events, timers |
| 13 | Gameplay: The Game | Objectives, levels, win/lose |
