#include "engine.h"
#include "geometry.h"
#include "world.h"

struct PlatformerApp : App {
    World  world;
    Entity player = NULL_ENTITY;

    static constexpr float MOVE_SPEED  = 4.0f;
    static constexpr float JUMP_FORCE  = 7.0f;

    void on_init() override {
        create_game_meshes();

        // Player
        player = world.entities.create();
        world.transforms.add(player, {{0.0f, 2.0f, 0.0f}, {0.0f, 2.0f, 0.0f}});
        world.renderers.add(player, {game_meshes.cube});
        world.rigidbodies.add(player, {{0.0f, 0.0f, 0.0f}, true});
        world.colliders.add(player, {{BOX_HALF, BOX_HALF, BOX_HALF}, false, false});

        // ── Test Level (TASK-24) ────────────────────────────────────
        // Ground platform
        spawn_platform({0.0f, -1.0f, 0.0f}, {8.0f, 0.5f, 1.0f});

        // Stepping platforms
        spawn_platform({3.0f,  0.5f, 0.0f}, {1.5f, 0.3f, 1.0f});
        spawn_platform({6.0f,  1.5f, 0.0f}, {1.5f, 0.3f, 1.0f});
        spawn_platform({9.0f,  2.5f, 0.0f}, {2.0f, 0.3f, 1.0f});

        // Floating platform (gap to jump over)
        spawn_platform({-3.0f, 1.0f, 0.0f}, {1.2f, 0.3f, 1.0f});
        spawn_platform({-6.0f, 2.0f, 0.0f}, {1.5f, 0.3f, 1.0f});
    }

    void spawn_platform(glm::vec3 pos, glm::vec3 half) {
        Entity e = world.entities.create();
        world.transforms.add(e, {pos, pos, half * 2.0f});  // scale = full size
        world.renderers.add(e, {game_meshes.platform});
        world.colliders.add(e, {half, true, false});
    }

    void on_update(float dt) override {
        save_prev_transforms(world);

        // Input: A/D movement, Space to jump
        auto& rb  = world.rigidbodies.get(player);
        auto& col = world.colliders.get(player);

        rb.velocity.x = 0.0f;
        if (key_held(GLFW_KEY_A)) rb.velocity.x = -MOVE_SPEED;
        if (key_held(GLFW_KEY_D)) rb.velocity.x =  MOVE_SPEED;

        if (key_held(GLFW_KEY_SPACE) && col.grounded) {
            rb.velocity.y = JUMP_FORCE;
            col.grounded = false;
        }

        // Systems
        physics_system(world, dt);
        collision_system(world);

        // Camera follows player
        const auto& tf = world.transforms.get(player);
        camera_system(tf.position, dt);
    }

    void on_render(float alpha) override {
        render_system(world, alpha);
    }

    void on_shutdown() override {}
};

int main() {
    PlatformerApp app;
    engine_run(app);
    return 0;
}
