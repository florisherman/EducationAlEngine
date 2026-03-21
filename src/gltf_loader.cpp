#define CGLTF_IMPLEMENTATION
#include "../third_party/cgltf.h"
#include "../third_party/stb_image.h"
#include "gltf_loader.h"
#include "skeleton.h"
#include "engine.h"
#include <cstring>
#include <string>
#include <vector>
#include <unordered_map>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cmath> // For cheap noise functions

// ── Procedural Textures ─────────────────────────────────────────────
static constexpr uint32_t TEX_SIZE = 128;

static MaterialHandle generate_grass_material() {
    std::vector<unsigned char> pixels(TEX_SIZE * TEX_SIZE * 4);
    for (uint32_t y = 0; y < TEX_SIZE; ++y) {
        for (uint32_t x = 0; x < TEX_SIZE; ++x) {
            uint32_t index = (y * TEX_SIZE + x) * 4;
            // Checkerboard grass: two shades of green
            bool checker = ((x / 4) + (y / 4)) % 2 == 0;
            pixels[index + 0] = checker ? 45 : 35;    // R
            pixels[index + 1] = checker ? 120 : 100;   // G
            pixels[index + 2] = checker ? 45 : 35;    // B
            pixels[index + 3] = 255;
        }
    }
    TextureHandle texture = upload_texture(pixels.data(), TEX_SIZE, TEX_SIZE);
    return create_material(texture);
}

// 1. The Fixed Helper (C++ Friendly)
static inline float simple_noise(float x, float y) {
    float dot_product = x * 12.9898f + y * 78.233f;
    float sin_val = std::sin(dot_product) * 43758.5453f;
    // Manual fract: subtract the whole number from the total
    return sin_val - std::floor(sin_val); 
}
// 2. The Full Material Function
static MaterialHandle generate_weathered_brick_material() {
    uint32_t RES = 128; // 128x128 for that 3060 Ti crispness
    std::vector<unsigned char> pixels(RES * RES * 4);

    for (uint32_t y = 0; y < RES; ++y) {
        for (uint32_t x = 0; x < RES; ++x) {
            uint32_t index = (y * RES + x) * 4;

            // Pattern Logic
            bool mortar_h = (y % 16 == 0);
            uint32_t offset = (y / 16) % 2 == 0 ? 0 : 16;
            bool mortar_v = ((x + offset) % 32 == 0);

            // Noise for weathering
            float n_color = simple_noise(x * 0.05f, y * 0.05f);
            float n_edge  = simple_noise(x * 1.5f, y * 1.5f);

            // Brick Colors from your reference image
            glm::vec3 c_red   = {145.0f, 70.0f, 60.0f};  // Terracotta
            glm::vec3 c_light = {180.0f, 120.0f, 85.0f}; // Weathered tan
            glm::vec3 brick   = glm::mix(c_red, c_light, n_color);

            if (mortar_h || mortar_v) {
                if (n_edge < 0.75f) { // Jagged mortar lines
                    pixels[index + 0] = 45; // Dark charcoal mortar
                    pixels[index + 1] = 45;
                    pixels[index + 2] = 48;
                } else { // Chipped brick edge
                    pixels[index + 0] = (unsigned char)brick.x;
                    pixels[index + 1] = (unsigned char)brick.y;
                    pixels[index + 2] = (unsigned char)brick.z;
                }
            } else { // Solid brick face
                pixels[index + 0] = (unsigned char)brick.x;
                pixels[index + 1] = (unsigned char)brick.y;
                pixels[index + 2] = (unsigned char)brick.z;
            }
            pixels[index + 3] = 255;
        }
    }
    TextureHandle texture = upload_texture(pixels.data(), RES, RES);
    return create_material(texture);
}


static MaterialHandle generate_tree_material() {
    std::vector<unsigned char> pixels(TEX_SIZE * TEX_SIZE * 4);
    for (uint32_t y = 0; y < TEX_SIZE; ++y) {
        for (uint32_t x = 0; x < TEX_SIZE; ++x) {
            uint32_t index = (y * TEX_SIZE + x) * 4;
            // Bark-like vertical grain with color variation
            float noise = simple_noise(x * 0.1f, y * 0.3f);
            unsigned char base_r = (unsigned char)(60 + noise * 30);
            unsigned char base_g = (unsigned char)(45 + noise * 25);
            unsigned char base_b = (unsigned char)(25 + noise * 15);
            // Vertical grain lines
            if (x % 8 == 0 || x % 8 == 1) {
                base_r = (unsigned char)(base_r * 0.7f);
                base_g = (unsigned char)(base_g * 0.7f);
                base_b = (unsigned char)(base_b * 0.7f);
            }
            pixels[index + 0] = base_r;
            pixels[index + 1] = base_g;
            pixels[index + 2] = base_b;
            pixels[index + 3] = 255;
        }
    }
    TextureHandle texture = upload_texture(pixels.data(), TEX_SIZE, TEX_SIZE);
    return create_material(texture);
}

