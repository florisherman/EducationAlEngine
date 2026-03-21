#include "engine.h"
#include "ui.h"
#include <algorithm>

// ── Shader Module ───────────────────────────────────────────────────
static VkShaderModule create_shader(const char* path) {
    auto shader_code = read_file(path);
    VkShaderModuleCreateInfo module_info{};
    module_info.sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    module_info.codeSize = shader_code.size();
    module_info.pCode    = reinterpret_cast<const uint32_t*>(shader_code.data());
    VkShaderModule shader_module;
    VK_CHECK(vkCreateShaderModule(g.device, &module_info, nullptr, &shader_module));
    return shader_module;
}

// ── Shared pipeline state helpers ───────────────────────────────────
static VkVertexInputBindingDescription vertex_binding() {
    VkVertexInputBindingDescription binding{};
    binding.binding   = 0;
    binding.stride    = sizeof(Vertex);
    binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
    return binding;
}

// Only position is needed for shadow pass (location 0)
static VkPipelineVertexInputStateCreateInfo shadow_vertex_input_state(
        VkVertexInputBindingDescription& binding,
        VkVertexInputAttributeDescription& position_attr) {
    position_attr = {};
    position_attr.location = 0;
    position_attr.binding  = 0;
    position_attr.format   = VK_FORMAT_R32G32B32_SFLOAT;
    position_attr.offset   = offsetof(Vertex, pos);

    VkPipelineVertexInputStateCreateInfo vertex_input{};
    vertex_input.sType                           = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertex_input.vertexBindingDescriptionCount   = 1;
    vertex_input.pVertexBindingDescriptions      = &binding;
    vertex_input.vertexAttributeDescriptionCount = 1;
    vertex_input.pVertexAttributeDescriptions    = &position_attr;
    return vertex_input;
}

