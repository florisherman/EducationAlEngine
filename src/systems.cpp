#include "world.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>

// ── Save Previous Transforms (before physics) ──────────────────────
void save_prev_transforms(World& world) {
    for (uint32_t i = 0; i < world.transforms.size(); ++i) {
        auto& tf = world.transforms.data()[i];
        tf.prev_position = tf.position;
    }
}

// ── Render System ───────────────────────────────────────────────────
void render_system(World& world, float alpha) {
    for (uint32_t i = 0; i < world.renderers.size(); ++i) {
        Entity e = world.renderers.entities()[i];
        if (!world.transforms.has(e)) continue;

        const auto& tf = world.transforms.get(e);
        const auto& mr = world.renderers.data()[i];

        // Interpolate between previous and current position
        glm::vec3 pos = glm::mix(tf.prev_position, tf.position, alpha);
        glm::mat4 model = glm::translate(glm::mat4(1.0f), pos);
        model = glm::scale(model, tf.scale);
        submit_draw(mr.mesh, model);
    }
}

// ── Physics System ──────────────────────────────────────────────────
void physics_system(World& world, float dt) {
    constexpr float GRAVITY = -15.0f;  // tuned for platformer feel

    for (uint32_t i = 0; i < world.rigidbodies.size(); ++i) {
        Entity e = world.rigidbodies.entities()[i];
        if (!world.transforms.has(e)) continue;

        auto& rb = world.rigidbodies.data()[i];
        auto& tf = world.transforms.get(e);

        if (rb.use_gravity)
            rb.velocity.y += GRAVITY * dt;

        tf.position += rb.velocity * dt;

        // Lock Z for 2.5D
        tf.position.z = 0.0f;
    }
}

// ── AABB Overlap Check ──────────────────────────────────────────────
struct AABB {
    glm::vec3 min, max;
};

static AABB make_aabb(const glm::vec3& pos, const glm::vec3& half) {
    return {pos - half, pos + half};
}

static bool aabb_overlap(const AABB& a, const AABB& b) {
    return a.min.x < b.max.x && a.max.x > b.min.x &&
           a.min.y < b.max.y && a.max.y > b.min.y &&
           a.min.z < b.max.z && a.max.z > b.min.z;
}

// ── Collision System ────────────────────────────────────────────────
void collision_system(World& world) {
    // Collect static colliders
    struct StaticBox { AABB box; };
    std::vector<StaticBox> statics;

    for (uint32_t i = 0; i < world.colliders.size(); ++i) {
        Entity e = world.colliders.entities()[i];
        const auto& col = world.colliders.data()[i];
        if (!col.is_static) continue;
        if (!world.transforms.has(e)) continue;
        const auto& tf = world.transforms.get(e);
        statics.push_back({make_aabb(tf.position, col.half_extents)});
    }

    // Resolve dynamic colliders against statics
    for (uint32_t i = 0; i < world.colliders.size(); ++i) {
        Entity e = world.colliders.entities()[i];
        auto& col = world.colliders.data()[i];
        if (col.is_static) continue;
        if (!world.transforms.has(e)) continue;
        if (!world.rigidbodies.has(e)) continue;

        auto& tf = world.transforms.get(e);
        auto& rb = world.rigidbodies.get(e);
        col.grounded = false;

        for (const auto& s : statics) {
            AABB dyn = make_aabb(tf.position, col.half_extents);
            if (!aabb_overlap(dyn, s.box)) continue;

            // Compute penetration on each axis
            float ox_right = dyn.max.x - s.box.min.x;
            float ox_left  = s.box.max.x - dyn.min.x;
            float oy_top   = dyn.max.y - s.box.min.y;
            float oy_bot   = s.box.max.y - dyn.min.y;

            float pen_x = std::min(ox_right, ox_left);
            float pen_y = std::min(oy_top, oy_bot);

            // Resolve on axis of least penetration
            if (pen_y < pen_x) {
                if (oy_top < oy_bot) {
                    // Hitting ceiling
                    tf.position.y -= oy_top;
                    if (rb.velocity.y > 0.0f) rb.velocity.y = 0.0f;
                } else {
                    // Landing on top
                    tf.position.y += oy_bot;
                    if (rb.velocity.y < 0.0f) rb.velocity.y = 0.0f;
                    col.grounded = true;
                }
            } else {
                if (ox_right < ox_left) {
                    tf.position.x -= ox_right;
                } else {
                    tf.position.x += ox_left;
                }
                rb.velocity.x = 0.0f;
            }
        }
    }
}

// ── Camera System ───────────────────────────────────────────────────
void camera_system(const glm::vec3& target, float dt) {
    constexpr float SMOOTH = 5.0f;
    float t = 1.0f - std::exp(-SMOOTH * dt);
    g.camera_target = glm::mix(g.camera_target, target, t);
    g.camera_pos.x = g.camera_target.x;
    g.camera_pos.y = g.camera_target.y + 1.5f;
    g.camera_pos.z = g.camera_z_dist;
}
