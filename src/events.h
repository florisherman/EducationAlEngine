#pragma once

#include "ecs.h"
#include <vector>
#include <functional>

// ── Event Types ─────────────────────────────────────────────────────
enum class EventType {
    TriggerEnter,
    TriggerExit,
    CoinCollected,
    PlayerDied,
    LevelComplete,
};

struct Event {
    EventType type;
    Entity    entity_a = NULL_ENTITY;  // e.g. player
    Entity    entity_b = NULL_ENTITY;  // e.g. trigger/coin
};

// ── Event Bus ───────────────────────────────────────────────────────
// Simple publish/subscribe. Systems publish events, game logic subscribes.
using EventCallback = std::function<void(const Event&)>;

struct EventBus {
    void subscribe(EventType type, EventCallback callback) {
        listeners.push_back({type, std::move(callback)});
    }

    void publish(const Event& event) {
        pending.push_back(event);
    }

    // Flush all pending events — call once per frame after all systems
    void dispatch() {
        for (const auto& event : pending) {
            for (const auto& listener : listeners) {
                if (listener.type == event.type)
                    listener.callback(event);
            }
        }
        pending.clear();
    }

private:
    struct Listener {
        EventType     type;
        EventCallback callback;
    };
    std::vector<Listener> listeners;
    std::vector<Event>    pending;
};
