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

layout(set = 3, binding = 0) uniform BonePalette {
    mat4 bones[96];
};

void main() {
    // Blend bone matrices using 4 bone influences
    mat4 skin_matrix =
        in_weights.x * bones[in_joints.x] +
        in_weights.y * bones[in_joints.y] +
        in_weights.z * bones[in_joints.z] +
        in_weights.w * bones[in_joints.w];

    vec4 skinned_pos = skin_matrix * vec4(in_pos, 1.0);
    gl_Position = pc.mvp * skinned_pos;
}
