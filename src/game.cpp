#include "game_interface.h"
#include <GLFW/glfw3.h>
#include <random>
#include <cmath>
#include <iostream>
#include <string>

// ── Constants ──────────────────────────────────────────────────────
static constexpr float MOVE_SPEED        = 4.0f;
static constexpr float JUMP_FORCE        = 12.0f;
static constexpr float COIN_SIZE         = 0.2f;
static constexpr float DEATH_Y           = -5.0f;
static constexpr float HUD_ANIM_DURATION = 0.4f;

// ── Helpers (local to game library) ────────────────────────────────

static void spawn_coin(GameState* state, [[maybe_unused]] const GameAPI* api, const WorldAPI* world, glm::vec3 position) {
    Entity coin = world->create_entity();
    glm::vec3 coin_scale(0.5f, 0.5f, 0.5f);
    world->add_transform(coin, {position, position, coin_scale});
    world->add_renderer(coin, {state->star_asset.mesh, state->star_asset.material});
    world->add_trigger(coin, {{COIN_SIZE, COIN_SIZE, COIN_SIZE}, false});
    world->add_sine_animation(coin, {
        {0.0f, 1.0f, 0.0f},
        0.15f, 1.2f,
        position.x * 1.7f,
        position
    });
    state->coins.push_back(coin);
    state->coin_spawn_positions.push_back(position);
}

static void respawn_all_coins(GameState* state, const GameAPI* api, const WorldAPI* world) {
    for (Entity coin : state->coins)
        world->destroy_entity(coin);
    state->coins.clear();

    std::vector<glm::vec3> positions = state->coin_spawn_positions;
    state->coin_spawn_positions.clear();
    for (const auto& pos : positions)
        spawn_coin(state, api, world, pos);
}

static void restart_game(GameState* state, const GameAPI* api, const WorldAPI* world) {
    auto& transform = world->get_transform(state->player);
    auto& body = world->get_rigidbody(state->player);
    transform.position = state->spawn_position;
    transform.prev_position = state->spawn_position;
    body.velocity = {0.0f, 0.0f, 0.0f};
    state->score = 0;
    state->lives = 3;
    respawn_all_coins(state, api, world);
    state->total_coins = (int)state->coins.size();
    state->elapsed_time = 0.0f;
    state->timer_paused = false;
    state->coin_pulse_timer = 0.0f;
    state->lives_flash_timer = 0.0f;
    state->screen = GameState::Screen::Playing;
}

