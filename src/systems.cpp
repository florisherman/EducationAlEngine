#include "world.h"
#include "engine.h"
#include "events.h"
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <iostream>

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
        if (transform.rotation_y != 0.0f)
            model = glm::rotate(model, transform.rotation_y, glm::vec3(0.0f, 1.0f, 0.0f));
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
static float cam_height   = 3.0f;
static float cam_dist     = 12.0f;
static float cam_look_y   = 0.0f;
static float cam_angle    = glm::radians(0.0f);  // straight side view
static bool cam_debug     = false;
static bool tilde_was_pressed = false;

void camera_system(const glm::vec3& target, float dt) {
    // Toggle debug camera with ~ (grave accent) or § (WORLD_1, Mac keyboard)
    bool tilde_pressed = key_held(GLFW_KEY_GRAVE_ACCENT) || key_held(GLFW_KEY_WORLD_1);
    if (tilde_pressed && !tilde_was_pressed) {
        cam_debug = !cam_debug;
        std::cout << (cam_debug ? "Debug ON — arrows: cam | +/-: dist | */div: look | 1-4: sun | 5/6: fog"
                                : "Debug OFF") << "\n";
    }
    tilde_was_pressed = tilde_pressed;

    if (cam_debug) {
        float step = 0.05f;
        // Camera: arrow keys + numpad
        if (key_held(GLFW_KEY_UP))          cam_height += step;
        if (key_held(GLFW_KEY_DOWN))        cam_height -= step;
        if (key_held(GLFW_KEY_RIGHT))       cam_angle  += step * 0.5f;
        if (key_held(GLFW_KEY_LEFT))        cam_angle  -= step * 0.5f;
        if (key_held(GLFW_KEY_KP_ADD))      cam_dist   += step;
        if (key_held(GLFW_KEY_KP_SUBTRACT)) cam_dist   -= step;
        if (key_held(GLFW_KEY_KP_MULTIPLY)) cam_look_y += step;
        if (key_held(GLFW_KEY_KP_DIVIDE))   cam_look_y -= step;

        // Sun orbit: 1/2 = azimuth, 3/4 = elevation
        float sun_step = 0.02f;
        if (key_held(GLFW_KEY_1)) g.sun_azimuth   += sun_step;
        if (key_held(GLFW_KEY_2)) g.sun_azimuth   -= sun_step;
        if (key_held(GLFW_KEY_3)) g.sun_elevation  += sun_step;
        if (key_held(GLFW_KEY_4)) g.sun_elevation  -= sun_step;
        g.sun_elevation = std::clamp(g.sun_elevation, 0.05f, glm::half_pi<float>());

        // Fog: 5/6 = start distance, 7/8 = end distance
        float fog_step = 0.5f;
        if (key_held(GLFW_KEY_5)) g.fog_start = std::max(0.0f, g.fog_start - fog_step);
        if (key_held(GLFW_KEY_6)) g.fog_start += fog_step;
        if (key_held(GLFW_KEY_7)) g.fog_end = std::max(g.fog_start + 1.0f, g.fog_end - fog_step);
        if (key_held(GLFW_KEY_8)) g.fog_end += fog_step;

        std::cout << "CAM: h=" << cam_height
                  << " d=" << cam_dist
                  << " a=" << glm::degrees(cam_angle) << "deg"
                  << " ly=" << cam_look_y
                  << " | SUN: az=" << glm::degrees(g.sun_azimuth) << "deg"
                  << " el=" << glm::degrees(g.sun_elevation) << "deg"
                  << " | FOG: " << g.fog_start << "-" << g.fog_end
                  << "\r" << std::flush;
    }

    // ── 1. SMOOTHING ────────────────────────────────────────────────
    const float SMOOTH = 3.5f;
    float interpolation = 1.0f - std::exp(-SMOOTH * dt);

    glm::vec3 look_target = target + glm::vec3(0.0f, cam_look_y, 0.0f);
    g.camera_target = glm::mix(g.camera_target, look_target, interpolation);

    // ── 2. OUTPUT ───────────────────────────────────────────────────
    glm::vec3 desired_pos = glm::vec3(
        g.camera_target.x + std::sin(cam_angle) * cam_dist,
        g.camera_target.y + cam_height,
        g.camera_target.z + std::cos(cam_angle) * cam_dist
    );
    g.camera_pos = glm::mix(g.camera_pos, desired_pos, interpolation);
}

// ── Trigger System ─────────────────────────────────────────────────
void trigger_system(World& world, Entity player, EventBus& events) {
    if (!world.transforms.has(player)) return;
    const auto& player_pos = world.transforms.get(player).position;
    // Use player collider half-extents if available, otherwise default
    glm::vec3 player_half = {0.4f, 0.45f, 0.3f};
    if (world.colliders.has(player))
        player_half = world.colliders.get(player).half_extents;

    AABB player_box = make_aabb(player_pos, player_half);

    for (uint32_t i = 0; i < world.triggers.size(); ++i) {
        Entity trigger_entity = world.triggers.entities()[i];
        auto& trigger = world.triggers.data()[i];
        if (!world.transforms.has(trigger_entity)) continue;

        const auto& trigger_pos = world.transforms.get(trigger_entity).position;
        AABB trigger_box = make_aabb(trigger_pos, trigger.half_extents);

        bool overlapping = aabb_overlap(player_box, trigger_box);

        if (overlapping && !trigger.occupied) {
            events.publish({EventType::TriggerEnter, player, trigger_entity});
        } else if (!overlapping && trigger.occupied) {
            events.publish({EventType::TriggerExit, player, trigger_entity});
        }
        trigger.occupied = overlapping;
    }
}

// ── Sine Animation System ─────────────────────────────────────────
void sine_animation_system(World& world, float time) {
    for (uint32_t i = 0; i < world.sine_animations.size(); ++i) {
        Entity entity = world.sine_animations.entities()[i];
        if (!world.transforms.has(entity)) continue;

        const auto& anim = world.sine_animations.data()[i];
        auto& transform = world.transforms.get(entity);

        float offset = std::sin(time * anim.frequency * 6.2832f + anim.phase) * anim.amplitude;
        transform.position = anim.base_position + anim.axis * offset;
    }
}
