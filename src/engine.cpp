#include "engine.h"
#include "audio.h"
#include "settings.h"
#include "ui.h"
#include "../third_party/stb_image.h"
#include <algorithm>
#include <fstream>

Engine g;

// ── Helpers ─────────────────────────────────────────────────────────
void die(const char* msg) {
    std::cerr << "FATAL: " << msg << '\n';
    std::exit(EXIT_FAILURE);
}

std::vector<char> read_file(const char* path) {
    std::ifstream file(path, std::ios::ate | std::ios::binary);
    if (!file.is_open()) { std::string error = "Cannot open: "; error += path; die(error.c_str()); }
    auto size = file.tellg();
    std::vector<char> buffer(size);
    file.seekg(0);
    file.read(buffer.data(), size);
    return buffer;
}

// ── One-shot Command Buffer ─────────────────────────────────────────
static VkCommandBuffer begin_oneshot() {
    VkCommandBufferAllocateInfo alloc_info{};
    alloc_info.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    alloc_info.commandPool        = g.cmd_pool;
    alloc_info.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    alloc_info.commandBufferCount = 1;

    VkCommandBuffer command_buffer;
    VK_CHECK(vkAllocateCommandBuffers(g.device, &alloc_info, &command_buffer));

    VkCommandBufferBeginInfo begin_info{};
    begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    VK_CHECK(vkBeginCommandBuffer(command_buffer, &begin_info));
    return command_buffer;
}

static void end_oneshot(VkCommandBuffer command_buffer) {
    VK_CHECK(vkEndCommandBuffer(command_buffer));

    VkSubmitInfo submit_info{};
    submit_info.sType              = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit_info.commandBufferCount = 1;
    submit_info.pCommandBuffers    = &command_buffer;
    VK_CHECK(vkQueueSubmit(g.queue, 1, &submit_info, VK_NULL_HANDLE));
    vkQueueWaitIdle(g.queue);

    vkFreeCommandBuffers(g.device, g.cmd_pool, 1, &command_buffer);
}

// ── VMA Buffer Creation (staging → device-local) ────────────────────
static void create_device_buffer(VkDeviceSize size, VkBufferUsageFlags usage,
                                 VkBuffer& buffer, VmaAllocation& allocation,
                                 const void* data) {
    // Staging buffer (CPU-visible)
    VkBufferCreateInfo staging_buffer_info{};
    staging_buffer_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    staging_buffer_info.size  = size;
    staging_buffer_info.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;

    VmaAllocationCreateInfo staging_alloc_info{};
    staging_alloc_info.usage = VMA_MEMORY_USAGE_AUTO;
    staging_alloc_info.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                               VMA_ALLOCATION_CREATE_MAPPED_BIT;

    VkBuffer staging_buffer;
    VmaAllocation staging_allocation;
    VmaAllocationInfo staging_info;
    VK_CHECK(vmaCreateBuffer(g.allocator, &staging_buffer_info, &staging_alloc_info,
                             &staging_buffer, &staging_allocation, &staging_info));

    std::memcpy(staging_info.pMappedData, data, size);

    // Device-local buffer
    VkBufferCreateInfo device_buffer_info{};
    device_buffer_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    device_buffer_info.size  = size;
    device_buffer_info.usage = usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT;

    VmaAllocationCreateInfo device_alloc_info{};
    device_alloc_info.usage = VMA_MEMORY_USAGE_AUTO;
    device_alloc_info.flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT;

    VK_CHECK(vmaCreateBuffer(g.allocator, &device_buffer_info, &device_alloc_info,
                             &buffer, &allocation, nullptr));

    // Copy via one-shot command buffer
    VkCommandBuffer command_buffer = begin_oneshot();
    VkBufferCopy copy_region{};
    copy_region.size = size;
    vkCmdCopyBuffer(command_buffer, staging_buffer, buffer, 1, &copy_region);
    end_oneshot(command_buffer);

    vmaDestroyBuffer(g.allocator, staging_buffer, staging_allocation);
}

// ── Vulkan Instance ─────────────────────────────────────────────────
void create_instance() {
    VkApplicationInfo app_info{};
    app_info.sType              = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app_info.pApplicationName   = APP_NAME;
    app_info.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
    app_info.apiVersion         = VK_API_VERSION_1_3;

    uint32_t glfw_ext_count = 0;
    const char** glfw_exts = glfwGetRequiredInstanceExtensions(&glfw_ext_count);

    // Copy GLFW extensions so we can add more if needed
    std::vector<const char*> instance_extensions(glfw_exts, glfw_exts + glfw_ext_count);

    VkInstanceCreateInfo instance_info{};
    instance_info.sType            = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    instance_info.pApplicationInfo = &app_info;

#ifdef __APPLE__
    // MoltenVK requires portability enumeration to discover its device
    instance_extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
    instance_info.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
#endif

    instance_info.enabledExtensionCount   = (uint32_t)instance_extensions.size();
    instance_info.ppEnabledExtensionNames = instance_extensions.data();

#ifndef NDEBUG
    const char* validation[] = {"VK_LAYER_KHRONOS_validation"};
    instance_info.enabledLayerCount   = 1;
    instance_info.ppEnabledLayerNames = validation;
#endif

    VK_CHECK(vkCreateInstance(&instance_info, nullptr, &g.instance));
}

