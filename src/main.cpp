#include "engine.h"
#include "geometry.h"

struct PlatformerApp : App {
    glm::vec3 box_pos = {0.0f, 0.0f, 0.0f};
    glm::vec3 box_vel = {0.0f, 0.0f, 0.0f};

    static constexpr float GRAVITY   = -9.81f;
    static constexpr float BOX_SPEED = 2.0f;

    void on_init() override {
        create_game_meshes();
    }

    void on_update(float dt) override {
        // Input
        box_vel.x = 0.0f;
        box_vel.z = 0.0f;
        if (key_held(GLFW_KEY_W)) box_vel.z = -BOX_SPEED;
        if (key_held(GLFW_KEY_S)) box_vel.z =  BOX_SPEED;
        if (key_held(GLFW_KEY_A)) box_vel.x = -BOX_SPEED;
        if (key_held(GLFW_KEY_D)) box_vel.x =  BOX_SPEED;

        // Physics
        box_vel.y += GRAVITY * dt;
        box_pos += box_vel * dt;

        // AABB collision
        constexpr float WALL_LIMIT = PLANE_HALF - BOX_HALF;

        if (box_pos.y - BOX_HALF <= PLANE_Y) {
            box_pos.y = PLANE_Y + BOX_HALF;
            box_vel.y = 0.0f;
        }
        box_pos.x = glm::clamp(box_pos.x, -WALL_LIMIT, WALL_LIMIT);
        box_pos.z = glm::clamp(box_pos.z, -WALL_LIMIT, WALL_LIMIT);

        // Submit draws
        submit_draw(game_meshes.cube, glm::translate(glm::mat4(1.0f), box_pos));
        submit_draw(game_meshes.plane, glm::mat4(1.0f));
        submit_draw(game_meshes.walls, glm::mat4(1.0f));
    }

    void on_shutdown() override {}
};

int main() {
    PlatformerApp app;
    engine_run(app);
    return 0;
}
