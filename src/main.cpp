#include "engine.h"
#include "geometry.h"
#include "world.h"

struct PlatformerApp : App {
    World world;
    Entity player = NULL_ENTITY;

    static constexpr float BOX_SPEED = 2.0f;

    void on_init() override {
        create_game_meshes();

        // Player (cube)
        player = world.entities.create();
        world.transforms.add(player, {{0.0f, 0.0f, 0.0f}});
        world.renderers.add(player, {game_meshes.cube});
        world.rigidbodies.add(player, {{0.0f, 0.0f, 0.0f}, true});
        world.colliders.add(player, {{BOX_HALF, BOX_HALF, BOX_HALF}});

        // Plane
        Entity plane = world.entities.create();
        world.transforms.add(plane, {{0.0f, 0.0f, 0.0f}});
        world.renderers.add(plane, {game_meshes.plane});

        // Walls
        Entity walls = world.entities.create();
        world.transforms.add(walls, {{0.0f, 0.0f, 0.0f}});
        world.renderers.add(walls, {game_meshes.walls});
    }

    void on_update(float dt) override {
        // Input → player velocity
        auto& rb = world.rigidbodies.get(player);
        rb.velocity.x = 0.0f;
        rb.velocity.z = 0.0f;
        if (key_held(GLFW_KEY_W)) rb.velocity.z = -BOX_SPEED;
        if (key_held(GLFW_KEY_S)) rb.velocity.z =  BOX_SPEED;
        if (key_held(GLFW_KEY_A)) rb.velocity.x = -BOX_SPEED;
        if (key_held(GLFW_KEY_D)) rb.velocity.x =  BOX_SPEED;

        // Systems
        physics_system(world, dt);
        collision_system(world);
        render_system(world);
    }

    void on_shutdown() override {}
};

int main() {
    PlatformerApp app;
    engine_run(app);
    return 0;
}