// ── Graphics Pipelines ──────────────────────────────────────────────
void create_pipeline() {
    VkShaderModule vertex_shader   = create_shader("shaders/triangle.vert.spv");
    VkShaderModule fragment_shader = create_shader("shaders/triangle.frag.spv");
    VkShaderModule shadow_vertex   = create_shader("shaders/shadow.vert.spv");

    // ── Shared state ────────────────────────────────────────────────
    VkPipelineInputAssemblyStateCreateInfo input_assembly{};
    input_assembly.sType    = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    input_assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkPipelineMultisampleStateCreateInfo multisample{};
    multisample.sType                = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPushConstantRange push_range{};
    push_range.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    push_range.offset     = 0;
    push_range.size       = sizeof(PushConstants);

    VkDescriptorSetLayout set_layouts[] = {g.material_layout, g.scene_layout, g.shadow_layout};

    VkPipelineLayoutCreateInfo layout_info{};
    layout_info.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout_info.setLayoutCount         = 3;
    layout_info.pSetLayouts            = set_layouts;
    layout_info.pushConstantRangeCount = 1;
    layout_info.pPushConstantRanges    = &push_range;
    VK_CHECK(vkCreatePipelineLayout(g.device, &layout_info, nullptr, &g.pipe_layout));

    // ── Main pipeline ───────────────────────────────────────────────
    VkPipelineShaderStageCreateInfo main_stages[2]{};
    main_stages[0].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    main_stages[0].stage  = VK_SHADER_STAGE_VERTEX_BIT;
    main_stages[0].module = vertex_shader;
    main_stages[0].pName  = "main";
    main_stages[1].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    main_stages[1].stage  = VK_SHADER_STAGE_FRAGMENT_BIT;
    main_stages[1].module = fragment_shader;
    main_stages[1].pName  = "main";

    auto binding = vertex_binding();
    VkVertexInputAttributeDescription attributes[4]{};
    attributes[0] = {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, pos)};
    attributes[1] = {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, normal)};
    attributes[2] = {2, 0, VK_FORMAT_R32G32_SFLOAT,    offsetof(Vertex, uv)};
    attributes[3] = {3, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, color)};

    VkPipelineVertexInputStateCreateInfo vertex_input{};
    vertex_input.sType                           = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertex_input.vertexBindingDescriptionCount   = 1;
    vertex_input.pVertexBindingDescriptions      = &binding;
    vertex_input.vertexAttributeDescriptionCount = 4;
    vertex_input.pVertexAttributeDescriptions    = attributes;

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

    VkPipelineDepthStencilStateCreateInfo depth_stencil{};
    depth_stencil.sType                 = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depth_stencil.depthTestEnable       = VK_TRUE;
    depth_stencil.depthWriteEnable      = VK_TRUE;
    depth_stencil.depthCompareOp        = VK_COMPARE_OP_LESS;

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

    VkFormat depth_format = VK_FORMAT_D32_SFLOAT;
    VkPipelineRenderingCreateInfo dynamic_rendering{};
    dynamic_rendering.sType                   = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    dynamic_rendering.colorAttachmentCount    = 1;
    dynamic_rendering.pColorAttachmentFormats = &g.sc_format;
    dynamic_rendering.depthAttachmentFormat   = depth_format;

    VkGraphicsPipelineCreateInfo pipeline_info{};
    pipeline_info.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipeline_info.pNext               = &dynamic_rendering;
    pipeline_info.stageCount          = 2;
    pipeline_info.pStages             = main_stages;
    pipeline_info.pVertexInputState   = &vertex_input;
    pipeline_info.pInputAssemblyState = &input_assembly;
    pipeline_info.pViewportState      = &viewport_state;
    pipeline_info.pRasterizationState = &rasterization;
    pipeline_info.pMultisampleState   = &multisample;
    pipeline_info.pDepthStencilState  = &depth_stencil;
    pipeline_info.pColorBlendState    = &color_blend;
    pipeline_info.layout              = g.pipe_layout;

    VK_CHECK(vkCreateGraphicsPipelines(g.device, VK_NULL_HANDLE, 1, &pipeline_info, nullptr, &g.pipeline));

    // ── Shadow pipeline (depth-only, no fragment shader) ────────────
    VkPipelineShaderStageCreateInfo shadow_stage{};
    shadow_stage.sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    shadow_stage.stage  = VK_SHADER_STAGE_VERTEX_BIT;
    shadow_stage.module = shadow_vertex;
    shadow_stage.pName  = "main";

    auto shadow_binding = vertex_binding();
    VkVertexInputAttributeDescription shadow_pos_attr;
    auto shadow_vi = shadow_vertex_input_state(shadow_binding, shadow_pos_attr);

    uint32_t shadow_size = Engine::SHADOW_MAP_SIZE;
    VkViewport shadow_viewport{0.f, 0.f, (float)shadow_size, (float)shadow_size, 0.f, 1.f};
    VkRect2D shadow_scissor{{0, 0}, {shadow_size, shadow_size}};
    VkPipelineViewportStateCreateInfo shadow_vp_state{};
    shadow_vp_state.sType         = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    shadow_vp_state.viewportCount = 1;
    shadow_vp_state.pViewports    = &shadow_viewport;
    shadow_vp_state.scissorCount  = 1;
    shadow_vp_state.pScissors     = &shadow_scissor;

    VkPipelineRasterizationStateCreateInfo shadow_rasterization{};
    shadow_rasterization.sType                = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    shadow_rasterization.polygonMode          = VK_POLYGON_MODE_FILL;
    shadow_rasterization.cullMode             = VK_CULL_MODE_FRONT_BIT;  // front-face culling reduces acne
    shadow_rasterization.frontFace            = VK_FRONT_FACE_CLOCKWISE;
    shadow_rasterization.lineWidth            = 1.0f;
    shadow_rasterization.depthBiasEnable      = VK_TRUE;
    shadow_rasterization.depthBiasConstantFactor = 1.5f;
    shadow_rasterization.depthBiasSlopeFactor    = 1.75f;

    VkPipelineColorBlendStateCreateInfo shadow_color_blend{};
    shadow_color_blend.sType           = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    shadow_color_blend.attachmentCount = 0;

    VkPipelineRenderingCreateInfo shadow_rendering{};
    shadow_rendering.sType                 = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    shadow_rendering.colorAttachmentCount  = 0;
    shadow_rendering.depthAttachmentFormat = depth_format;

    VkGraphicsPipelineCreateInfo shadow_pipeline_info{};
    shadow_pipeline_info.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    shadow_pipeline_info.pNext               = &shadow_rendering;
    shadow_pipeline_info.stageCount          = 1;
    shadow_pipeline_info.pStages             = &shadow_stage;
    shadow_pipeline_info.pVertexInputState   = &shadow_vi;
    shadow_pipeline_info.pInputAssemblyState = &input_assembly;
    shadow_pipeline_info.pViewportState      = &shadow_vp_state;
    shadow_pipeline_info.pRasterizationState = &shadow_rasterization;
    shadow_pipeline_info.pMultisampleState   = &multisample;
    shadow_pipeline_info.pDepthStencilState  = &depth_stencil;
    shadow_pipeline_info.pColorBlendState    = &shadow_color_blend;
    shadow_pipeline_info.layout              = g.pipe_layout;

    VK_CHECK(vkCreateGraphicsPipelines(g.device, VK_NULL_HANDLE, 1, &shadow_pipeline_info, nullptr, &g.shadow_pipeline));

    // ── Sky pipeline (fullscreen triangle, no vertex input) ─────────
    VkShaderModule sky_vert = create_shader("shaders/sky.vert.spv");
    VkShaderModule sky_frag = create_shader("shaders/sky.frag.spv");

    VkPipelineShaderStageCreateInfo sky_stages[2]{};
    sky_stages[0].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    sky_stages[0].stage  = VK_SHADER_STAGE_VERTEX_BIT;
    sky_stages[0].module = sky_vert;
    sky_stages[0].pName  = "main";
    sky_stages[1].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    sky_stages[1].stage  = VK_SHADER_STAGE_FRAGMENT_BIT;
    sky_stages[1].module = sky_frag;
    sky_stages[1].pName  = "main";

    // Sky only needs scene UBO (set 1)
    VkPipelineLayoutCreateInfo sky_layout_info{};
    sky_layout_info.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    sky_layout_info.setLayoutCount         = 3;
    sky_layout_info.pSetLayouts            = set_layouts;  // reuse same layout
    sky_layout_info.pushConstantRangeCount = 0;
    VK_CHECK(vkCreatePipelineLayout(g.device, &sky_layout_info, nullptr, &g.sky_pipe_layout));

    VkPipelineVertexInputStateCreateInfo sky_vertex_input{};
    sky_vertex_input.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    VkPipelineDepthStencilStateCreateInfo sky_depth_stencil{};
    sky_depth_stencil.sType            = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    sky_depth_stencil.depthTestEnable  = VK_TRUE;
    sky_depth_stencil.depthWriteEnable = VK_FALSE;
    sky_depth_stencil.depthCompareOp   = VK_COMPARE_OP_LESS_OR_EQUAL;

    VkPipelineRasterizationStateCreateInfo sky_rasterization{};
    sky_rasterization.sType       = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    sky_rasterization.polygonMode = VK_POLYGON_MODE_FILL;
    sky_rasterization.cullMode    = VK_CULL_MODE_NONE;
    sky_rasterization.frontFace   = VK_FRONT_FACE_CLOCKWISE;
    sky_rasterization.lineWidth   = 1.0f;

    VkGraphicsPipelineCreateInfo sky_pipeline_info{};
    sky_pipeline_info.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    sky_pipeline_info.pNext               = &dynamic_rendering;
    sky_pipeline_info.stageCount          = 2;
    sky_pipeline_info.pStages             = sky_stages;
    sky_pipeline_info.pVertexInputState   = &sky_vertex_input;
    sky_pipeline_info.pInputAssemblyState = &input_assembly;
    sky_pipeline_info.pViewportState      = &viewport_state;
    sky_pipeline_info.pRasterizationState = &sky_rasterization;
    sky_pipeline_info.pMultisampleState   = &multisample;
    sky_pipeline_info.pDepthStencilState  = &sky_depth_stencil;
    sky_pipeline_info.pColorBlendState    = &color_blend;
    sky_pipeline_info.layout              = g.sky_pipe_layout;

    VK_CHECK(vkCreateGraphicsPipelines(g.device, VK_NULL_HANDLE, 1, &sky_pipeline_info, nullptr, &g.sky_pipeline));

    vkDestroyShaderModule(g.device, sky_vert, nullptr);
    vkDestroyShaderModule(g.device, sky_frag, nullptr);
    vkDestroyShaderModule(g.device, shadow_vertex, nullptr);
    vkDestroyShaderModule(g.device, vertex_shader, nullptr);
    vkDestroyShaderModule(g.device, fragment_shader, nullptr);

    // ── Skinned pipelines ────────────────────────────────────────────
    VkShaderModule skinned_vert        = create_shader("shaders/skinned.vert.spv");
    VkShaderModule skinned_shadow_vert = create_shader("shaders/skinned_shadow.vert.spv");
    // Reuse the same fragment shader for skinned meshes
    VkShaderModule skinned_frag        = create_shader("shaders/triangle.frag.spv");

    // Skinned pipeline layout: 4 descriptor sets (material + scene + shadow + bones)
    VkDescriptorSetLayout skinned_set_layouts[] = {
        g.material_layout, g.scene_layout, g.shadow_layout, g.bone_layout
    };

    VkPushConstantRange skinned_push_range{};
    skinned_push_range.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    skinned_push_range.offset     = 0;
    skinned_push_range.size       = sizeof(PushConstants);

    VkPipelineLayoutCreateInfo skinned_layout_info{};
    skinned_layout_info.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    skinned_layout_info.setLayoutCount         = 4;
    skinned_layout_info.pSetLayouts            = skinned_set_layouts;
    skinned_layout_info.pushConstantRangeCount = 1;
    skinned_layout_info.pPushConstantRanges    = &skinned_push_range;
    VK_CHECK(vkCreatePipelineLayout(g.device, &skinned_layout_info, nullptr, &g.skinned_pipe_layout));

    // Vertex input for SkinnedVertex (6 attributes)
    VkVertexInputBindingDescription skinned_binding{};
    skinned_binding.binding   = 0;
    skinned_binding.stride    = sizeof(SkinnedVertex);
    skinned_binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

    VkVertexInputAttributeDescription skinned_attrs[6]{};
    skinned_attrs[0] = {0, 0, VK_FORMAT_R32G32B32_SFLOAT,    offsetof(SkinnedVertex, pos)};
    skinned_attrs[1] = {1, 0, VK_FORMAT_R32G32B32_SFLOAT,    offsetof(SkinnedVertex, normal)};
    skinned_attrs[2] = {2, 0, VK_FORMAT_R32G32_SFLOAT,       offsetof(SkinnedVertex, uv)};
    skinned_attrs[3] = {3, 0, VK_FORMAT_R32G32B32_SFLOAT,    offsetof(SkinnedVertex, color)};
    skinned_attrs[4] = {4, 0, VK_FORMAT_R16G16B16A16_UINT,   offsetof(SkinnedVertex, joints)};
    skinned_attrs[5] = {5, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(SkinnedVertex, weights)};

    VkPipelineVertexInputStateCreateInfo skinned_vertex_input{};
    skinned_vertex_input.sType                           = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    skinned_vertex_input.vertexBindingDescriptionCount   = 1;
    skinned_vertex_input.pVertexBindingDescriptions      = &skinned_binding;
    skinned_vertex_input.vertexAttributeDescriptionCount = 6;
    skinned_vertex_input.pVertexAttributeDescriptions    = skinned_attrs;

    // ── Skinned main pipeline ────────────────────────────────────────
    VkPipelineShaderStageCreateInfo skinned_stages[2]{};
    skinned_stages[0].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    skinned_stages[0].stage  = VK_SHADER_STAGE_VERTEX_BIT;
    skinned_stages[0].module = skinned_vert;
    skinned_stages[0].pName  = "main";
    skinned_stages[1].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    skinned_stages[1].stage  = VK_SHADER_STAGE_FRAGMENT_BIT;
    skinned_stages[1].module = skinned_frag;
    skinned_stages[1].pName  = "main";

    VkGraphicsPipelineCreateInfo skinned_pipeline_info{};
    skinned_pipeline_info.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    skinned_pipeline_info.pNext               = &dynamic_rendering;
    skinned_pipeline_info.stageCount          = 2;
    skinned_pipeline_info.pStages             = skinned_stages;
    skinned_pipeline_info.pVertexInputState   = &skinned_vertex_input;
    skinned_pipeline_info.pInputAssemblyState = &input_assembly;
    skinned_pipeline_info.pViewportState      = &viewport_state;
    skinned_pipeline_info.pRasterizationState = &rasterization;
    skinned_pipeline_info.pMultisampleState   = &multisample;
    skinned_pipeline_info.pDepthStencilState  = &depth_stencil;
    skinned_pipeline_info.pColorBlendState    = &color_blend;
    skinned_pipeline_info.layout              = g.skinned_pipe_layout;

    VK_CHECK(vkCreateGraphicsPipelines(g.device, VK_NULL_HANDLE, 1, &skinned_pipeline_info, nullptr, &g.skinned_pipeline));

    // ── Skinned shadow pipeline ──────────────────────────────────────
    VkPipelineShaderStageCreateInfo skinned_shadow_stage{};
    skinned_shadow_stage.sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    skinned_shadow_stage.stage  = VK_SHADER_STAGE_VERTEX_BIT;
    skinned_shadow_stage.module = skinned_shadow_vert;
    skinned_shadow_stage.pName  = "main";

    VkGraphicsPipelineCreateInfo skinned_shadow_info{};
    skinned_shadow_info.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    skinned_shadow_info.pNext               = &shadow_rendering;
    skinned_shadow_info.stageCount          = 1;
    skinned_shadow_info.pStages             = &skinned_shadow_stage;
    skinned_shadow_info.pVertexInputState   = &skinned_vertex_input;
    skinned_shadow_info.pInputAssemblyState = &input_assembly;
    skinned_shadow_info.pViewportState      = &shadow_vp_state;
    skinned_shadow_info.pRasterizationState = &shadow_rasterization;
    skinned_shadow_info.pMultisampleState   = &multisample;
    skinned_shadow_info.pDepthStencilState  = &depth_stencil;
    skinned_shadow_info.pColorBlendState    = &shadow_color_blend;
    skinned_shadow_info.layout              = g.skinned_pipe_layout;

    VK_CHECK(vkCreateGraphicsPipelines(g.device, VK_NULL_HANDLE, 1, &skinned_shadow_info, nullptr, &g.skinned_shadow_pipeline));

    vkDestroyShaderModule(g.device, skinned_shadow_vert, nullptr);
    vkDestroyShaderModule(g.device, skinned_vert, nullptr);
    vkDestroyShaderModule(g.device, skinned_frag, nullptr);
}