static MaterialHandle generate_wall_material() {
    std::vector<unsigned char> pixels(TEX_SIZE * TEX_SIZE * 4);
    for (uint32_t y = 0; y < TEX_SIZE; ++y) {
        for (uint32_t x = 0; x < TEX_SIZE; ++x) {
            uint32_t index = (y * TEX_SIZE + x) * 4;
            // Brick pattern: warm reddish-brown
            bool mortar_h = (y % 8 == 0);
            uint32_t offset = (y / 8) % 2 == 0 ? 0 : 8;
            bool mortar_v = ((x + offset) % 16 == 0);
            if (mortar_h || mortar_v) {
                pixels[index + 0] = 120;
                pixels[index + 1] = 110;
                pixels[index + 2] = 100;
            } else {
                unsigned char variation = (unsigned char)(((x * 11 + y * 7) % 15));
                pixels[index + 0] = (unsigned char)(140 + variation);
                pixels[index + 1] = (unsigned char)(70 + variation);
                pixels[index + 2] = (unsigned char)(60 + variation);
            }
            pixels[index + 3] = 255;
        }
    }
    TextureHandle texture = upload_texture(pixels.data(), TEX_SIZE, TEX_SIZE);
    return create_material(texture);
}

// ── Level Materials (created once per load) ─────────────────────────
struct LevelMaterials {
    MaterialHandle grass;
    MaterialHandle stone;
    MaterialHandle wall;
    MaterialHandle tree;
    bool created = false;
};

static LevelMaterials level_materials;

static void ensure_level_materials() {
    if (level_materials.created) return;
    level_materials.grass = generate_grass_material();
    level_materials.stone = generate_weathered_brick_material();
    level_materials.wall  = generate_wall_material();
    level_materials.tree  = generate_tree_material();
    level_materials.created = true;
}

static MaterialHandle material_for_name(const char* name) {
    if (name && std::strstr(name, "ground"))   return level_materials.grass;
    if (name && std::strstr(name, "platform")) return level_materials.stone;
    if (name && std::strstr(name, "wall"))     return level_materials.wall;
    if (name && std::strstr(name, "tree"))     return level_materials.tree;
    return {UINT32_MAX};
}

// ── Mesh Loading ────────────────────────────────────────────────────
static MeshHandle load_mesh_from_primitive(const cgltf_primitive& primitive, glm::vec3 color) {
    // Find attribute accessors
    const cgltf_accessor* position_accessor = nullptr;
    const cgltf_accessor* normal_accessor   = nullptr;
    const cgltf_accessor* uv_accessor       = nullptr;
    for (cgltf_size i = 0; i < primitive.attributes_count; ++i) {
        if (primitive.attributes[i].type == cgltf_attribute_type_position)
            position_accessor = primitive.attributes[i].data;
        else if (primitive.attributes[i].type == cgltf_attribute_type_normal)
            normal_accessor = primitive.attributes[i].data;
        else if (primitive.attributes[i].type == cgltf_attribute_type_texcoord)
            uv_accessor = primitive.attributes[i].data;
    }
    if (!position_accessor) die("glTF mesh has no position attribute");

    // Read vertex data
    std::vector<Vertex> vertices(position_accessor->count);
    for (cgltf_size i = 0; i < position_accessor->count; ++i) {
        cgltf_accessor_read_float(position_accessor, i, vertices[i].pos, 3);

        if (normal_accessor) {
            cgltf_accessor_read_float(normal_accessor, i, vertices[i].normal, 3);
        } else {
            vertices[i].normal[0] = 0.0f;
            vertices[i].normal[1] = 1.0f;
            vertices[i].normal[2] = 0.0f;
        }

        if (uv_accessor)
            cgltf_accessor_read_float(uv_accessor, i, vertices[i].uv, 2);
        else
            std::memset(vertices[i].uv, 0, sizeof(float) * 2);

        vertices[i].color[0] = color.x;
        vertices[i].color[1] = color.y;
        vertices[i].color[2] = color.z;
    }

    // Read indices
    std::vector<uint16_t> indices;
    if (primitive.indices) {
        indices.resize(primitive.indices->count);
        for (cgltf_size i = 0; i < primitive.indices->count; ++i) {
            indices[i] = (uint16_t)cgltf_accessor_read_index(primitive.indices, i);
        }
    } else {
        // No index buffer — generate sequential indices
        indices.resize(position_accessor->count);
        for (uint16_t i = 0; i < (uint16_t)position_accessor->count; ++i)
            indices[i] = i;
    }

    return upload_mesh(vertices.data(), (uint32_t)vertices.size(),
                       indices.data(), (uint32_t)indices.size());
}

// ── glTF Image Loading ──────────────────────────────────────────────
// Global texture file cache — avoids reloading the same image from different GLBs
static std::unordered_map<std::string, TextureHandle> global_texture_cache;

