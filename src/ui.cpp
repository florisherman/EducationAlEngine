#include "ui.h"
#include "engine.h"
#include <string>
#include <vector>
#include <cstring>

// ── Embedded 8x8 bitmap font (public domain, CP437-style) ──────────
// Covers ASCII 32-126. Each character is 8 bytes (rows), bit 0 = leftmost pixel.
static const uint8_t font8x8_basic[128][8] = {
    // 0-31: control chars (blank)
    {0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},
    // 32: space
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    // 33: !
    {0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x00},
    // 34: "
    {0x36,0x36,0x00,0x00,0x00,0x00,0x00,0x00},
    // 35: #
    {0x36,0x36,0x7F,0x36,0x7F,0x36,0x36,0x00},
    // 36: $
    {0x0C,0x3E,0x03,0x1E,0x30,0x1F,0x0C,0x00},
    // 37: %
    {0x00,0x63,0x33,0x18,0x0C,0x66,0x63,0x00},
    // 38: &
    {0x1C,0x36,0x1C,0x6E,0x3B,0x33,0x6E,0x00},
    // 39: '
    {0x06,0x06,0x03,0x00,0x00,0x00,0x00,0x00},
    // 40: (
    {0x18,0x0C,0x06,0x06,0x06,0x0C,0x18,0x00},
    // 41: )
    {0x06,0x0C,0x18,0x18,0x18,0x0C,0x06,0x00},
    // 42: *
    {0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00},
    // 43: +
    {0x00,0x0C,0x0C,0x3F,0x0C,0x0C,0x00,0x00},
    // 44: ,
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C,0x06},
    // 45: -
    {0x00,0x00,0x00,0x3F,0x00,0x00,0x00,0x00},
    // 46: .
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C,0x00},
    // 47: /
    {0x60,0x30,0x18,0x0C,0x06,0x03,0x01,0x00},
    // 48: 0
    {0x3E,0x63,0x73,0x7B,0x6F,0x67,0x3E,0x00},
    // 49: 1
    {0x0C,0x0E,0x0C,0x0C,0x0C,0x0C,0x3F,0x00},
    // 50: 2
    {0x1E,0x33,0x30,0x1C,0x06,0x33,0x3F,0x00},
    // 51: 3
    {0x1E,0x33,0x30,0x1C,0x30,0x33,0x1E,0x00},
    // 52: 4
    {0x38,0x3C,0x36,0x33,0x7F,0x30,0x78,0x00},
    // 53: 5
    {0x3F,0x03,0x1F,0x30,0x30,0x33,0x1E,0x00},
    // 54: 6
    {0x1C,0x06,0x03,0x1F,0x33,0x33,0x1E,0x00},
    // 55: 7
    {0x3F,0x33,0x30,0x18,0x0C,0x0C,0x0C,0x00},
    // 56: 8
    {0x1E,0x33,0x33,0x1E,0x33,0x33,0x1E,0x00},
    // 57: 9
    {0x1E,0x33,0x33,0x3E,0x30,0x18,0x0E,0x00},
    // 58: :
    {0x00,0x0C,0x0C,0x00,0x00,0x0C,0x0C,0x00},
    // 59: ;
    {0x00,0x0C,0x0C,0x00,0x00,0x0C,0x0C,0x06},
    // 60: <
    {0x18,0x0C,0x06,0x03,0x06,0x0C,0x18,0x00},
    // 61: =
    {0x00,0x00,0x3F,0x00,0x00,0x3F,0x00,0x00},
    // 62: >
    {0x06,0x0C,0x18,0x30,0x18,0x0C,0x06,0x00},
    // 63: ?
    {0x1E,0x33,0x30,0x18,0x0C,0x00,0x0C,0x00},
    // 64: @
    {0x3E,0x63,0x7B,0x7B,0x7B,0x03,0x1E,0x00},
    // 65: A
    {0x0C,0x1E,0x33,0x33,0x3F,0x33,0x33,0x00},
    // 66: B
    {0x3F,0x66,0x66,0x3E,0x66,0x66,0x3F,0x00},
    // 67: C
    {0x3C,0x66,0x03,0x03,0x03,0x66,0x3C,0x00},
    // 68: D
    {0x1F,0x36,0x66,0x66,0x66,0x36,0x1F,0x00},
    // 69: E
    {0x7F,0x46,0x16,0x1E,0x16,0x46,0x7F,0x00},
    // 70: F
    {0x7F,0x46,0x16,0x1E,0x16,0x06,0x0F,0x00},
    // 71: G
    {0x3C,0x66,0x03,0x03,0x73,0x66,0x7C,0x00},
    // 72: H
    {0x33,0x33,0x33,0x3F,0x33,0x33,0x33,0x00},
    // 73: I
    {0x1E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0x00},
    // 74: J
    {0x78,0x30,0x30,0x30,0x33,0x33,0x1E,0x00},
    // 75: K
    {0x67,0x66,0x36,0x1E,0x36,0x66,0x67,0x00},
    // 76: L
    {0x0F,0x06,0x06,0x06,0x46,0x66,0x7F,0x00},
    // 77: M
    {0x63,0x77,0x7F,0x7F,0x6B,0x63,0x63,0x00},
    // 78: N
    {0x63,0x67,0x6F,0x7B,0x73,0x63,0x63,0x00},
    // 79: O
    {0x1C,0x36,0x63,0x63,0x63,0x36,0x1C,0x00},
    // 80: P
    {0x3F,0x66,0x66,0x3E,0x06,0x06,0x0F,0x00},
    // 81: Q
    {0x1E,0x33,0x33,0x33,0x3B,0x1E,0x38,0x00},
    // 82: R
    {0x3F,0x66,0x66,0x3E,0x36,0x66,0x67,0x00},
    // 83: S
    {0x1E,0x33,0x07,0x0E,0x38,0x33,0x1E,0x00},
    // 84: T
    {0x3F,0x2D,0x0C,0x0C,0x0C,0x0C,0x1E,0x00},
    // 85: U
    {0x33,0x33,0x33,0x33,0x33,0x33,0x3F,0x00},
    // 86: V
    {0x33,0x33,0x33,0x33,0x33,0x1E,0x0C,0x00},
    // 87: W
    {0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0x00},
    // 88: X
    {0x63,0x63,0x36,0x1C,0x1C,0x36,0x63,0x00},
    // 89: Y
    {0x33,0x33,0x33,0x1E,0x0C,0x0C,0x1E,0x00},
    // 90: Z
    {0x7F,0x63,0x31,0x18,0x4C,0x66,0x7F,0x00},
    // 91: [
    {0x1E,0x06,0x06,0x06,0x06,0x06,0x1E,0x00},
    // 92: backslash
    {0x03,0x06,0x0C,0x18,0x30,0x60,0x40,0x00},
    // 93: ]
    {0x1E,0x18,0x18,0x18,0x18,0x18,0x1E,0x00},
    // 94: ^
    {0x08,0x1C,0x36,0x63,0x00,0x00,0x00,0x00},
    // 95: _
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xFF},
    // 96: `
    {0x0C,0x0C,0x18,0x00,0x00,0x00,0x00,0x00},
    // 97: a
    {0x00,0x00,0x1E,0x30,0x3E,0x33,0x6E,0x00},
    // 98: b
    {0x07,0x06,0x06,0x3E,0x66,0x66,0x3B,0x00},
    // 99: c
    {0x00,0x00,0x1E,0x33,0x03,0x33,0x1E,0x00},
    // 100: d
    {0x38,0x30,0x30,0x3E,0x33,0x33,0x6E,0x00},
    // 101: e
    {0x00,0x00,0x1E,0x33,0x3F,0x03,0x1E,0x00},
    // 102: f
    {0x1C,0x36,0x06,0x0F,0x06,0x06,0x0F,0x00},
    // 103: g
    {0x00,0x00,0x6E,0x33,0x33,0x3E,0x30,0x1F},
    // 104: h
    {0x07,0x06,0x36,0x6E,0x66,0x66,0x67,0x00},
    // 105: i
    {0x0C,0x00,0x0E,0x0C,0x0C,0x0C,0x1E,0x00},
    // 106: j
    {0x30,0x00,0x30,0x30,0x30,0x33,0x33,0x1E},
    // 107: k
    {0x07,0x06,0x66,0x36,0x1E,0x36,0x67,0x00},
    // 108: l
    {0x0E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0x00},
    // 109: m
    {0x00,0x00,0x33,0x7F,0x7F,0x6B,0x63,0x00},
    // 110: n
    {0x00,0x00,0x1F,0x33,0x33,0x33,0x33,0x00},
    // 111: o
    {0x00,0x00,0x1E,0x33,0x33,0x33,0x1E,0x00},
    // 112: p
    {0x00,0x00,0x3B,0x66,0x66,0x3E,0x06,0x0F},
    // 113: q
    {0x00,0x00,0x6E,0x33,0x33,0x3E,0x30,0x78},
    // 114: r
    {0x00,0x00,0x3B,0x6E,0x66,0x06,0x0F,0x00},
    // 115: s
    {0x00,0x00,0x3E,0x03,0x1E,0x30,0x1F,0x00},
    // 116: t
    {0x08,0x0C,0x3E,0x0C,0x0C,0x2C,0x18,0x00},
    // 117: u
    {0x00,0x00,0x33,0x33,0x33,0x33,0x6E,0x00},
    // 118: v
    {0x00,0x00,0x33,0x33,0x33,0x1E,0x0C,0x00},
    // 119: w
    {0x00,0x00,0x63,0x6B,0x7F,0x7F,0x36,0x00},
    // 120: x
    {0x00,0x00,0x63,0x36,0x1C,0x36,0x63,0x00},
    // 121: y
    {0x00,0x00,0x33,0x33,0x33,0x3E,0x30,0x1F},
    // 122: z
    {0x00,0x00,0x3F,0x19,0x0C,0x26,0x3F,0x00},
    // 123: {
    {0x38,0x0C,0x0C,0x07,0x0C,0x0C,0x38,0x00},
    // 124: |
    {0x18,0x18,0x18,0x00,0x18,0x18,0x18,0x00},
    // 125: }
    {0x07,0x0C,0x0C,0x38,0x0C,0x0C,0x07,0x00},
    // 126: ~
    {0x6E,0x3B,0x00,0x00,0x00,0x00,0x00,0x00},
    // 127: DEL (blank)
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
};

