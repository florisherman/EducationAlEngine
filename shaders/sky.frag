#version 450

layout(location = 0) in vec2 screen_uv;

layout(set = 1, binding = 0) uniform SceneData {
    vec4 sun_direction;
    vec4 sun_color;
    vec4 ambient_color;
    mat4 light_vp;
    mat4 inverse_vp;
} scene;

layout(location = 0) out vec4 out_color;

void main() {
    // Unproject screen position to world-space ray direction
    vec4 world_far  = scene.inverse_vp * vec4(screen_uv, 1.0, 1.0);
    vec4 world_near = scene.inverse_vp * vec4(screen_uv, 0.0, 1.0);
    vec3 ray_dir = normalize(world_far.xyz / world_far.w - world_near.xyz / world_near.w);

    // Vertical component for gradient
    float up = ray_dir.y;

    // Sky gradient: horizon → zenith
    vec3 horizon_color = vec3(0.7, 0.8, 0.95);
    vec3 zenith_color  = vec3(0.25, 0.45, 0.85);
    vec3 ground_color  = vec3(0.35, 0.35, 0.3);

    vec3 sky;
    if (up > 0.0) {
        sky = mix(horizon_color, zenith_color, pow(up, 0.5));
    } else {
        sky = mix(horizon_color, ground_color, pow(-up, 0.7));
    }

    // Sun disk
    float sun_dot = dot(ray_dir, scene.sun_direction.xyz);
    float sun_intensity = smoothstep(0.997, 0.9995, sun_dot);
    sky = mix(sky, vec3(1.0, 0.95, 0.8), sun_intensity);

    // Sun glow halo
    sky += vec3(0.3, 0.2, 0.1) * pow(max(sun_dot, 0.0), 64.0);

    out_color = vec4(sky, 1.0);
}
