# CONTINUE PROMPT: Phase 20 Hot-Reload — Testing & Polish

**Role:** Senior C++ Engine Architect.
**Context:** Building a 2.5D platformer engine with Vulkan 1.3. Currently on macOS Apple Silicon (M4).

**Core Instruction:** Read `blueprint.md` for architecture context, then read `tasklist.md` for current progress. We are on branch `feature/phase-20-hot-reload`. Phase 20 hot-reload system is fully implemented (TASK-120–136). The engine now loads game logic from a shared library (libgame.dylib) and supports live code reload.

**Git Workflow:**
- Work on `feature/phase-20-hot-reload` branch.
- Phase 19 (skeletal animation) is on a separate branch `feature/phase-19-skeletal-animation`.
- Do NOT merge yet — still testing.

**Rules:**
- Do NOT reinstall packages — the environment is set up.
- Run the engine from `build/` directory after building.
- Zero validation errors required.
- KISS — keep it simple.

---

## Architecture

```
Engine (executable)                     Game (libgame.dylib)
├── Vulkan, GLFW, VMA, audio           ├── game.cpp (all game logic)
├── ECS (World, ComponentArrays)        ├── Includes only: game_interface.h
├── Systems (physics, collision, etc.)  ├── Exports: game_init/update/render/shutdown
├── main.cpp (HotReloadApp)            └── Links: GLM + GLFW (key constants)
│   ├── Builds GameAPI (fn pointers)
│   ├── Builds WorldAPI (fn pointers)
│   ├── Loads libgame.dylib via dlopen
│   ├── FileWatcher polls mtime
│   └── GameState (heap, survives reload)
```

## Key Files
- `src/handles.h` — Shared opaque handles (MeshHandle, TextureHandle, MaterialHandle, SoundHandle, TileAsset)
- `src/game_interface.h` — GameAPI, WorldAPI, GameState structs + C-linkage export macros
- `src/game.cpp` — Game shared library (all game logic, level building, HUD rendering)
- `src/dynamic_lib.h` — Cross-platform dlopen wrapper + GameLibrary manager
- `src/file_watcher.h` — File mtime polling for auto-reload detection
- `src/main.cpp` — Engine host (HotReloadApp, API bridge tables, hot-reload loop)

## How to Test Hot-Reload

1. Build and run the engine:
   ```bash
   cd build
   cmake --build .
   ./engine
   ```

2. While the engine is running, edit `src/game.cpp`. For example:
   - Change `MOVE_SPEED` from 4.0f to 8.0f
   - Change a HUD color
   - Add/remove a level tile

3. In another terminal, rebuild only the game library:
   ```bash
   cd build
   cmake --build . --target game
   ```

4. The engine should detect the change within ~500ms and print:
   ```
   [HOT RELOAD] Success #1 (XXms)
   ```

5. The change should be visible immediately without restarting.

6. Manual controls:
   - **F5** — Force reload now
   - **Shift+F5** — Full restart (shutdown + re-init from scratch)

## What Works
- Game library loads and runs identically to the old monolithic build
- File watcher detects library changes and triggers reload
- Copy-before-load prevents file lock conflicts
- GameState survives reload (player position, score, etc. preserved)
- Fallback: if reload fails, engine keeps running

## Remaining Task
- [TASK-137] This file (continue.md) — done!

## Future Enhancements (not blocking)
- Debug overlay integration (show reload count + timing on screen)
- State version mismatch detection (auto full-restart when GameState layout changes)
- Windows testing (LoadLibrary path)
