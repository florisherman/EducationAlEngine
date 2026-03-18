#include "engine.h"
#include <fstream>

Engine g;

// ── Helpers ─────────────────────────────────────────────────────────
void die(const char* msg) {
    std::cerr << "FATAL: " << msg << '\n';
    std::exit(EXIT_FAILURE);
}

std::vector<char> read_file(const char* path) {
    std::ifstream f(path, std::ios::ate | std::ios::binary);
    if (!f.is_open()) { std::string s = "Cannot open: "; s += path; die(s.c_str()); }
    auto size = f.tellg();
    std::vector<char> buf(size);
    f.seekg(0);
    f.read(buf.data(), size);
    return buf;
}

uint32_t find_memory_type(uint32_t type_filter, VkMemoryPropertyFlags props) {
    VkPhysicalDeviceMemoryProperties mem_props;
    vkGetPhysicalDeviceMemoryProperties(g.gpu, &mem_props);
    for (uint32_t i = 0; i < mem_props.memoryTypeCount; ++i) {
        if ((type_filter & (1 << i)) &&
            (mem_props.memoryTypes[i].propertyFlags & props) == props)
            return i;
    }
    die("Failed to find suitable memory type");
    return 0;
}

void create_buffer(VkDeviceSize size, VkBufferUsageFlags usage,
                   VkBuffer& buf, VkDeviceMemory& mem, const void* data) {
    VkBufferCreateInfo bci{};
    bci.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bci.size        = size;
    bci.usage       = usage;
    bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VK_CHECK(vkCreateBuffer(g.device, &bci, nullptr, &buf));

    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(g.device, buf, &req);

    VkMemoryAllocateInfo mai{};
    mai.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize  = req.size;
    mai.memoryTypeIndex = find_memory_type(req.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    VK_CHECK(vkAllocateMemory(g.device, &mai, nullptr, &mem));
    vkBindBufferMemory(g.device, buf, mem, 0);

    void* mapped;
    vkMapMemory(g.device, mem, 0, size, 0, &mapped);
    std::memcpy(mapped, data, size);
    vkUnmapMemory(g.device, mem);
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

    VkInstanceCreateInfo ci{};
    ci.sType                   = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ci.pApplicationInfo        = &app_info;
    ci.enabledExtensionCount   = glfw_ext_count;
    ci.ppEnabledExtensionNames = glfw_exts;

#ifndef NDEBUG
    const char* validation[] = {"VK_LAYER_KHRONOS_validation"};
    ci.enabledLayerCount   = 1;
    ci.ppEnabledLayerNames = validation;
#endif

    VK_CHECK(vkCreateInstance(&ci, nullptr, &g.instance));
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
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(gpu, &props);
        if (std::strstr(props.deviceName, "3060")) {
            g.gpu = gpu;
            std::cout << "GPU: " << props.deviceName << '\n';
            return;
        }
    }
    g.gpu = gpus[0];
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(g.gpu, &props);
    std::cout << "GPU (fallback): " << props.deviceName << '\n';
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
    VkDeviceQueueCreateInfo qci{};
    qci.sType            = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    qci.queueFamilyIndex = g.queue_family;
    qci.queueCount       = 1;
    qci.pQueuePriorities = &priority;

    const char* exts[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};

    VkPhysicalDeviceVulkan13Features features13{};
    features13.sType            = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    features13.synchronization2 = VK_TRUE;
    features13.dynamicRendering = VK_TRUE;

    VkDeviceCreateInfo dci{};
    dci.sType                   = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    dci.pNext                   = &features13;
    dci.queueCreateInfoCount    = 1;
    dci.pQueueCreateInfos       = &qci;
    dci.enabledExtensionCount   = 1;
    dci.ppEnabledExtensionNames = exts;

    VK_CHECK(vkCreateDevice(g.gpu, &dci, nullptr, &g.device));
    vkGetDeviceQueue(g.device, g.queue_family, 0, &g.queue);
}