// ── Surface ─────────────────────────────────────────────────────────
void create_surface() {
    VK_CHECK(glfwCreateWindowSurface(g.instance, g.window, nullptr, &g.surface));
}

// ── Physical Device — prefer discrete GPU, fallback to first ────────
void pick_gpu() {
    uint32_t count = 0;
    vkEnumeratePhysicalDevices(g.instance, &count, nullptr);
    if (count == 0) die("No Vulkan GPUs found");

    std::vector<VkPhysicalDevice> gpus(count);
    vkEnumeratePhysicalDevices(g.instance, &count, gpus.data());

    // Prefer discrete GPU if available
    for (auto& gpu : gpus) {
        VkPhysicalDeviceProperties properties;
        vkGetPhysicalDeviceProperties(gpu, &properties);
        if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
            g.gpu = gpu;
            std::cout << "GPU: " << properties.deviceName << '\n';
            return;
        }
    }
    // Fallback: first device (integrated GPU, MoltenVK, etc.)
    g.gpu = gpus[0];
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(g.gpu, &properties);
    std::cout << "GPU: " << properties.deviceName << '\n';
}

// ── Queue Family ────────────────────────────────────────────────────
void find_queue_family() {
    uint32_t count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(g.gpu, &count, nullptr);
    std::vector<VkQueueFamilyProperties> families(count);
    vkGetPhysicalDeviceQueueFamilyProperties(g.gpu, &count, families.data());

    for (uint32_t i = 0; i < count; ++i) {
        VkBool32 present = VK_FALSE;
        vkGetPhysicalDeviceSurfaceSupportKHR(g.gpu, i, g.surface, &present);
        if ((families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && present) {
            g.queue_family = i;
            return;
        }
    }
    die("No suitable queue family");
}

// ── Check if device supports a given extension ──────────────────────
static bool device_supports_extension(VkPhysicalDevice gpu, const char* extension_name) {
    uint32_t count = 0;
    vkEnumerateDeviceExtensionProperties(gpu, nullptr, &count, nullptr);
    std::vector<VkExtensionProperties> available(count);
    vkEnumerateDeviceExtensionProperties(gpu, nullptr, &count, available.data());
    for (const auto& ext : available) {
        if (std::strcmp(ext.extensionName, extension_name) == 0)
            return true;
    }
    return false;
}

// ── Logical Device + VMA ────────────────────────────────────────────
void create_device() {
    float priority = 1.0f;
    VkDeviceQueueCreateInfo queue_info{};
    queue_info.sType            = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queue_info.queueFamilyIndex = g.queue_family;
    queue_info.queueCount       = 1;
    queue_info.pQueuePriorities = &priority;

    std::vector<const char*> device_extensions = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};

    // MoltenVK requires portability subset extension
    if (device_supports_extension(g.gpu, "VK_KHR_portability_subset"))
        device_extensions.push_back("VK_KHR_portability_subset");

    VkPhysicalDeviceVulkan13Features features13{};
    features13.sType            = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    features13.synchronization2 = VK_TRUE;
    features13.dynamicRendering = VK_TRUE;

    // MoltenVK portability: enable mutableComparisonSamplers for shadow map PCF
    VkPhysicalDevicePortabilitySubsetFeaturesKHR portability_features{};
    portability_features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PORTABILITY_SUBSET_FEATURES_KHR;
    portability_features.mutableComparisonSamplers = VK_TRUE;

    if (device_supports_extension(g.gpu, "VK_KHR_portability_subset"))
        features13.pNext = &portability_features;

    VkDeviceCreateInfo device_info{};
    device_info.sType                   = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    device_info.pNext                   = &features13;
    device_info.queueCreateInfoCount    = 1;
    device_info.pQueueCreateInfos       = &queue_info;
    device_info.enabledExtensionCount   = (uint32_t)device_extensions.size();
    device_info.ppEnabledExtensionNames = device_extensions.data();

    VK_CHECK(vkCreateDevice(g.gpu, &device_info, nullptr, &g.device));
    vkGetDeviceQueue(g.device, g.queue_family, 0, &g.queue);

    // VMA allocator
    VmaAllocatorCreateInfo allocator_info{};
    allocator_info.physicalDevice = g.gpu;
    allocator_info.device         = g.device;
    allocator_info.instance       = g.instance;
    allocator_info.vulkanApiVersion = VK_API_VERSION_1_3;
    VK_CHECK(vmaCreateAllocator(&allocator_info, &g.allocator));
}

