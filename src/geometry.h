#pragma once

#include "engine.h"
#include <array>

// ── World constants ─────────────────────────────────────────────────
inline constexpr float PLANE_HALF = 5.0f;   // plane extends -5..+5
inline constexpr float PLANE_Y    = -0.4f;  // plane height
inline constexpr float BOX_HALF   = 0.3f;   // cube half-size
inline constexpr float WALL_H     = 1.0f;   // wall height

// ── Cube ────────────────────────────────────────────────────────────
inline constexpr std::array<Vertex, 8> CUBE_VERTS = {{
    {{-0.3f, -0.3f, -0.3f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}},
    {{ 0.3f, -0.3f, -0.3f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}},
    {{ 0.3f,  0.3f, -0.3f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}},
    {{-0.3f,  0.3f, -0.3f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 1.0f, 0.0f}},
    {{-0.3f, -0.3f,  0.3f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 0.0f, 1.0f}},
    {{ 0.3f, -0.3f,  0.3f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 1.0f, 1.0f}},
    {{ 0.3f,  0.3f,  0.3f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}},
    {{-0.3f,  0.3f,  0.3f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {0.5f, 0.5f, 0.5f}},
}};

inline constexpr std::array<uint16_t, 36> CUBE_INDICES = {{
    0, 1, 2,  2, 3, 0,   // front
    1, 5, 6,  6, 2, 1,   // right
    5, 4, 7,  7, 6, 5,   // back
    4, 0, 3,  3, 7, 4,   // left
    3, 2, 6,  6, 7, 3,   // top
    4, 5, 1,  1, 0, 4,   // bottom
}};

// ── Plane ───────────────────────────────────────────────────────────
inline constexpr float PW = PLANE_HALF;
inline constexpr float PY = PLANE_Y;

inline constexpr std::array<Vertex, 4> PLANE_VERTS = {{
    {{-PW, PY, -PW}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {0.1f, 0.4f, 0.1f}},
    {{ PW, PY, -PW}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f}, {0.1f, 0.5f, 0.1f}},
    {{ PW, PY,  PW}, {0.0f, 1.0f, 0.0f}, {1.0f, 1.0f}, {0.2f, 0.6f, 0.2f}},
    {{-PW, PY,  PW}, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f}, {0.1f, 0.45f, 0.1f}},
}};

inline constexpr std::array<uint16_t, 6> PLANE_INDICES = {{
    0, 1, 2,  0, 2, 3,
}};

// ── Walls ───────────────────────────────────────────────────────────
inline constexpr float WW = PLANE_HALF;
inline constexpr float WY = PLANE_Y;
inline constexpr float WH = WALL_H;

inline constexpr std::array<Vertex, 16> WALL_VERTS = {{
    // Back wall (z = -W), faces toward +Z
    {{-WW, WY, -WW}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f}, {0.4f, 0.2f, 0.2f}},
    {{ WW, WY, -WW}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f}, {0.4f, 0.2f, 0.2f}},
    {{ WW, WY + WH, -WW}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f}, {0.5f, 0.3f, 0.3f}},
    {{-WW, WY + WH, -WW}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f}, {0.5f, 0.3f, 0.3f}},
    // Front wall (z = +W), faces toward -Z
    {{ WW, WY,  WW}, {0.0f, 0.0f, -1.0f}, {0.0f, 0.0f}, {0.4f, 0.2f, 0.2f}},
    {{-WW, WY,  WW}, {0.0f, 0.0f, -1.0f}, {0.0f, 0.0f}, {0.4f, 0.2f, 0.2f}},
    {{-WW, WY + WH,  WW}, {0.0f, 0.0f, -1.0f}, {0.0f, 0.0f}, {0.5f, 0.3f, 0.3f}},
    {{ WW, WY + WH,  WW}, {0.0f, 0.0f, -1.0f}, {0.0f, 0.0f}, {0.5f, 0.3f, 0.3f}},
    // Left wall (x = -W), faces toward +X
    {{-WW, WY,  WW}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}, {0.2f, 0.2f, 0.4f}},
    {{-WW, WY, -WW}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}, {0.2f, 0.2f, 0.4f}},
    {{-WW, WY + WH, -WW}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}, {0.3f, 0.3f, 0.5f}},
    {{-WW, WY + WH,  WW}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}, {0.3f, 0.3f, 0.5f}},
    // Right wall (x = +W), faces toward -X
    {{ WW, WY, -WW}, {-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}, {0.2f, 0.2f, 0.4f}},
    {{ WW, WY,  WW}, {-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}, {0.2f, 0.2f, 0.4f}},
    {{ WW, WY + WH,  WW}, {-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}, {0.3f, 0.3f, 0.5f}},
    {{ WW, WY + WH, -WW}, {-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}, {0.3f, 0.3f, 0.5f}},
}};

