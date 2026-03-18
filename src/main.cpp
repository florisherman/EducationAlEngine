#include "engine.h"
#include "geometry.h"

constexpr float GRAVITY = -9.81f;

int main() {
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
    create_game_meshes();
    create_pipeline();

    double last_time = glfwGetTime();
    while (!glfwWindowShouldClose(g.window)) {
        double now = glfwGetTime();
        float dt = (float)(now - last_time);
        last_time = now;

        glfwPollEvents();
        g.box_vel.y += GRAVITY * dt;
        g.box_pos += g.box_vel * dt;

        // AABB collision
        constexpr float WALL_LIMIT = PLANE_HALF - BOX_HALF;

        // Ground
        if (g.box_pos.y - BOX_HALF <= PLANE_Y) {
            g.box_pos.y = PLANE_Y + BOX_HALF;
            g.box_vel.y = 0.0f;
        }

        // Walls (XZ clamp)
        g.box_pos.x = glm::clamp(g.box_pos.x, -WALL_LIMIT, WALL_LIMIT);
        g.box_pos.z = glm::clamp(g.box_pos.z, -WALL_LIMIT, WALL_LIMIT);

        draw_frame();
    }

    cleanup();
    return 0;
}
