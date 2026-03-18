#include "world.h"
#include <glm/gtc/matrix_transform.hpp>

// ── Render System (TASK-16) ─────────────────────────────────────────
void render_system(World& world) {
    for (uint32_t i = 0; i < world.renderers.size(); ++i) {
        Entity e = world.renderers.entities()[i];
        if (!world.transforms.has(e)) continue;

        const auto& tf = world.transforms.get(e);
        const auto& mr = world.renderers.data()[i];

        glm::mat4 model = glm::translate(glm::mat4(1.0f), tf.position);
        model = glm::scale(model, tf.scale);
        submit_draw(mr.mesh, model);
    }
}

// ── Physics System (TASK-17) ────────────────────────────────────────
void physics_system(World& world, float dt) {
    constexpr float GRAVITY = -9.81f;

    for (uint32_t i = 0; i < world.rigidbodies.size(); ++i) {
        Entity e = world.rigidbodies.entities()[i];
        if (!world.transforms.has(e)) continue;

        auto& rb = world.rigidbodies.data()[i];
        auto& tf = world.transforms.get(e);

        if (rb.use_gravity)
            rb.velocity.y += GRAVITY * dt;

        tf.position += rb.velocity * dt;
    }
}

// ── Collision System (TASK-17) ──────────────────────────────────────
void collision_system(World& world) {
    for (uint32_t i = 0; i < world.colliders.size(); ++i) {
        Entity e = world.colliders.entities()[i];
        if (!world.transforms.has(e)) continue;
        if (!world.rigidbodies.has(e)) continue;

        auto& tf = world.transforms.get(e);
        auto& rb = world.rigidbodies.get(e);
        const auto& col = world.colliders.data()[i];

        // Ground collision (hardcoded plane Y for now)
        constexpr float PLANE_Y = -0.4f;
        if (tf.position.y - col.half_extents.y <= PLANE_Y) {
            tf.position.y = PLANE_Y + col.half_extents.y;
            rb.velocity.y = 0.0f;
        }

        // Wall collision (hardcoded plane bounds for now)
        constexpr float PLANE_HALF = 5.0f;
        float wall_limit = PLANE_HALF - col.half_extents.x;
        tf.position.x = glm::clamp(tf.position.x, -wall_limit, wall_limit);
        tf.position.z = glm::clamp(tf.position.z, -wall_limit, wall_limit);
    }
}
