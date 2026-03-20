#pragma once

#include <vector>
#include <functional>

// ── Game Timer ──────────────────────────────────────────────────────
// Pauseable game clock with delayed callbacks. Separate from engine time.
struct GameTimer {
    float elapsed = 0.0f;
    bool  paused  = false;

    void update(float dt) {
        if (paused) return;
        elapsed += dt;

        // Process pending timers
        for (auto it = timers.begin(); it != timers.end(); ) {
            it->remaining -= dt;
            if (it->remaining <= 0.0f) {
                it->callback();
                it = timers.erase(it);
            } else {
                ++it;
            }
        }
    }

    void set_timer(float seconds, std::function<void()> callback) {
        timers.push_back({seconds, std::move(callback)});
    }

    void pause()  { paused = true; }
    void resume() { paused = false; }
    void reset()  { elapsed = 0.0f; timers.clear(); paused = false; }

private:
    struct DelayedCallback {
        float                   remaining;
        std::function<void()>   callback;
    };
    std::vector<DelayedCallback> timers;
};
