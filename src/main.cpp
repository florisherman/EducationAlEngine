#include "engine.h"
#include "audio.h"
#include "geometry.h"
#include "world.h"
#include "gltf_loader.h"

struct PlatformerApp : App {
    World  world;
    Entity player = NULL_ENTITY;
    int    score  = 0;

    std::vector<Entity> coins;

    static constexpr float MOVE_SPEED  = 4.0f;
    static constexpr float JUMP_FORCE  = 12.0f;
    static constexpr float COIN_SIZE   = 0.2f;

    SoundHandle jump_sound;
    SoundHandle land_sound;
    SoundHandle coin_sound;
    bool was_grounded = false;

    void on_init() override {
        create_game_meshes();

        // Load level from Blender
        load_glb("levels/level_v4_sample.glb", world);

        // Player (spawns above the ground)
        player = world.entities.create();
        world.transforms.add(player, {{0.0f, 3.0f, 0.0f}, {0.0f, 3.0f, 0.0f}});
        world.renderers.add(player, {game_meshes.cube, g.default_material});
        world.rigidbodies.add(player, {{0.0f, 0.0f, 0.0f}, true});
        world.colliders.add(player, {{BOX_HALF, BOX_HALF, BOX_HALF}, false, false});

        // Coins scattered on platforms
        spawn_coin({0.0f,  2.0f, 0.0f});
        spawn_coin({-4.0f, 2.0f, 0.0f});
        spawn_coin({-4.0f, 4.5f, 0.0f});
        spawn_coin({-8.0f, 4.5f, 0.0f});
        spawn_coin({-8.0f, 7.5f, 0.0f});

        // Load sounds
        jump_sound = generate_jump_sound();
        land_sound = generate_land_sound();
        coin_sound = generate_coin_sound();

        // Background parallax layers (behind gameplay plane)
        spawn_background({-10.0f, 5.0f, -8.0f}, {6.0f, 8.0f, 1.0f}, 0.2f, {0.3f, 0.35f, 0.5f});
        spawn_background({  5.0f, 3.0f, -8.0f}, {4.0f, 6.0f, 1.0f}, 0.2f, {0.35f, 0.35f, 0.45f});
        spawn_background({ 15.0f, 6.0f, -8.0f}, {5.0f, 9.0f, 1.0f}, 0.2f, {0.3f, 0.3f, 0.45f});
        spawn_background({ -3.0f, 2.0f, -4.0f}, {3.0f, 4.0f, 1.0f}, 0.5f, {0.4f, 0.45f, 0.35f});
        spawn_background({  8.0f, 1.5f, -4.0f}, {2.5f, 3.0f, 1.0f}, 0.5f, {0.45f, 0.4f, 0.35f});

        std::cout << "Collect all " << coins.size() << " coins! Score: 0" << std::endl;
    }

    void spawn_background(glm::vec3 position, glm::vec3 scale, float depth_factor, glm::vec3 color) {
        // Create a simple colored unit cube as background element
        // Use unit cube mesh scaled to size, with custom vertex color via a tinted texture
        Entity background = world.entities.create();
        world.transforms.add(background, {position, position, scale});
        world.renderers.add(background, {game_meshes.platform, g.default_material});
        world.parallax_layers.add(background, {depth_factor});
        (void)color;  // vertex color comes from mesh; background uses default material
    }

    void spawn_coin(glm::vec3 position) {
        Entity coin = world.entities.create();
        glm::vec3 coin_scale(COIN_SIZE * 2.0f);
        world.transforms.add(coin, {position, position, coin_scale});
        world.renderers.add(coin, {game_meshes.coin, g.default_material});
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
            play_sound(jump_sound);
        }

        // Systems
        physics_system(world, dt);
        collision_system(world);

        // Land detection (airborne → grounded transition)
        if (player_collider.grounded && !was_grounded)
            play_sound(land_sound);
        was_grounded = player_collider.grounded;

        // Coin Pickup
        const auto& player_transform = world.transforms.get(player);
        for (auto it = coins.begin(); it != coins.end(); ) {
            Entity coin = *it;
            const auto& coin_transform = world.transforms.get(coin);

            float distance = glm::length(player_transform.position - coin_transform.position);
            if (distance < BOX_HALF + COIN_SIZE) {
                score++;
                play_sound(coin_sound);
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
