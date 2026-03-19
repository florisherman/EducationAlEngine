#include "engine.h"
#include "audio.h"
#include "geometry.h"
#include "world.h"
#include "gltf_loader.h"
#include "events.h"
#include "game_timer.h"

// ── Game States ─────────────────────────────────────────────────────
enum class GameState { Menu, Playing, Paused, GameOver };

struct PlatformerApp : App {
    World     world;
    EventBus  events;
    GameTimer timer;
    GameState state = GameState::Playing;

    Entity player = NULL_ENTITY;
    int    score  = 0;
    int    total_coins = 0;
    int    lives  = 3;

    std::vector<Entity> coins;

    static constexpr float MOVE_SPEED    = 4.0f;
    static constexpr float JUMP_FORCE    = 12.0f;
    static constexpr float COIN_SIZE     = 0.2f;
    static constexpr float DEATH_Y       = -5.0f;

    glm::vec3 spawn_position = {0.0f, 1.5f, 0.0f};

    SoundHandle jump_sound;
    SoundHandle land_sound;
    SoundHandle coin_sound;
    SoundHandle music;
    bool was_grounded = false;
    bool pause_was_pressed = false;

    void on_init() override {
        create_game_meshes();

        // ── Build procedural Mario-style level from tile assets ──────
        build_level();

        // Player (spawns above the ground)
        TileAsset character = load_glb_asset("tiles/flag.glb");
        player = world.entities.create();
        world.transforms.add(player, {{0.0f, 1.5f, 0.0f}, {0.0f, 1.5f, 0.0f}, {1.0f, 1.0f, 1.0f}, glm::radians(180.0f)});
        world.renderers.add(player, {character.mesh, character.material});
        world.rigidbodies.add(player, {{0.0f, 0.0f, 0.0f}, true});
        world.colliders.add(player, {{0.4f, 0.45f, 0.3f}, false, false});

        // Load sounds
        jump_sound = generate_jump_sound();
        land_sound = generate_land_sound();
        coin_sound = generate_coin_sound();
        music = generate_background_music();
        play_sound_looping(music);


        total_coins = (int)coins.size();

        // ── Event subscriptions ──────────────────────────────────────
        events.subscribe(EventType::TriggerEnter, [this](const Event& event) {
            // Check if it's a coin pickup
            for (auto it = coins.begin(); it != coins.end(); ++it) {
                if (*it == event.entity_b) {
                    score++;
                    play_sound(coin_sound);
                    std::cout << "Coin! Score: " << score << "/" << total_coins << "\n";
                    world.destroy(event.entity_b);
                    coins.erase(it);

                    if (coins.empty()) {
                        std::cout << "All coins collected! Level complete!\n";
                        events.publish({EventType::LevelComplete, player, NULL_ENTITY});
                    }
                    return;
                }
            }
        });

        events.subscribe(EventType::LevelComplete, [this](const Event&) {
            state = GameState::GameOver;
            std::cout << "YOU WIN! Final score: " << score << "/" << total_coins << "\n";
        });

        events.subscribe(EventType::PlayerDied, [this](const Event&) {
            lives--;
            if (lives <= 0) {
                state = GameState::GameOver;
                std::cout << "GAME OVER! Score: " << score << "/" << total_coins << " — press R to restart\n";
            } else {
                std::cout << "Fell! Lives: " << lives << " — Respawning...\n";
                auto& body = world.rigidbodies.get(player);
                auto& transform = world.transforms.get(player);
                transform.position = spawn_position;
                transform.prev_position = spawn_position;
                body.velocity = {0.0f, 0.0f, 0.0f};
            }
        });

        std::cout << "Collect all " << total_coins << " coins! Score: 0" << std::endl;
    }

