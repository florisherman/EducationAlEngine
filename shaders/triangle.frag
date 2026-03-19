#version 450

layout(location = 0) in vec3 frag_color;
layout(location = 1) in vec3 frag_normal;
layout(location = 2) in vec2 frag_uv;

layout(set = 0, binding = 0) uniform sampler2D diffuse_texture;

layout(set = 1, binding = 0) uniform SceneData {
    vec4 sun_direction;
    vec4 sun_color;
    vec4 ambient_color;
} scene;

layout(location = 0) out vec4 out_color;

void main() {
    vec4 texel = texture(diffuse_texture, frag_uv);
    vec3 base_color = texel.rgb * frag_color;

    // Diffuse lighting: N dot L
    vec3 normal = normalize(frag_normal);
    float diffuse = max(dot(normal, scene.sun_direction.xyz), 0.0);

    vec3 lit_color = base_color * (diffuse * scene.sun_color.rgb + scene.ambient_color.rgb);
    out_color = vec4(lit_color, 1.0);
}
