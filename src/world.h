#pragma once

#include "ecs.h"
#include "components.h"

// ── World ───────────────────────────────────────────────────────────
struct World {
    EntityManager              entities;
    ComponentArray<Transform>  transforms;
    ComponentArray<MeshRenderer> renderers;
    ComponentArray<RigidBody>  rigidbodies;
    ComponentArray<BoxCollider>   colliders;
    ComponentArray<ParallaxLayer> parallax_layers;

    void destroy(Entity e) {
        if (transforms.has(e))       transforms.remove(e);
        if (renderers.has(e))        renderers.remove(e);
        if (rigidbodies.has(e))      rigidbodies.remove(e);
        if (colliders.has(e))        colliders.remove(e);
        if (parallax_layers.has(e))  parallax_layers.remove(e);
        entities.destroy(e);
    }
};

// ── Systems (free functions) ────────────────────────────────────────
void save_prev_transforms(World& world);
void render_system(World& world, float alpha);
void physics_system(World& world, float dt);
void collision_system(World& world);
void camera_system(const glm::vec3& target, float dt);
