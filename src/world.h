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
void render_system(World& world);
void physics_system(World& world, float dt);
void collision_system(World& world);