// ── Swapchain ───────────────────────────────────────────────────────
void create_swapchain() {
    VkSurfaceCapabilitiesKHR capabilities;
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g.gpu, g.surface, &capabilities);

    uint32_t format_count = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(g.gpu, g.surface, &format_count, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(format_count);
    vkGetPhysicalDeviceSurfaceFormatsKHR(g.gpu, g.surface, &format_count, formats.data());

    g.sc_format = formats[0].format;
    VkColorSpaceKHR color_space = formats[0].colorSpace;
    for (auto& format : formats) {
        if (format.format == VK_FORMAT_B8G8R8A8_SRGB) {
            g.sc_format = format.format;
            color_space = format.colorSpace;
            break;
        }
    }

    g.sc_extent = capabilities.currentExtent;
    if (g.sc_extent.width == UINT32_MAX)
        g.sc_extent = {WIN_W, WIN_H};

    uint32_t image_count = capabilities.minImageCount + 1;
    if (capabilities.maxImageCount > 0 && image_count > capabilities.maxImageCount)
        image_count = capabilities.maxImageCount;

    VkSwapchainCreateInfoKHR swapchain_info{};
    swapchain_info.sType            = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    swapchain_info.surface          = g.surface;
    swapchain_info.minImageCount    = image_count;
    swapchain_info.imageFormat      = g.sc_format;
    swapchain_info.imageColorSpace  = color_space;
    swapchain_info.imageExtent      = g.sc_extent;
    swapchain_info.imageArrayLayers = 1;
    swapchain_info.imageUsage       = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    swapchain_info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    swapchain_info.preTransform     = capabilities.currentTransform;
    swapchain_info.compositeAlpha   = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    swapchain_info.presentMode      = VK_PRESENT_MODE_FIFO_KHR;
    swapchain_info.clipped          = VK_TRUE;

    VK_CHECK(vkCreateSwapchainKHR(g.device, &swapchain_info, nullptr, &g.swapchain));

    vkGetSwapchainImagesKHR(g.device, g.swapchain, &image_count, nullptr);
    g.sc_images.resize(image_count);
    vkGetSwapchainImagesKHR(g.device, g.swapchain, &image_count, g.sc_images.data());

    g.sc_views.resize(image_count);
    for (uint32_t i = 0; i < image_count; ++i) {
        VkImageViewCreateInfo view_info{};
        view_info.sType    = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        view_info.image    = g.sc_images[i];
        view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view_info.format   = g.sc_format;
        view_info.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        VK_CHECK(vkCreateImageView(g.device, &view_info, nullptr, &g.sc_views[i]));
    }
}

// ── Depth Buffer ────────────────────────────────────────────────────
void create_depth_buffer() {
    VkFormat depth_format = VK_FORMAT_D32_SFLOAT;

    VkImageCreateInfo image_info{};
    image_info.sType         = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    image_info.imageType     = VK_IMAGE_TYPE_2D;
    image_info.format        = depth_format;
    image_info.extent        = {g.sc_extent.width, g.sc_extent.height, 1};
    image_info.mipLevels     = 1;
    image_info.arrayLayers   = 1;
    image_info.samples       = VK_SAMPLE_COUNT_1_BIT;
    image_info.tiling        = VK_IMAGE_TILING_OPTIMAL;
    image_info.usage         = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;

    VmaAllocationCreateInfo alloc_info{};
    alloc_info.usage = VMA_MEMORY_USAGE_AUTO;
    alloc_info.flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT;

    VK_CHECK(vmaCreateImage(g.allocator, &image_info, &alloc_info,
                            &g.depth_image, &g.depth_alloc, nullptr));

    VkImageViewCreateInfo view_info{};
    view_info.sType    = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    view_info.image    = g.depth_image;
    view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view_info.format   = depth_format;
    view_info.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
    VK_CHECK(vkCreateImageView(g.device, &view_info, nullptr, &g.depth_view));
}

