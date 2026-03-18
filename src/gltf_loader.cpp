#define CGLTF_IMPLEMENTATION
#include "../third_party/cgltf.h"
#include "gltf_loader.h"
#include "engine.h"
#include <cstring>
#include <glm/gtc/matrix_transform.hpp>

static glm::vec3 default_color_for_name(const char* name) {
    if (name && std::strstr(name, "platform")) return {0.3f, 0.3f, 0.35f};
    if (name && std::strstr(name, "ground"))   return {0.2f, 0.5f, 0.2f};
    if (name && std::strstr(name, "wall"))     return {0.4f, 0.2f, 0.2f};
    return {0.5f, 0.5f, 0.5f};  // default grey
}

static MeshHandle load_mesh_from_primitive(const cgltf_primitive& primitive, glm::vec3 color) {
    // Find position accessor
    const cgltf_accessor* position_accessor = nullptr;
    for (cgltf_size i = 0; i < primitive.attributes_count; ++i) {
        if (primitive.attributes[i].type == cgltf_attribute_type_position) {
            position_accessor = primitive.attributes[i].data;
            break;
        }
    }
    if (!position_accessor) die("glTF mesh has no position attribute");

    // Read positions into Vertex array
    std::vector<Vertex> vertices(position_accessor->count);
    for (cgltf_size i = 0; i < position_accessor->count; ++i) {
        cgltf_accessor_read_float(position_accessor, i, vertices[i].pos, 3);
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

void load_glb(const char* path, World& world) {
    cgltf_options options{};
    cgltf_data* data = nullptr;
    cgltf_result result = cgltf_parse_file(&options, path, &data);
    if (result != cgltf_result_success) die("Failed to parse glTF file");

    result = cgltf_load_buffers(&options, data, path);
    if (result != cgltf_result_success) { cgltf_free(data); die("Failed to load glTF buffers"); }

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
        glm::vec3 color = default_color_for_name(name);

        // Load each primitive as a mesh
        for (cgltf_size p = 0; p < node.mesh->primitives_count; ++p) {
            MeshHandle mesh_handle = load_mesh_from_primitive(node.mesh->primitives[p], color);

            Entity entity = world.entities.create();
            world.transforms.add(entity, {position, position, scale});
            world.renderers.add(entity, {mesh_handle});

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
