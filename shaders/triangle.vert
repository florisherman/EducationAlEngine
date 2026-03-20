#version 450

layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec2 in_uv;
layout(location = 3) in vec3 in_color;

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

layout(location = 0) out vec3 frag_color;
layout(location = 1) out vec3 frag_normal;
layout(location = 2) out vec2 frag_uv;
layout(location = 3) out vec4 frag_light_space_pos;
layout(location = 4) out vec3 frag_world_pos;

void main() {
    vec4 world_pos = pc.model * vec4(in_pos, 1.0);
    gl_Position = pc.mvp * vec4(in_pos, 1.0);
    frag_color  = in_color;
    frag_normal = normalize(mat3(pc.model) * in_normal);
    frag_uv     = in_uv;
    frag_light_space_pos = scene.light_vp * world_pos;
    frag_world_pos = world_pos.xyz;
}
