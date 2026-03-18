#pragma once

#include <cstdint>
#include <vector>
#include <cassert>

// ── Entity ──────────────────────────────────────────────────────────
using Entity = uint32_t;
inline constexpr Entity NULL_ENTITY = UINT32_MAX;
inline constexpr uint32_t MAX_ENTITIES = 4096;

// ── Entity Manager ──────────────────────────────────────────────────
struct EntityManager {
    Entity create() {
        Entity e;
        if (!free_list.empty()) {
            e = free_list.back();
            free_list.pop_back();
        } else {
            e = next_id++;
            assert(e < MAX_ENTITIES);
            if (e >= alive.size()) alive.resize(e + 1, false);
        }
        alive[e] = true;
        ++count;
        return e;
    }

    void destroy(Entity e) {
        assert(e < alive.size() && alive[e]);
        alive[e] = false;
        free_list.push_back(e);
        --count;
    }

    bool is_alive(Entity e) const {
        return e < alive.size() && alive[e];
    }

    uint32_t alive_count() const { return count; }

private:
    std::vector<bool>   alive;
    std::vector<Entity> free_list;
    Entity              next_id = 0;
    uint32_t            count   = 0;
};

// ── Component Array (sparse-set) ────────────────────────────────────
template<typename T>
struct ComponentArray {
    void add(Entity e, const T& comp) {
        assert(e < MAX_ENTITIES);
        if (e >= sparse.size()) sparse.resize(e + 1, UINT32_MAX);
        assert(sparse[e] == UINT32_MAX); // no duplicates
        sparse[e] = (uint32_t)dense_entity.size();
        dense_entity.push_back(e);
        dense_data.push_back(comp);
    }

    void remove(Entity e) {
        assert(e < sparse.size() && sparse[e] != UINT32_MAX);
        uint32_t idx = sparse[e];
        uint32_t last = (uint32_t)dense_entity.size() - 1;

        // Swap-and-pop
        if (idx != last) {
            dense_entity[idx] = dense_entity[last];
            dense_data[idx]   = dense_data[last];
            sparse[dense_entity[idx]] = idx;
        }
        dense_entity.pop_back();
        dense_data.pop_back();
        sparse[e] = UINT32_MAX;
    }

    bool has(Entity e) const {
        return e < sparse.size() && sparse[e] != UINT32_MAX;
    }

    T& get(Entity e) {
        assert(has(e));
        return dense_data[sparse[e]];
    }

    const T& get(Entity e) const {
        assert(has(e));
        return dense_data[sparse[e]];
    }

    uint32_t size() const { return (uint32_t)dense_entity.size(); }

    // Iterate all components
    const std::vector<Entity>& entities() const { return dense_entity; }
    T*       data()       { return dense_data.data(); }
    const T* data() const { return dense_data.data(); }

private:
    std::vector<uint32_t> sparse;        // entity → dense index
    std::vector<Entity>   dense_entity;  // dense index → entity
    std::vector<T>        dense_data;    // dense index → component
};
