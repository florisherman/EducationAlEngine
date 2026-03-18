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
        Entity entity;
        if (!free_list.empty()) {
            entity = free_list.back();
            free_list.pop_back();
        } else {
            entity = next_id++;
            assert(entity < MAX_ENTITIES);
            if (entity >= alive.size()) alive.resize(entity + 1, false);
        }
        alive[entity] = true;
        ++count;
        return entity;
    }

    void destroy(Entity entity) {
        assert(entity < alive.size() && alive[entity]);
        alive[entity] = false;
        free_list.push_back(entity);
        --count;
    }

    bool is_alive(Entity entity) const {
        return entity < alive.size() && alive[entity];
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
    void add(Entity entity, const T& component) {
        assert(entity < MAX_ENTITIES);
        if (entity >= sparse.size()) sparse.resize(entity + 1, UINT32_MAX);
        assert(sparse[entity] == UINT32_MAX); // no duplicates
        sparse[entity] = (uint32_t)dense_entity.size();
        dense_entity.push_back(entity);
        dense_data.push_back(component);
    }

    void remove(Entity entity) {
        assert(entity < sparse.size() && sparse[entity] != UINT32_MAX);
        uint32_t index = sparse[entity];
        uint32_t last_index = (uint32_t)dense_entity.size() - 1;

        // Swap-and-pop
        if (index != last_index) {
            dense_entity[index] = dense_entity[last_index];
            dense_data[index]   = dense_data[last_index];
            sparse[dense_entity[index]] = index;
        }
        dense_entity.pop_back();
        dense_data.pop_back();
        sparse[entity] = UINT32_MAX;
    }

    bool has(Entity entity) const {
        return entity < sparse.size() && sparse[entity] != UINT32_MAX;
    }

    T& get(Entity entity) {
        assert(has(entity));
        return dense_data[sparse[entity]];
    }

    const T& get(Entity entity) const {
        assert(has(entity));
        return dense_data[sparse[entity]];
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