// ── Image Layout Transition ─────────────────────────────────────────
static void cmd_image_barrier(VkCommandBuffer command_buffer, VkImage image,
                              VkImageLayout old_layout, VkImageLayout new_layout,
                              VkPipelineStageFlags2 src_stage, VkAccessFlags2 src_access,
                              VkPipelineStageFlags2 dst_stage, VkAccessFlags2 dst_access,
                              VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT) {
    VkImageMemoryBarrier2 barrier{};
    barrier.sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
    barrier.srcStageMask        = src_stage;
    barrier.srcAccessMask       = src_access;
    barrier.dstStageMask        = dst_stage;
    barrier.dstAccessMask       = dst_access;
    barrier.oldLayout           = old_layout;
    barrier.newLayout           = new_layout;
    barrier.image               = image;
    barrier.subresourceRange    = {aspect, 0, 1, 0, 1};

    VkDependencyInfo dependency{};
    dependency.sType                   = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    dependency.imageMemoryBarrierCount = 1;
    dependency.pImageMemoryBarriers    = &barrier;
    vkCmdPipelineBarrier2(command_buffer, &dependency);
}

// ── Draw a mesh (push constants) ────────────────────────────────────
static void draw_mesh(VkCommandBuffer command_buffer, const glm::mat4& mvp,
                      const glm::mat4& model, MeshHandle handle) {
    const Mesh& mesh = g.meshes[handle.id];
    PushConstants push_constants{};
    push_constants.mvp   = mvp;
    push_constants.model = model;
    vkCmdPushConstants(command_buffer, g.pipe_layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(push_constants), &push_constants);
    VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(command_buffer, 0, 1, &mesh.vert_buf, &offset);
    vkCmdBindIndexBuffer(command_buffer, mesh.idx_buf, 0, VK_INDEX_TYPE_UINT16);
    vkCmdDrawIndexed(command_buffer, mesh.idx_count, 1, 0, 0, 0);
}

