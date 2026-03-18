#pragma once

#include "ecs.h"
#include "components.h"

// ── World ───────────────────────────────────────────────────────────
struct World {
    EntityManager              entities;
    ComponentArray<Transform>  transforms;
    ComponentArray<MeshRenderer> renderers;
    ComponentArray<RigidBody>  rigidbodies;
    ComponentArray<BoxCollider> colliders;
};

// ── Systems (free functions) ────────────────────────────────────────
void save_prev_transforms(World& world);
void render_system(World& world, float alpha);
void physics_system(World& world, float dt);
void collision_system(World& world);
void camera_system(const glm::vec3& target, float dt);