// ── Shadow Map ──────────────────────────────────────────────────────
void create_shadow_map() {
    VkFormat depth_format = VK_FORMAT_D32_SFLOAT;
    uint32_t size = Engine::SHADOW_MAP_SIZE;

    // Depth image for shadow map
    VkImageCreateInfo image_info{};
    image_info.sType         = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    image_info.imageType     = VK_IMAGE_TYPE_2D;
    image_info.format        = depth_format;
    image_info.extent        = {size, size, 1};
    image_info.mipLevels     = 1;
    image_info.arrayLayers   = 1;
    image_info.samples       = VK_SAMPLE_COUNT_1_BIT;
    image_info.tiling        = VK_IMAGE_TILING_OPTIMAL;
    image_info.usage         = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;

    VmaAllocationCreateInfo alloc_info{};
    alloc_info.usage = VMA_MEMORY_USAGE_AUTO;
    alloc_info.flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT;

    VK_CHECK(vmaCreateImage(g.allocator, &image_info, &alloc_info,
                            &g.shadow_image, &g.shadow_alloc, nullptr));

    // Image view
    VkImageViewCreateInfo view_info{};
    view_info.sType    = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    view_info.image    = g.shadow_image;
    view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view_info.format   = depth_format;
    view_info.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
    VK_CHECK(vkCreateImageView(g.device, &view_info, nullptr, &g.shadow_view));

    // Comparison sampler for PCF
    VkSamplerCreateInfo sampler_info{};
    sampler_info.sType        = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sampler_info.magFilter    = VK_FILTER_LINEAR;
    sampler_info.minFilter    = VK_FILTER_LINEAR;
    sampler_info.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    sampler_info.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    sampler_info.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    sampler_info.borderColor  = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
    sampler_info.compareEnable = VK_TRUE;
    sampler_info.compareOp     = VK_COMPARE_OP_LESS_OR_EQUAL;
    VK_CHECK(vkCreateSampler(g.device, &sampler_info, nullptr, &g.shadow_sampler));

    // Descriptor set for shadow map (allocated from pool)
    VkDescriptorSetAllocateInfo desc_alloc_info{};
    desc_alloc_info.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    desc_alloc_info.descriptorPool     = g.descriptor_pool;
    desc_alloc_info.descriptorSetCount = 1;
    desc_alloc_info.pSetLayouts        = &g.shadow_layout;
    VK_CHECK(vkAllocateDescriptorSets(g.device, &desc_alloc_info, &g.shadow_descriptor_set));

    VkDescriptorImageInfo desc_image_info{};
    desc_image_info.sampler     = g.shadow_sampler;
    desc_image_info.imageView   = g.shadow_view;
    desc_image_info.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;

    VkWriteDescriptorSet write{};
    write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet          = g.shadow_descriptor_set;
    write.dstBinding      = 0;
    write.descriptorCount = 1;
    write.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo      = &desc_image_info;
    vkUpdateDescriptorSets(g.device, 1, &write, 0, nullptr);
}

// ── Command Pool & Buffers ──────────────────────────────────────────
void create_commands() {
    VkCommandPoolCreateInfo pool_info{};
    pool_info.sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pool_info.flags            = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool_info.queueFamilyIndex = g.queue_family;
    VK_CHECK(vkCreateCommandPool(g.device, &pool_info, nullptr, &g.cmd_pool));

    uint32_t count = (uint32_t)g.sc_images.size();
    g.cmd_bufs.resize(count);
    VkCommandBufferAllocateInfo alloc_info{};
    alloc_info.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    alloc_info.commandPool        = g.cmd_pool;
    alloc_info.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    alloc_info.commandBufferCount = count;
    VK_CHECK(vkAllocateCommandBuffers(g.device, &alloc_info, g.cmd_bufs.data()));
}

// ── Sync Objects ────────────────────────────────────────────────────
void create_sync() {
    uint32_t count = (uint32_t)g.sc_images.size();
    g.sem_available.resize(count);
    g.sem_finished.resize(count);
    g.fence_flight.resize(count);

    VkSemaphoreCreateInfo semaphore_info{};
    semaphore_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    VkFenceCreateInfo fence_info{};
    fence_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fence_info.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    for (uint32_t i = 0; i < count; ++i) {
        VK_CHECK(vkCreateSemaphore(g.device, &semaphore_info, nullptr, &g.sem_available[i]));
        VK_CHECK(vkCreateSemaphore(g.device, &semaphore_info, nullptr, &g.sem_finished[i]));
        VK_CHECK(vkCreateFence(g.device, &fence_info, nullptr, &g.fence_flight[i]));
    }
}