static TextureHandle load_gltf_image(const cgltf_image* image, const char* glb_path) {
    int width, height, channels;
    unsigned char* pixels = nullptr;

    const char* image_name = image->name ? image->name : "unnamed";

    if (image->buffer_view) {
        // Embedded image — load from buffer
        const uint8_t* buffer_data = cgltf_buffer_view_data(image->buffer_view);
        int buffer_size = (int)image->buffer_view->size;
        pixels = stbi_load_from_memory(buffer_data, buffer_size, &width, &height, &channels, 4);
        if (pixels) std::cout << "  Loaded embedded texture: \"" << image_name << "\" (" << width << "x" << height << ")\n";
    } else if (image->uri) {
        // External image — resolve path relative to the glb file
        std::string base_dir(glb_path);
        size_t last_slash = base_dir.find_last_of('/');
        if (last_slash != std::string::npos) base_dir = base_dir.substr(0, last_slash + 1);
        else base_dir = "";
        std::string full_path = base_dir + image->uri;

        // Check global cache by resolved path
        auto cached = global_texture_cache.find(full_path);
        if (cached != global_texture_cache.end()) return cached->second;

        pixels = stbi_load(full_path.c_str(), &width, &height, &channels, 4);
        if (pixels) {
            std::cout << "  Loaded external texture: \"" << full_path << "\" (" << width << "x" << height << ")\n";
            TextureHandle texture = upload_texture(pixels, (uint32_t)width, (uint32_t)height);
            stbi_image_free(pixels);
            global_texture_cache[full_path] = texture;
            return texture;
        }
    }

    if (!pixels) {
        std::cerr << "  WARNING: Failed to load texture: \"" << image_name << "\"\n";
        return {UINT32_MAX};
    }

    TextureHandle texture = upload_texture(pixels, (uint32_t)width, (uint32_t)height);
    stbi_image_free(pixels);
    return texture;
}

// ── glTF Level Loader ───────────────────────────────────────────────
LevelInfo load_glb(const char* path, World& world) {
    LevelInfo level_info;
    cgltf_options options{};
    cgltf_data* data = nullptr;
    cgltf_result result = cgltf_parse_file(&options, path, &data);
    if (result != cgltf_result_success) die("Failed to parse glTF file");

    result = cgltf_load_buffers(&options, data, path);
    if (result != cgltf_result_success) { cgltf_free(data); die("Failed to load glTF buffers"); }

    // Create procedural textures for level materials
    ensure_level_materials();

    // Cache mesh handles by primitive pointer to avoid duplicate VRAM uploads
    std::unordered_map<const cgltf_primitive*, MeshHandle> mesh_cache;
    // Cache glTF image textures to avoid loading the same image twice
    std::unordered_map<const cgltf_image*, MaterialHandle> gltf_material_cache;

    // Process all nodes
    for (cgltf_size i = 0; i < data->nodes_count; ++i) {
        const cgltf_node& node = data->nodes[i];
        if (!node.mesh) continue;

        // Get node transform
        float matrix[16];
        cgltf_node_transform_world(&node, matrix);

        glm::vec3 position(matrix[12], matrix[13], matrix[14]);
        glm::vec3 scale(
            glm::length(glm::vec3(matrix[0], matrix[1], matrix[2])),
            glm::length(glm::vec3(matrix[4], matrix[5], matrix[6])),
            glm::length(glm::vec3(matrix[8], matrix[9], matrix[10]))
        );

        const char* name = node.name ? node.name : "";

        // ── Naming conventions (no mesh needed) ─────────────────────
        if (std::strstr(name, "spawn_player")) {
            level_info.spawn_position = position;
            continue;
        }
        if (std::strstr(name, "pickup_coin")) {
            level_info.coin_positions.push_back(position);
            continue;
        }

        // Load each primitive — reuse cached mesh if already uploaded
        for (cgltf_size p = 0; p < node.mesh->primitives_count; ++p) {
            const cgltf_primitive* primitive = &node.mesh->primitives[p];

            // Resolve material: glTF texture > name-based procedural > default
            MaterialHandle prim_material = {UINT32_MAX};

            // 1. Try glTF material texture first (Blender-assigned)
            if (primitive->material) {
                const cgltf_material* mat = primitive->material;
                if (mat->has_pbr_metallic_roughness &&
                    mat->pbr_metallic_roughness.base_color_texture.texture &&
                    mat->pbr_metallic_roughness.base_color_texture.texture->image) {

                    const cgltf_image* image = mat->pbr_metallic_roughness.base_color_texture.texture->image;
                    auto cached_mat = gltf_material_cache.find(image);
                    if (cached_mat != gltf_material_cache.end()) {
                        prim_material = cached_mat->second;
                    } else {
                        TextureHandle tex = load_gltf_image(image, path);
                        if (tex.id != UINT32_MAX) {
                            prim_material = create_material(tex);
                            gltf_material_cache[image] = prim_material;
                        }
                    }
                }
            }

            // 2. Fall back to name-based procedural material
            if (prim_material.id == UINT32_MAX) prim_material = material_for_name(name);

            // 3. Final fallback to default material
            if (prim_material.id == UINT32_MAX) prim_material = g.default_material;

            // Textured meshes use white vertex color (texture provides the color)
            bool has_texture = (prim_material.id != g.default_material.id);
            glm::vec3 color = has_texture ? glm::vec3(1.0f) : glm::vec3(0.5f);

            auto cached = mesh_cache.find(primitive);
            MeshHandle mesh_handle;
            if (cached != mesh_cache.end()) {
                mesh_handle = cached->second;
            } else {
                mesh_handle = load_mesh_from_primitive(*primitive, color);
                mesh_cache[primitive] = mesh_handle;
            }

            Entity entity = world.entities.create();
            world.transforms.add(entity, {position, position, scale});
            world.renderers.add(entity, {mesh_handle, prim_material});

            // Trigger exit zone
            if (std::strstr(name, "trigger_exit")) {
                level_info.exit_trigger = entity;
                world.triggers.add(entity, {{0.5f, 1.0f, 0.5f}, false});
            }

            // Static collider for platforms/ground/walls
            bool is_static = (std::strstr(name, "platform") ||
                              std::strstr(name, "ground") ||
                              std::strstr(name, "wall"));
            if (is_static) {
                // Compute half extents from mesh bounds * scale
                const cgltf_accessor* position_accessor = nullptr;
                for (cgltf_size a = 0; a < node.mesh->primitives[p].attributes_count; ++a) {
                    if (node.mesh->primitives[p].attributes[a].type == cgltf_attribute_type_position) {
                        position_accessor = node.mesh->primitives[p].attributes[a].data;
                        break;
                    }
                }
                if (position_accessor && position_accessor->has_min && position_accessor->has_max) {
                    glm::vec3 half_extents(
                        (float)(position_accessor->max[0] - position_accessor->min[0]) * 0.5f * scale.x,
                        (float)(position_accessor->max[1] - position_accessor->min[1]) * 0.5f * scale.y,
                        (float)(position_accessor->max[2] - position_accessor->min[2]) * 0.5f * scale.z
                    );
                    world.colliders.add(entity, {half_extents, true, false});
                }
            }
        }
    }

    cgltf_free(data);
    return level_info;
}

