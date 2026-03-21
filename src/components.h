#pragma once

#include <glm/glm.hpp>
#include "handles.h"

// ── Transform ───────────────────────────────────────────────────────
struct Transform {
    glm::vec3 position      = {0.0f, 0.0f, 0.0f};
    glm::vec3 prev_position = {0.0f, 0.0f, 0.0f};  // for render interpolation
    glm::vec3 scale         = {1.0f, 1.0f, 1.0f};
    float     rotation_y    = 0.0f;                  // Y-axis rotation in radians
};

// ── Mesh Renderer ───────────────────────────────────────────────────
struct MeshRenderer {
    MeshHandle     mesh;
    MaterialHandle material;
};

// ── RigidBody ───────────────────────────────────────────────────────
struct RigidBody {
    glm::vec3 velocity    = {0.0f, 0.0f, 0.0f};
    bool      use_gravity = false;
};

// ── Parallax Layer (background depth effect) ────────────────────────
struct ParallaxLayer {
    float depth_factor = 0.5f;  // 0 = static background, 1 = normal foreground
};

// ── Box Collider ────────────────────────────────────────────────────
struct BoxCollider {
    glm::vec3 half_extents = {0.5f, 0.5f, 0.5f};
    bool      is_static    = false;   // static colliders don't move
    bool      grounded     = false;   // touching ground/platform below
};

// ── Sine Animation (bobbing, drifting) ──────────────────────────────
struct SineAnimation {
    glm::vec3 axis      = {0.0f, 1.0f, 0.0f};  // which axis to oscillate on
    float     amplitude = 0.3f;                  // how far to move
    float     frequency = 2.0f;                  // cycles per second
    float     phase     = 0.0f;                  // offset so not all in sync
    glm::vec3 base_position = {0.0f, 0.0f, 0.0f}; // original rest position
};

// ── Trigger Volume ──────────────────────────────────────────────────
// Non-solid overlap zone. Fires TriggerEnter/TriggerExit events.
struct TriggerVolume {
    glm::vec3 half_extents = {0.5f, 0.5f, 0.5f};
    bool      occupied     = false;   // was overlapping last frame
};