// ── UI Vertex ───────────────────────────────────────────────────────
struct UIVertex {
    float pos[2];
    float uv[2];
    float color[4];
};

// ── Constants ───────────────────────────────────────────────────────
static constexpr uint32_t ATLAS_COLS    = 16;
static constexpr uint32_t ATLAS_ROWS    = 8;
static constexpr uint32_t GLYPH_SIZE    = 8;  // pixels per glyph
static constexpr uint32_t ATLAS_WIDTH   = ATLAS_COLS * GLYPH_SIZE;  // 128
static constexpr uint32_t ATLAS_HEIGHT  = ATLAS_ROWS * GLYPH_SIZE;  // 64
static constexpr uint32_t MAX_CHARS     = 4096;
static constexpr uint32_t VERTS_PER_CHAR = 6;  // 2 triangles, no index buffer
static constexpr uint32_t MAX_VERTICES  = MAX_CHARS * VERTS_PER_CHAR;

// ── State ───────────────────────────────────────────────────────────
enum class UICommandType { Text, Rect };

struct UICommand {
    UICommandType type;
    std::string text;
    float x, y, scale;
    float width, height;  // for rects
    glm::vec4 color;
};

static std::vector<UICommand> ui_queue;

static VkPipeline           ui_pipeline    = VK_NULL_HANDLE;
static VkPipelineLayout     ui_pipe_layout = VK_NULL_HANDLE;
static TextureHandle        font_texture;
static MaterialHandle       font_material;

