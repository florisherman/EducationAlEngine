#pragma once

#include <glm/glm.hpp>
#include "engine.h"
#include "skeleton.h"
#include "animation.h"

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

// ── Skinned Mesh Renderer ───────────────────────────────────────────
struct SkinnedMeshRenderer {
    SkinnedMeshHandle mesh;
    MaterialHandle    material;
    BonePaletteGPU    bone_palette;  // per-instance GPU bone data
};

// ── Animator (drives skeletal animation playback) ───────────────────
struct Animator {
    Skeleton*                   skeleton = nullptr;  // shared, not owned
    std::vector<AnimationClip>* clips    = nullptr;  // shared, not owned
    int32_t  current_clip  = 0;
    float    time          = 0.0f;
    float    speed         = 1.0f;
    bool     playing       = true;

    // Crossfade state
    int32_t  prev_clip     = -1;
    float    blend_time    = 0.0f;
    float    blend_duration = 0.15f;  // ~150ms crossfade

    // State machine
    AnimState state = AnimState::Idle;
    int32_t clip_idle = 0;
    int32_t clip_walk = -1;
    int32_t clip_jump = -1;
    int32_t clip_fall = -1;

    // Set animation state with crossfade
    void set_state(AnimState new_state) {
        if (new_state == state) return;
        state = new_state;

        int32_t target_clip = clip_idle;
        switch (new_state) {
            case AnimState::Idle: target_clip = clip_idle; break;
            case AnimState::Walk: target_clip = clip_walk; break;
            case AnimState::Jump: target_clip = clip_jump; break;
            case AnimState::Fall: target_clip = clip_fall; break;
        }

        // Fall back to idle if clip not assigned
        if (target_clip < 0) target_clip = clip_idle;
        if (target_clip == current_clip) return;

        prev_clip = current_clip;
        current_clip = target_clip;
        blend_time = 0.0f;
        time = 0.0f;
    }
};
