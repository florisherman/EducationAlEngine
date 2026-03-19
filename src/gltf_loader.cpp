#define CGLTF_IMPLEMENTATION
#include "../third_party/cgltf.h"
#include "gltf_loader.h"
#include "engine.h"
#include <cstring>
#include <vector>
#include <glm/gtc/matrix_transform.hpp>

// ── Procedural Textures ─────────────────────────────────────────────
static constexpr uint32_t TEX_SIZE = 32;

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

static MaterialHandle generate_stone_material() {
    std::vector<unsigned char> pixels(TEX_SIZE * TEX_SIZE * 4);
    for (uint32_t y = 0; y < TEX_SIZE; ++y) {
        for (uint32_t x = 0; x < TEX_SIZE; ++x) {
            uint32_t index = (y * TEX_SIZE + x) * 4;
            // Brick pattern: mortar lines every 8 pixels, offset alternating rows
            bool mortar_h = (y % 8 == 0);
            uint32_t offset = (y / 8) % 2 == 0 ? 0 : 8;
            bool mortar_v = ((x + offset) % 16 == 0);
            if (mortar_h || mortar_v) {
                pixels[index + 0] = 100;  // mortar grey
                pixels[index + 1] = 95;
                pixels[index + 2] = 85;
            } else {
                // Slightly varied stone color
                unsigned char variation = (unsigned char)(((x * 7 + y * 13) % 20));
                pixels[index + 0] = (unsigned char)(110 + variation);
                pixels[index + 1] = (unsigned char)(105 + variation);
                pixels[index + 2] = (unsigned char)(95 + variation);
            }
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
    bool created = false;
};

static LevelMaterials level_materials;

static void ensure_level_materials() {
    if (level_materials.created) return;
    level_materials.grass = generate_grass_material();
    level_materials.stone = generate_stone_material();
    level_materials.wall  = generate_wall_material();
    level_materials.created = true;
}

static MaterialHandle material_for_name(const char* name) {
    if (name && std::strstr(name, "ground"))   return level_materials.grass;
    if (name && std::strstr(name, "platform")) return level_materials.stone;
    if (name && std::strstr(name, "wall"))     return level_materials.wall;
    return g.default_material;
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

// ── glTF Level Loader ───────────────────────────────────────────────
void load_glb(const char* path, World& world) {
    cgltf_options options{};
    cgltf_data* data = nullptr;
    cgltf_result result = cgltf_parse_file(&options, path, &data);
    if (result != cgltf_result_success) die("Failed to parse glTF file");

    result = cgltf_load_buffers(&options, data, path);
    if (result != cgltf_result_success) { cgltf_free(data); die("Failed to load glTF buffers"); }

    // Create procedural textures for level materials
    ensure_level_materials();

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
        MaterialHandle node_material = material_for_name(name);

        // Textured meshes use white vertex color (texture provides the color)
        bool has_texture = (node_material.id != g.default_material.id);
        glm::vec3 color = has_texture ? glm::vec3(1.0f) : glm::vec3(0.5f);

        // Load each primitive as a mesh
        for (cgltf_size p = 0; p < node.mesh->primitives_count; ++p) {
            MeshHandle mesh_handle = load_mesh_from_primitive(node.mesh->primitives[p], color);

            Entity entity = world.entities.create();
            world.transforms.add(entity, {position, position, scale});
            world.renderers.add(entity, {mesh_handle, node_material});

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
}
