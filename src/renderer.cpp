#include "engine.h"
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

// ── Graphics Pipeline ───────────────────────────────────────────────
void create_pipeline() {
    VkShaderModule vertex_shader   = create_shader("shaders/triangle.vert.spv");
    VkShaderModule fragment_shader = create_shader("shaders/triangle.frag.spv");

    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage  = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vertex_shader;
    stages[0].pName  = "main";
    stages[1].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage  = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = fragment_shader;
    stages[1].pName  = "main";

    VkVertexInputBindingDescription binding{};
    binding.binding   = 0;
    binding.stride    = sizeof(Vertex);
    binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

    VkVertexInputAttributeDescription attributes[4]{};
    attributes[0].location = 0;
    attributes[0].binding  = 0;
    attributes[0].format   = VK_FORMAT_R32G32B32_SFLOAT;
    attributes[0].offset   = offsetof(Vertex, pos);
    attributes[1].location = 1;
    attributes[1].binding  = 0;
    attributes[1].format   = VK_FORMAT_R32G32B32_SFLOAT;
    attributes[1].offset   = offsetof(Vertex, normal);
    attributes[2].location = 2;
    attributes[2].binding  = 0;
    attributes[2].format   = VK_FORMAT_R32G32_SFLOAT;
    attributes[2].offset   = offsetof(Vertex, uv);
    attributes[3].location = 3;
    attributes[3].binding  = 0;
    attributes[3].format   = VK_FORMAT_R32G32B32_SFLOAT;
    attributes[3].offset   = offsetof(Vertex, color);

    VkPipelineVertexInputStateCreateInfo vertex_input{};
    vertex_input.sType                           = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertex_input.vertexBindingDescriptionCount   = 1;
    vertex_input.pVertexBindingDescriptions      = &binding;
    vertex_input.vertexAttributeDescriptionCount = 4;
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
    rasterization.cullMode    = VK_CULL_MODE_BACK_BIT;
    rasterization.frontFace   = VK_FRONT_FACE_CLOCKWISE;
    rasterization.lineWidth   = 1.0f;

    VkPipelineMultisampleStateCreateInfo multisample{};
    multisample.sType                = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo depth_stencil{};
    depth_stencil.sType                 = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depth_stencil.depthTestEnable       = VK_TRUE;
    depth_stencil.depthWriteEnable      = VK_TRUE;
    depth_stencil.depthCompareOp        = VK_COMPARE_OP_LESS;

    VkPipelineColorBlendAttachmentState blend_attachment{};
    blend_attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                     VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

    VkPipelineColorBlendStateCreateInfo color_blend{};
    color_blend.sType           = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    color_blend.attachmentCount = 1;
    color_blend.pAttachments    = &blend_attachment;

    VkPushConstantRange push_range{};
    push_range.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    push_range.offset     = 0;
    push_range.size       = sizeof(PushConstants);

    VkDescriptorSetLayout set_layouts[] = {g.material_layout, g.scene_layout};

    VkPipelineLayoutCreateInfo layout_info{};
    layout_info.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout_info.setLayoutCount         = 2;
    layout_info.pSetLayouts            = set_layouts;
    layout_info.pushConstantRangeCount = 1;
    layout_info.pPushConstantRanges    = &push_range;
    VK_CHECK(vkCreatePipelineLayout(g.device, &layout_info, nullptr, &g.pipe_layout));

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
    pipeline_info.pStages             = stages;
    pipeline_info.pVertexInputState   = &vertex_input;
    pipeline_info.pInputAssemblyState = &input_assembly;
    pipeline_info.pViewportState      = &viewport_state;
    pipeline_info.pRasterizationState = &rasterization;
    pipeline_info.pMultisampleState   = &multisample;
    pipeline_info.pDepthStencilState  = &depth_stencil;
    pipeline_info.pColorBlendState    = &color_blend;
    pipeline_info.layout              = g.pipe_layout;

    VK_CHECK(vkCreateGraphicsPipelines(g.device, VK_NULL_HANDLE, 1, &pipeline_info, nullptr, &g.pipeline));

    vkDestroyShaderModule(g.device, vertex_shader, nullptr);
    vkDestroyShaderModule(g.device, fragment_shader, nullptr);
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

// ── Draw a mesh by handle ───────────────────────────────────────────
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

// ── Draw Frame ──────────────────────────────────────────────────────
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

    // Dynamic rendering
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

    // Update scene UBO (lighting)
    SceneData scene{};
    scene.sun_direction = glm::vec4(glm::normalize(glm::vec3(0.4f, 0.8f, 0.3f)), 0.0f);
    scene.sun_color     = glm::vec4(1.0f, 0.95f, 0.85f, 1.0f);
    scene.ambient_color = glm::vec4(0.15f, 0.15f, 0.2f, 1.0f);
    std::memcpy(g.scene_ubo_mapped[frame_index], &scene, sizeof(scene));

    // Bind scene UBO (set 1)
    vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                            g.pipe_layout, 1, 1, &g.scene_descriptor_sets[frame_index], 0, nullptr);

    // View/projection from camera state
    float aspect_ratio = (float)g.sc_extent.width / (float)g.sc_extent.height;
    glm::mat4 view = glm::lookAt(g.camera_pos, g.camera_target, glm::vec3(0.0f, 1.0f, 0.0f));
    glm::mat4 projection = glm::perspective(glm::radians(60.0f), aspect_ratio, 0.1f, 100.0f);
    projection[1][1] *= -1.0f;  // Vulkan Y-flip

    glm::mat4 view_projection = projection * view;

    // Sort draw list by material to minimize descriptor set switches
    std::sort(g.draw_list.begin(), g.draw_list.end(),
              [](const DrawCmd& a, const DrawCmd& b) { return a.material.id < b.material.id; });

    // Draw all submitted commands, binding descriptor set per material change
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
