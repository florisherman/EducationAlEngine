#version 450

layout(location = 0) in vec3 frag_color;
layout(location = 1) in vec3 frag_normal;
layout(location = 2) in vec2 frag_uv;

layout(set = 0, binding = 0) uniform sampler2D diffuse_texture;

layout(location = 0) out vec4 out_color;

void main() {
    vec4 texel = texture(diffuse_texture, frag_uv);
    out_color = texel * vec4(frag_color, 1.0);
}