// ── Tile-based GLB Loader ──────────────────────────────────────────
// Global caches for tile assets — avoids reloading the same mesh/texture per tile
static std::unordered_map<std::string, MeshHandle> tile_mesh_cache;
static std::unordered_map<std::string, MaterialHandle> tile_material_cache;
static std::unordered_map<std::string, glm::vec3> tile_half_extents_cache;

void load_glb_tile(const char* path, World& world, glm::vec3 position, bool is_static) {
    std::string path_str(path);

    // Check if we already loaded this tile's mesh
    auto mesh_it = tile_mesh_cache.find(path_str);
    if (mesh_it != tile_mesh_cache.end()) {
        // Reuse cached mesh and material
        Entity entity = world.entities.create();
        world.transforms.add(entity, {position, position, {1.0f, 1.0f, 1.0f}});
        world.renderers.add(entity, {mesh_it->second, tile_material_cache[path_str]});
        if (is_static) {
            world.colliders.add(entity, {tile_half_extents_cache[path_str], true, false});
        }
        return;
    }

    // First time loading this tile — parse the GLB
    cgltf_options options{};
    cgltf_data* data = nullptr;
    cgltf_result result = cgltf_parse_file(&options, path, &data);
    if (result != cgltf_result_success) die("Failed to parse glTF tile");

    result = cgltf_load_buffers(&options, data, path);
    if (result != cgltf_result_success) { cgltf_free(data); die("Failed to load glTF tile buffers"); }

    // Find the first mesh node
    for (cgltf_size i = 0; i < data->nodes_count; ++i) {
        const cgltf_node& node = data->nodes[i];
        if (!node.mesh || node.mesh->primitives_count == 0) continue;

        const cgltf_primitive& primitive = node.mesh->primitives[0];

        // Resolve material from glTF texture
        MaterialHandle material = {UINT32_MAX};
        if (primitive.material) {
            const cgltf_material* mat = primitive.material;
            if (mat->has_pbr_metallic_roughness &&
                mat->pbr_metallic_roughness.base_color_texture.texture &&
                mat->pbr_metallic_roughness.base_color_texture.texture->image) {
                TextureHandle tex = load_gltf_image(
                    mat->pbr_metallic_roughness.base_color_texture.texture->image, path);
                if (tex.id != UINT32_MAX)
                    material = create_material(tex);
            }
        }
        if (material.id == UINT32_MAX) material = g.default_material;

        bool has_texture = (material.id != g.default_material.id);
        glm::vec3 color = has_texture ? glm::vec3(1.0f) : glm::vec3(0.5f);

        MeshHandle mesh = load_mesh_from_primitive(primitive, color);

        // Compute half extents from mesh bounds
        glm::vec3 half_extents(0.25f);
        const cgltf_accessor* pos_accessor = nullptr;
        for (cgltf_size a = 0; a < primitive.attributes_count; ++a) {
            if (primitive.attributes[a].type == cgltf_attribute_type_position) {
                pos_accessor = primitive.attributes[a].data;
                break;
            }
        }
        if (pos_accessor && pos_accessor->has_min && pos_accessor->has_max) {
            half_extents = glm::vec3(
                (float)(pos_accessor->max[0] - pos_accessor->min[0]) * 0.5f,
                (float)(pos_accessor->max[1] - pos_accessor->min[1]) * 0.5f,
                (float)(pos_accessor->max[2] - pos_accessor->min[2]) * 0.5f
            );
        }

        // Cache for reuse
        tile_mesh_cache[path_str] = mesh;
        tile_material_cache[path_str] = material;
        tile_half_extents_cache[path_str] = half_extents;

        // Create the entity
        Entity entity = world.entities.create();
        world.transforms.add(entity, {position, position, {1.0f, 1.0f, 1.0f}});
        world.renderers.add(entity, {mesh, material});
        if (is_static) {
            world.colliders.add(entity, {half_extents, true, false});
        }

        break;  // Only load first mesh node
    }

    cgltf_free(data);
}

