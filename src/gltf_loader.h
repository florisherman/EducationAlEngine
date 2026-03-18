#pragma once

#include "world.h"

// Load a .glb file: creates entities with Transform + MeshRenderer + BoxCollider (for static platforms).
// Naming convention: nodes starting with "platform" get static colliders.
void load_glb(const char* path, World& world);