// Per-frame vertex buffers (one per swapchain image)
static std::vector<VkBuffer>       ui_vertex_buffers;
static std::vector<VmaAllocation>  ui_vertex_allocs;
static std::vector<void*>          ui_vertex_mapped;

// ── Generate Font Atlas ─────────────────────────────────────────────
static void generate_font_atlas() {
    std::vector<uint8_t> atlas(ATLAS_WIDTH * ATLAS_HEIGHT * 4, 0);

    for (int ch = 0; ch < 128; ++ch) {
        int col = ch % ATLAS_COLS;
        int row = ch / ATLAS_COLS;

        for (int y = 0; y < 8; ++y) {
            uint8_t bits = font8x8_basic[ch][y];
            for (int x = 0; x < 8; ++x) {
                if (bits & (1 << x)) {
                    int px = col * GLYPH_SIZE + x;
                    int py = row * GLYPH_SIZE + y;
                    int idx = (py * ATLAS_WIDTH + px) * 4;
                    atlas[idx + 0] = 255;  // R
                    atlas[idx + 1] = 255;  // G
                    atlas[idx + 2] = 255;  // B
                    atlas[idx + 3] = 255;  // A
                }
            }
        }
    }

    // Write a solid white pixel at (0,0) — used for drawing solid-color rects
    // (char 0 is a control char, top-left corner is unused)
    atlas[0] = 255; atlas[1] = 255; atlas[2] = 255; atlas[3] = 255;

    font_texture = upload_texture(atlas.data(), ATLAS_WIDTH, ATLAS_HEIGHT);
    font_material = create_material(font_texture);
}