TileAsset load_glb_asset(const char* path) {
    std::string path_str(path);

    // If not cached yet, parse and cache the mesh+material
    if (tile_mesh_cache.find(path_str) == tile_mesh_cache.end()) {
        cgltf_options options{};
        cgltf_data* data = nullptr;
        cgltf_result result = cgltf_parse_file(&options, path, &data);
        if (result != cgltf_result_success) die("Failed to parse glTF asset");
        result = cgltf_load_buffers(&options, data, path);
        if (result != cgltf_result_success) { cgltf_free(data); die("Failed to load glTF asset buffers"); }

        // Try meshes array directly (some GLBs have meshes not referenced by nodes)
        bool found = false;
        for (cgltf_size i = 0; i < data->meshes_count && !found; ++i) {
            const cgltf_mesh& mesh = data->meshes[i];
            if (mesh.primitives_count == 0) continue;
            const cgltf_primitive& primitive = mesh.primitives[0];

            MaterialHandle material = {UINT32_MAX};
            if (primitive.material) {
                const cgltf_material* mat = primitive.material;
                if (mat->has_pbr_metallic_roughness &&
                    mat->pbr_metallic_roughness.base_color_texture.texture &&
                    mat->pbr_metallic_roughness.base_color_texture.texture->image) {
                    TextureHandle tex = load_gltf_image(
                        mat->pbr_metallic_roughness.base_color_texture.texture->image, path);
                    if (tex.id != UINT32_MAX)
                        material = create_material(tex);
                }
            }
            if (material.id == UINT32_MAX) material = g.default_material;

            bool has_texture = (material.id != g.default_material.id);
            glm::vec3 color = has_texture ? glm::vec3(1.0f) : glm::vec3(0.5f);

            tile_mesh_cache[path_str] = load_mesh_from_primitive(primitive, color);
            tile_material_cache[path_str] = material;
            found = true;
        }
        cgltf_free(data);
    }

    return {tile_mesh_cache[path_str], tile_material_cache[path_str]};
}

// ── Skinned Mesh Loading (JOINTS_0 + WEIGHTS_0) ─────────────────────
static SkinnedMeshHandle load_skinned_mesh_from_primitive(
        const cgltf_primitive& primitive, glm::vec3 color) {
    // Find attribute accessors
    const cgltf_accessor* position_accessor = nullptr;
    const cgltf_accessor* normal_accessor   = nullptr;
    const cgltf_accessor* uv_accessor       = nullptr;
    const cgltf_accessor* joints_accessor   = nullptr;
    const cgltf_accessor* weights_accessor  = nullptr;

    for (cgltf_size i = 0; i < primitive.attributes_count; ++i) {
        switch (primitive.attributes[i].type) {
            case cgltf_attribute_type_position: position_accessor = primitive.attributes[i].data; break;
            case cgltf_attribute_type_normal:   normal_accessor   = primitive.attributes[i].data; break;
            case cgltf_attribute_type_texcoord: uv_accessor       = primitive.attributes[i].data; break;
            case cgltf_attribute_type_joints:   joints_accessor   = primitive.attributes[i].data; break;
            case cgltf_attribute_type_weights:  weights_accessor  = primitive.attributes[i].data; break;
            default: break;
        }
    }
    if (!position_accessor) die("Skinned mesh has no position attribute");
    if (!joints_accessor || !weights_accessor) die("Skinned mesh missing JOINTS_0 or WEIGHTS_0");

    // Read vertex data
    std::vector<SkinnedVertex> vertices(position_accessor->count);
    for (cgltf_size i = 0; i < position_accessor->count; ++i) {
        auto& vertex = vertices[i];
        cgltf_accessor_read_float(position_accessor, i, vertex.pos, 3);

        if (normal_accessor) {
            cgltf_accessor_read_float(normal_accessor, i, vertex.normal, 3);
        } else {
            vertex.normal[0] = 0.0f; vertex.normal[1] = 1.0f; vertex.normal[2] = 0.0f;
        }

        if (uv_accessor)
            cgltf_accessor_read_float(uv_accessor, i, vertex.uv, 2);
        else
            std::memset(vertex.uv, 0, sizeof(float) * 2);

        vertex.color[0] = color.x;
        vertex.color[1] = color.y;
        vertex.color[2] = color.z;

        // Read joint indices (cgltf gives uint, we store uint16)
        cgltf_uint joint_values[4] = {0, 0, 0, 0};
        cgltf_accessor_read_uint(joints_accessor, i, joint_values, 4);
        for (int j = 0; j < 4; ++j)
            vertex.joints[j] = (uint16_t)joint_values[j];

        // Read weights
        cgltf_accessor_read_float(weights_accessor, i, vertex.weights, 4);
    }

    // Read indices
    std::vector<uint16_t> indices;
    if (primitive.indices) {
        indices.resize(primitive.indices->count);
        for (cgltf_size i = 0; i < primitive.indices->count; ++i)
            indices[i] = (uint16_t)cgltf_accessor_read_index(primitive.indices, i);
    } else {
        indices.resize(position_accessor->count);
        for (uint16_t i = 0; i < (uint16_t)position_accessor->count; ++i)
            indices[i] = i;
    }

    return upload_skinned_mesh(vertices.data(), (uint32_t)vertices.size(),
                               indices.data(), (uint32_t)indices.size());
}

