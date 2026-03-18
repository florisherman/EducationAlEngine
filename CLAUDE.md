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
  engine.h/cpp      — Engine struct, Vulkan init/cleanup, helpers
  geometry.h/cpp    — Vertex/index data, buffer creation
  input.cpp         — Window init, key callback
  renderer.cpp      — Pipeline, draw_frame()
  main.cpp          — Game loop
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
