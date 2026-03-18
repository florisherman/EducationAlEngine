#include "engine.h"
#include "geometry.h"
#include "world.h"

struct PlatformerApp : App {
    World  world;
    Entity player = NULL_ENTITY;
    int    score  = 0;

    // Coin entities (track them for pickup checks)
    std::vector<Entity> coins;

    static constexpr float MOVE_SPEED  = 4.0f;
    static constexpr float JUMP_FORCE  = 7.0f;
    static constexpr float COIN_SIZE   = 0.2f;

    void on_init() override {
        create_game_meshes();

        // Player
        player = world.entities.create();
        world.transforms.add(player, {{0.0f, 2.0f, 0.0f}, {0.0f, 2.0f, 0.0f}});
        world.renderers.add(player, {game_meshes.cube});
        world.rigidbodies.add(player, {{0.0f, 0.0f, 0.0f}, true});
        world.colliders.add(player, {{BOX_HALF, BOX_HALF, BOX_HALF}, false, false});

        // ── Platforms ───────────────────────────────────────────────
        spawn_platform({0.0f, -1.0f, 0.0f}, {8.0f, 0.5f, 1.0f});
        spawn_platform({3.0f,  0.5f, 0.0f}, {1.5f, 0.3f, 1.0f});
        spawn_platform({6.0f,  1.5f, 0.0f}, {1.5f, 0.3f, 1.0f});
        spawn_platform({9.0f,  2.5f, 0.0f}, {2.0f, 0.3f, 1.0f});
        spawn_platform({-3.0f, 1.0f, 0.0f}, {1.2f, 0.3f, 1.0f});
        spawn_platform({-6.0f, 2.0f, 0.0f}, {1.5f, 0.3f, 1.0f});

        // ── Coins ───────────────────────────────────────────────────
        spawn_coin({1.0f,  0.0f, 0.0f});
        spawn_coin({3.0f,  1.5f, 0.0f});
        spawn_coin({6.0f,  2.5f, 0.0f});
        spawn_coin({9.0f,  3.5f, 0.0f});
        spawn_coin({-3.0f, 2.0f, 0.0f});

        std::cout << "Collect all " << coins.size() << " coins! Score: 0" << std::endl;
    }

    void spawn_platform(glm::vec3 position, glm::vec3 half_extents) {
        Entity platform = world.entities.create();
        world.transforms.add(platform, {position, position, half_extents * 2.0f});
        world.renderers.add(platform, {game_meshes.platform});
        world.colliders.add(platform, {half_extents, true, false});
    }

    void spawn_coin(glm::vec3 position) {
        Entity coin = world.entities.create();
        glm::vec3 coin_scale(COIN_SIZE * 2.0f);
        world.transforms.add(coin, {position, position, coin_scale});
        world.renderers.add(coin, {game_meshes.coin});
        coins.push_back(coin);
    }

    void on_update(float dt) override {
        save_prev_transforms(world);

        // Input
        auto& player_body     = world.rigidbodies.get(player);
        auto& player_collider = world.colliders.get(player);

        player_body.velocity.x = 0.0f;
        if (key_held(GLFW_KEY_A)) player_body.velocity.x = -MOVE_SPEED;
        if (key_held(GLFW_KEY_D)) player_body.velocity.x =  MOVE_SPEED;

        if (key_held(GLFW_KEY_SPACE) && player_collider.grounded) {
            player_body.velocity.y = JUMP_FORCE;
            player_collider.grounded = false;
        }

        // Systems
        physics_system(world, dt);
        collision_system(world);

        // ── Coin Pickup ─────────────────────────────────────────────
        const auto& player_transform = world.transforms.get(player);
        for (auto it = coins.begin(); it != coins.end(); ) {
            Entity coin = *it;
            const auto& coin_transform = world.transforms.get(coin);

            float distance = glm::length(player_transform.position - coin_transform.position);
            if (distance < BOX_HALF + COIN_SIZE) {
                score++;
                std::cout << "Coin! Score: " << score << "/" << (score + (int)(coins.size() - 1)) << "\n";
                world.destroy(coin);
                it = coins.erase(it);

                if (coins.empty())
                    std::cout << "All coins collected!\n";
            } else {
                ++it;
            }
        }

        // Camera
        camera_system(player_transform.position, dt);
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
