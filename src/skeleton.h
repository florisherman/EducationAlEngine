#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <vector>
#include <string>
#include "engine.h"

// ── Bone ────────────────────────────────────────────────────────────
struct Bone {
    std::string name;
    int32_t     parent_index = -1;  // -1 = root bone
    glm::mat4   inverse_bind = glm::mat4(1.0f);
};

// ── Skeleton ────────────────────────────────────────────────────────
struct Skeleton {
    std::vector<Bone> bones;

    int32_t find_bone(const std::string& name) const {
        for (int32_t i = 0; i < (int32_t)bones.size(); ++i)
            if (bones[i].name == name) return i;
        return -1;
    }
};

// ── Animation Keyframes ─────────────────────────────────────────────
struct TranslationKey { float time; glm::vec3 value; };
struct RotationKey    { float time; glm::quat value; };
struct ScaleKey       { float time; glm::vec3 value; };

struct BoneChannel {
    int32_t bone_index = -1;
    std::vector<TranslationKey> translations;
    std::vector<RotationKey>    rotations;
    std::vector<ScaleKey>       scales;
};

// ── Animation Clip ──────────────────────────────────────────────────
struct AnimationClip {
    std::string name;
    float       duration = 0.0f;
    std::vector<BoneChannel> channels;
};

// ── Skinned Character Asset (loaded from GLB) ──────────────────────
struct SkinnedCharacterAsset {
    SkinnedMeshHandle          mesh;
    MaterialHandle             material;
    Skeleton                   skeleton;
    std::vector<AnimationClip> clips;
};