// ── Check if a primitive has skinning attributes ────────────────────
static bool primitive_is_skinned(const cgltf_primitive& primitive) {
    for (cgltf_size i = 0; i < primitive.attributes_count; ++i)
        if (primitive.attributes[i].type == cgltf_attribute_type_joints)
            return true;
    return false;
}

// ── Parse Skeleton from cgltf_skin ──────────────────────────────────
static Skeleton parse_skeleton(const cgltf_skin* skin, [[maybe_unused]] const cgltf_data* data) {
    Skeleton skeleton;
    skeleton.bones.resize(skin->joints_count);

    for (cgltf_size i = 0; i < skin->joints_count; ++i) {
        const cgltf_node* joint_node = skin->joints[i];
        skeleton.bones[i].name = joint_node->name ? joint_node->name : "";

        // Find parent index within the skin's joint list
        skeleton.bones[i].parent_index = -1;
        if (joint_node->parent) {
            for (cgltf_size j = 0; j < skin->joints_count; ++j) {
                if (skin->joints[j] == joint_node->parent) {
                    skeleton.bones[i].parent_index = (int32_t)j;
                    break;
                }
            }
        }
    }

    // Read inverse bind matrices
    if (skin->inverse_bind_matrices) {
        for (cgltf_size i = 0; i < skin->joints_count; ++i) {
            float matrix[16];
            cgltf_accessor_read_float(skin->inverse_bind_matrices, i, matrix, 16);
            // cgltf gives column-major, glm::mat4 is also column-major
            std::memcpy(&skeleton.bones[i].inverse_bind, matrix, sizeof(float) * 16);
        }
    }

    std::cout << "  Skeleton: " << skeleton.bones.size() << " bones\n";
    for (const auto& bone : skeleton.bones)
        std::cout << "    " << bone.name << " (parent: " << bone.parent_index << ")\n";

    return skeleton;
}

