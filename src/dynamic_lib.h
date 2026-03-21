#pragma once

// ── Dynamic Library Loader ─────────────────────────────────────────
// Cross-platform dlopen/dlclose/dlsym wrapper.
// macOS/Linux: dlfcn.h    Windows: LoadLibrary/FreeLibrary

#include "game_interface.h"
#include <string>
#include <iostream>
#include <filesystem>
#ifdef _WIN32
    #include <windows.h>
    using LibHandle = HMODULE;
#else
    #include <dlfcn.h>
    using LibHandle = void*;
#endif

// ── Low-level dynamic library operations ───────────────────────────

inline LibHandle lib_open(const char* path) {
#ifdef _WIN32
    return LoadLibraryA(path);
#else
    return dlopen(path, RTLD_NOW);
#endif
}

inline void lib_close(LibHandle handle) {
    if (!handle) return;
#ifdef _WIN32
    FreeLibrary(handle);
#else
    dlclose(handle);
#endif
}

inline void* lib_symbol(LibHandle handle, const char* name) {
    if (!handle) return nullptr;
#ifdef _WIN32
    return (void*)GetProcAddress(handle, name);
#else
    return dlsym(handle, name);
#endif
}

inline std::string lib_error() {
#ifdef _WIN32
    DWORD err = GetLastError();
    char buf[256];
    FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM, nullptr, err, 0, buf, sizeof(buf), nullptr);
    return buf;
#else
    const char* err = dlerror();
    return err ? err : "unknown error";
#endif
}

// ── Game Library Manager ───────────────────────────────────────────
// Manages loading/unloading the game shared library and resolving
// the 4 exported function pointers.

struct GameLibrary {
    LibHandle handle = nullptr;

    GameInitFn     game_init     = nullptr;
    GameUpdateFn   game_update   = nullptr;
    GameRenderFn   game_render   = nullptr;
    GameShutdownFn game_shutdown = nullptr;

    std::string source_path;   // original library path (compiler writes here)
    std::string live_path;     // copy we actually load (avoids file-in-use lock)

    bool load(const std::string& library_path) {
        source_path = library_path;

        // Determine live copy path (same dir, "_live" suffix)
        std::filesystem::path source(library_path);
        std::string stem = source.stem().string();
        std::string ext  = source.extension().string();
        live_path = (source.parent_path() / (stem + "_live" + ext)).string();

        // Copy source → live (so compiler can overwrite source while we run)
        std::error_code copy_error;
        std::filesystem::copy_file(source_path, live_path,
            std::filesystem::copy_options::overwrite_existing, copy_error);
        if (copy_error) {
            std::cerr << "[HOT RELOAD] Failed to copy library: " << copy_error.message() << "\n";
            return false;
        }

        // Open the live copy
        handle = lib_open(live_path.c_str());
        if (!handle) {
            std::cerr << "[HOT RELOAD] Failed to load " << live_path << ": " << lib_error() << "\n";
            return false;
        }

        // Resolve function pointers
        game_init     = (GameInitFn)     lib_symbol(handle, "game_init");
        game_update   = (GameUpdateFn)   lib_symbol(handle, "game_update");
        game_render   = (GameRenderFn)   lib_symbol(handle, "game_render");
        game_shutdown = (GameShutdownFn) lib_symbol(handle, "game_shutdown");

        if (!game_init || !game_update || !game_render || !game_shutdown) {
            std::cerr << "[HOT RELOAD] Missing game exports in " << library_path << "\n";
            if (!game_init)     std::cerr << "  - game_init not found\n";
            if (!game_update)   std::cerr << "  - game_update not found\n";
            if (!game_render)   std::cerr << "  - game_render not found\n";
            if (!game_shutdown) std::cerr << "  - game_shutdown not found\n";
            unload();
            return false;
        }

        std::cout << "[HOT RELOAD] Loaded game library: " << library_path << "\n";
        return true;
    }

    void unload() {
        if (handle) {
            lib_close(handle);
            handle = nullptr;
        }
        game_init     = nullptr;
        game_update   = nullptr;
        game_render   = nullptr;
        game_shutdown = nullptr;
    }

    bool is_loaded() const { return handle != nullptr; }

    // Reload: close old, copy new, open new, resolve symbols.
    // Returns true on success. On failure, keeps old function pointers.
    bool reload() {
        // Close old handle
        lib_close(handle);
        handle = nullptr;
        game_init = nullptr;
        game_update = nullptr;
        game_render = nullptr;
        game_shutdown = nullptr;

        // Try loading new version
        if (load(source_path)) {
            return true;
        }

        // Reload failed — we can't restore the old handle (it's closed).
        // The engine will keep running but game functions are null.
        std::cerr << "[HOT RELOAD] Reload FAILED — game functions unavailable until next successful reload\n";

        // Attempt to reload from live copy as last resort
        handle = lib_open(live_path.c_str());
        if (handle) {
            game_init     = (GameInitFn)     lib_symbol(handle, "game_init");
            game_update   = (GameUpdateFn)   lib_symbol(handle, "game_update");
            game_render   = (GameRenderFn)   lib_symbol(handle, "game_render");
            game_shutdown = (GameShutdownFn) lib_symbol(handle, "game_shutdown");
            if (game_init && game_update && game_render && game_shutdown) {
                std::cerr << "[HOT RELOAD] Fell back to previous version\n";
                return false;
            }
        }

        return false;
    }
};