// ── Mesh Upload (staging → device-local) ────────────────────────────
MeshHandle upload_mesh(const Vertex* verts, uint32_t vert_count,
                       const uint16_t* indices, uint32_t idx_count) {
    Mesh mesh;
    mesh.idx_count = idx_count;
    create_device_buffer(vert_count * sizeof(Vertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                         mesh.vert_buf, mesh.vert_alloc, verts);
    create_device_buffer(idx_count * sizeof(uint16_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                         mesh.idx_buf, mesh.idx_alloc, indices);

    MeshHandle handle;
    handle.id = (uint32_t)g.meshes.size();
    g.meshes.push_back(mesh);
    return handle;
}

// ── Skinned Mesh Upload ─────────────────────────────────────────────
SkinnedMeshHandle upload_skinned_mesh(const SkinnedVertex* verts, uint32_t vert_count,
                                      const uint16_t* indices, uint32_t idx_count) {
    SkinnedMesh mesh;
    mesh.idx_count = idx_count;
    create_device_buffer(vert_count * sizeof(SkinnedVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                         mesh.vert_buf, mesh.vert_alloc, verts);
    create_device_buffer(idx_count * sizeof(uint16_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                         mesh.idx_buf, mesh.idx_alloc, indices);

    SkinnedMeshHandle handle;
    handle.id = (uint32_t)g.skinned_meshes.size();
    g.skinned_meshes.push_back(mesh);
    return handle;
}

// ── Bone Palette Creation ───────────────────────────────────────────
BonePaletteGPU create_bone_palette() {
    BonePaletteGPU palette;

    VkBufferCreateInfo buffer_info{};
    buffer_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    buffer_info.size  = sizeof(glm::mat4) * MAX_BONES;
    buffer_info.usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;

    VmaAllocationCreateInfo alloc_info{};
    alloc_info.usage = VMA_MEMORY_USAGE_AUTO;
    alloc_info.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                       VMA_ALLOCATION_CREATE_MAPPED_BIT;

    VmaAllocationInfo mapped_info;
    VK_CHECK(vmaCreateBuffer(g.allocator, &buffer_info, &alloc_info,
                             &palette.buffer, &palette.allocation, &mapped_info));
    palette.mapped = mapped_info.pMappedData;

    // Initialize to identity matrices
    auto* matrices = static_cast<glm::mat4*>(palette.mapped);
    for (uint32_t i = 0; i < MAX_BONES; ++i)
        matrices[i] = glm::mat4(1.0f);

    // Allocate descriptor set
    VkDescriptorSetAllocateInfo desc_alloc_info{};
    desc_alloc_info.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    desc_alloc_info.descriptorPool     = g.descriptor_pool;
    desc_alloc_info.descriptorSetCount = 1;
    desc_alloc_info.pSetLayouts        = &g.bone_layout;
    VK_CHECK(vkAllocateDescriptorSets(g.device, &desc_alloc_info, &palette.descriptor));

    // Point descriptor at buffer
    VkDescriptorBufferInfo desc_buffer_info{};
    desc_buffer_info.buffer = palette.buffer;
    desc_buffer_info.offset = 0;
    desc_buffer_info.range  = sizeof(glm::mat4) * MAX_BONES;

    VkWriteDescriptorSet write{};
    write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet          = palette.descriptor;
    write.dstBinding      = 0;
    write.descriptorCount = 1;
    write.descriptorType  = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    write.pBufferInfo     = &desc_buffer_info;
    vkUpdateDescriptorSets(g.device, 1, &write, 0, nullptr);

    return palette;
}

// ── Skinned Draw Submission ─────────────────────────────────────────
void submit_skinned_draw(SkinnedMeshHandle mesh, MaterialHandle material,
                         const glm::mat4& transform, BonePaletteGPU* bone_palette) {
    g.skinned_draw_list.push_back({mesh, material, transform, bone_palette});
}

// ── Descriptor Set Layout & Pool ────────────────────────────────────
void create_descriptors() {
    // Set 0: material (combined image sampler)
    VkDescriptorSetLayoutBinding sampler_binding{};
    sampler_binding.binding         = 0;
    sampler_binding.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    sampler_binding.descriptorCount = 1;
    sampler_binding.stageFlags      = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo material_layout_info{};
    material_layout_info.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    material_layout_info.bindingCount = 1;
    material_layout_info.pBindings    = &sampler_binding;
    VK_CHECK(vkCreateDescriptorSetLayout(g.device, &material_layout_info, nullptr, &g.material_layout));

    // Set 1: scene UBO (lighting + shadow matrix)
    VkDescriptorSetLayoutBinding ubo_binding{};
    ubo_binding.binding         = 0;
    ubo_binding.descriptorType  = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    ubo_binding.descriptorCount = 1;
    ubo_binding.stageFlags      = VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_VERTEX_BIT;

    VkDescriptorSetLayoutCreateInfo scene_layout_info{};
    scene_layout_info.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    scene_layout_info.bindingCount = 1;
    scene_layout_info.pBindings    = &ubo_binding;
    VK_CHECK(vkCreateDescriptorSetLayout(g.device, &scene_layout_info, nullptr, &g.scene_layout));

    // Set 2: shadow map (comparison sampler)
    VkDescriptorSetLayoutBinding shadow_binding{};
    shadow_binding.binding         = 0;
    shadow_binding.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    shadow_binding.descriptorCount = 1;
    shadow_binding.stageFlags      = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo shadow_layout_info{};
    shadow_layout_info.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    shadow_layout_info.bindingCount = 1;
    shadow_layout_info.pBindings    = &shadow_binding;
    VK_CHECK(vkCreateDescriptorSetLayout(g.device, &shadow_layout_info, nullptr, &g.shadow_layout));

    // Set 3: bone palette UBO (for skinned meshes)
    VkDescriptorSetLayoutBinding bone_binding{};
    bone_binding.binding         = 0;
    bone_binding.descriptorType  = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    bone_binding.descriptorCount = 1;
    bone_binding.stageFlags      = VK_SHADER_STAGE_VERTEX_BIT;

    VkDescriptorSetLayoutCreateInfo bone_layout_info{};
    bone_layout_info.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    bone_layout_info.bindingCount = 1;
    bone_layout_info.pBindings    = &bone_binding;
    VK_CHECK(vkCreateDescriptorSetLayout(g.device, &bone_layout_info, nullptr, &g.bone_layout));

    // Pool: 64 material samplers + per-frame UBOs + 1 shadow sampler + bone palettes
    uint32_t frame_count = (uint32_t)g.sc_images.size();
    VkDescriptorPoolSize pool_sizes[] = {
        {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 65},             // 64 materials + 1 shadow
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, frame_count + 16u},      // scene UBOs + bone palettes
    };

    VkDescriptorPoolCreateInfo pool_info{};
    pool_info.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pool_info.maxSets       = 65 + frame_count + 16;  // materials + scene + shadow + bone palettes
    pool_info.poolSizeCount = 2;
    pool_info.pPoolSizes    = pool_sizes;
    VK_CHECK(vkCreateDescriptorPool(g.device, &pool_info, nullptr, &g.descriptor_pool));

    // Per-frame scene UBO buffers + descriptor sets
    g.scene_ubos.resize(frame_count);
    g.scene_ubo_allocs.resize(frame_count);
    g.scene_ubo_mapped.resize(frame_count);
    g.scene_descriptor_sets.resize(frame_count);

    for (uint32_t i = 0; i < frame_count; ++i) {
        VkBufferCreateInfo buffer_info{};
        buffer_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        buffer_info.size  = sizeof(SceneData);
        buffer_info.usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;

        VmaAllocationCreateInfo alloc_info{};
        alloc_info.usage = VMA_MEMORY_USAGE_AUTO;
        alloc_info.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                           VMA_ALLOCATION_CREATE_MAPPED_BIT;

        VmaAllocationInfo mapped_info;
        VK_CHECK(vmaCreateBuffer(g.allocator, &buffer_info, &alloc_info,
                                 &g.scene_ubos[i], &g.scene_ubo_allocs[i], &mapped_info));
        g.scene_ubo_mapped[i] = mapped_info.pMappedData;

        // Allocate descriptor set
        VkDescriptorSetAllocateInfo desc_alloc_info{};
        desc_alloc_info.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        desc_alloc_info.descriptorPool     = g.descriptor_pool;
        desc_alloc_info.descriptorSetCount = 1;
        desc_alloc_info.pSetLayouts        = &g.scene_layout;
        VK_CHECK(vkAllocateDescriptorSets(g.device, &desc_alloc_info, &g.scene_descriptor_sets[i]));

        // Point descriptor at buffer
        VkDescriptorBufferInfo desc_buffer_info{};
        desc_buffer_info.buffer = g.scene_ubos[i];
        desc_buffer_info.offset = 0;
        desc_buffer_info.range  = sizeof(SceneData);

        VkWriteDescriptorSet write{};
        write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet          = g.scene_descriptor_sets[i];
        write.dstBinding      = 0;
        write.descriptorCount = 1;
        write.descriptorType  = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        write.pBufferInfo     = &desc_buffer_info;
        vkUpdateDescriptorSets(g.device, 1, &write, 0, nullptr);
    }
}

// ── Texture Loading (stb_image → Vulkan image) ─────────────────────
TextureHandle upload_texture(const unsigned char* pixels,
                             uint32_t width, uint32_t height) {
    VkDeviceSize image_size = width * height * 4;

    // Staging buffer
    VkBufferCreateInfo staging_buffer_info{};
    staging_buffer_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    staging_buffer_info.size  = image_size;
    staging_buffer_info.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;

    VmaAllocationCreateInfo staging_alloc_info{};
    staging_alloc_info.usage = VMA_MEMORY_USAGE_AUTO;
    staging_alloc_info.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                               VMA_ALLOCATION_CREATE_MAPPED_BIT;

    VkBuffer staging_buffer;
    VmaAllocation staging_allocation;
    VmaAllocationInfo staging_info;
    VK_CHECK(vmaCreateBuffer(g.allocator, &staging_buffer_info, &staging_alloc_info,
                             &staging_buffer, &staging_allocation, &staging_info));
    std::memcpy(staging_info.pMappedData, pixels, image_size);

    // Create Vulkan image
    VkImageCreateInfo image_info{};
    image_info.sType         = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    image_info.imageType     = VK_IMAGE_TYPE_2D;
    image_info.format        = VK_FORMAT_R8G8B8A8_SRGB;
    image_info.extent        = {width, height, 1};
    image_info.mipLevels     = 1;
    image_info.arrayLayers   = 1;
    image_info.samples       = VK_SAMPLE_COUNT_1_BIT;
    image_info.tiling        = VK_IMAGE_TILING_OPTIMAL;
    image_info.usage         = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;

    VmaAllocationCreateInfo device_alloc_info{};
    device_alloc_info.usage = VMA_MEMORY_USAGE_AUTO;
    device_alloc_info.flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT;

    Texture texture;
    VK_CHECK(vmaCreateImage(g.allocator, &image_info, &device_alloc_info,
                            &texture.image, &texture.allocation, nullptr));

    // Transition UNDEFINED → TRANSFER_DST
    VkCommandBuffer command_buffer = begin_oneshot();

    VkImageMemoryBarrier2 barrier{};
    barrier.sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
    barrier.srcStageMask        = VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
    barrier.srcAccessMask       = 0;
    barrier.dstStageMask        = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
    barrier.dstAccessMask       = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    barrier.oldLayout           = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout           = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.image               = texture.image;
    barrier.subresourceRange    = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

    VkDependencyInfo dependency{};
    dependency.sType                   = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    dependency.imageMemoryBarrierCount = 1;
    dependency.pImageMemoryBarriers    = &barrier;
    vkCmdPipelineBarrier2(command_buffer, &dependency);

    // Copy staging buffer → image
    VkBufferImageCopy copy_region{};
    copy_region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    copy_region.imageExtent      = {width, height, 1};
    vkCmdCopyBufferToImage(command_buffer, staging_buffer, texture.image,
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy_region);

    // Transition TRANSFER_DST → SHADER_READ_ONLY
    barrier.srcStageMask  = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
    barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    barrier.dstStageMask  = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    barrier.dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
    barrier.oldLayout     = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.newLayout     = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    vkCmdPipelineBarrier2(command_buffer, &dependency);

    end_oneshot(command_buffer);
    vmaDestroyBuffer(g.allocator, staging_buffer, staging_allocation);

    // Image view
    VkImageViewCreateInfo view_info{};
    view_info.sType    = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    view_info.image    = texture.image;
    view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view_info.format   = VK_FORMAT_R8G8B8A8_SRGB;
    view_info.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VK_CHECK(vkCreateImageView(g.device, &view_info, nullptr, &texture.view));

    // Sampler
    VkSamplerCreateInfo sampler_info{};
    sampler_info.sType        = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sampler_info.magFilter    = VK_FILTER_LINEAR;
    sampler_info.minFilter    = VK_FILTER_LINEAR;
    sampler_info.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    sampler_info.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    sampler_info.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    VK_CHECK(vkCreateSampler(g.device, &sampler_info, nullptr, &texture.sampler));

    // Descriptor set
    VkDescriptorSetAllocateInfo desc_alloc_info{};
    desc_alloc_info.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    desc_alloc_info.descriptorPool     = g.descriptor_pool;
    desc_alloc_info.descriptorSetCount = 1;
    desc_alloc_info.pSetLayouts        = &g.material_layout;
    VK_CHECK(vkAllocateDescriptorSets(g.device, &desc_alloc_info, &texture.descriptor_set));

    VkDescriptorImageInfo desc_image_info{};
    desc_image_info.sampler     = texture.sampler;
    desc_image_info.imageView   = texture.view;
    desc_image_info.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    VkWriteDescriptorSet write{};
    write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet          = texture.descriptor_set;
    write.dstBinding      = 0;
    write.descriptorCount = 1;
    write.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo      = &desc_image_info;
    vkUpdateDescriptorSets(g.device, 1, &write, 0, nullptr);

    TextureHandle handle;
    handle.id = (uint32_t)g.textures.size();
    g.textures.push_back(texture);
    return handle;
}

TextureHandle load_texture(const char* path) {
    int width, height, channels;
    unsigned char* pixels = stbi_load(path, &width, &height, &channels, 4);
    if (!pixels) { std::string error = "Failed to load texture: "; error += path; die(error.c_str()); }

    TextureHandle handle = upload_texture(pixels, (uint32_t)width, (uint32_t)height);
    stbi_image_free(pixels);
    return handle;
}

// ── Default White Texture (1x1 white pixel) ─────────────────────────
static void create_default_texture() {
    unsigned char white_pixel[4] = {255, 255, 255, 255};
    TextureHandle white_texture = upload_texture(white_pixel, 1, 1);
    g.default_material.id = (uint32_t)g.materials.size();
    g.materials.push_back({white_texture});
}

// ── Material Creation ───────────────────────────────────────────────
MaterialHandle create_material(TextureHandle diffuse) {
    MaterialHandle handle;
    handle.id = (uint32_t)g.materials.size();
    g.materials.push_back({diffuse});
    return handle;
}

// ── Draw Submission ─────────────────────────────────────────────────
void submit_draw(MeshHandle mesh, MaterialHandle material, const glm::mat4& transform) {
    g.draw_list.push_back({mesh, material, transform});
}

// ── Deletion Queue ──────────────────────────────────────────────────
void queue_deletion(std::function<void()> deleter) {
    g.deletion_queues[g.frame_idx].push_back(std::move(deleter));
}

// ── Cleanup ─────────────────────────────────────────────────────────
void cleanup() {
    vkDeviceWaitIdle(g.device);
    cleanup_ui();

    // Flush all pending deletions
    for (auto& queue : g.deletion_queues)
        for (auto& deleter : queue) deleter();
    g.deletion_queues.clear();

    vkDestroyImageView(g.device, g.depth_view, nullptr);
    vmaDestroyImage(g.allocator, g.depth_image, g.depth_alloc);
    vkDestroySampler(g.device, g.shadow_sampler, nullptr);
    vkDestroyImageView(g.device, g.shadow_view, nullptr);
    vmaDestroyImage(g.allocator, g.shadow_image, g.shadow_alloc);
    for (auto& texture : g.textures) {
        vkDestroySampler(g.device, texture.sampler, nullptr);
        vkDestroyImageView(g.device, texture.view, nullptr);
        vmaDestroyImage(g.allocator, texture.image, texture.allocation);
    }
    for (auto& mesh : g.meshes) {
        vmaDestroyBuffer(g.allocator, mesh.idx_buf, mesh.idx_alloc);
        vmaDestroyBuffer(g.allocator, mesh.vert_buf, mesh.vert_alloc);
    }
    for (auto& mesh : g.skinned_meshes) {
        vmaDestroyBuffer(g.allocator, mesh.idx_buf, mesh.idx_alloc);
        vmaDestroyBuffer(g.allocator, mesh.vert_buf, mesh.vert_alloc);
    }
    if (g.default_bone_palette.buffer)
        vmaDestroyBuffer(g.allocator, g.default_bone_palette.buffer, g.default_bone_palette.allocation);
    for (uint32_t i = 0; i < g.scene_ubos.size(); ++i)
        vmaDestroyBuffer(g.allocator, g.scene_ubos[i], g.scene_ubo_allocs[i]);
    vkDestroyDescriptorPool(g.device, g.descriptor_pool, nullptr);
    vkDestroyDescriptorSetLayout(g.device, g.bone_layout, nullptr);
    vkDestroyDescriptorSetLayout(g.device, g.shadow_layout, nullptr);
    vkDestroyDescriptorSetLayout(g.device, g.scene_layout, nullptr);
    vkDestroyDescriptorSetLayout(g.device, g.material_layout, nullptr);
    vkDestroyPipeline(g.device, g.sky_pipeline, nullptr);
    vkDestroyPipelineLayout(g.device, g.sky_pipe_layout, nullptr);
    vkDestroyPipeline(g.device, g.skinned_shadow_pipeline, nullptr);
    vkDestroyPipeline(g.device, g.skinned_pipeline, nullptr);
    vkDestroyPipelineLayout(g.device, g.skinned_pipe_layout, nullptr);
    vkDestroyPipeline(g.device, g.shadow_pipeline, nullptr);
    vkDestroyPipeline(g.device, g.pipeline, nullptr);
    vkDestroyPipelineLayout(g.device, g.pipe_layout, nullptr);
    for (uint32_t i = 0; i < g.fence_flight.size(); ++i) {
        vkDestroyFence(g.device, g.fence_flight[i], nullptr);
        vkDestroySemaphore(g.device, g.sem_finished[i], nullptr);
        vkDestroySemaphore(g.device, g.sem_available[i], nullptr);
    }
    vkDestroyCommandPool(g.device, g.cmd_pool, nullptr);
    for (auto view : g.sc_views) vkDestroyImageView(g.device, view, nullptr);
    vkDestroySwapchainKHR(g.device, g.swapchain, nullptr);
    vmaDestroyAllocator(g.allocator);
    vkDestroyDevice(g.device, nullptr);
    vkDestroySurfaceKHR(g.instance, g.surface, nullptr);
    vkDestroyInstance(g.instance, nullptr);
    glfwDestroyWindow(g.window);
    glfwTerminate();
}

// ── Engine Run (fixed timestep) ─────────────────────────────────────
void engine_run(App& app) {
    init_window();
    create_instance();
    create_surface();
    pick_gpu();
    find_queue_family();
    create_device();
    create_swapchain();
    create_depth_buffer();
    create_commands();
    create_sync();
    g.deletion_queues.resize(g.sc_images.size());
    create_descriptors();
    create_shadow_map();
    create_pipeline();
    g.default_bone_palette = create_bone_palette();
    create_default_texture();
    init_ui();
    load_settings();
    init_audio();

    app.on_init();

    constexpr float FIXED_DT = 1.0f / 60.0f;
    constexpr float MAX_FRAME = 0.25f;  // prevent spiral of death
    float accumulator = 0.0f;
    double last_time = glfwGetTime();

    while (!glfwWindowShouldClose(g.window)) {
        double now = glfwGetTime();
        float frame_dt = std::min((float)(now - last_time), MAX_FRAME);
        last_time = now;
        accumulator += frame_dt;

        glfwPollEvents();

        // Fixed timestep updates
        while (accumulator >= FIXED_DT) {
            app.on_update(FIXED_DT);
            accumulator -= FIXED_DT;
        }

        // Alpha for render interpolation
        app.on_render(accumulator / FIXED_DT);
        draw_frame();
    }

    app.on_shutdown();
    cleanup_audio();
    cleanup();  // calls vkDeviceWaitIdle first, then destroys resources
}