// ── Parse Animation Clips from cgltf ────────────────────────────────
static std::vector<AnimationClip> parse_animations(
        const cgltf_data* data, const cgltf_skin* skin) {
    std::vector<AnimationClip> clips;

    for (cgltf_size anim_idx = 0; anim_idx < data->animations_count; ++anim_idx) {
        const cgltf_animation& anim = data->animations[anim_idx];
        AnimationClip clip;
        clip.name = anim.name ? anim.name : "unnamed";
        clip.duration = 0.0f;

        // Build channels per bone
        std::unordered_map<int32_t, size_t> bone_to_channel;

        for (cgltf_size ch = 0; ch < anim.channels_count; ++ch) {
            const cgltf_animation_channel& channel = anim.channels[ch];
            const cgltf_animation_sampler& sampler = *channel.sampler;
            if (!channel.target_node) continue;

            // Find this node's index in the skin's joint list
            int32_t bone_index = -1;
            for (cgltf_size j = 0; j < skin->joints_count; ++j) {
                if (skin->joints[j] == channel.target_node) {
                    bone_index = (int32_t)j;
                    break;
                }
            }
            if (bone_index < 0) continue;  // not a bone we care about

            // Get or create channel
            if (bone_to_channel.find(bone_index) == bone_to_channel.end()) {
                bone_to_channel[bone_index] = clip.channels.size();
                BoneChannel bone_channel;
                bone_channel.bone_index = bone_index;
                clip.channels.push_back(bone_channel);
            }
            BoneChannel& bone_channel = clip.channels[bone_to_channel[bone_index]];

            // Read timestamps
            cgltf_size keyframe_count = sampler.input->count;
            std::vector<float> timestamps(keyframe_count);
            for (cgltf_size k = 0; k < keyframe_count; ++k)
                cgltf_accessor_read_float(sampler.input, k, &timestamps[k], 1);

            // Track max time for clip duration
            if (keyframe_count > 0 && timestamps.back() > clip.duration)
                clip.duration = timestamps.back();

            // Read values based on channel type
            switch (channel.target_path) {
                case cgltf_animation_path_type_translation:
                    bone_channel.translations.resize(keyframe_count);
                    for (cgltf_size k = 0; k < keyframe_count; ++k) {
                        bone_channel.translations[k].time = timestamps[k];
                        cgltf_accessor_read_float(sampler.output, k,
                            &bone_channel.translations[k].value.x, 3);
                    }
                    break;

                case cgltf_animation_path_type_rotation:
                    bone_channel.rotations.resize(keyframe_count);
                    for (cgltf_size k = 0; k < keyframe_count; ++k) {
                        bone_channel.rotations[k].time = timestamps[k];
                        float quat[4];
                        cgltf_accessor_read_float(sampler.output, k, quat, 4);
                        // glTF quaternion order: x, y, z, w → glm constructor: w, x, y, z
                        bone_channel.rotations[k].value = glm::quat(quat[3], quat[0], quat[1], quat[2]);
                    }
                    break;

                case cgltf_animation_path_type_scale:
                    bone_channel.scales.resize(keyframe_count);
                    for (cgltf_size k = 0; k < keyframe_count; ++k) {
                        bone_channel.scales[k].time = timestamps[k];
                        cgltf_accessor_read_float(sampler.output, k,
                            &bone_channel.scales[k].value.x, 3);
                    }
                    break;

                default: break;
            }
        }

        std::cout << "  Animation: \"" << clip.name << "\" (" << clip.duration
                  << "s, " << clip.channels.size() << " channels)\n";
        clips.push_back(std::move(clip));
    }

    return clips;
}

// ── Load Skinned Character (mesh + skeleton + animations) ───────────
SkinnedCharacterAsset load_skinned_character(const char* path) {
    cgltf_options options{};
    cgltf_data* data = nullptr;
    cgltf_result result = cgltf_parse_file(&options, path, &data);
    if (result != cgltf_result_success) die("Failed to parse skinned character glTF");

    result = cgltf_load_buffers(&options, data, path);
    if (result != cgltf_result_success) { cgltf_free(data); die("Failed to load skinned character buffers"); }

    std::cout << "Loading skinned character: " << path << "\n";

    SkinnedCharacterAsset asset;

    // Find skin
    if (data->skins_count == 0) { cgltf_free(data); die("No skin found in skinned character"); }
    const cgltf_skin* skin = &data->skins[0];

    // Parse skeleton (TASK-106)
    asset.skeleton = parse_skeleton(skin, data);
    if (asset.skeleton.bones.size() > MAX_BONES)
        die("Skeleton exceeds MAX_BONES limit");

    // Parse animations (TASK-107)
    asset.clips = parse_animations(data, skin);

    // Find first skinned mesh node and load it (TASK-105)
    bool mesh_found = false;
    for (cgltf_size i = 0; i < data->nodes_count && !mesh_found; ++i) {
        const cgltf_node& node = data->nodes[i];
        if (!node.mesh || !node.skin) continue;

        for (cgltf_size p = 0; p < node.mesh->primitives_count && !mesh_found; ++p) {
            const cgltf_primitive& primitive = node.mesh->primitives[p];
            if (!primitive_is_skinned(primitive)) continue;

            // Resolve material
            MaterialHandle material = {UINT32_MAX};
            if (primitive.material) {
                const cgltf_material* mat = primitive.material;
                if (mat->has_pbr_metallic_roughness &&
                    mat->pbr_metallic_roughness.base_color_texture.texture &&
                    mat->pbr_metallic_roughness.base_color_texture.texture->image) {
                    TextureHandle tex = load_gltf_image(
                        mat->pbr_metallic_roughness.base_color_texture.texture->image, path);
                    if (tex.id != UINT32_MAX)
                        material = create_material(tex);
                }
            }
            if (material.id == UINT32_MAX) material = g.default_material;

            bool has_texture = (material.id != g.default_material.id);
            glm::vec3 color = has_texture ? glm::vec3(1.0f) : glm::vec3(0.7f);

            asset.mesh = load_skinned_mesh_from_primitive(primitive, color);
            asset.material = material;
            mesh_found = true;

            // Count vertices for logging
            uint32_t vert_count = 0;
            for (cgltf_size a = 0; a < primitive.attributes_count; ++a)
                if (primitive.attributes[a].type == cgltf_attribute_type_position)
                    { vert_count = (uint32_t)primitive.attributes[a].data->count; break; }
            std::cout << "  Loaded skinned mesh: " << vert_count << " vertices\n";
        }
    }

    if (!mesh_found) { cgltf_free(data); die("No skinned mesh found in character file"); }

    cgltf_free(data);
    return asset;
}

