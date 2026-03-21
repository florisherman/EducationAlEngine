#pragma once

// MoltenVK portability subset types are in vulkan_beta.h
#ifdef __APPLE__
#define VK_ENABLE_BETA_EXTENSIONS
#endif

#include <vulkan/vulkan.h>
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "../third_party/vk_mem_alloc.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <iostream>
#include <vector>

// ── Config ──────────────────────────────────────────────────────────
inline constexpr uint32_t WIN_W = 1280;
inline constexpr uint32_t WIN_H = 720;
inline constexpr const char* APP_NAME = "EducationAlEngine";
inline constexpr VkClearColorValue CLEAR_COLOR = {{0.12f, 0.12f, 0.12f, 1.0f}};

// ── Vertex ──────────────────────────────────────────────────────────
struct Vertex {
    float pos[3];
    float normal[3];
    float uv[2];
    float color[3];
};

// ── Skinned Vertex (extends Vertex with bone influence data) ────────
struct SkinnedVertex {
    float    pos[3];
    float    normal[3];
    float    uv[2];
    float    color[3];
    uint16_t joints[4];   // bone indices
    float    weights[4];  // bone weights (sum to 1.0)
};

// ── Mesh System ─────────────────────────────────────────────────────
struct MeshHandle { uint32_t id = UINT32_MAX; };

struct Mesh {
    VkBuffer      vert_buf    = VK_NULL_HANDLE;
    VmaAllocation vert_alloc  = VK_NULL_HANDLE;
    VkBuffer      idx_buf     = VK_NULL_HANDLE;
    VmaAllocation idx_alloc   = VK_NULL_HANDLE;
    uint32_t      idx_count   = 0;
};

// ── Skinned Mesh System ─────────────────────────────────────────────
struct SkinnedMeshHandle { uint32_t id = UINT32_MAX; };

struct SkinnedMesh {
    VkBuffer      vert_buf    = VK_NULL_HANDLE;
    VmaAllocation vert_alloc  = VK_NULL_HANDLE;
    VkBuffer      idx_buf     = VK_NULL_HANDLE;
    VmaAllocation idx_alloc   = VK_NULL_HANDLE;
    uint32_t      idx_count   = 0;
};

// ── Bone Palette (per-instance GPU data for skeletal animation) ─────
inline constexpr uint32_t MAX_BONES = 96;

struct BonePaletteGPU {
    VkBuffer        buffer      = VK_NULL_HANDLE;
    VmaAllocation   allocation  = VK_NULL_HANDLE;
    void*           mapped      = nullptr;
    VkDescriptorSet descriptor  = VK_NULL_HANDLE;
};

// ── Texture System ──────────────────────────────────────────────────
struct TextureHandle { uint32_t id = UINT32_MAX; };

struct Texture {
    VkImage       image      = VK_NULL_HANDLE;
    VmaAllocation allocation = VK_NULL_HANDLE;
    VkImageView   view       = VK_NULL_HANDLE;
    VkSampler     sampler    = VK_NULL_HANDLE;
    VkDescriptorSet descriptor_set = VK_NULL_HANDLE;
};

// ── Material System ─────────────────────────────────────────────────
struct MaterialHandle { uint32_t id = UINT32_MAX; };

struct Material {
    TextureHandle diffuse_texture;
};

// ── Scene Lighting (UBO) ────────────────────────────────────────────
struct SceneData {
    glm::vec4 sun_direction;   // xyz = normalized direction TO sun, w unused
    glm::vec4 sun_color;       // rgb, a unused
    glm::vec4 ambient_color;   // rgb, a unused
    glm::mat4 light_vp;        // light-space view-projection for shadow mapping
    glm::mat4 inverse_vp;      // inverse view-projection for sky ray direction
    glm::vec4 camera_pos;      // xyz = camera world position, w unused
    glm::vec4 fog_color;       // rgb = horizon/sky blend color, a unused
    glm::vec4 fog_params;      // x = start distance, y = end distance, z/w unused
};

// ── Push Constants ──────────────────────────────────────────────────
struct PushConstants {
    glm::mat4 mvp;
    glm::mat4 model;
};

// ── Draw Commands ───────────────────────────────────────────────────
struct DrawCmd {
    MeshHandle     mesh;
    MaterialHandle material;
    glm::mat4      transform;
};

struct SkinnedDrawCmd {
    SkinnedMeshHandle mesh;
    MaterialHandle    material;
    glm::mat4         transform;
    BonePaletteGPU*   bone_palette;  // pointer to per-instance bone data
};

// ── Engine State ────────────────────────────────────────────────────
struct Engine {
    GLFWwindow*          window       = nullptr;
    VkInstance           instance     = VK_NULL_HANDLE;
    VkSurfaceKHR         surface      = VK_NULL_HANDLE;
    VkPhysicalDevice     gpu          = VK_NULL_HANDLE;
    VkDevice             device       = VK_NULL_HANDLE;
    VmaAllocator         allocator    = VK_NULL_HANDLE;
    uint32_t             queue_family = 0;
    VkQueue              queue        = VK_NULL_HANDLE;
    VkSwapchainKHR       swapchain    = VK_NULL_HANDLE;
    VkFormat             sc_format    = VK_FORMAT_UNDEFINED;
    VkExtent2D           sc_extent    = {};
    std::vector<VkImage> sc_images;
    std::vector<VkImageView> sc_views;
    VkCommandPool                cmd_pool     = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer> cmd_bufs;
    std::vector<VkSemaphore>     sem_available;
    std::vector<VkSemaphore>     sem_finished;
    std::vector<VkFence>         fence_flight;
    uint32_t                     frame_idx    = 0;

