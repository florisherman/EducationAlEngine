#pragma once

#include "ecs.h"
#include "components.h"

struct EventBus;  // forward declare

// ── World ───────────────────────────────────────────────────────────
struct World {
    EntityManager              entities;
    ComponentArray<Transform>  transforms;
    ComponentArray<MeshRenderer> renderers;
    ComponentArray<RigidBody>  rigidbodies;
    ComponentArray<BoxCollider>   colliders;
    ComponentArray<ParallaxLayer> parallax_layers;
    ComponentArray<TriggerVolume> triggers;
    ComponentArray<SineAnimation> sine_animations;

    void destroy(Entity e) {
        if (transforms.has(e))       transforms.remove(e);
        if (renderers.has(e))        renderers.remove(e);
        if (rigidbodies.has(e))      rigidbodies.remove(e);
        if (colliders.has(e))        colliders.remove(e);
        if (parallax_layers.has(e))  parallax_layers.remove(e);
        if (triggers.has(e))         triggers.remove(e);
        if (sine_animations.has(e))  sine_animations.remove(e);
        entities.destroy(e);
    }
};

// ── Systems (free functions) ────────────────────────────────────────
void save_prev_transforms(World& world);
void render_system(World& world, float alpha);
void physics_system(World& world, float dt);
void collision_system(World& world);
void camera_system(const glm::vec3& target, float dt);
void trigger_system(World& world, Entity player, EventBus& events);
void sine_animation_system(World& world, float time);
bool is_camera_debug();