static void build_level(GameState* state, const GameAPI* api, const WorldAPI* world) {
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

    // ── Ground plane ─────────────────────────────────────────────
    unsigned char earth_pixels[4 * 4];
    for (int i = 0; i < 4; ++i) {
        earth_pixels[i * 4 + 0] = 45;
        earth_pixels[i * 4 + 1] = 60;
        earth_pixels[i * 4 + 2] = 35;
        earth_pixels[i * 4 + 3] = 255;
    }
    TextureHandle earth_tex = api->upload_texture(earth_pixels, 2, 2);
    MaterialHandle earth_mat = api->create_material(earth_tex);

    Entity ground_plane = world->create_entity();
    world->add_transform(ground_plane, {
        {20.0f, -0.5f, 0.0f},
        {20.0f, -0.5f, 0.0f},
        {100.0f, 1.0f, 20.0f}
    });
    world->add_renderer(ground_plane, {state->platform_mesh, earth_mat});

    // ── SECTION 1: Starting area (x: -3 to 12) ──────────────────
    for (float x = -3.0f; x < 12.0f; x += grass_w)
        api->load_glb_tile(grass, {x, 0.0f, 0.0f}, true);

    api->load_glb_tile(sign_tile, {-1.5f, 1.0f, 0.0f}, false);
    api->load_glb_tile(flowers_tile, {0.5f, 1.0f, 0.3f}, false);
    api->load_glb_tile(grass_deco, {2.0f, 1.0f, 0.3f}, false);
    api->load_glb_tile(plant_tile, {3.5f, 1.0f, 0.3f}, false);
    api->load_glb_tile(mushroom_tile, {6.0f, 1.0f, 0.3f}, false);
    api->load_glb_tile(stones_tile, {9.0f, 1.0f, 0.3f}, false);
    api->load_glb_tile(heart_tile, {1.0f, 1.5f, 0.0f}, false);

    for (int i = 0; i < 4; i++)
        api->load_glb_tile(brick, {4.0f + i * brick_w, 2.5f, 0.0f}, true);

    api->load_glb_tile(barrel_tile, {7.5f, 1.0f, 0.0f}, true);

    for (int i = 0; i < 2; i++)
        api->load_glb_tile(brick, {9.0f + i * brick_w, 3.0f, 0.0f}, true);

    api->load_glb_tile(brick, {10.5f, 4.0f, 0.0f}, true);
    api->load_glb_tile(brick, {11.0f, 4.0f, 0.0f}, true);

    api->load_glb_tile(tree_tile, {-2.0f, 0.0f, -1.5f}, false);
    api->load_glb_tile(tree_pine, {3.0f, 0.0f, -2.0f}, false);
    api->load_glb_tile(tree_tile, {8.0f, 0.0f, -1.5f}, false);

    // ── SECTION 2: Pipe gap ──────────────────────────────────────
    api->load_glb_tile(pipe_tile, {11.5f, 1.0f, 0.0f}, true);

    // ── SECTION 3: Crate alley (x: 15 to 25) ────────────────────
    for (float x = 15.0f; x < 25.0f; x += grass_w)
        api->load_glb_tile(grass, {x, 0.0f, 0.0f}, true);

    api->load_glb_tile(crate_tile, {16.0f, 1.0f, 0.0f}, true);
    api->load_glb_tile(crate_tile, {16.0f, 1.5f, 0.0f}, true);
    api->load_glb_tile(crate_tile, {18.5f, 1.0f, 0.0f}, true);
    api->load_glb_tile(fence_tile, {17.0f, 1.0f, 0.3f}, false);
    api->load_glb_tile(fence_tile, {17.5f, 1.0f, 0.3f}, false);
    api->load_glb_tile(spike_tile, {19.5f, 1.0f, 0.0f}, false);
    api->load_glb_tile(spike_tile, {20.5f, 1.0f, 0.0f}, false);

    for (int i = 0; i < 5; i++)
        api->load_glb_tile(brick, {19.0f + i * brick_w, 3.0f, 0.0f}, true);

    api->load_glb_tile(spring_tile, {22.0f, 1.0f, 0.0f}, false);

    for (int i = 0; i < 4; i++)
        api->load_glb_tile(platform_f, {22.0f + i * 1.0f, 5.0f, 0.0f}, true);
    api->load_glb_tile(star_tile, {23.0f, 5.5f, 0.0f}, false);

    api->load_glb_tile(rocks_tile, {15.5f, 1.0f, 0.3f}, false);
    api->load_glb_tile(mushroom_tile, {23.5f, 1.0f, 0.3f}, false);
    api->load_glb_tile(tree_pine, {16.0f, 0.0f, -2.0f}, false);
    api->load_glb_tile(tree_tile, {21.0f, 0.0f, -1.5f}, false);
    api->load_glb_tile(tree_pine, {24.0f, 0.0f, -2.5f}, false);

    // ── SECTION 4: Big gap (x: 25 to 28) ────────────────────────
    api->load_glb_tile(brick, {26.0f, 2.0f, 0.0f}, true);
    api->load_glb_tile(brick, {27.0f, 3.0f, 0.0f}, true);
    api->load_glb_tile(brick, {27.5f, 3.0f, 0.0f}, true);

    // ── SECTION 5: Castle approach (x: 28 to 45) ────────────────
    for (float x = 28.0f; x < 45.0f; x += grass_w)
        api->load_glb_tile(grass, {x, 0.0f, 0.0f}, true);

    api->load_glb_tile(pipe_tile, {28.5f, 1.0f, 0.0f}, true);
    api->load_glb_tile(barrel_tile, {30.0f, 1.0f, 0.0f}, true);
    api->load_glb_tile(barrel_tile, {32.0f, 1.0f, 0.0f}, true);
    api->load_glb_tile(barrel_tile, {33.5f, 1.0f, 0.0f}, true);

    for (int i = 0; i < 6; i++)
        api->load_glb_tile(brick, {35.0f + i * brick_w, 2.5f, 0.0f}, true);
    api->load_glb_tile(spike_tile, {36.0f, 1.0f, 0.0f}, false);

    // Staircase
    for (int step = 0; step < 6; step++)
        for (int col = step; col < 6; col++)
            api->load_glb_tile(brick, {39.0f + col * brick_w, (step + 1) * brick_h, 0.0f}, true);

    api->load_glb_tile(ladder_tile, {39.0f, 1.0f, 0.1f}, false);
    api->load_glb_tile(flag_tile, {41.5f, 3.5f, 0.0f}, false);
    api->load_glb_tile(chest_tile, {43.0f, 1.0f, 0.0f}, false);
    api->load_glb_tile(hedge_tile, {44.0f, 1.0f, 0.0f}, true);
    api->load_glb_tile(hedge_tile, {44.0f, 1.4f, 0.0f}, true);

    api->load_glb_tile(flowers_tile, {29.5f, 1.0f, 0.3f}, false);
    api->load_glb_tile(plant_tile, {38.0f, 1.0f, 0.3f}, false);
    api->load_glb_tile(grass_deco, {40.0f, 1.0f, 0.3f}, false);

    api->load_glb_tile(tree_tile, {29.0f, 0.0f, -1.5f}, false);
    api->load_glb_tile(tree_pine, {34.0f, 0.0f, -2.0f}, false);
    api->load_glb_tile(tree_tile, {38.0f, 0.0f, -2.5f}, false);
    api->load_glb_tile(tree_pine, {42.0f, 0.0f, -1.5f}, false);
    api->load_glb_tile(tree_tile, {44.0f, 0.0f, -2.0f}, false);

    // Deep background trees
    api->load_glb_tile(tree_tile, {-1.0f, 0.0f, -5.0f}, false);
    api->load_glb_tile(tree_pine, {5.0f, 0.0f, -4.5f}, false);
    api->load_glb_tile(tree_tile, {12.0f, 0.0f, -5.5f}, false);
    api->load_glb_tile(tree_pine, {19.0f, 0.0f, -4.0f}, false);
    api->load_glb_tile(tree_tile, {26.0f, 0.0f, -5.0f}, false);
    api->load_glb_tile(tree_pine, {33.0f, 0.0f, -4.5f}, false);
    api->load_glb_tile(tree_tile, {40.0f, 0.0f, -5.5f}, false);

    // Mid-depth trees
    api->load_glb_tile(tree_pine, {1.0f, 0.0f, -3.0f}, false);
    api->load_glb_tile(tree_tile, {10.0f, 0.0f, -3.5f}, false);
    api->load_glb_tile(tree_pine, {17.0f, 0.0f, -3.0f}, false);
    api->load_glb_tile(tree_tile, {25.0f, 0.0f, -3.5f}, false);
    api->load_glb_tile(tree_pine, {31.0f, 0.0f, -3.0f}, false);
    api->load_glb_tile(tree_tile, {37.0f, 0.0f, -3.5f}, false);
    api->load_glb_tile(tree_pine, {43.0f, 0.0f, -3.0f}, false);

    // Foreground decorations
    api->load_glb_tile(rocks_tile, {-2.5f, 1.0f, 0.4f}, false);
    api->load_glb_tile(flowers_tile, {4.5f, 1.0f, 0.4f}, false);
    api->load_glb_tile(plant_tile, {7.0f, 1.0f, 0.5f}, false);
    api->load_glb_tile(flowers_tile, {16.5f, 1.0f, 0.4f}, false);
    api->load_glb_tile(rocks_tile, {20.0f, 1.0f, 0.5f}, false);
    api->load_glb_tile(mushroom_tile, {21.5f, 1.0f, 0.4f}, false);
    api->load_glb_tile(rocks_tile, {30.5f, 1.0f, 0.4f}, false);
    api->load_glb_tile(flowers_tile, {33.0f, 1.0f, 0.5f}, false);
    api->load_glb_tile(mushroom_tile, {36.5f, 1.0f, 0.4f}, false);
    api->load_glb_tile(plant_tile, {41.0f, 1.0f, 0.5f}, false);
    api->load_glb_tile(rocks_tile, {43.5f, 1.0f, 0.4f}, false);

    // ── Coins ────────────────────────────────────────────────────
    std::mt19937 coin_rng(123);
    std::uniform_real_distribution<float> coin_jitter(-0.3f, 0.3f);

    // Section 1: ground coins
    for (float x = 0.0f; x < 11.0f; x += 1.2f + std::abs(coin_jitter(coin_rng)))
        spawn_coin(state, api, world, {x + coin_jitter(coin_rng), 1.3f, 0.0f});
    // Section 1: above floating bricks
    for (int i = 0; i < 3; ++i)
        spawn_coin(state, api, world, {4.25f + i * 0.6f + coin_jitter(coin_rng), 3.2f, 0.0f});
    // Section 1: high step reward
    spawn_coin(state, api, world, {10.75f + coin_jitter(coin_rng), 4.8f, 0.0f});

    // Section 2: gap coins
    for (float x = 12.5f; x < 14.5f; x += 0.7f) {
        float arc_y = 2.5f + std::sin((x - 12.5f) * 1.5f) * 0.8f;
        spawn_coin(state, api, world, {x + coin_jitter(coin_rng), arc_y, 0.0f});
    }

    // Section 3: ground coins
    for (float x = 15.5f; x < 24.0f; x += 1.5f + std::abs(coin_jitter(coin_rng)))
        spawn_coin(state, api, world, {x + coin_jitter(coin_rng), 1.3f, 0.0f});
    for (int i = 0; i < 3; ++i)
        spawn_coin(state, api, world, {19.5f + i * 0.7f + coin_jitter(coin_rng), 3.8f, 0.0f});
    for (int i = 0; i < 4; ++i)
        spawn_coin(state, api, world, {22.5f + i * 0.5f + coin_jitter(coin_rng), 5.8f, 0.0f});

    // Section 4: gap stepping stones
    spawn_coin(state, api, world, {26.0f + coin_jitter(coin_rng), 2.8f, 0.0f});
    spawn_coin(state, api, world, {27.25f + coin_jitter(coin_rng), 3.8f, 0.0f});

    // Section 5: ground coins
    for (float x = 29.0f; x < 43.0f; x += 1.4f + std::abs(coin_jitter(coin_rng)))
        spawn_coin(state, api, world, {x + coin_jitter(coin_rng), 1.3f, 0.0f});
    for (int i = 0; i < 3; ++i)
        spawn_coin(state, api, world, {35.5f + i * 0.8f + coin_jitter(coin_rng), 3.3f, 0.0f});
    spawn_coin(state, api, world, {43.0f, 1.5f, 0.0f});
}

