#pragma once

// ── Opaque Resource Handles ────────────────────────────────────────
// Shared between engine and game code. No Vulkan dependencies.

#include <cstdint>

struct MeshHandle     { uint32_t id = UINT32_MAX; };
struct TextureHandle  { uint32_t id = UINT32_MAX; };
struct MaterialHandle { uint32_t id = UINT32_MAX; };
struct SoundHandle    { uint32_t id = UINT32_MAX; };

// ── Tile Asset (mesh + material pair from a .glb file) ─────────────
struct TileAsset {
    MeshHandle     mesh;
    MaterialHandle material;
};