// ── Spawn Skinned Character Entity ──────────────────────────────────
Entity spawn_skinned_character(World& world, SkinnedCharacterAsset& asset,
                               glm::vec3 position, glm::vec3 scale) {
    Entity entity = world.entities.create();

    world.transforms.add(entity, {position, position, scale});

    // Create a per-instance bone palette
    BonePaletteGPU bone_palette = create_bone_palette();
    world.skinned_renderers.add(entity, {asset.mesh, asset.material, bone_palette});

    Animator animator;
    animator.skeleton = &asset.skeleton;
    animator.clips = &asset.clips;
    animator.current_clip = 0;
    animator.playing = true;
    world.animators.add(entity, animator);

    return entity;
}

// ── Load Animation from Separate GLB ────────────────────────────────
std::vector<AnimationClip> load_animation_from_glb(const char* path, const Skeleton& skeleton) {
    cgltf_options options{};
    cgltf_data* data = nullptr;
    cgltf_result result = cgltf_parse_file(&options, path, &data);
    if (result != cgltf_result_success) die("Failed to parse animation glTF");

    result = cgltf_load_buffers(&options, data, path);
    if (result != cgltf_result_success) { cgltf_free(data); die("Failed to load animation buffers"); }

    std::cout << "Loading animations from: " << path << "\n";

    std::vector<AnimationClip> clips;

    // We need to map animation target nodes to our skeleton bones by name
    if (data->skins_count == 0 || data->animations_count == 0) {
        cgltf_free(data);
        return clips;
    }

    const cgltf_skin* skin = &data->skins[0];

    // Build node → skeleton bone index mapping (by name)
    std::unordered_map<const cgltf_node*, int32_t> node_to_bone;
    for (cgltf_size i = 0; i < skin->joints_count; ++i) {
        const char* joint_name = skin->joints[i]->name;
        if (!joint_name) continue;
        int32_t bone_index = skeleton.find_bone(joint_name);
        if (bone_index >= 0)
            node_to_bone[skin->joints[i]] = bone_index;
    }

    for (cgltf_size anim_idx = 0; anim_idx < data->animations_count; ++anim_idx) {
        const cgltf_animation& anim = data->animations[anim_idx];
        AnimationClip clip;
        clip.name = anim.name ? anim.name : "unnamed";
        clip.duration = 0.0f;

        std::unordered_map<int32_t, size_t> bone_to_channel;

        for (cgltf_size ch = 0; ch < anim.channels_count; ++ch) {
            const cgltf_animation_channel& channel = anim.channels[ch];
            const cgltf_animation_sampler& sampler = *channel.sampler;
            if (!channel.target_node) continue;

            auto it = node_to_bone.find(channel.target_node);
            if (it == node_to_bone.end()) continue;
            int32_t bone_index = it->second;

            if (bone_to_channel.find(bone_index) == bone_to_channel.end()) {
                bone_to_channel[bone_index] = clip.channels.size();
                BoneChannel bone_channel;
                bone_channel.bone_index = bone_index;
                clip.channels.push_back(bone_channel);
            }
            BoneChannel& bone_channel = clip.channels[bone_to_channel[bone_index]];

            cgltf_size keyframe_count = sampler.input->count;
            std::vector<float> timestamps(keyframe_count);
            for (cgltf_size k = 0; k < keyframe_count; ++k)
                cgltf_accessor_read_float(sampler.input, k, &timestamps[k], 1);

            if (keyframe_count > 0 && timestamps.back() > clip.duration)
                clip.duration = timestamps.back();

            switch (channel.target_path) {
                case cgltf_animation_path_type_translation:
                    bone_channel.translations.resize(keyframe_count);
                    for (cgltf_size k = 0; k < keyframe_count; ++k) {
                        bone_channel.translations[k].time = timestamps[k];
                        cgltf_accessor_read_float(sampler.output, k,
                            &bone_channel.translations[k].value.x, 3);
                    }
                    break;
                case cgltf_animation_path_type_rotation:
                    bone_channel.rotations.resize(keyframe_count);
                    for (cgltf_size k = 0; k < keyframe_count; ++k) {
                        bone_channel.rotations[k].time = timestamps[k];
                        float quat[4];
                        cgltf_accessor_read_float(sampler.output, k, quat, 4);
                        bone_channel.rotations[k].value = glm::quat(quat[3], quat[0], quat[1], quat[2]);
                    }
                    break;
                case cgltf_animation_path_type_scale:
                    bone_channel.scales.resize(keyframe_count);
                    for (cgltf_size k = 0; k < keyframe_count; ++k) {
                        bone_channel.scales[k].time = timestamps[k];
                        cgltf_accessor_read_float(sampler.output, k,
                            &bone_channel.scales[k].value.x, 3);
                    }
                    break;
                default: break;
            }
        }

        std::cout << "  Animation: \"" << clip.name << "\" (" << clip.duration
                  << "s, " << clip.channels.size() << " channels)\n";
        clips.push_back(std::move(clip));
    }

    cgltf_free(data);
    return clips;
}