// ====================================================================
// EXPORTED GAME FUNCTIONS
// ====================================================================

GAME_EXPORT void game_init(GameState* state, const GameAPI* api, const WorldAPI* world) {
    // Load shared assets
    state->star_asset = api->load_glb_asset("tiles/star.glb");

    // Build level
    build_level(state, api, world);

    // Cloud sprites
    const char* cloud_files[] = {
        "photos/cloud_1.png", "photos/cloud_2.png",
        "photos/cloud_3.png", "photos/cloud_4.png"
    };
    MaterialHandle cloud_materials[4];
    for (int i = 0; i < 4; ++i)
        cloud_materials[i] = api->create_material(api->load_texture(cloud_files[i]));

    std::mt19937 rng(42);
    std::uniform_real_distribution<float> cloud_x(-10.0f, 55.0f);
    std::uniform_real_distribution<float> cloud_scale(3.0f, 9.0f);
    std::uniform_int_distribution<int>    cloud_type(0, 3);

    struct CloudBand { float y_min, y_max, z_min, z_max, depth_min, depth_max; int count; };
    CloudBand bands[] = {
        { 6.0f, 10.0f, -40.0f, -30.0f, 0.01f, 0.04f, 5 },
        { 4.0f,  7.0f, -25.0f, -15.0f, 0.05f, 0.12f, 5 },
        { 3.0f,  5.0f, -10.0f,  -5.0f, 0.15f, 0.30f, 4 },
    };

    float cloud_aspect = 392.0f / 512.0f;
    for (const auto& band : bands) {
        std::uniform_real_distribution<float> rand_y(band.y_min, band.y_max);
        std::uniform_real_distribution<float> rand_z(band.z_min, band.z_max);
        std::uniform_real_distribution<float> rand_depth(band.depth_min, band.depth_max);

        for (int i = 0; i < band.count; ++i) {
            float cx = cloud_x(rng);
            float cy = rand_y(rng);
            float cz = rand_z(rng);
            float cscale = cloud_scale(rng);
            float depth_factor = rand_depth(rng);
            int type = cloud_type(rng);

            Entity cloud = world->create_entity();
            float cloud_width = cscale;
            float cloud_height = cloud_width * cloud_aspect;
            world->add_transform(cloud, {
                {cx, cy, cz}, {cx, cy, cz},
                {cloud_width, cloud_height, 1.0f}
            });
            world->add_renderer(cloud, {state->billboard_mesh, cloud_materials[type]});
            world->add_parallax(cloud, {depth_factor});
            world->add_sine_animation(cloud, {
                {1.0f, 0.0f, 0.0f},
                1.5f + cscale * 0.2f,
                0.05f + depth_factor * 0.1f,
                cx * 0.5f,
                {cx, cy, cz}
            });
        }
    }

    // Player
    TileAsset character = api->load_glb_asset("tiles/flag.glb");
    state->player = world->create_entity();
    world->add_transform(state->player, {{0.0f, 1.5f, 0.0f}, {0.0f, 1.5f, 0.0f}, {1.0f, 1.0f, 1.0f}, glm::radians(180.0f)});
    world->add_renderer(state->player, {character.mesh, character.material});
    world->add_rigidbody(state->player, {{0.0f, 0.0f, 0.0f}, true});
    world->add_collider(state->player, {{0.4f, 0.45f, 0.3f}, false, false});

    // Sounds
    state->jump_sound = api->generate_jump_sound();
    state->land_sound = api->generate_land_sound();
    state->coin_sound = api->generate_coin_sound();
    state->music = api->load_sound("music/cid-s-theme.wav");
    if (state->music.id != UINT32_MAX)
        api->play_sound_looping(state->music);
    else {
        state->music = api->generate_background_music();
        api->play_sound_looping(state->music);
    }

    state->total_coins = (int)state->coins.size();

    // Event subscriptions
    world->subscribe(EventType::TriggerEnter, [state, api, world](const Event& event) {
        for (auto it = state->coins.begin(); it != state->coins.end(); ++it) {
            if (*it == event.entity_b) {
                state->score++;
                state->coin_pulse_timer = HUD_ANIM_DURATION;
                api->play_sound(state->coin_sound);
                std::cout << "Coin! Score: " << state->score << "/" << state->total_coins << "\n";
                world->destroy_entity(event.entity_b);
                it = state->coins.erase(it);

                if (state->coins.empty()) {
                    std::cout << "All coins collected! Level complete!\n";
                    world->publish({EventType::LevelComplete, state->player, NULL_ENTITY});
                }
                return;
            }
        }
    });

    world->subscribe(EventType::LevelComplete, [state](const Event&) {
        state->screen = GameState::Screen::GameOver;
        std::cout << "YOU WIN! Final score: " << state->score << "/" << state->total_coins << "\n";
    });

    world->subscribe(EventType::PlayerDied, [state, world](const Event&) {
        state->lives--;
        state->lives_flash_timer = HUD_ANIM_DURATION;
        if (state->lives <= 0) {
            state->screen = GameState::Screen::GameOver;
            std::cout << "GAME OVER! Score: " << state->score << "/" << state->total_coins << "\n";
        } else {
            std::cout << "Fell! Lives: " << state->lives << " — Respawning...\n";
            auto& body = world->get_rigidbody(state->player);
            auto& transform = world->get_transform(state->player);
            transform.position = state->spawn_position;
            transform.prev_position = state->spawn_position;
            body.velocity = {0.0f, 0.0f, 0.0f};
        }
    });

    std::cout << "Collect all " << state->total_coins << " coins! Score: 0" << std::endl;
    state->initialized = true;
}

