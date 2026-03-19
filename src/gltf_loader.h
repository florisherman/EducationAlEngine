#pragma once

#include "world.h"
#include <glm/glm.hpp>

// Load a .glb scene: creates entities with Transform + MeshRenderer + BoxCollider (for static platforms).
void load_glb(const char* path, World& world);

// Load a single .glb tile at a given position. Optionally adds a static collider.
void load_glb_tile(const char* path, World& world, glm::vec3 position, bool is_static = false);

// Load mesh + material from a .glb file (cached). Returns {mesh, material}.
struct TileAsset { MeshHandle mesh; MaterialHandle material; };
TileAsset load_glb_asset(const char* path);
