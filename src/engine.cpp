#include "engine.h"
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

uint32_t find_memory_type(uint32_t type_filter, VkMemoryPropertyFlags properties) {
    VkPhysicalDeviceMemoryProperties mem_properties;
    vkGetPhysicalDeviceMemoryProperties(g.gpu, &mem_properties);
    for (uint32_t i = 0; i < mem_properties.memoryTypeCount; ++i) {
        if ((type_filter & (1 << i)) &&
            (mem_properties.memoryTypes[i].propertyFlags & properties) == properties)
            return i;
    }
    die("Failed to find suitable memory type");
    return 0;
}

void create_buffer(VkDeviceSize size, VkBufferUsageFlags usage,
                   VkBuffer& buffer, VkDeviceMemory& memory, const void* data) {
    VkBufferCreateInfo buffer_info{};
    buffer_info.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    buffer_info.size        = size;
    buffer_info.usage       = usage;
    buffer_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VK_CHECK(vkCreateBuffer(g.device, &buffer_info, nullptr, &buffer));

    VkMemoryRequirements requirements;
    vkGetBufferMemoryRequirements(g.device, buffer, &requirements);

    VkMemoryAllocateInfo alloc_info{};
    alloc_info.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    alloc_info.allocationSize  = requirements.size;
    alloc_info.memoryTypeIndex = find_memory_type(requirements.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    VK_CHECK(vkAllocateMemory(g.device, &alloc_info, nullptr, &memory));
    vkBindBufferMemory(g.device, buffer, memory, 0);

    void* mapped;
    vkMapMemory(g.device, memory, 0, size, 0, &mapped);
    std::memcpy(mapped, data, size);
    vkUnmapMemory(g.device, memory);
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

    VkInstanceCreateInfo instance_info{};
    instance_info.sType                   = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    instance_info.pApplicationInfo        = &app_info;
    instance_info.enabledExtensionCount   = glfw_ext_count;
    instance_info.ppEnabledExtensionNames = glfw_exts;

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

// ── Physical Device — prefer RTX 3060 Ti ────────────────────────────
void pick_gpu() {
    uint32_t count = 0;
    vkEnumeratePhysicalDevices(g.instance, &count, nullptr);
    if (count == 0) die("No Vulkan GPUs found");

    std::vector<VkPhysicalDevice> gpus(count);
    vkEnumeratePhysicalDevices(g.instance, &count, gpus.data());

    for (auto& gpu : gpus) {
        VkPhysicalDeviceProperties properties;
        vkGetPhysicalDeviceProperties(gpu, &properties);
        if (std::strstr(properties.deviceName, "3060")) {
            g.gpu = gpu;
            std::cout << "GPU: " << properties.deviceName << '\n';
            return;
        }
    }
    g.gpu = gpus[0];
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(g.gpu, &properties);
    std::cout << "GPU (fallback): " << properties.deviceName << '\n';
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

// ── Logical Device ──────────────────────────────────────────────────
void create_device() {
    float priority = 1.0f;
    VkDeviceQueueCreateInfo queue_info{};
    queue_info.sType            = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queue_info.queueFamilyIndex = g.queue_family;
    queue_info.queueCount       = 1;
    queue_info.pQueuePriorities = &priority;

    const char* extensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};

    VkPhysicalDeviceVulkan13Features features13{};
    features13.sType            = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    features13.synchronization2 = VK_TRUE;
    features13.dynamicRendering = VK_TRUE;

    VkDeviceCreateInfo device_info{};
    device_info.sType                   = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    device_info.pNext                   = &features13;
    device_info.queueCreateInfoCount    = 1;
    device_info.pQueueCreateInfos       = &queue_info;
    device_info.enabledExtensionCount   = 1;
    device_info.ppEnabledExtensionNames = extensions;

    VK_CHECK(vkCreateDevice(g.gpu, &device_info, nullptr, &g.device));
    vkGetDeviceQueue(g.device, g.queue_family, 0, &g.queue);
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
    VK_CHECK(vkCreateImage(g.device, &image_info, nullptr, &g.depth_image));

    VkMemoryRequirements requirements;
    vkGetImageMemoryRequirements(g.device, g.depth_image, &requirements);

    VkMemoryAllocateInfo alloc_info{};
    alloc_info.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    alloc_info.allocationSize  = requirements.size;
    alloc_info.memoryTypeIndex = find_memory_type(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VK_CHECK(vkAllocateMemory(g.device, &alloc_info, nullptr, &g.depth_mem));
    vkBindImageMemory(g.device, g.depth_image, g.depth_mem, 0);

    VkImageViewCreateInfo view_info{};
    view_info.sType    = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    view_info.image    = g.depth_image;
    view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view_info.format   = depth_format;
    view_info.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
    VK_CHECK(vkCreateImageView(g.device, &view_info, nullptr, &g.depth_view));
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

// ── Mesh Upload ─────────────────────────────────────────────────────
MeshHandle upload_mesh(const Vertex* verts, uint32_t vert_count,
                       const uint16_t* indices, uint32_t idx_count) {
    Mesh mesh;
    mesh.idx_count = idx_count;
    create_buffer(vert_count * sizeof(Vertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                  mesh.vert_buf, mesh.vert_mem, verts);
    create_buffer(idx_count * sizeof(uint16_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                  mesh.idx_buf, mesh.idx_mem, indices);

    MeshHandle handle;
    handle.id = (uint32_t)g.meshes.size();
    g.meshes.push_back(mesh);
    return handle;
}

// ── Draw Submission ─────────────────────────────────────────────────
void submit_draw(MeshHandle mesh, const glm::mat4& transform) {
    g.draw_list.push_back({mesh, transform});
}

// ── Cleanup ─────────────────────────────────────────────────────────
void cleanup() {
    vkDeviceWaitIdle(g.device);

    vkDestroyImageView(g.device, g.depth_view, nullptr);
    vkDestroyImage(g.device, g.depth_image, nullptr);
    vkFreeMemory(g.device, g.depth_mem, nullptr);
    for (auto& mesh : g.meshes) {
        vkDestroyBuffer(g.device, mesh.idx_buf, nullptr);
        vkFreeMemory(g.device, mesh.idx_mem, nullptr);
        vkDestroyBuffer(g.device, mesh.vert_buf, nullptr);
        vkFreeMemory(g.device, mesh.vert_mem, nullptr);
    }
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
    create_pipeline();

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
    cleanup();
}
