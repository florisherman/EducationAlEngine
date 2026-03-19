#include "world.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>

// ── Save Previous Transforms (before physics) ──────────────────────
void save_prev_transforms(World& world) {
    for (uint32_t i = 0; i < world.transforms.size(); ++i) {
        auto& transform = world.transforms.data()[i];
        transform.prev_position = transform.position;
    }
}

// ── Render System ───────────────────────────────────────────────────
void render_system(World& world, float alpha) {
    for (uint32_t i = 0; i < world.renderers.size(); ++i) {
        Entity entity = world.renderers.entities()[i];
        if (!world.transforms.has(entity)) continue;

        const auto& transform     = world.transforms.get(entity);
        const auto& mesh_renderer = world.renderers.data()[i];

        // Interpolate between previous and current position
        glm::vec3 position = glm::mix(transform.prev_position, transform.position, alpha);

        // Parallax: offset position to counteract camera movement
        if (world.parallax_layers.has(entity)) {
            float depth_factor = world.parallax_layers.get(entity).depth_factor;
            glm::vec3 parallax_offset = g.camera_target * (1.0f - depth_factor);
            parallax_offset.z = 0.0f;
            position += parallax_offset;
        }

        glm::mat4 model = glm::translate(glm::mat4(1.0f), position);
        model = glm::scale(model, transform.scale);
        submit_draw(mesh_renderer.mesh, mesh_renderer.material, model);
    }
}

// ── Physics System ──────────────────────────────────────────────────
void physics_system(World& world, float dt) {
    constexpr float GRAVITY = -15.0f;  // tuned for platformer feel

    for (uint32_t i = 0; i < world.rigidbodies.size(); ++i) {
        Entity entity = world.rigidbodies.entities()[i];
        if (!world.transforms.has(entity)) continue;

        auto& rigidbody = world.rigidbodies.data()[i];
        auto& transform = world.transforms.get(entity);

        if (rigidbody.use_gravity)
            rigidbody.velocity.y += GRAVITY * dt;

        transform.position += rigidbody.velocity * dt;

        // Lock Z for 2.5D
        transform.position.z = 0.0f;
    }
}

// ── AABB Overlap Check ──────────────────────────────────────────────
struct AABB {
    glm::vec3 min, max;
};

static AABB make_aabb(const glm::vec3& position, const glm::vec3& half_extents) {
    return {position - half_extents, position + half_extents};
}

static bool aabb_overlap(const AABB& first, const AABB& second) {
    return first.min.x < second.max.x && first.max.x > second.min.x &&
           first.min.y < second.max.y && first.max.y > second.min.y &&
           first.min.z < second.max.z && first.max.z > second.min.z;
}

// ── Collision System ────────────────────────────────────────────────
void collision_system(World& world) {
    // Collect static colliders
    struct StaticBox { AABB box; };
    std::vector<StaticBox> statics;

    for (uint32_t i = 0; i < world.colliders.size(); ++i) {
        Entity entity = world.colliders.entities()[i];
        const auto& collider = world.colliders.data()[i];
        if (!collider.is_static) continue;
        if (!world.transforms.has(entity)) continue;
        const auto& transform = world.transforms.get(entity);
        statics.push_back({make_aabb(transform.position, collider.half_extents)});
    }

    // Resolve dynamic colliders against statics
    for (uint32_t i = 0; i < world.colliders.size(); ++i) {
        Entity entity = world.colliders.entities()[i];
        auto& collider = world.colliders.data()[i];
        if (collider.is_static) continue;
        if (!world.transforms.has(entity)) continue;
        if (!world.rigidbodies.has(entity)) continue;

        auto& transform = world.transforms.get(entity);
        auto& rigidbody = world.rigidbodies.get(entity);
        collider.grounded = false;

        for (const auto& static_box : statics) {
            AABB dynamic_box = make_aabb(transform.position, collider.half_extents);
            if (!aabb_overlap(dynamic_box, static_box.box)) continue;

            // Compute penetration on each axis
            float overlap_right  = dynamic_box.max.x - static_box.box.min.x;
            float overlap_left   = static_box.box.max.x - dynamic_box.min.x;
            float overlap_top    = dynamic_box.max.y - static_box.box.min.y;
            float overlap_bottom = static_box.box.max.y - dynamic_box.min.y;

            float penetration_x = std::min(overlap_right, overlap_left);
            float penetration_y = std::min(overlap_top, overlap_bottom);

            // Step-up: if vertical overlap is small, always resolve upward
            // instead of treating the seam as a wall. Prevents edge snagging.
            constexpr float STEP_UP_THRESHOLD = 0.15f;
            bool step_up = (overlap_bottom <= STEP_UP_THRESHOLD && overlap_bottom < overlap_top);

            // Resolve on axis of least penetration (or force Y for step-up)
            if (penetration_y < penetration_x || step_up) {
                if (overlap_top < overlap_bottom) {
                    // Hitting ceiling
                    transform.position.y -= overlap_top;
                    if (rigidbody.velocity.y > 0.0f) rigidbody.velocity.y = 0.0f;
                } else {
                    // Landing on top
                    transform.position.y += overlap_bottom;
                    if (rigidbody.velocity.y < 0.0f) rigidbody.velocity.y = 0.0f;
                    collider.grounded = true;
                }
            } else {
                if (overlap_right < overlap_left) {
                    transform.position.x -= overlap_right;
                } else {
                    transform.position.x += overlap_left;
                }
                rigidbody.velocity.x = 0.0f;
            }
        }
    }
}

// ── Camera System ───────────────────────────────────────────────────
void camera_system(const glm::vec3& target, float dt) {
    // ── 1. SMOOTHING (The "Feel") ───────────────────────────────────
    // Increase for snappy camera, decrease for "lazy" cinematic follow
    const float SMOOTH = 5.0f;
    float interpolation = 1.0f - std::exp(-SMOOTH * dt);
    
    // Smoothly nudge the internal target toward the actual box
    g.camera_target = glm::mix(g.camera_target, target, interpolation);

    // ── 2. CONFIG (The "Angle & Distance") ──────────────────────────
    // TWEAK THESE TO CHANGE THE VIEW:
    float zoom        = 0.5f;   // Larger = further away
    float base_height = 3.0f;   // Y-axis: High = Top-down
    float base_dist   = 5.0f;  // Z-axis: Negative = Flipped view

    // ── 3. CALCULATION ──────────────────────────────────────────────
    float h_off = base_height * zoom;
    float d_off = base_dist   * zoom;

    // ── 4. OUTPUT ───────────────────────────────────────────────────
    // Update the global camera position used by the renderer
    g.camera_pos.x = g.camera_target.x;
    g.camera_pos.y = g.camera_target.y + h_off;
    g.camera_pos.z = g.camera_target.z + d_off;
}