// ── Create UI Pipeline ──────────────────────────────────────────────
static VkShaderModule create_shader(const char* path) {
    auto code = read_file(path);
    VkShaderModuleCreateInfo info{};
    info.sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    info.codeSize = code.size();
    info.pCode    = reinterpret_cast<const uint32_t*>(code.data());
    VkShaderModule module;
    VK_CHECK(vkCreateShaderModule(g.device, &info, nullptr, &module));
    return module;
}

static void create_ui_pipeline() {
    VkShaderModule vert = create_shader("shaders/ui.vert.spv");
    VkShaderModule frag = create_shader("shaders/ui.frag.spv");

    // Pipeline layout: set 0 = font texture, push constant = mat4 ortho
    VkPushConstantRange push_range{};
    push_range.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    push_range.offset     = 0;
    push_range.size       = sizeof(glm::mat4);

    VkPipelineLayoutCreateInfo layout_info{};
    layout_info.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout_info.setLayoutCount         = 1;
    layout_info.pSetLayouts            = &g.material_layout;
    layout_info.pushConstantRangeCount = 1;
    layout_info.pPushConstantRanges    = &push_range;
    VK_CHECK(vkCreatePipelineLayout(g.device, &layout_info, nullptr, &ui_pipe_layout));

    // Shader stages
    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage  = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vert;
    stages[0].pName  = "main";
    stages[1].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage  = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = frag;
    stages[1].pName  = "main";

    // Vertex input: pos2D + uv + color
    VkVertexInputBindingDescription binding{};
    binding.binding   = 0;
    binding.stride    = sizeof(UIVertex);
    binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

    VkVertexInputAttributeDescription attributes[3]{};
    attributes[0] = {0, 0, VK_FORMAT_R32G32_SFLOAT,       offsetof(UIVertex, pos)};
    attributes[1] = {1, 0, VK_FORMAT_R32G32_SFLOAT,       offsetof(UIVertex, uv)};
    attributes[2] = {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT,  offsetof(UIVertex, color)};

    VkPipelineVertexInputStateCreateInfo vertex_input{};
    vertex_input.sType                           = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertex_input.vertexBindingDescriptionCount   = 1;
    vertex_input.pVertexBindingDescriptions      = &binding;
    vertex_input.vertexAttributeDescriptionCount = 3;
    vertex_input.pVertexAttributeDescriptions    = attributes;

    VkPipelineInputAssemblyStateCreateInfo input_assembly{};
    input_assembly.sType    = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    input_assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkViewport viewport{0.f, 0.f, (float)g.sc_extent.width, (float)g.sc_extent.height, 0.f, 1.f};
    VkRect2D scissor{{0, 0}, g.sc_extent};
    VkPipelineViewportStateCreateInfo viewport_state{};
    viewport_state.sType         = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewport_state.viewportCount = 1;
    viewport_state.pViewports    = &viewport;
    viewport_state.scissorCount  = 1;
    viewport_state.pScissors     = &scissor;

    VkPipelineRasterizationStateCreateInfo rasterization{};
    rasterization.sType       = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterization.polygonMode = VK_POLYGON_MODE_FILL;
    rasterization.cullMode    = VK_CULL_MODE_NONE;
    rasterization.frontFace   = VK_FRONT_FACE_CLOCKWISE;
    rasterization.lineWidth   = 1.0f;

    VkPipelineMultisampleStateCreateInfo multisample{};
    multisample.sType                = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    // No depth test for UI
    VkPipelineDepthStencilStateCreateInfo depth_stencil{};
    depth_stencil.sType            = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depth_stencil.depthTestEnable  = VK_FALSE;
    depth_stencil.depthWriteEnable = VK_FALSE;

    // Alpha blending
    VkPipelineColorBlendAttachmentState blend_attachment{};
    blend_attachment.blendEnable         = VK_TRUE;
    blend_attachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    blend_attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blend_attachment.colorBlendOp        = VK_BLEND_OP_ADD;
    blend_attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    blend_attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
    blend_attachment.alphaBlendOp        = VK_BLEND_OP_ADD;
    blend_attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                     VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

    VkPipelineColorBlendStateCreateInfo color_blend{};
    color_blend.sType           = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    color_blend.attachmentCount = 1;
    color_blend.pAttachments    = &blend_attachment;

    // Dynamic rendering (same color format as main pipeline)
    VkPipelineRenderingCreateInfo dynamic_rendering{};
    dynamic_rendering.sType                   = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    dynamic_rendering.colorAttachmentCount    = 1;
    dynamic_rendering.pColorAttachmentFormats = &g.sc_format;
    dynamic_rendering.depthAttachmentFormat   = VK_FORMAT_D32_SFLOAT;

    VkGraphicsPipelineCreateInfo pipeline_info{};
    pipeline_info.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipeline_info.pNext               = &dynamic_rendering;
    pipeline_info.stageCount          = 2;
    pipeline_info.pStages             = stages;
    pipeline_info.pVertexInputState   = &vertex_input;
    pipeline_info.pInputAssemblyState = &input_assembly;
    pipeline_info.pViewportState      = &viewport_state;
    pipeline_info.pRasterizationState = &rasterization;
    pipeline_info.pMultisampleState   = &multisample;
    pipeline_info.pDepthStencilState  = &depth_stencil;
    pipeline_info.pColorBlendState    = &color_blend;
    pipeline_info.layout              = ui_pipe_layout;

    VK_CHECK(vkCreateGraphicsPipelines(g.device, VK_NULL_HANDLE, 1, &pipeline_info, nullptr, &ui_pipeline));

    vkDestroyShaderModule(g.device, vert, nullptr);
    vkDestroyShaderModule(g.device, frag, nullptr);
}

