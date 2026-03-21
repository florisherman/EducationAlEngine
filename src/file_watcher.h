#pragma once

// ── File Timestamp Watcher ─────────────────────────────────────────
// Polls a file's modification time to detect changes.
// Used to trigger hot-reload when the game library is recompiled.

#include <string>
#include <filesystem>

struct FileWatcher {
    std::string watched_path;
    std::filesystem::file_time_type last_modified;
    float poll_interval  = 0.5f;   // seconds between checks
    float time_since_check = 0.0f;
    float settle_delay   = 0.1f;   // wait after change detected (compiler may still be writing)
    float settle_timer   = 0.0f;
    bool  change_pending = false;

    void start(const std::string& path) {
        watched_path = path;
        if (std::filesystem::exists(path)) {
            last_modified = std::filesystem::last_write_time(path);
        }
    }

    // Call every frame with dt. Returns true once when the file has changed
    // and the settle delay has elapsed.
    bool check(float dt) {
        if (watched_path.empty()) return false;

        // If a change is pending, count down the settle timer
        if (change_pending) {
            settle_timer -= dt;
            if (settle_timer <= 0.0f) {
                change_pending = false;
                // Update last_modified to current
                if (std::filesystem::exists(watched_path)) {
                    last_modified = std::filesystem::last_write_time(watched_path);
                }
                return true;  // ready to reload
            }
            return false;
        }

        // Poll at interval
        time_since_check += dt;
        if (time_since_check < poll_interval) return false;
        time_since_check = 0.0f;

        if (!std::filesystem::exists(watched_path)) return false;

        auto current_modified = std::filesystem::last_write_time(watched_path);
        if (current_modified != last_modified) {
            change_pending = true;
            settle_timer = settle_delay;
        }

        return false;
    }
};
