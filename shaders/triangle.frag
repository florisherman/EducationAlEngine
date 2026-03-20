#version 450

layout(location = 0) in vec3 frag_color;
layout(location = 1) in vec3 frag_normal;
layout(location = 2) in vec2 frag_uv;
layout(location = 3) in vec4 frag_light_space_pos;
layout(location = 4) in vec3 frag_world_pos;

layout(set = 0, binding = 0) uniform sampler2D diffuse_texture;

layout(set = 1, binding = 0) uniform SceneData {
    vec4 sun_direction;
    vec4 sun_color;
    vec4 ambient_color;
    mat4 light_vp;
    mat4 inverse_vp;
    vec4 camera_pos;
    vec4 fog_color;
    vec4 fog_params;    // x = start, y = end
} scene;

layout(set = 2, binding = 0) uniform sampler2DShadow shadow_map;

layout(location = 0) out vec4 out_color;

float compute_shadow() {
    // Perspective divide (ortho so w=1, but good practice)
    vec3 proj = frag_light_space_pos.xyz / frag_light_space_pos.w;

    // Vulkan depth is already [0,1], xy needs [-1,1] -> [0,1]
    vec2 shadow_uv = proj.xy * 0.5 + 0.5;
    float current_depth = proj.z;

    // Outside shadow map = fully lit
    if (shadow_uv.x < 0.0 || shadow_uv.x > 1.0 ||
        shadow_uv.y < 0.0 || shadow_uv.y > 1.0)
        return 1.0;

    // PCF 3x3
    float shadow = 0.0;
    vec2 texel_size = 1.0 / textureSize(shadow_map, 0);
    for (int x = -1; x <= 1; x++) {
        for (int y = -1; y <= 1; y++) {
            vec2 offset = vec2(x, y) * texel_size;
            shadow += texture(shadow_map, vec3(shadow_uv + offset, current_depth));
        }
    }
    return shadow / 9.0;
}

void main() {
    vec4 texel = texture(diffuse_texture, frag_uv);
    if (texel.a < 0.1) discard;  // alpha cutout for transparent sprites
    vec3 base_color = texel.rgb * frag_color;

    // Diffuse lighting
    vec3 normal = normalize(frag_normal);
    float diffuse = max(dot(normal, scene.sun_direction.xyz), 0.0);

    // Shadow
    float shadow = compute_shadow();

    vec3 lit_color = base_color * (shadow * diffuse * scene.sun_color.rgb + scene.ambient_color.rgb);

    // Distance fog — blend to horizon color
    float dist = distance(frag_world_pos, scene.camera_pos.xyz);
    float fog_factor = clamp((dist - scene.fog_params.x) / (scene.fog_params.y - scene.fog_params.x), 0.0, 1.0);
    fog_factor = fog_factor * fog_factor;  // quadratic falloff for smoother blend
    lit_color = mix(lit_color, scene.fog_color.rgb, fog_factor);

    out_color = vec4(lit_color, texel.a);
}