// ── Create per-frame vertex buffers ─────────────────────────────────
static void create_vertex_buffers() {
    uint32_t frame_count = (uint32_t)g.sc_images.size();
    ui_vertex_buffers.resize(frame_count);
    ui_vertex_allocs.resize(frame_count);
    ui_vertex_mapped.resize(frame_count);

    VkDeviceSize buffer_size = MAX_VERTICES * sizeof(UIVertex);

    for (uint32_t i = 0; i < frame_count; ++i) {
        VkBufferCreateInfo buffer_info{};
        buffer_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        buffer_info.size  = buffer_size;
        buffer_info.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;

        VmaAllocationCreateInfo alloc_info{};
        alloc_info.usage = VMA_MEMORY_USAGE_AUTO;
        alloc_info.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                           VMA_ALLOCATION_CREATE_MAPPED_BIT;

        VmaAllocationInfo mapped_info;
        VK_CHECK(vmaCreateBuffer(g.allocator, &buffer_info, &alloc_info,
                                 &ui_vertex_buffers[i], &ui_vertex_allocs[i], &mapped_info));
        ui_vertex_mapped[i] = mapped_info.pMappedData;
    }
}

// ── Public API ──────────────────────────────────────────────────────
void init_ui() {
    generate_font_atlas();
    create_ui_pipeline();
    create_vertex_buffers();
}

void cleanup_ui() {
    for (uint32_t i = 0; i < ui_vertex_buffers.size(); ++i)
        vmaDestroyBuffer(g.allocator, ui_vertex_buffers[i], ui_vertex_allocs[i]);
    ui_vertex_buffers.clear();

    vkDestroyPipeline(g.device, ui_pipeline, nullptr);
    vkDestroyPipelineLayout(g.device, ui_pipe_layout, nullptr);
}

void draw_text(const char* text, float x, float y, float scale, glm::vec4 color) {
    ui_queue.push_back({UICommandType::Text, text, x, y, scale, 0, 0, color});
}

void draw_text_centered(const char* text, float center_x, float y, float scale, glm::vec4 color) {
    float text_width = std::strlen(text) * GLYPH_SIZE * scale;
    draw_text(text, center_x - text_width * 0.5f, y, scale, color);
}

void draw_rect(float x, float y, float width, float height, glm::vec4 color) {
    ui_queue.push_back({UICommandType::Rect, "", x, y, 0, width, height, color});
}

