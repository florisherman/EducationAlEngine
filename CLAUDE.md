# EducationAl Engine

## Build & Run
```bash
cd build
cmake --build .                # incremental
cmake --build . --clean-first  # clean rebuild
./engine                       # MUST run from build/ (shaders in build/shaders/)
```

## Project Structure
```
src/
  engine.h/cpp      — Engine struct, Vulkan init/cleanup, helpers, App interface, texture/material API
  ecs.h             — EntityManager, ComponentArray<T> (sparse-set)
  components.h      — Transform, MeshRenderer, RigidBody, BoxCollider
  world.h           — World struct (all component arrays), system declarations
  systems.cpp       — render_system, physics_system, collision_system
  geometry.h/cpp    — Vertex/index data, mesh creation
  gltf_loader.h/cpp — Load .glb files into entities (cgltf), procedural textures
  vma_impl.cpp      — VMA implementation (single TU)
  stb_impl.cpp      — stb_image implementation (single TU)
  input.cpp         — Window init, key_held() input query
  renderer.cpp      — Pipeline, descriptor sets, draw_frame()
  main.cpp          — PlatformerApp (game logic, entities)
third_party/        — VMA, stb_image, cgltf (single-header libs)
shaders/            — GLSL sources (compiled to build/shaders/*.spv)
blueprint.md        — Architecture, game design, layer diagram
tasklist.md         — All tasks with status + dev journal
continue.md         — Quick-start prompt for continuing work
```

## Rules
- Read `blueprint.md` for architecture decisions
- Read `tasklist.md` for current progress and next task
- Do NOT reinstall packages — environment is set up
- Do NOT add debug/verbose logging unless asked
- Run engine from `build/` directory (shader paths are relative)
- Verify zero validation errors after every build
- KISS — crawl before walk. No over-engineering.
- No heavy inheritance. Components and free functions.
- 10-Second Rule: if a function takes > 10s to grasp, refactor it
- Naming Rule: use descriptive variable names everywhere. No single-letter (`e`, `m`, `s`) or cryptic abbreviations (`tf`, `rb`, `ci`, `vp`). Names must read like English: `entity`, `mesh`, `transform`, `view_projection`, `buffer_info`.