inline constexpr std::array<uint16_t, 24> WALL_INDICES = {{
    0,  2,  1,   0,  3,  2,
    4,  6,  5,   4,  7,  6,
    8,  10, 9,   8,  11, 10,
    12, 14, 13,  12, 15, 14,
}};

// ── Unit Cube (for platforms, ±0.5) ─────────────────────────────────
inline constexpr std::array<Vertex, 8> UNIT_CUBE_VERTS = {{
    {{-0.5f, -0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {0.3f, 0.3f, 0.35f}},
    {{ 0.5f, -0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {0.3f, 0.3f, 0.35f}},
    {{ 0.5f,  0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {0.45f, 0.45f, 0.5f}},
    {{-0.5f,  0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {0.45f, 0.45f, 0.5f}},
    {{-0.5f, -0.5f,  0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {0.3f, 0.3f, 0.35f}},
    {{ 0.5f, -0.5f,  0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {0.3f, 0.3f, 0.35f}},
    {{ 0.5f,  0.5f,  0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {0.4f, 0.4f, 0.45f}},
    {{-0.5f,  0.5f,  0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {0.4f, 0.4f, 0.45f}},
}};

// Reuse CUBE_INDICES for unit cube (same topology)

// ── Coin (small yellow unit cube) ───────────────────────────────────
inline constexpr std::array<Vertex, 8> COIN_VERTS = {{
    {{-0.5f, -0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 0.85f, 0.0f}},
    {{ 0.5f, -0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 0.85f, 0.0f}},
    {{ 0.5f,  0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 0.95f, 0.2f}},
    {{-0.5f,  0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 0.95f, 0.2f}},
    {{-0.5f, -0.5f,  0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 0.85f, 0.0f}},
    {{ 0.5f, -0.5f,  0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 0.85f, 0.0f}},
    {{ 0.5f,  0.5f,  0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 0.95f, 0.2f}},
    {{-0.5f,  0.5f,  0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 0.95f, 0.2f}},
}};

// ── Billboard Quad (1x1, centered, faces +Z) ───────────────────────
inline constexpr std::array<Vertex, 4> BILLBOARD_VERTS = {{
    {{-0.5f, -0.5f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f}, {1.0f, 1.0f, 1.0f}},
    {{ 0.5f, -0.5f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 1.0f, 1.0f}},
    {{ 0.5f,  0.5f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f}, {1.0f, 1.0f, 1.0f}},
    {{-0.5f,  0.5f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}},
}};

inline constexpr std::array<uint16_t, 6> BILLBOARD_INDICES = {{
    0, 1, 2,  0, 2, 3,
}};

// ── Billboard slice (custom UV Y range) ─────────────────────────────
// Creates a billboard quad sampling a horizontal strip of a texture.
// uv_top/uv_bottom are in texture space (0 = top of image, 1 = bottom).
inline MeshHandle create_billboard_slice(float uv_top, float uv_bottom) {
    Vertex verts[4] = {
        {{-0.5f, -0.5f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, uv_bottom}, {1.0f, 1.0f, 1.0f}},
        {{ 0.5f, -0.5f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, uv_bottom}, {1.0f, 1.0f, 1.0f}},
        {{ 0.5f,  0.5f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, uv_top},    {1.0f, 1.0f, 1.0f}},
        {{-0.5f,  0.5f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, uv_top},    {1.0f, 1.0f, 1.0f}},
    };
    uint16_t indices[6] = {0, 1, 2, 0, 2, 3};
    return upload_mesh(verts, 4, indices, 6);
}

// ── Mesh handles (set during init) ──────────────────────────────────
struct GameMeshes {
    MeshHandle cube;
    MeshHandle platform;
    MeshHandle coin;
    MeshHandle plane;
    MeshHandle walls;
    MeshHandle billboard;
};

extern GameMeshes game_meshes;
void create_game_meshes();