void render_ui(VkCommandBuffer command_buffer) {
    if (ui_queue.empty()) return;

    // Build vertex data from all queued commands
    uint32_t frame_index = g.frame_idx;
    auto* vertices = static_cast<UIVertex*>(ui_vertex_mapped[frame_index]);
    uint32_t vertex_count = 0;

    float atlas_w = (float)ATLAS_WIDTH;
    float atlas_h = (float)ATLAS_HEIGHT;
    float cell_w  = (float)GLYPH_SIZE / atlas_w;
    float cell_h  = (float)GLYPH_SIZE / atlas_h;

    // UV for solid white pixel at (0,0) — used for solid-color rects
    float solid_u = 0.5f / atlas_w;
    float solid_v = 0.5f / atlas_h;

    for (const auto& cmd : ui_queue) {
        if (cmd.type == UICommandType::Rect) {
            if (vertex_count + VERTS_PER_CHAR > MAX_VERTICES) break;

            float x0 = cmd.x, y0 = cmd.y;
            float x1 = cmd.x + cmd.width, y1 = cmd.y + cmd.height;
            float c[4] = {cmd.color.r, cmd.color.g, cmd.color.b, cmd.color.a};

            // Two triangles using the solid white pixel at (0,0)
            vertices[vertex_count++] = {{x0, y0}, {solid_u, solid_v}, {c[0],c[1],c[2],c[3]}};
            vertices[vertex_count++] = {{x1, y0}, {solid_u, solid_v}, {c[0],c[1],c[2],c[3]}};
            vertices[vertex_count++] = {{x1, y1}, {solid_u, solid_v}, {c[0],c[1],c[2],c[3]}};
            vertices[vertex_count++] = {{x0, y0}, {solid_u, solid_v}, {c[0],c[1],c[2],c[3]}};
            vertices[vertex_count++] = {{x1, y1}, {solid_u, solid_v}, {c[0],c[1],c[2],c[3]}};
            vertices[vertex_count++] = {{x0, y1}, {solid_u, solid_v}, {c[0],c[1],c[2],c[3]}};
            continue;
        }

        // UICommandType::Text
        float cursor_x = cmd.x;
        float cursor_y = cmd.y;
        float glyph_w  = GLYPH_SIZE * cmd.scale;
        float glyph_h  = GLYPH_SIZE * cmd.scale;

        for (char ch : cmd.text) {
            if (vertex_count + VERTS_PER_CHAR > MAX_VERTICES) break;

            int code = (unsigned char)ch;
            if (code > 127) code = '?';

            float uv_x = (float)(code % ATLAS_COLS) * cell_w;
            float uv_y = (float)(code / ATLAS_COLS) * cell_h;

            // Quad corners: top-left, top-right, bottom-right, bottom-left
            float x0 = cursor_x,          y0 = cursor_y;
            float x1 = cursor_x + glyph_w, y1 = cursor_y + glyph_h;
            float u0 = uv_x,              v0 = uv_y;
            float u1 = uv_x + cell_w,     v1 = uv_y + cell_h;

            float c[4] = {cmd.color.r, cmd.color.g, cmd.color.b, cmd.color.a};

            // Triangle 1: TL, TR, BR
            vertices[vertex_count++] = {{x0, y0}, {u0, v0}, {c[0],c[1],c[2],c[3]}};
            vertices[vertex_count++] = {{x1, y0}, {u1, v0}, {c[0],c[1],c[2],c[3]}};
            vertices[vertex_count++] = {{x1, y1}, {u1, v1}, {c[0],c[1],c[2],c[3]}};
            // Triangle 2: TL, BR, BL
            vertices[vertex_count++] = {{x0, y0}, {u0, v0}, {c[0],c[1],c[2],c[3]}};
            vertices[vertex_count++] = {{x1, y1}, {u1, v1}, {c[0],c[1],c[2],c[3]}};
            vertices[vertex_count++] = {{x0, y1}, {u0, v1}, {c[0],c[1],c[2],c[3]}};

            cursor_x += glyph_w;
        }
    }

    ui_queue.clear();
    if (vertex_count == 0) return;

    // Bind UI pipeline
    vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, ui_pipeline);

    // Bind font texture (set 0)
    const Texture& tex = g.textures[g.materials[font_material.id].diffuse_texture.id];
    vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                            ui_pipe_layout, 0, 1, &tex.descriptor_set, 0, nullptr);

    // Push orthographic projection (0,0 top-left, Y down)
    // Vulkan NDC: Y points down, so swap top/bottom from OpenGL convention
    glm::mat4 ortho = glm::ortho(0.0f, (float)g.sc_extent.width,
                                  0.0f, (float)g.sc_extent.height);
    vkCmdPushConstants(command_buffer, ui_pipe_layout, VK_SHADER_STAGE_VERTEX_BIT,
                       0, sizeof(glm::mat4), &ortho);

    // Bind vertex buffer and draw
    VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(command_buffer, 0, 1, &ui_vertex_buffers[frame_index], &offset);
    vkCmdDraw(command_buffer, vertex_count, 1, 0, 0);
}