// ── Swapchain ───────────────────────────────────────────────────────
void create_swapchain() {
    VkSurfaceCapabilitiesKHR caps;
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g.gpu, g.surface, &caps);

    uint32_t fmt_count = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(g.gpu, g.surface, &fmt_count, nullptr);
    std::vector<VkSurfaceFormatKHR> fmts(fmt_count);
    vkGetPhysicalDeviceSurfaceFormatsKHR(g.gpu, g.surface, &fmt_count, fmts.data());

    g.sc_format = fmts[0].format;
    VkColorSpaceKHR color_space = fmts[0].colorSpace;
    for (auto& f : fmts) {
        if (f.format == VK_FORMAT_B8G8R8A8_SRGB) {
            g.sc_format = f.format;
            color_space = f.colorSpace;
            break;
        }
    }

    g.sc_extent = caps.currentExtent;
    if (g.sc_extent.width == UINT32_MAX)
        g.sc_extent = {WIN_W, WIN_H};

    uint32_t img_count = caps.minImageCount + 1;
    if (caps.maxImageCount > 0 && img_count > caps.maxImageCount)
        img_count = caps.maxImageCount;

    VkSwapchainCreateInfoKHR sci{};
    sci.sType            = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    sci.surface          = g.surface;
    sci.minImageCount    = img_count;
    sci.imageFormat      = g.sc_format;
    sci.imageColorSpace  = color_space;
    sci.imageExtent      = g.sc_extent;
    sci.imageArrayLayers = 1;
    sci.imageUsage       = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    sci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    sci.preTransform     = caps.currentTransform;
    sci.compositeAlpha   = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    sci.presentMode      = VK_PRESENT_MODE_FIFO_KHR;
    sci.clipped          = VK_TRUE;

    VK_CHECK(vkCreateSwapchainKHR(g.device, &sci, nullptr, &g.swapchain));

    vkGetSwapchainImagesKHR(g.device, g.swapchain, &img_count, nullptr);
    g.sc_images.resize(img_count);
    vkGetSwapchainImagesKHR(g.device, g.swapchain, &img_count, g.sc_images.data());

    g.sc_views.resize(img_count);
    for (uint32_t i = 0; i < img_count; ++i) {
        VkImageViewCreateInfo vci{};
        vci.sType    = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        vci.image    = g.sc_images[i];
        vci.viewType = VK_IMAGE_VIEW_TYPE_2D;
        vci.format   = g.sc_format;
        vci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        VK_CHECK(vkCreateImageView(g.device, &vci, nullptr, &g.sc_views[i]));
    }
}

// ── Depth Buffer ────────────────────────────────────────────────────
void create_depth_buffer() {
    VkFormat depth_fmt = VK_FORMAT_D32_SFLOAT;

    VkImageCreateInfo ici{};
    ici.sType         = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ici.imageType     = VK_IMAGE_TYPE_2D;
    ici.format        = depth_fmt;
    ici.extent        = {g.sc_extent.width, g.sc_extent.height, 1};
    ici.mipLevels     = 1;
    ici.arrayLayers   = 1;
    ici.samples       = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling        = VK_IMAGE_TILING_OPTIMAL;
    ici.usage         = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    VK_CHECK(vkCreateImage(g.device, &ici, nullptr, &g.depth_image));

    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(g.device, g.depth_image, &req);

    VkMemoryAllocateInfo mai{};
    mai.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize  = req.size;
    mai.memoryTypeIndex = find_memory_type(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VK_CHECK(vkAllocateMemory(g.device, &mai, nullptr, &g.depth_mem));
    vkBindImageMemory(g.device, g.depth_image, g.depth_mem, 0);

    VkImageViewCreateInfo vci{};
    vci.sType    = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    vci.image    = g.depth_image;
    vci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vci.format   = depth_fmt;
    vci.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
    VK_CHECK(vkCreateImageView(g.device, &vci, nullptr, &g.depth_view));
}

// ── Command Pool & Buffers ──────────────────────────────────────────
void create_commands() {
    VkCommandPoolCreateInfo pci{};
    pci.sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pci.flags            = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pci.queueFamilyIndex = g.queue_family;
    VK_CHECK(vkCreateCommandPool(g.device, &pci, nullptr, &g.cmd_pool));

    uint32_t n = (uint32_t)g.sc_images.size();
    g.cmd_bufs.resize(n);
    VkCommandBufferAllocateInfo ai{};
    ai.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    ai.commandPool        = g.cmd_pool;
    ai.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ai.commandBufferCount = n;
    VK_CHECK(vkAllocateCommandBuffers(g.device, &ai, g.cmd_bufs.data()));
}

// ── Sync Objects ────────────────────────────────────────────────────
void create_sync() {
    uint32_t n = (uint32_t)g.sc_images.size();
    g.sem_available.resize(n);
    g.sem_finished.resize(n);
    g.fence_flight.resize(n);

    VkSemaphoreCreateInfo sci{};
    sci.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    VkFenceCreateInfo fci{};
    fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fci.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    for (uint32_t i = 0; i < n; ++i) {
        VK_CHECK(vkCreateSemaphore(g.device, &sci, nullptr, &g.sem_available[i]));
        VK_CHECK(vkCreateSemaphore(g.device, &sci, nullptr, &g.sem_finished[i]));
        VK_CHECK(vkCreateFence(g.device, &fci, nullptr, &g.fence_flight[i]));
    }
}

// ── Mesh Upload ─────────────────────────────────────────────────────
MeshHandle upload_mesh(const Vertex* verts, uint32_t vert_count,
                       const uint16_t* indices, uint32_t idx_count) {
    Mesh m;
    m.idx_count = idx_count;
    create_buffer(vert_count * sizeof(Vertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                  m.vert_buf, m.vert_mem, verts);
    create_buffer(idx_count * sizeof(uint16_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                  m.idx_buf, m.idx_mem, indices);

    MeshHandle h;
    h.id = (uint32_t)g.meshes.size();
    g.meshes.push_back(m);
    return h;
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
    for (auto& m : g.meshes) {
        vkDestroyBuffer(g.device, m.idx_buf, nullptr);
        vkFreeMemory(g.device, m.idx_mem, nullptr);
        vkDestroyBuffer(g.device, m.vert_buf, nullptr);
        vkFreeMemory(g.device, m.vert_mem, nullptr);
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
