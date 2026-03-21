#include "animation.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cstring>

// ── Binary search: find the keyframe index just before 'time' ───────
template<typename KeyType>
static uint32_t find_keyframe(const std::vector<KeyType>& keys, float time) {
    if (keys.size() <= 1) return 0;
    for (uint32_t i = 0; i < (uint32_t)keys.size() - 1; ++i) {
        if (time < keys[i + 1].time) return i;
    }
    return (uint32_t)keys.size() - 2;  // clamp to second-to-last
}

// ── Interpolation factor between two keyframes ──────────────────────
template<typename KeyType>
static float key_factor(const std::vector<KeyType>& keys, uint32_t index, float time) {
    float start = keys[index].time;
    float end   = keys[index + 1].time;
    float range = end - start;
    if (range <= 0.0f) return 0.0f;
    return std::clamp((time - start) / range, 0.0f, 1.0f);
}

// ── Sample Animation ────────────────────────────────────────────────
void sample_animation(const AnimationClip& clip, float time,
                      std::vector<BoneLocalTransform>& out_transforms) {
    // Wrap time to loop
    if (clip.duration > 0.0f)
        time = std::fmod(time, clip.duration);

    for (const auto& channel : clip.channels) {
        if (channel.bone_index < 0 || channel.bone_index >= (int32_t)out_transforms.size())
            continue;

        auto& transform = out_transforms[channel.bone_index];

        // Translation
        if (channel.translations.size() == 1) {
            transform.translation = channel.translations[0].value;
        } else if (channel.translations.size() > 1) {
            uint32_t index = find_keyframe(channel.translations, time);
            float factor = key_factor(channel.translations, index, time);
            transform.translation = glm::mix(
                channel.translations[index].value,
                channel.translations[index + 1].value, factor);
        }

        // Rotation (slerp)
        if (channel.rotations.size() == 1) {
            transform.rotation = channel.rotations[0].value;
        } else if (channel.rotations.size() > 1) {
            uint32_t index = find_keyframe(channel.rotations, time);
            float factor = key_factor(channel.rotations, index, time);
            transform.rotation = glm::slerp(
                channel.rotations[index].value,
                channel.rotations[index + 1].value, factor);
        }

        // Scale
        if (channel.scales.size() == 1) {
            transform.scale = channel.scales[0].value;
        } else if (channel.scales.size() > 1) {
            uint32_t index = find_keyframe(channel.scales, time);
            float factor = key_factor(channel.scales, index, time);
            transform.scale = glm::mix(
                channel.scales[index].value,
                channel.scales[index + 1].value, factor);
        }
    }
}

// ── Compute Bone Matrices (forward kinematics) ─────────────────────
void compute_bone_matrices(const Skeleton& skeleton,
                           const std::vector<BoneLocalTransform>& local_transforms,
                           std::vector<glm::mat4>& out_matrices) {
    uint32_t bone_count = (uint32_t)skeleton.bones.size();
    out_matrices.resize(bone_count);

    // Temporary: world-space transforms per bone
    std::vector<glm::mat4> world_transforms(bone_count);

    for (uint32_t i = 0; i < bone_count; ++i) {
        // Compose local TRS matrix
        const auto& local = local_transforms[i];
        glm::mat4 local_matrix = glm::translate(glm::mat4(1.0f), local.translation)
                                * glm::mat4_cast(local.rotation)
                                * glm::scale(glm::mat4(1.0f), local.scale);

        // Multiply by parent's world transform (forward kinematics)
        int32_t parent = skeleton.bones[i].parent_index;
        if (parent >= 0)
            world_transforms[i] = world_transforms[parent] * local_matrix;
        else
            world_transforms[i] = local_matrix;

        // Final bone matrix = world transform * inverse bind
        out_matrices[i] = world_transforms[i] * skeleton.bones[i].inverse_bind;
    }
}