    void build_level() {
        // ── Tile paths ───────────────────────────────────────────────
        const char* brick       = "tiles/brick.glb";
        const char* grass       = "tiles/block-grass.glb";
        const char* tree_tile   = "tiles/tree.glb";
        const char* tree_pine   = "tiles/tree-pine.glb";
        const char* pipe_tile   = "tiles/pipe.glb";
        const char* barrel_tile = "tiles/barrel.glb";
        const char* crate_tile  = "tiles/crate.glb";
        const char* fence_tile  = "tiles/fence-straight.glb";
        const char* flowers_tile = "tiles/flowers.glb";
        const char* mushroom_tile = "tiles/mushrooms.glb";
        const char* rocks_tile  = "tiles/rocks.glb";
        const char* sign_tile   = "tiles/sign.glb";
        const char* flag_tile   = "tiles/flag.glb";
        const char* chest_tile  = "tiles/chest.glb";
        const char* spike_tile  = "tiles/spike-block.glb";
        const char* spring_tile = "tiles/spring.glb";
        const char* star_tile   = "tiles/star.glb";
        const char* heart_tile  = "tiles/heart.glb";
        const char* hedge_tile  = "tiles/hedge.glb";
        const char* plant_tile  = "tiles/plant.glb";
        const char* grass_deco  = "tiles/grass.glb";
        const char* stones_tile = "tiles/stones.glb";
        const char* platform_f  = "tiles/platform-fortified.glb";
        const char* ladder_tile = "tiles/ladder.glb";

        float brick_w = 0.5f;
        float brick_h = 0.5f;
        float grass_w = 1.0f;

        // =============================================================
        // SECTION 1: Starting area (x: -3 to 12)
        // =============================================================
        // Ground
        for (float x = -3.0f; x < 12.0f; x += grass_w) {
            load_glb_tile(grass, world, {x, 0.0f, 0.0f}, true);
        }

        // Welcome sign
        load_glb_tile(sign_tile, world, {-1.5f, 1.0f, 0.0f}, false);

        // Starting area decorations
        load_glb_tile(flowers_tile, world, {0.5f, 1.0f, 0.3f}, false);
        load_glb_tile(grass_deco, world, {2.0f, 1.0f, 0.3f}, false);
        load_glb_tile(plant_tile, world, {3.5f, 1.0f, 0.3f}, false);
        load_glb_tile(mushroom_tile, world, {6.0f, 1.0f, 0.3f}, false);
        load_glb_tile(stones_tile, world, {9.0f, 1.0f, 0.3f}, false);

        // Heart pickup near start
        load_glb_tile(heart_tile, world, {1.0f, 1.5f, 0.0f}, false);

        // First floating bricks with coins
        for (int i = 0; i < 4; i++) {
            load_glb_tile(brick, world, {4.0f + i * brick_w, 2.5f, 0.0f}, true);
        }
        spawn_coin({4.25f, 3.2f, 0.0f});
        spawn_coin({4.75f, 3.2f, 0.0f});
        spawn_coin({5.25f, 3.2f, 0.0f});
        spawn_coin({5.75f, 3.2f, 0.0f});

        // Barrel obstacle
        load_glb_tile(barrel_tile, world, {7.5f, 1.0f, 0.0f}, true);

        // Stepping bricks going up
        for (int i = 0; i < 2; i++) {
            load_glb_tile(brick, world, {9.0f + i * brick_w, 3.0f, 0.0f}, true);
        }
        // Higher step
        load_glb_tile(brick, world, {10.5f, 4.0f, 0.0f}, true);
        load_glb_tile(brick, world, {11.0f, 4.0f, 0.0f}, true);
        spawn_coin({10.75f, 4.8f, 0.0f});

        // Ground coins
        for (float x = 1.0f; x < 7.0f; x += 1.5f) {
            spawn_coin({x, 1.2f, 0.0f});
        }

        // Trees in background
        load_glb_tile(tree_tile, world, {-2.0f, 1.0f, -1.5f}, false);
        load_glb_tile(tree_pine, world, {3.0f, 1.0f, -2.0f}, false);
        load_glb_tile(tree_tile, world, {8.0f, 1.0f, -1.5f}, false);

        // =============================================================
        // SECTION 2: Pipe gap (x: 12 to 15) — first challenge
        // =============================================================
        // Pipe at end of first section
        load_glb_tile(pipe_tile, world, {11.5f, 1.0f, 0.0f}, true);

        // Coins over the gap (daring jump!)
        spawn_coin({13.0f, 2.5f, 0.0f});
        spawn_coin({13.5f, 3.0f, 0.0f});
        spawn_coin({14.0f, 2.5f, 0.0f});

        // =============================================================
        // SECTION 3: Crate alley (x: 15 to 25)
        // =============================================================
        for (float x = 15.0f; x < 25.0f; x += grass_w) {
            load_glb_tile(grass, world, {x, 0.0f, 0.0f}, true);
        }

        // Crate stacking — parkour obstacles
        load_glb_tile(crate_tile, world, {16.0f, 1.0f, 0.0f}, true);
        load_glb_tile(crate_tile, world, {16.0f, 1.5f, 0.0f}, true);
        load_glb_tile(crate_tile, world, {18.5f, 1.0f, 0.0f}, true);

        // Fence decoration
        load_glb_tile(fence_tile, world, {17.0f, 1.0f, 0.3f}, false);
        load_glb_tile(fence_tile, world, {17.5f, 1.0f, 0.3f}, false);

        // Spike danger zone!
        load_glb_tile(spike_tile, world, {19.5f, 1.0f, 0.0f}, false);
        load_glb_tile(spike_tile, world, {20.5f, 1.0f, 0.0f}, false);

        // Safe platform above spikes — must jump over
        for (int i = 0; i < 5; i++) {
            load_glb_tile(brick, world, {19.0f + i * brick_w, 3.0f, 0.0f}, true);
        }
        spawn_coin({19.5f, 3.8f, 0.0f});
        spawn_coin({20.0f, 3.8f, 0.0f});
        spawn_coin({20.5f, 3.8f, 0.0f});

        // Spring launcher!
        load_glb_tile(spring_tile, world, {22.0f, 1.0f, 0.0f}, false);

        // High reward platform (reach with spring or skill)
        for (int i = 0; i < 4; i++) {
            load_glb_tile(platform_f, world, {22.0f + i * 1.0f, 5.0f, 0.0f}, true);
        }
        load_glb_tile(star_tile, world, {23.0f, 5.5f, 0.0f}, false);
        spawn_coin({22.5f, 5.8f, 0.0f});
        spawn_coin({23.0f, 5.8f, 0.0f});
        spawn_coin({23.5f, 5.8f, 0.0f});
        spawn_coin({24.0f, 5.8f, 0.0f});

        // Rocks and mushrooms decoration
        load_glb_tile(rocks_tile, world, {15.5f, 1.0f, 0.3f}, false);
        load_glb_tile(mushroom_tile, world, {23.5f, 1.0f, 0.3f}, false);

        // Background trees
        load_glb_tile(tree_pine, world, {16.0f, 1.0f, -2.0f}, false);
        load_glb_tile(tree_tile, world, {21.0f, 1.0f, -1.5f}, false);
        load_glb_tile(tree_pine, world, {24.0f, 1.0f, -2.5f}, false);

        // Ground coins between obstacles
        spawn_coin({15.5f, 1.2f, 0.0f});
        spawn_coin({17.5f, 1.2f, 0.0f});
        spawn_coin({22.0f, 1.2f, 0.0f});

        // =============================================================
        // SECTION 4: The big gap (x: 25 to 28) — platforming challenge
        // =============================================================
        // Floating brick stepping stones across the gap
        load_glb_tile(brick, world, {26.0f, 2.0f, 0.0f}, true);
        load_glb_tile(brick, world, {27.0f, 3.0f, 0.0f}, true);
        load_glb_tile(brick, world, {27.5f, 3.0f, 0.0f}, true);

        // Coins to guide the jump path
        spawn_coin({26.0f, 2.8f, 0.0f});
        spawn_coin({27.25f, 3.8f, 0.0f});

        // =============================================================
        // SECTION 5: Castle approach + staircase (x: 28 to 45)
        // =============================================================
        for (float x = 28.0f; x < 45.0f; x += grass_w) {
            load_glb_tile(grass, world, {x, 0.0f, 0.0f}, true);
        }

        // Pipe entrance
        load_glb_tile(pipe_tile, world, {28.5f, 1.0f, 0.0f}, true);

        // Barrel run — dodge these!
        load_glb_tile(barrel_tile, world, {30.0f, 1.0f, 0.0f}, true);
        load_glb_tile(barrel_tile, world, {32.0f, 1.0f, 0.0f}, true);
        load_glb_tile(barrel_tile, world, {33.5f, 1.0f, 0.0f}, true);

        // Coins through barrel run
        spawn_coin({31.0f, 1.2f, 0.0f});
        spawn_coin({32.5f, 1.8f, 0.0f});
        spawn_coin({34.0f, 1.2f, 0.0f});

        // Mid-section floating bricks with spikes below
        for (int i = 0; i < 6; i++) {
            load_glb_tile(brick, world, {35.0f + i * brick_w, 2.5f, 0.0f}, true);
        }
        load_glb_tile(spike_tile, world, {36.0f, 1.0f, 0.0f}, false);
        spawn_coin({35.5f, 3.3f, 0.0f});
        spawn_coin({36.5f, 3.3f, 0.0f});
        spawn_coin({37.5f, 3.3f, 0.0f});

        // ── Mario staircase to the flag ──────────────────────────────
        for (int step = 0; step < 6; step++) {
            for (int col = step; col < 6; col++) {
                load_glb_tile(brick, world, {39.0f + col * brick_w, (step + 1) * brick_h, 0.0f}, true);
            }
        }

        // Ladder decoration on staircase
        load_glb_tile(ladder_tile, world, {39.0f, 1.0f, 0.1f}, false);

        // ── Flag at the top! ─────────────────────────────────────────
        load_glb_tile(flag_tile, world, {41.5f, 3.5f, 0.0f}, false);

        // ── Treasure chest behind the flag ───────────────────────────
        load_glb_tile(chest_tile, world, {43.0f, 1.0f, 0.0f}, false);
        spawn_coin({43.0f, 1.5f, 0.0f});

        // ── Hedge wall at the end ────────────────────────────────────
        load_glb_tile(hedge_tile, world, {44.0f, 1.0f, 0.0f}, true);
        load_glb_tile(hedge_tile, world, {44.0f, 1.4f, 0.0f}, true);

        // Decoration along final section
        load_glb_tile(flowers_tile, world, {29.5f, 1.0f, 0.3f}, false);
        load_glb_tile(plant_tile, world, {38.0f, 1.0f, 0.3f}, false);
        load_glb_tile(grass_deco, world, {40.0f, 1.0f, 0.3f}, false);

        // Background scenery for final section
        load_glb_tile(tree_tile, world, {29.0f, 1.0f, -1.5f}, false);
        load_glb_tile(tree_pine, world, {34.0f, 1.0f, -2.0f}, false);
        load_glb_tile(tree_tile, world, {38.0f, 1.0f, -2.5f}, false);
        load_glb_tile(tree_pine, world, {42.0f, 1.0f, -1.5f}, false);
        load_glb_tile(tree_tile, world, {44.0f, 1.0f, -2.0f}, false);
    }

