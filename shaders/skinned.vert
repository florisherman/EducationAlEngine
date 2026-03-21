#version 450

layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec2 in_uv;
layout(location = 3) in vec3 in_color;
layout(location = 4) in uvec4 in_joints;
layout(location = 5) in vec4 in_weights;

layout(push_constant) uniform PushConstants {
    mat4 mvp;
    mat4 model;
} pc;

layout(set = 1, binding = 0) uniform SceneData {
    vec4 sun_direction;
    vec4 sun_color;
    vec4 ambient_color;
    mat4 light_vp;
    mat4 inverse_vp;
} scene;

layout(set = 3, binding = 0) uniform BonePalette {
    mat4 bones[96];
};

layout(location = 0) out vec3 frag_color;
layout(location = 1) out vec3 frag_normal;
layout(location = 2) out vec2 frag_uv;
layout(location = 3) out vec4 frag_light_space_pos;
layout(location = 4) out vec3 frag_world_pos;

void main() {
    // Blend bone matrices using 4 bone influences
    mat4 skin_matrix =
        in_weights.x * bones[in_joints.x] +
        in_weights.y * bones[in_joints.y] +
        in_weights.z * bones[in_joints.z] +
        in_weights.w * bones[in_joints.w];

    vec4 skinned_pos = skin_matrix * vec4(in_pos, 1.0);
    vec3 skinned_normal = mat3(skin_matrix) * in_normal;

    vec4 world_pos = pc.model * skinned_pos;
    gl_Position = pc.mvp * skinned_pos;
    frag_color  = in_color;
    frag_normal = normalize(mat3(pc.model) * skinned_normal);
    frag_uv     = in_uv;
    frag_light_space_pos = scene.light_vp * world_pos;
    frag_world_pos = world_pos.xyz;
}