    // Pipeline
    VkPipelineLayout     pipe_layout       = VK_NULL_HANDLE;
    VkPipeline           pipeline          = VK_NULL_HANDLE;
    VkPipeline           shadow_pipeline   = VK_NULL_HANDLE;
    VkPipelineLayout     sky_pipe_layout   = VK_NULL_HANDLE;
    VkPipeline           sky_pipeline      = VK_NULL_HANDLE;

    // Skinned pipeline
    VkPipelineLayout     skinned_pipe_layout   = VK_NULL_HANDLE;
    VkPipeline           skinned_pipeline      = VK_NULL_HANDLE;
    VkPipeline           skinned_shadow_pipeline = VK_NULL_HANDLE;

    // Descriptors
    VkDescriptorSetLayout material_layout   = VK_NULL_HANDLE;  // set 0: texture sampler
    VkDescriptorSetLayout scene_layout      = VK_NULL_HANDLE;  // set 1: scene UBO
    VkDescriptorSetLayout shadow_layout     = VK_NULL_HANDLE;  // set 2: shadow map sampler
    VkDescriptorSetLayout bone_layout       = VK_NULL_HANDLE;  // set 3: bone palette UBO
    VkDescriptorPool      descriptor_pool   = VK_NULL_HANDLE;

    // Per-frame scene UBO
    std::vector<VkBuffer>         scene_ubos;
    std::vector<VmaAllocation>    scene_ubo_allocs;
    std::vector<void*>            scene_ubo_mapped;
    std::vector<VkDescriptorSet>  scene_descriptor_sets;

    // Meshes
    std::vector<Mesh>     meshes;
    std::vector<SkinnedMesh> skinned_meshes;

    // Textures & Materials
    std::vector<Texture>  textures;
    std::vector<Material> materials;
    MaterialHandle        default_material;  // white, untextured

    // Depth
    VkImage              depth_image  = VK_NULL_HANDLE;
    VmaAllocation        depth_alloc  = VK_NULL_HANDLE;
    VkImageView          depth_view   = VK_NULL_HANDLE;

    // Shadow map
    static constexpr uint32_t SHADOW_MAP_SIZE = 2048;
    VkImage              shadow_image   = VK_NULL_HANDLE;
    VmaAllocation        shadow_alloc   = VK_NULL_HANDLE;
    VkImageView          shadow_view    = VK_NULL_HANDLE;
    VkSampler            shadow_sampler = VK_NULL_HANDLE;
    VkDescriptorSet      shadow_descriptor_set = VK_NULL_HANDLE;

    // Draw list
    std::vector<DrawCmd> draw_list;
    std::vector<SkinnedDrawCmd> skinned_draw_list;

    // Default bone palette (identity matrices, for fallback)
    BonePaletteGPU default_bone_palette;

    // Deletion queue (per-frame deferred destruction)
    std::vector<std::vector<std::function<void()>>> deletion_queues;

    // Camera
    glm::vec3 camera_target = {0.0f, 0.0f, 0.0f};
    glm::vec3 camera_pos    = {0.0f, 2.0f, 10.0f};
    float     camera_z_dist = 10.0f;

    // Sun (spherical: azimuth = horizontal orbit, elevation = height)
    float sun_azimuth   = glm::radians(27.0f);  // matches camera angle — sun behind camera
    float sun_elevation = glm::radians(45.0f);  // 45° overhead

    // Fog
    float fog_start = 15.0f;
    float fog_end   = 60.0f;
};

extern Engine g;

// ── App Interface ───────────────────────────────────────────────────
struct App {
    virtual ~App() = default;
    virtual void on_init()           = 0;
    virtual void on_update(float dt) = 0;
    virtual void on_render(float alpha) = 0;
    virtual void on_shutdown()       = 0;
};

void engine_run(App& app);

// ── Helpers ─────────────────────────────────────────────────────────
[[noreturn]] void die(const char* msg);
#define VK_CHECK(call) do { if ((call) != VK_SUCCESS) die(#call); } while(0)

std::vector<char> read_file(const char* path);

// ── Subsystem init/cleanup ──────────────────────────────────────────
void init_window();
void create_instance();
void create_surface();
void pick_gpu();
void find_queue_family();
void create_device();
void create_swapchain();
void create_depth_buffer();
void create_commands();
void create_sync();
void create_pipeline();
void create_shadow_map();
MeshHandle upload_mesh(const Vertex* verts, uint32_t vert_count,
                       const uint16_t* indices, uint32_t idx_count);
SkinnedMeshHandle upload_skinned_mesh(const SkinnedVertex* verts, uint32_t vert_count,
                                      const uint16_t* indices, uint32_t idx_count);
BonePaletteGPU create_bone_palette();
TextureHandle load_texture(const char* path);
TextureHandle upload_texture(const unsigned char* pixels, uint32_t width, uint32_t height);
MaterialHandle create_material(TextureHandle diffuse);
void create_descriptors();
void submit_draw(MeshHandle mesh, MaterialHandle material, const glm::mat4& transform);
void submit_skinned_draw(SkinnedMeshHandle mesh, MaterialHandle material,
                         const glm::mat4& transform, BonePaletteGPU* bone_palette);
void queue_deletion(std::function<void()> deleter);
bool key_held(int key);
void draw_frame();
void cleanup();