GAME_EXPORT void game_update(GameState* state, const GameAPI* api, const WorldAPI* world, float dt) {
    state->title_time += dt;
    if (state->coin_pulse_timer > 0.0f) state->coin_pulse_timer = std::max(0.0f, state->coin_pulse_timer - dt);
    if (state->lives_flash_timer > 0.0f) state->lives_flash_timer = std::max(0.0f, state->lives_flash_timer - dt);

    // ── Title screen ─────────────────────────────────────────────
    bool space_pressed = api->key_held(GLFW_KEY_SPACE);
    if (state->screen == GameState::Screen::Menu) {
        if (space_pressed && !state->space_was_pressed)
            restart_game(state, api, world);
        state->space_was_pressed = space_pressed;
        float pan_x = std::fmod(state->title_time * 1.5f, 40.0f);
        api->camera_system({pan_x, 3.0f, 0.0f}, dt);
        world->sine_animation_system(state->title_time);
        return;
    }
    state->space_was_pressed = space_pressed;

    // ── Pause toggle ─────────────────────────────────────────────
    bool pause_pressed = api->key_held(GLFW_KEY_P);
    if (pause_pressed && !state->pause_was_pressed && state->screen == GameState::Screen::Playing) {
        state->screen = GameState::Screen::Paused;
        state->timer_paused = true;
    } else if (pause_pressed && !state->pause_was_pressed && state->screen == GameState::Screen::Paused) {
        state->screen = GameState::Screen::Playing;
        state->timer_paused = false;
    }
    state->pause_was_pressed = pause_pressed;

    // ── Restart / Title ──────────────────────────────────────────
    if (state->screen == GameState::Screen::GameOver) {
        if (api->key_held(GLFW_KEY_R)) restart_game(state, api, world);
        if (api->key_held(GLFW_KEY_T)) {
            restart_game(state, api, world);
            state->screen = GameState::Screen::Menu;
            state->title_time = 0.0f;
        }
    }

    // ── Paused / GameOver: only update camera ────────────────────
    if (state->screen == GameState::Screen::Paused || state->screen == GameState::Screen::GameOver) {
        api->camera_system(world->get_transform(state->player).position, dt);
        return;
    }

    world->save_prev_transforms();
    if (!state->timer_paused) state->elapsed_time += dt;

    // Input
    auto& player_body      = world->get_rigidbody(state->player);
    auto& player_collider  = world->get_collider(state->player);
    auto& player_transform = world->get_transform(state->player);

    if (state->screen == GameState::Screen::Playing) {
        player_body.velocity.x = 0.0f;
        if (api->key_held(GLFW_KEY_A)) {
            player_body.velocity.x = -MOVE_SPEED;
            player_transform.rotation_y = glm::radians(0.0f);
        }
        if (api->key_held(GLFW_KEY_D)) {
            player_body.velocity.x = MOVE_SPEED;
            player_transform.rotation_y = glm::radians(180.0f);
        }

        if (api->key_held(GLFW_KEY_SPACE) && player_collider.grounded) {
            player_body.velocity.y = JUMP_FORCE;
            player_collider.grounded = false;
            api->play_sound(state->jump_sound);
        }
    }

    // Systems
    world->physics_system(dt);
    world->collision_system();
    world->trigger_system(state->player);
    world->sine_animation_system(state->elapsed_time);

    // Land detection
    if (player_collider.grounded && !state->was_grounded)
        api->play_sound(state->land_sound);
    state->was_grounded = player_collider.grounded;

    // Death
    if (player_transform.position.y < DEATH_Y && state->screen == GameState::Screen::Playing)
        world->publish({EventType::PlayerDied, state->player, NULL_ENTITY});

    world->dispatch_events();

    // Camera
    api->camera_system(player_transform.position, dt);

    // Window title HUD
    std::string title = "Coins: " + std::to_string(state->score) + "/" + std::to_string(state->total_coins)
                      + "  Lives: " + std::to_string(state->lives)
                      + "  Time: " + std::to_string((int)state->elapsed_time) + "s";
    if (state->screen == GameState::Screen::Paused) title += "  [PAUSED]";
    api->set_window_title(title.c_str());
}

