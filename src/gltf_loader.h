#pragma once

#include "world.h"
#include "skeleton.h"
#include <glm/glm.hpp>
#include <vector>

// Level metadata extracted from glTF naming conventions
struct LevelInfo {
    glm::vec3              spawn_position = {0.0f, 1.5f, 0.0f};
    std::vector<glm::vec3> coin_positions;
    std::vector<Entity>    coin_entities;   // filled after coins are spawned
    Entity                 exit_trigger = NULL_ENTITY;
};

// Load a .glb scene: creates entities with Transform + MeshRenderer + BoxCollider.
// Naming conventions: "spawn_player" → spawn pos, "pickup_coin_*" → coin,
// "trigger_exit" → win zone, "platform_*"/"ground_*"/"wall_*" → static collider.
LevelInfo load_glb(const char* path, World& world);

// Load a single .glb tile at a given position. Optionally adds a static collider.
void load_glb_tile(const char* path, World& world, glm::vec3 position, bool is_static = false);

// Load mesh + material from a .glb file (cached). Returns {mesh, material}.
struct TileAsset { MeshHandle mesh; MaterialHandle material; };
TileAsset load_glb_asset(const char* path);

// Load a skinned character from a .glb file (mesh + skeleton + animations).
SkinnedCharacterAsset load_skinned_character(const char* path);

// Load animation clips from a separate .glb file, matching bones by name.
std::vector<AnimationClip> load_animation_from_glb(const char* path, const Skeleton& skeleton);

// Spawn a skinned character entity with Transform + SkinnedMeshRenderer + Animator.
// Returns the entity. Caller should add RigidBody/BoxCollider as needed.
Entity spawn_skinned_character(World& world, SkinnedCharacterAsset& asset,
                               glm::vec3 position, glm::vec3 scale = glm::vec3(1.0f));
