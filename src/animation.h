#pragma once

#include "skeleton.h"
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <vector>

// ── Animation State (for state machine) ─────────────────────────────
enum class AnimState { Idle, Walk, Jump, Fall };

// ── Per-bone local transform (TRS) ─────────────────────────────────
struct BoneLocalTransform {
    glm::vec3 translation = {0.0f, 0.0f, 0.0f};
    glm::quat rotation    = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    glm::vec3 scale       = {1.0f, 1.0f, 1.0f};
};

// Sample an animation clip at a given time. Returns local transforms per bone.
// Bones without keyframes in this clip get identity transforms.
void sample_animation(const AnimationClip& clip, float time,
                      std::vector<BoneLocalTransform>& out_transforms);

// Compute final bone matrices from local transforms + skeleton hierarchy.
// Result is the array of matrices to upload to the bone palette UBO.
void compute_bone_matrices(const Skeleton& skeleton,
                           const std::vector<BoneLocalTransform>& local_transforms,
                           std::vector<glm::mat4>& out_matrices);