// ── Draw a skinned mesh (push constants + bone palette) ─────────────
static void draw_skinned_mesh(VkCommandBuffer command_buffer, const glm::mat4& mvp,
                               const glm::mat4& model, SkinnedMeshHandle handle) {
    const SkinnedMesh& mesh = g.skinned_meshes[handle.id];
    PushConstants push_constants{};
    push_constants.mvp   = mvp;
    push_constants.model = model;
    vkCmdPushConstants(command_buffer, g.skinned_pipe_layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(push_constants), &push_constants);
    VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(command_buffer, 0, 1, &mesh.vert_buf, &offset);
    vkCmdBindIndexBuffer(command_buffer, mesh.idx_buf, 0, VK_INDEX_TYPE_UINT16);
    vkCmdDrawIndexed(command_buffer, mesh.idx_count, 1, 0, 0, 0);
}

// ── Draw Frame (shadow pass + main pass) ────────────────────────────
void draw_frame() {
    uint32_t frame_index = g.frame_idx;
    vkWaitForFences(g.device, 1, &g.fence_flight[frame_index], VK_TRUE, UINT64_MAX);
    vkResetFences(g.device, 1, &g.fence_flight[frame_index]);

    // Flush deletion queue for this frame (GPU is done with it)
    for (auto& deleter : g.deletion_queues[frame_index])
        deleter();
    g.deletion_queues[frame_index].clear();

    uint32_t image_index;
    vkAcquireNextImageKHR(g.device, g.swapchain, UINT64_MAX,
                          g.sem_available[frame_index], VK_NULL_HANDLE, &image_index);

    VkCommandBuffer command_buffer = g.cmd_bufs[frame_index];
    vkResetCommandBuffer(command_buffer, 0);

    VkCommandBufferBeginInfo begin_info{};
    begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    VK_CHECK(vkBeginCommandBuffer(command_buffer, &begin_info));

    // ── Compute light-space matrix ──────────────────────────────────
    glm::vec3 sun_direction = glm::vec3(
        std::cos(g.sun_elevation) * std::sin(g.sun_azimuth),
        std::sin(g.sun_elevation),
        std::cos(g.sun_elevation) * std::cos(g.sun_azimuth)
    );
    glm::vec3 light_pos = g.camera_target + sun_direction * 20.0f;
    glm::mat4 light_view = glm::lookAt(light_pos, g.camera_target, glm::vec3(0.0f, 1.0f, 0.0f));
    glm::mat4 light_proj = glm::ortho(-20.0f, 20.0f, -15.0f, 15.0f, 0.1f, 50.0f);
    light_proj[1][1] *= -1.0f;  // Vulkan Y-flip
    glm::mat4 light_vp = light_proj * light_view;

    // Compute view/projection early (needed for scene UBO + drawing)
    float aspect_ratio = (float)g.sc_extent.width / (float)g.sc_extent.height;
    glm::mat4 view = glm::lookAt(g.camera_pos, g.camera_target, glm::vec3(0.0f, 1.0f, 0.0f));
    glm::mat4 projection = glm::perspective(glm::radians(45.0f), aspect_ratio, 0.1f, 1000.0f);
    projection[1][1] *= -1.0f;  // Vulkan Y-flip
    glm::mat4 view_projection = projection * view;

    // Update scene UBO
    SceneData scene{};
    scene.sun_direction = glm::vec4(sun_direction, 0.0f);
    scene.sun_color     = glm::vec4(1.0f, 0.95f, 0.85f, 1.0f);
    scene.ambient_color = glm::vec4(0.15f, 0.15f, 0.2f, 1.0f);
    scene.light_vp      = light_vp;
    scene.inverse_vp    = glm::inverse(view_projection);
    scene.camera_pos    = glm::vec4(g.camera_pos, 0.0f);
    scene.fog_color     = glm::vec4(0.6f, 0.7f, 0.9f, 1.0f);  // sky-blue horizon
    scene.fog_params    = glm::vec4(g.fog_start, g.fog_end, 0.0f, 0.0f);
    std::memcpy(g.scene_ubo_mapped[frame_index], &scene, sizeof(scene));

    // ── Shadow Pass ─────────────────────────────────────────────────
    // Transition shadow map: UNDEFINED -> DEPTH_ATTACHMENT
    cmd_image_barrier(command_buffer, g.shadow_image,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
        VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, 0,
        VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT,
        VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
        VK_IMAGE_ASPECT_DEPTH_BIT);

    VkRenderingAttachmentInfo shadow_depth{};
    shadow_depth.sType       = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    shadow_depth.imageView   = g.shadow_view;
    shadow_depth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
    shadow_depth.loadOp      = VK_ATTACHMENT_LOAD_OP_CLEAR;
    shadow_depth.storeOp     = VK_ATTACHMENT_STORE_OP_STORE;
    shadow_depth.clearValue.depthStencil = {1.0f, 0};

    uint32_t shadow_size = Engine::SHADOW_MAP_SIZE;
    VkRenderingInfo shadow_render_info{};
    shadow_render_info.sType                = VK_STRUCTURE_TYPE_RENDERING_INFO;
    shadow_render_info.renderArea           = {{0, 0}, {shadow_size, shadow_size}};
    shadow_render_info.layerCount           = 1;
    shadow_render_info.colorAttachmentCount = 0;
    shadow_render_info.pDepthAttachment     = &shadow_depth;

    vkCmdBeginRendering(command_buffer, &shadow_render_info);
    vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, g.shadow_pipeline);

    // Draw all meshes from light's perspective
    for (const auto& draw_command : g.draw_list) {
        draw_mesh(command_buffer, light_vp * draw_command.transform,
                  draw_command.transform, draw_command.mesh);
    }

    // Draw skinned meshes in shadow pass
    if (!g.skinned_draw_list.empty()) {
        vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, g.skinned_shadow_pipeline);
        for (const auto& draw_command : g.skinned_draw_list) {
            BonePaletteGPU* palette = draw_command.bone_palette ? draw_command.bone_palette : &g.default_bone_palette;
            vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    g.skinned_pipe_layout, 3, 1, &palette->descriptor, 0, nullptr);
            draw_skinned_mesh(command_buffer, light_vp * draw_command.transform,
                              draw_command.transform, draw_command.mesh);
        }
    }

    vkCmdEndRendering(command_buffer);

    // Transition shadow map: DEPTH_ATTACHMENT -> SHADER_READ_ONLY
    cmd_image_barrier(command_buffer, g.shadow_image,
        VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
        VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL,
        VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
        VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
        VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
        VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
        VK_IMAGE_ASPECT_DEPTH_BIT);

    // ── Main Pass ───────────────────────────────────────────────────
    // Transition color: UNDEFINED -> COLOR_ATTACHMENT
    cmd_image_barrier(command_buffer, g.sc_images[image_index],
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, 0,
        VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
        VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);

    // Transition depth: UNDEFINED -> DEPTH_ATTACHMENT
    cmd_image_barrier(command_buffer, g.depth_image,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
        VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, 0,
        VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT,
        VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
        VK_IMAGE_ASPECT_DEPTH_BIT);

    VkRenderingAttachmentInfo color_attachment{};
    color_attachment.sType       = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    color_attachment.imageView   = g.sc_views[image_index];
    color_attachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    color_attachment.loadOp      = VK_ATTACHMENT_LOAD_OP_CLEAR;
    color_attachment.storeOp     = VK_ATTACHMENT_STORE_OP_STORE;
    color_attachment.clearValue.color = CLEAR_COLOR;

    VkRenderingAttachmentInfo depth_attachment{};
    depth_attachment.sType       = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    depth_attachment.imageView   = g.depth_view;
    depth_attachment.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
    depth_attachment.loadOp      = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depth_attachment.storeOp     = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depth_attachment.clearValue.depthStencil = {1.0f, 0};

    VkRenderingInfo render_info{};
    render_info.sType                = VK_STRUCTURE_TYPE_RENDERING_INFO;
    render_info.renderArea           = {{0, 0}, g.sc_extent};
    render_info.layerCount           = 1;
    render_info.colorAttachmentCount = 1;
    render_info.pColorAttachments    = &color_attachment;
    render_info.pDepthAttachment     = &depth_attachment;

    vkCmdBeginRendering(command_buffer, &render_info);
    vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, g.pipeline);

    // Bind scene UBO (set 1) and shadow map (set 2)
    vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                            g.pipe_layout, 1, 1, &g.scene_descriptor_sets[frame_index], 0, nullptr);
    vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                            g.pipe_layout, 2, 1, &g.shadow_descriptor_set, 0, nullptr);

    // Sort draw list by material to minimize descriptor set switches
    std::sort(g.draw_list.begin(), g.draw_list.end(),
              [](const DrawCmd& a, const DrawCmd& b) { return a.material.id < b.material.id; });

    // Draw all submitted commands
    uint32_t bound_material = UINT32_MAX;
    for (const auto& draw_command : g.draw_list) {
        if (draw_command.material.id != bound_material) {
            bound_material = draw_command.material.id;
            const Material& material = g.materials[bound_material];
            const Texture& texture = g.textures[material.diffuse_texture.id];
            vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    g.pipe_layout, 0, 1, &texture.descriptor_set, 0, nullptr);
        }
        draw_mesh(command_buffer, view_projection * draw_command.transform,
                  draw_command.transform, draw_command.mesh);
    }

    g.draw_list.clear();

    // Draw skinned meshes in main pass
    if (!g.skinned_draw_list.empty()) {
        vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, g.skinned_pipeline);
        vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                g.skinned_pipe_layout, 1, 1, &g.scene_descriptor_sets[frame_index], 0, nullptr);
        vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                g.skinned_pipe_layout, 2, 1, &g.shadow_descriptor_set, 0, nullptr);

        uint32_t skinned_bound_material = UINT32_MAX;
        for (const auto& draw_command : g.skinned_draw_list) {
            if (draw_command.material.id != skinned_bound_material) {
                skinned_bound_material = draw_command.material.id;
                const Material& material = g.materials[skinned_bound_material];
                const Texture& texture = g.textures[material.diffuse_texture.id];
                vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                        g.skinned_pipe_layout, 0, 1, &texture.descriptor_set, 0, nullptr);
            }
            BonePaletteGPU* palette = draw_command.bone_palette ? draw_command.bone_palette : &g.default_bone_palette;
            vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    g.skinned_pipe_layout, 3, 1, &palette->descriptor, 0, nullptr);
            draw_skinned_mesh(command_buffer, view_projection * draw_command.transform,
                              draw_command.transform, draw_command.mesh);
        }
        g.skinned_draw_list.clear();
    }

    // ── Sky (fullscreen triangle behind everything) ─────────────────
    vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, g.sky_pipeline);
    vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                            g.sky_pipe_layout, 1, 1, &g.scene_descriptor_sets[frame_index], 0, nullptr);
    vkCmdDraw(command_buffer, 3, 1, 0, 0);

    // ── UI (text overlay on top of everything) ──────────────────────
    render_ui(command_buffer);

    vkCmdEndRendering(command_buffer);

    // Transition: COLOR_ATTACHMENT -> PRESENT_SRC
    cmd_image_barrier(command_buffer, g.sc_images[image_index],
        VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
        VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
        VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
        VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT, 0);

    VK_CHECK(vkEndCommandBuffer(command_buffer));

    // Submit
    VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit_info{};
    submit_info.sType                = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit_info.waitSemaphoreCount   = 1;
    submit_info.pWaitSemaphores      = &g.sem_available[frame_index];
    submit_info.pWaitDstStageMask    = &wait_stage;
    submit_info.commandBufferCount   = 1;
    submit_info.pCommandBuffers      = &command_buffer;
    submit_info.signalSemaphoreCount = 1;
    submit_info.pSignalSemaphores    = &g.sem_finished[frame_index];
    VK_CHECK(vkQueueSubmit(g.queue, 1, &submit_info, g.fence_flight[frame_index]));

    // Present
    VkPresentInfoKHR present_info{};
    present_info.sType              = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    present_info.waitSemaphoreCount = 1;
    present_info.pWaitSemaphores    = &g.sem_finished[frame_index];
    present_info.swapchainCount     = 1;
    present_info.pSwapchains        = &g.swapchain;
    present_info.pImageIndices      = &image_index;
    vkQueuePresentKHR(g.queue, &present_info);
    g.frame_idx = (frame_index + 1) % (uint32_t)g.sc_images.size();
}