GAME_EXPORT void game_render(GameState* state, const GameAPI* api, const WorldAPI* world, float alpha) {
    world->render_system(alpha);

    float screen_w = api->get_screen_width();
    float screen_h = api->get_screen_height();

    // ── Title Screen ─────────────────────────────────────────────
    if (state->screen == GameState::Screen::Menu) {
        api->draw_rect(0, 0, screen_w, screen_h, {0.0f, 0.0f, 0.0f, 0.4f});
        api->draw_text_centered("EDUCATION AL", screen_w * 0.5f,
                               screen_h * 0.25f, 6.0f, {1.0f, 0.85f, 0.2f, 1.0f});
        api->draw_text_centered("A 2.5D Platformer", screen_w * 0.5f,
                               screen_h * 0.40f, 2.5f, {0.9f, 0.9f, 0.9f, 0.8f});

        float pulse = 0.5f + 0.5f * std::sin(state->title_time * 3.0f);
        api->draw_text_centered("Press SPACE to start", screen_w * 0.5f,
                               screen_h * 0.60f, 3.0f, {1.0f, 1.0f, 1.0f, pulse});
        api->draw_text_centered("WASD: Move  |  SPACE: Jump  |  P: Pause", screen_w * 0.5f,
                               screen_h * 0.78f, 2.0f, {0.7f, 0.7f, 0.7f, 0.6f});
        return;
    }

    // ── HUD ──────────────────────────────────────────────────────
    float base_scale = 3.0f;
    float padding = 6.0f;

    std::string coin_text = "Coins: " + std::to_string(state->score) + "/" + std::to_string(state->total_coins);
    std::string lives_text = "Lives: " + std::to_string(state->lives);
    std::string time_text = "Time: " + std::to_string((int)state->elapsed_time) + "s";

    float coin_anim = state->coin_pulse_timer / HUD_ANIM_DURATION;
    float coin_scale = base_scale + 1.0f * coin_anim;
    float coin_glyph = 8.0f * coin_scale;

    float lives_anim = state->lives_flash_timer / HUD_ANIM_DURATION;
    float lives_scale = base_scale + 0.6f * lives_anim;
    float lives_glyph = 8.0f * lives_scale;
    glm::vec4 lives_color = glm::mix(
        glm::vec4(1.0f, 0.3f, 0.3f, 1.0f),
        glm::vec4(1.0f, 1.0f, 1.0f, 1.0f),
        lives_anim
    );

    float time_glyph = 8.0f * base_scale;
    float hud_y = 10.0f;
    float lives_x = 10.0f;
    float coin_x = screen_w - coin_text.size() * coin_glyph - 10.0f;
    float time_x = screen_w * 0.5f - time_text.size() * time_glyph * 0.5f;

    api->draw_rect(lives_x - padding, hud_y - padding,
                   lives_text.size() * lives_glyph + padding * 2, lives_glyph + padding * 2,
                   {0.0f, 0.0f, 0.0f, 0.6f});
    api->draw_rect(coin_x - padding, hud_y - padding,
                   coin_text.size() * coin_glyph + padding * 2, coin_glyph + padding * 2,
                   {0.0f, 0.0f, 0.0f, 0.6f});
    api->draw_rect(time_x - padding, hud_y - padding,
                   time_text.size() * time_glyph + padding * 2, time_glyph + padding * 2,
                   {0.0f, 0.0f, 0.0f, 0.6f});

    api->draw_text(lives_text.c_str(), lives_x, hud_y, lives_scale, lives_color);
    api->draw_text(coin_text.c_str(), coin_x, hud_y, coin_scale, {1.0f, 0.9f, 0.2f, 1.0f});
    api->draw_text(time_text.c_str(), time_x, hud_y, base_scale, {1.0f, 1.0f, 1.0f, 1.0f});

    if (state->screen == GameState::Screen::Paused) {
        api->draw_rect(0, 0, screen_w, screen_h, {0.0f, 0.0f, 0.0f, 0.5f});
        api->draw_text_centered("PAUSED", screen_w * 0.5f,
                               screen_h * 0.4f, 5.0f, {1.0f, 1.0f, 1.0f, 0.9f});
        api->draw_text_centered("P to resume  |  ESC to quit", screen_w * 0.5f,
                               screen_h * 0.55f, 2.5f, {0.8f, 0.8f, 0.8f, 0.8f});
    }
    if (state->screen == GameState::Screen::GameOver) {
        api->draw_rect(0, 0, screen_w, screen_h, {0.0f, 0.0f, 0.0f, 0.5f});
        const char* title = (state->score >= state->total_coins) ? "YOU WIN!" : "GAME OVER";
        glm::vec4 title_color = (state->score >= state->total_coins)
            ? glm::vec4(0.2f, 1.0f, 0.3f, 1.0f)
            : glm::vec4(1.0f, 0.2f, 0.2f, 1.0f);
        api->draw_text_centered(title, screen_w * 0.5f,
                               screen_h * 0.35f, 5.0f, title_color);
        std::string final_score = "Score: " + std::to_string(state->score) + "/" + std::to_string(state->total_coins);
        api->draw_text_centered(final_score.c_str(), screen_w * 0.5f,
                               screen_h * 0.5f, 3.0f, {1.0f, 1.0f, 1.0f, 1.0f});
        api->draw_text_centered("R: Restart  |  T: Title  |  ESC: Quit", screen_w * 0.5f,
                               screen_h * 0.6f, 2.5f, {0.8f, 0.8f, 0.8f, 0.8f});
    }
}

GAME_EXPORT void game_shutdown(GameState* state, const GameAPI* api, const WorldAPI* world) {
    (void)state;
    (void)api;
    (void)world;
}
