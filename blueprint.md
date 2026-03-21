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
- **SkinnedVertex:** `{ float pos[3]; float normal[3]; float uv[2]; float color[3]; uint16_t joints[4]; float weights[4]; }` — extends Vertex with bone influence data for GPU skinning.
- **Entity:** uint32 ID. Components attached by type.
- **Core components:** `Transform`, `MeshRenderer`, `RigidBody`, `BoxCollider`, `TriggerVolume`, `ParallaxLayer`, `SineAnimation`, `Animator`, `SkinnedMeshRenderer`.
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
Input → Game Logic → Physics/Collision → Late Update (Camera) → Render 3D → Render UI
```

## UI System Rules
- **Bitmap font atlas**: Monospaced ASCII sprite sheet (PNG, 16x16 grid). Single texture, one draw call per text batch.
- **UI pipeline**: Separate Vulkan pipeline — orthographic screen-space projection, no depth test, no lighting, alpha blending. Renders after sky pass (on top of everything).
- **Screen manager**: `ScreenType` enum drives what's visible. Each screen (Title, Playing, Paused, GameOver) has its own update + render. Game world only ticks during `Playing`.
- **Debug overlay**: F3 toggles. Shows FPS, entity count, draw calls, camera/sun/fog state. Semi-transparent background panel. Independent of camera debug (§).

## Skeletal Animation System
- **GPU skinning:** Bone palette UBO (96 mat4s) on descriptor set 3. Vertex shader blends 4 bone matrices per vertex using `joint_indices[4]` + `joint_weights[4]`.
- **SkinnedMeshHandle:** Separate from `MeshHandle` — uses `SkinnedVertex` with 6 vertex attributes (pos, normal, uv, color, joints, weights).
- **Skeleton:** `Bone` array with parent indices + inverse bind matrices. Loaded from `cgltf_skin`. Max 96 bones per skeleton.
- **AnimationClip:** Per-bone keyframes (translation, rotation, scale) with timestamps. Loaded from `cgltf_animation`. Supports separate GLB files for clips.
- **Animation playback:** Binary search keyframes, lerp translation/scale, slerp rotation. Forward kinematics propagates parent→child transforms.
- **Animator component:** Holds current clip, time, playback state. `animation_system()` advances time, samples clip, uploads bone matrices to UBO each frame.
- **AnimState machine:** Idle/Walk/Jump/Fall states. Crossfade blending (~150ms) between states by sampling both clips and lerping bone matrices.
- **Skinned pipeline:** Dedicated vertex shader (`skinned.vert`) + shared fragment shader. Separate pipeline with 4 descriptor set layouts (material + scene + shadow + bone palette). Skinned meshes drawn after unskinned in both shadow and main pass.
- **Mixamo workflow:**
  1. Download character + animations from Mixamo as FBX (with skin)
  2. Import FBX into Blender (File → Import → FBX)
  3. Select armature, Ctrl+A → Apply All Transforms
  4. File → Export → glTF 2.0 (.glb), ensure "Include: Armatures, Skinned Meshes, Animations" are checked
  5. For separate animation GLBs: import each FBX, apply transforms, export as individual GLBs
  6. Place GLBs in `blender_levels/characters/` — CMake copies to `build/characters/`
  7. Load with `load_skinned_character("characters/my-char.glb")`
  8. Load extra animations with `load_animation_from_glb("characters/my-anim.glb", skeleton)`
  - No FBX support in engine — cgltf handles glTF natively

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
- **OS:** CachyOS (Linux/Arch) — also targeting macOS (Apple Silicon) and Windows
- **GPU:** NVIDIA RTX 3060 Ti (8GB) / Apple M-series (MoltenVK) / Windows (any Vulkan GPU)
- **API:** Vulkan 1.3 (MoltenVK on macOS — translates Vulkan to Metal)
- **Memory:** VMA (VulkanMemoryAllocator)
- **Math:** GLM (radians, depth zero-to-one)
- **Audio:** Miniaudio (single-header, cross-platform)
- **Build:** CMake 3.20+, C++20, glslc for SPIR-V
- **Asset loading:** cgltf.h (glTF), stb_image.h (textures)
- **Shaders:** GLSL 450, compiled to SPIR-V via glslc

## Cross-Platform Strategy

### Philosophy
The codebase is already ~95% portable thanks to GLFW, VMA, GLM, miniaudio, stb, and cgltf being cross-platform. The port is mostly about **build system**, **MoltenVK quirks**, and **testing**.

### Platform Matrix
| Platform | GPU API | Window | Audio Backend | Status |
|----------|---------|--------|---------------|--------|
| Linux (x86_64) | Vulkan 1.3 native | GLFW/X11/Wayland | PulseAudio/ALSA | ✅ Primary |
| macOS (Apple Silicon) | MoltenVK (Vulkan→Metal) | GLFW/Cocoa | CoreAudio | 🔧 Porting |
| Windows (x86_64) | Vulkan 1.3 native | GLFW/Win32 | WASAPI/DirectSound | 🔧 Porting |

### macOS / MoltenVK Considerations
- **MoltenVK** translates Vulkan calls to Metal at runtime. Installed via Vulkan SDK for macOS.
- **VK_KHR_portability_subset**: MoltenVK devices advertise this extension — must be enabled during device creation or `vkCreateDevice` fails.
- **VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR**: Required instance flag on macOS to discover MoltenVK devices.
- **Vulkan 1.3 features**: `dynamicRendering` and `synchronization2` are supported by MoltenVK 1.2+. Verify at device creation.
- **Push constant size**: Metal guarantees 4KB, so our 128-byte push constants are safe.
- **Depth format**: `D32_SFLOAT` is universally supported. No change needed.
- **Shadow map**: 2048x2048 depth texture works on all Apple GPUs.
- **No geometry shaders**: We don't use any — safe.
- **Texture formats**: Standard RGBA8/BGRA8 — no issues.

### Windows Considerations
- **Vulkan SDK**: Install LunarG Vulkan SDK (includes glslc, validation layers, Vulkan loader).
- **MSVC vs Clang**: CMake handles compiler detection. Use `target_compile_options` with generator expressions for MSVC flags (`/W4`) vs GCC/Clang (`-Wall`).
- **Window size**: May need DPI-awareness for HiDPI displays.
- **Path separators**: Already using relative paths with forward slashes — works on Windows with `std::ifstream`.

### CMake Cross-Platform Pattern
```cmake
# Platform detection
if(APPLE)
    # MoltenVK portability flags, framework linking
elseif(WIN32)
    # MSVC compile flags, manifest for DPI
else()
    # Linux — current setup
endif()
```

### What Stays the Same (No Changes Needed)
- All game logic, ECS, components, systems
- Shader GLSL source code (SPIR-V is platform-independent)
- Asset loading (cgltf, stb_image)
- Audio (miniaudio auto-selects backend)
- Physics, collision, input (GLFW abstracts all)
- GLM math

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
| 17 | Cross-Platform Port | CMake portability, MoltenVK, Windows, CI |
| 18 | UI & Menu System | Bitmap fonts, HUD, menus, debug overlay |
| 19 | Skeletal Animation | GPU skinning, glTF skins, animation playback, state machine |