    void spawn_coin(glm::vec3 position) {
        Entity coin = world.entities.create();
        glm::vec3 coin_scale(COIN_SIZE * 2.0f);
        world.transforms.add(coin, {position, position, coin_scale});
        world.renderers.add(coin, {game_meshes.coin, g.default_material});
        world.triggers.add(coin, {{COIN_SIZE, COIN_SIZE, COIN_SIZE}, false});
        coins.push_back(coin);
    }

    void on_update(float dt) override {
        // ── Pause toggle (P key) ────────────────────────────────────
        bool pause_pressed = key_held(GLFW_KEY_P);
        if (pause_pressed && !pause_was_pressed && state == GameState::Playing) {
            state = GameState::Paused;
            timer.pause();
            std::cout << "PAUSED — press P to resume\n";
        } else if (pause_pressed && !pause_was_pressed && state == GameState::Paused) {
            state = GameState::Playing;
            timer.resume();
            std::cout << "Resumed\n";
        }
        pause_was_pressed = pause_pressed;

        // ── Restart (R key in GameOver) ─────────────────────────────
        if (state == GameState::GameOver && key_held(GLFW_KEY_R)) {
            // Reset player
            auto& transform = world.transforms.get(player);
            auto& body = world.rigidbodies.get(player);
            transform.position = spawn_position;
            transform.prev_position = spawn_position;
            body.velocity = {0.0f, 0.0f, 0.0f};
            score = 0;
            lives = 3;
            state = GameState::Playing;
            timer.reset();
            std::cout << "Restarted! Collect coins. Lives: 3\n";
        }

        // ── State-specific update ───────────────────────────────────
        if (state == GameState::Paused || state == GameState::Menu) {
            camera_system(world.transforms.get(player).position, dt);
            return;
        }
        if (state == GameState::GameOver) {
            camera_system(world.transforms.get(player).position, dt);
            return;
        }

        save_prev_transforms(world);
        timer.update(dt);

        // Input (only when Playing)
        auto& player_body      = world.rigidbodies.get(player);
        auto& player_collider  = world.colliders.get(player);
        auto& player_transform = world.transforms.get(player);

        if (state == GameState::Playing) {
            player_body.velocity.x = 0.0f;
            if (key_held(GLFW_KEY_A)) {
                player_body.velocity.x = -MOVE_SPEED;
                player_transform.rotation_y = glm::radians(0.0f);
            }
            if (key_held(GLFW_KEY_D)) {
                player_body.velocity.x =  MOVE_SPEED;
                player_transform.rotation_y = glm::radians(180.0f);
            }

            if (key_held(GLFW_KEY_SPACE) && player_collider.grounded) {
                player_body.velocity.y = JUMP_FORCE;
                player_collider.grounded = false;
                play_sound(jump_sound);
            }
        }

        // Systems
        physics_system(world, dt);
        collision_system(world);
        trigger_system(world, player, events);

        // Land detection (airborne → grounded transition)
        if (player_collider.grounded && !was_grounded)
            play_sound(land_sound);
        was_grounded = player_collider.grounded;

        // Death by falling
        if (player_transform.position.y < DEATH_Y && state == GameState::Playing) {
            events.publish({EventType::PlayerDied, player, NULL_ENTITY});
        }

        // Dispatch all events from this frame
        events.dispatch();

        // Camera
        camera_system(player_transform.position, dt);

        // HUD via window title (simple, no extra pipeline needed)
        std::string title = "Coins: " + std::to_string(score) + "/" + std::to_string(total_coins)
                          + "  Lives: " + std::to_string(lives)
                          + "  Time: " + std::to_string((int)timer.elapsed) + "s";
        if (state == GameState::Paused) title += "  [PAUSED]";
        glfwSetWindowTitle(g.window, title.c_str());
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
