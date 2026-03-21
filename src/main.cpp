#include "engine.h"
#include "animation.h"
#include "audio.h"
#include "geometry.h"
#include "settings.h"
#include "world.h"
#include "gltf_loader.h"
#include "events.h"
#include "game_timer.h"
#include "ui.h"
#include <random>
#include <cmath>

// ── Game States ─────────────────────────────────────────────────────
enum class GameState { Menu, Playing, Paused, GameOver };

struct PlatformerApp : App {
    World     world;
    EventBus  events;
    GameTimer timer;
    GameState state = GameState::Menu;

    Entity player = NULL_ENTITY;
    int    score  = 0;
    int    total_coins = 0;
    int    lives  = 3;

    std::vector<Entity> coins;
    std::vector<glm::vec3> coin_spawn_positions;  // saved for restart
    float title_time = 0.0f;  // for pulsing text animation
    bool space_was_pressed = false;

    // HUD animation timers (count down to 0)
    float coin_pulse_timer = 0.0f;
    float lives_flash_timer = 0.0f;
    static constexpr float HUD_ANIM_DURATION = 0.4f;

    // Debug overlay
    bool debug_overlay = false;
    bool f3_was_pressed = false;
    bool m_was_pressed = false;
    float frame_time_ms = 0.0f;
    float fps_display = 0.0f;
    float fps_update_timer = 0.0f;
    int   draw_call_count = 0;

    static constexpr float MOVE_SPEED    = 4.0f;
    static constexpr float JUMP_FORCE    = 12.0f;
    static constexpr float COIN_SIZE     = 0.2f;
    static constexpr float DEATH_Y       = -5.0f;

    glm::vec3 spawn_position = {0.0f, 1.5f, 0.0f};

    Entity background = NULL_ENTITY;

    TileAsset star_asset;

    SoundHandle jump_sound;
    SoundHandle land_sound;
    SoundHandle coin_sound;
    SoundHandle music;
    bool was_grounded = false;
    bool pause_was_pressed = false;

    void on_init() override {
        create_game_meshes();

        // ── Load shared assets ──────────────────────────────────────
        star_asset = load_glb_asset("tiles/star.glb");

        // ── Build procedural Mario-style level from tile assets ──────
        build_level();

        // ── Background billboard (disabled for now) ───────────────
        // TextureHandle bg_texture = load_texture("photos/Gemini_Generated_Image_50q95u50q95u50q9.png");
        // MaterialHandle bg_material = create_material(bg_texture);
        // background = world.entities.create();
        // float bg_width = 80.0f;
        // float bg_height = bg_width * (1536.0f / 2752.0f);
        // world.transforms.add(background, {
        //     {20.0f, -5.76f, -40.5f},
        //     {20.0f, -5.76f, -40.5f},
        //     {bg_width, bg_height, 1.0f}
        // });
        // world.renderers.add(background, {game_meshes.billboard, bg_material});
        // world.parallax_layers.add(background, {0.15f});

        // ── Cloud sprites (randomly scattered) ──────────────────────
        const char* cloud_files[] = {
            "photos/cloud_1.png", "photos/cloud_2.png",
            "photos/cloud_3.png", "photos/cloud_4.png"
        };
        MaterialHandle cloud_materials[4];
        for (int i = 0; i < 4; ++i) {
            cloud_materials[i] = create_material(load_texture(cloud_files[i]));
        }

        std::mt19937 rng(42);  // fixed seed for reproducible layouts
        std::uniform_real_distribution<float> cloud_x(-10.0f, 55.0f);
        std::uniform_real_distribution<float> cloud_scale(3.0f, 9.0f);
        std::uniform_int_distribution<int>    cloud_type(0, 3);

        // 3 depth bands: far, mid, near
        struct CloudBand { float y_min, y_max, z_min, z_max, depth_min, depth_max; int count; };
        CloudBand bands[] = {
            { 6.0f, 10.0f, -40.0f, -30.0f, 0.01f, 0.04f, 5 },  // far
            { 4.0f,  7.0f, -25.0f, -15.0f, 0.05f, 0.12f, 5 },  // mid
            { 3.0f,  5.0f, -10.0f,  -5.0f, 0.15f, 0.30f, 4 },  // near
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

                Entity cloud = world.entities.create();
                float cloud_width = cscale;
                float cloud_height = cloud_width * cloud_aspect;
                world.transforms.add(cloud, {
                    {cx, cy, cz}, {cx, cy, cz},
                    {cloud_width, cloud_height, 1.0f}
                });
                world.renderers.add(cloud, {game_meshes.billboard, cloud_materials[type]});
                world.parallax_layers.add(cloud, {depth_factor});
                world.sine_animations.add(cloud, {
                    {1.0f, 0.0f, 0.0f},
                    1.5f + cscale * 0.2f,
                    0.05f + depth_factor * 0.1f,
                    cx * 0.5f,
                    {cx, cy, cz}
                });
            }
        }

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
        music = load_sound("music/cid-s-theme.wav");
        if (music.id != UINT32_MAX)
            play_sound_looping(music);
        else {
            music = generate_background_music();
            play_sound_looping(music);
        }


        total_coins = (int)coins.size();

        // ── Event subscriptions ──────────────────────────────────────
        events.subscribe(EventType::TriggerEnter, [this](const Event& event) {
            // Check if it's a coin pickup
            for (auto it = coins.begin(); it != coins.end(); ++it) {
                if (*it == event.entity_b) {
                    score++;
                    coin_pulse_timer = HUD_ANIM_DURATION;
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
            lives_flash_timer = HUD_ANIM_DURATION;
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

        // ── Ground plane (wide slab under the entire level) ─────────
        // Dark earthy green so it contrasts with the blue sky
        unsigned char earth_pixels[4 * 4];
        for (int i = 0; i < 4; ++i) {
            earth_pixels[i * 4 + 0] = 45;   // R — dark brown-green
            earth_pixels[i * 4 + 1] = 60;   // G
            earth_pixels[i * 4 + 2] = 35;   // B
            earth_pixels[i * 4 + 3] = 255;  // A
        }
        TextureHandle earth_tex = upload_texture(earth_pixels, 2, 2);
        MaterialHandle earth_mat = create_material(earth_tex);

        Entity ground_plane = world.entities.create();
        world.transforms.add(ground_plane, {
            {20.0f, -0.5f, 0.0f},   // centered on level, just below grass tiles
            {20.0f, -0.5f, 0.0f},
            {100.0f, 1.0f, 20.0f}   // very wide, thin, some depth
        });
        world.renderers.add(ground_plane, {game_meshes.platform, earth_mat});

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

        // Barrel obstacle
        load_glb_tile(barrel_tile, world, {7.5f, 1.0f, 0.0f}, true);

        // Stepping bricks going up
        for (int i = 0; i < 2; i++) {
            load_glb_tile(brick, world, {9.0f + i * brick_w, 3.0f, 0.0f}, true);
        }
        // Higher step
        load_glb_tile(brick, world, {10.5f, 4.0f, 0.0f}, true);
        load_glb_tile(brick, world, {11.0f, 4.0f, 0.0f}, true);

        // Trees in background
        load_glb_tile(tree_tile, world, {-2.0f, 0.0f, -1.5f}, false);
        load_glb_tile(tree_pine, world, {3.0f, 0.0f, -2.0f}, false);
        load_glb_tile(tree_tile, world, {8.0f, 0.0f, -1.5f}, false);

        // =============================================================
        // SECTION 2: Pipe gap (x: 12 to 15) — first challenge
        // =============================================================
        // Pipe at end of first section
        load_glb_tile(pipe_tile, world, {11.5f, 1.0f, 0.0f}, true);

        // (coins randomized below)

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
        // (coins randomized below)

        // Spring launcher!
        load_glb_tile(spring_tile, world, {22.0f, 1.0f, 0.0f}, false);

        // High reward platform (reach with spring or skill)
        for (int i = 0; i < 4; i++) {
            load_glb_tile(platform_f, world, {22.0f + i * 1.0f, 5.0f, 0.0f}, true);
        }
        load_glb_tile(star_tile, world, {23.0f, 5.5f, 0.0f}, false);
        // (coins randomized below)

        // Rocks and mushrooms decoration
        load_glb_tile(rocks_tile, world, {15.5f, 1.0f, 0.3f}, false);
        load_glb_tile(mushroom_tile, world, {23.5f, 1.0f, 0.3f}, false);

        // Background trees
        load_glb_tile(tree_pine, world, {16.0f, 0.0f, -2.0f}, false);
        load_glb_tile(tree_tile, world, {21.0f, 0.0f, -1.5f}, false);
        load_glb_tile(tree_pine, world, {24.0f, 0.0f, -2.5f}, false);

        // (coins randomized below)

        // =============================================================
        // SECTION 4: The big gap (x: 25 to 28) — platforming challenge
        // =============================================================
        // Floating brick stepping stones across the gap
        load_glb_tile(brick, world, {26.0f, 2.0f, 0.0f}, true);
        load_glb_tile(brick, world, {27.0f, 3.0f, 0.0f}, true);
        load_glb_tile(brick, world, {27.5f, 3.0f, 0.0f}, true);

        // (coins randomized below)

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

        // (coins randomized below)

        // Mid-section floating bricks with spikes below
        for (int i = 0; i < 6; i++) {
            load_glb_tile(brick, world, {35.0f + i * brick_w, 2.5f, 0.0f}, true);
        }
        load_glb_tile(spike_tile, world, {36.0f, 1.0f, 0.0f}, false);
        // (coins randomized below)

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

        // ── Hedge wall at the end ────────────────────────────────────
        load_glb_tile(hedge_tile, world, {44.0f, 1.0f, 0.0f}, true);
        load_glb_tile(hedge_tile, world, {44.0f, 1.4f, 0.0f}, true);

        // Decoration along final section
        load_glb_tile(flowers_tile, world, {29.5f, 1.0f, 0.3f}, false);
        load_glb_tile(plant_tile, world, {38.0f, 1.0f, 0.3f}, false);
        load_glb_tile(grass_deco, world, {40.0f, 1.0f, 0.3f}, false);

        // Background scenery for final section
        load_glb_tile(tree_tile, world, {29.0f, 0.0f, -1.5f}, false);
        load_glb_tile(tree_pine, world, {34.0f, 0.0f, -2.0f}, false);
        load_glb_tile(tree_tile, world, {38.0f, 0.0f, -2.5f}, false);
        load_glb_tile(tree_pine, world, {42.0f, 0.0f, -1.5f}, false);
        load_glb_tile(tree_tile, world, {44.0f, 0.0f, -2.0f}, false);

        // =============================================================
        // STATIC PROPS — deep background layer (z: -4 to -6)
        // =============================================================
        // Large trees far back for depth
        load_glb_tile(tree_tile, world, {-1.0f, 0.0f, -5.0f}, false);
        load_glb_tile(tree_pine, world, {5.0f, 0.0f, -4.5f}, false);
        load_glb_tile(tree_tile, world, {12.0f, 0.0f, -5.5f}, false);
        load_glb_tile(tree_pine, world, {19.0f, 0.0f, -4.0f}, false);
        load_glb_tile(tree_tile, world, {26.0f, 0.0f, -5.0f}, false);
        load_glb_tile(tree_pine, world, {33.0f, 0.0f, -4.5f}, false);
        load_glb_tile(tree_tile, world, {40.0f, 0.0f, -5.5f}, false);

        // Mid-depth trees (z: -3 to -3.5)
        load_glb_tile(tree_pine, world, {1.0f, 0.0f, -3.0f}, false);
        load_glb_tile(tree_tile, world, {10.0f, 0.0f, -3.5f}, false);
        load_glb_tile(tree_pine, world, {17.0f, 0.0f, -3.0f}, false);
        load_glb_tile(tree_tile, world, {25.0f, 0.0f, -3.5f}, false);
        load_glb_tile(tree_pine, world, {31.0f, 0.0f, -3.0f}, false);
        load_glb_tile(tree_tile, world, {37.0f, 0.0f, -3.5f}, false);
        load_glb_tile(tree_pine, world, {43.0f, 0.0f, -3.0f}, false);

        // =============================================================
        // STATIC PROPS — foreground decorations (z: 0.3 to 0.5)
        // =============================================================
        // Section 1 extras
        load_glb_tile(rocks_tile, world, {-2.5f, 1.0f, 0.4f}, false);
        load_glb_tile(flowers_tile, world, {4.5f, 1.0f, 0.4f}, false);
        load_glb_tile(plant_tile, world, {7.0f, 1.0f, 0.5f}, false);

        // Section 3 extras
        load_glb_tile(flowers_tile, world, {16.5f, 1.0f, 0.4f}, false);
        load_glb_tile(rocks_tile, world, {20.0f, 1.0f, 0.5f}, false);
        load_glb_tile(mushroom_tile, world, {21.5f, 1.0f, 0.4f}, false);

        // Section 5 extras
        load_glb_tile(rocks_tile, world, {30.5f, 1.0f, 0.4f}, false);
        load_glb_tile(flowers_tile, world, {33.0f, 1.0f, 0.5f}, false);
        load_glb_tile(mushroom_tile, world, {36.5f, 1.0f, 0.4f}, false);
        load_glb_tile(plant_tile, world, {41.0f, 1.0f, 0.5f}, false);
        load_glb_tile(rocks_tile, world, {43.5f, 1.0f, 0.4f}, false);

        // =============================================================
        // RANDOMIZED COINS — scattered across level sections
        // =============================================================
        std::mt19937 coin_rng(123);  // fixed seed for reproducible layouts
        std::uniform_real_distribution<float> coin_jitter(-0.3f, 0.3f);

        // Section 1: ground coins (x: -1 to 11)
        for (float x = 0.0f; x < 11.0f; x += 1.2f + std::abs(coin_jitter(coin_rng))) {
            spawn_coin({x + coin_jitter(coin_rng), 1.3f, 0.0f});
        }
        // Section 1: above floating bricks
        for (int i = 0; i < 3; ++i) {
            spawn_coin({4.25f + i * 0.6f + coin_jitter(coin_rng), 3.2f, 0.0f});
        }
        // Section 1: high step reward
        spawn_coin({10.75f + coin_jitter(coin_rng), 4.8f, 0.0f});

        // Section 2: gap coins (x: 12.5 to 14.5)
        for (float x = 12.5f; x < 14.5f; x += 0.7f) {
            float arc_y = 2.5f + std::sin((x - 12.5f) * 1.5f) * 0.8f;
            spawn_coin({x + coin_jitter(coin_rng), arc_y, 0.0f});
        }

        // Section 3: ground coins (x: 15 to 24)
        for (float x = 15.5f; x < 24.0f; x += 1.5f + std::abs(coin_jitter(coin_rng))) {
            spawn_coin({x + coin_jitter(coin_rng), 1.3f, 0.0f});
        }
        // Section 3: above spike platform
        for (int i = 0; i < 3; ++i) {
            spawn_coin({19.5f + i * 0.7f + coin_jitter(coin_rng), 3.8f, 0.0f});
        }
        // Section 3: high reward platform
        for (int i = 0; i < 4; ++i) {
            spawn_coin({22.5f + i * 0.5f + coin_jitter(coin_rng), 5.8f, 0.0f});
        }

        // Section 4: gap stepping stones (x: 25 to 28)
        spawn_coin({26.0f + coin_jitter(coin_rng), 2.8f, 0.0f});
        spawn_coin({27.25f + coin_jitter(coin_rng), 3.8f, 0.0f});

        // Section 5: ground coins (x: 28 to 44)
        for (float x = 29.0f; x < 43.0f; x += 1.4f + std::abs(coin_jitter(coin_rng))) {
            spawn_coin({x + coin_jitter(coin_rng), 1.3f, 0.0f});
        }
        // Section 5: above floating bricks
        for (int i = 0; i < 3; ++i) {
            spawn_coin({35.5f + i * 0.8f + coin_jitter(coin_rng), 3.3f, 0.0f});
        }
        // Section 5: chest reward
        spawn_coin({43.0f, 1.5f, 0.0f});
    }

    void spawn_coin(glm::vec3 position) {
        Entity coin = world.entities.create();
        glm::vec3 coin_scale(0.5f, 0.5f, 0.5f);
        world.transforms.add(coin, {position, position, coin_scale});
        world.renderers.add(coin, {star_asset.mesh, star_asset.material});
        world.triggers.add(coin, {{COIN_SIZE, COIN_SIZE, COIN_SIZE}, false});
        world.sine_animations.add(coin, {
            {0.0f, 1.0f, 0.0f},
            0.15f, 1.2f,
            position.x * 1.7f,
            position
        });
        coins.push_back(coin);
        coin_spawn_positions.push_back(position);
    }

    void respawn_all_coins() {
        // Destroy remaining coins
        for (Entity coin : coins)
            world.destroy(coin);
        coins.clear();

        // Respawn from saved positions
        std::vector<glm::vec3> positions = coin_spawn_positions;
        coin_spawn_positions.clear();
        for (const auto& pos : positions)
            spawn_coin(pos);
    }

    void restart_game() {
        auto& transform = world.transforms.get(player);
        auto& body = world.rigidbodies.get(player);
        transform.position = spawn_position;
        transform.prev_position = spawn_position;
        body.velocity = {0.0f, 0.0f, 0.0f};
        score = 0;
        lives = 3;
        respawn_all_coins();
        total_coins = (int)coins.size();
        timer.reset();
        coin_pulse_timer = 0.0f;
        lives_flash_timer = 0.0f;
        state = GameState::Playing;
    }

    void on_update(float dt) override {
        title_time += dt;
        if (coin_pulse_timer > 0.0f) coin_pulse_timer = std::max(0.0f, coin_pulse_timer - dt);
        if (lives_flash_timer > 0.0f) lives_flash_timer = std::max(0.0f, lives_flash_timer - dt);

        // F3 toggles debug overlay
        bool f3_pressed = key_held(GLFW_KEY_F3);
        if (f3_pressed && !f3_was_pressed) debug_overlay = !debug_overlay;
        f3_was_pressed = f3_pressed;

        // M toggles audio mute
        bool m_pressed = key_held(GLFW_KEY_M);
        if (m_pressed && !m_was_pressed) {
            settings.audio_muted = !settings.audio_muted;
            if (settings.audio_muted)
                stop_all_sounds();
            else
                play_sound_looping(music);  // restart music when unmuting
            save_settings();
        }
        m_was_pressed = m_pressed;

        // Update FPS display ~4 times per second (avoids flickering)
        frame_time_ms = dt * 1000.0f;
        fps_update_timer += dt;
        if (fps_update_timer >= 0.25f) {
            fps_display = 1.0f / dt;
            fps_update_timer = 0.0f;
        }

        // ── Title screen ─────────────────────────────────────────────
        bool space_pressed = key_held(GLFW_KEY_SPACE);
        if (state == GameState::Menu) {
            if (space_pressed && !space_was_pressed) {
                restart_game();
            }
            space_was_pressed = space_pressed;
            // Slow camera pan across level
            float pan_x = std::fmod(title_time * 1.5f, 40.0f);
            camera_system({pan_x, 3.0f, 0.0f}, dt);
            sine_animation_system(world, title_time);
            return;
        }
        space_was_pressed = space_pressed;

        // ── Pause toggle (P key) ────────────────────────────────────
        bool pause_pressed = key_held(GLFW_KEY_P);
        if (pause_pressed && !pause_was_pressed && state == GameState::Playing) {
            state = GameState::Paused;
            timer.pause();
        } else if (pause_pressed && !pause_was_pressed && state == GameState::Paused) {
            state = GameState::Playing;
            timer.resume();
        }
        pause_was_pressed = pause_pressed;

        // ── Restart / Title (R or T key in GameOver) ────────────────
        if (state == GameState::GameOver) {
            if (key_held(GLFW_KEY_R)) restart_game();
            if (key_held(GLFW_KEY_T)) {
                restart_game();
                state = GameState::Menu;
                title_time = 0.0f;
            }
        }

        // ── State-specific update ───────────────────────────────────
        if (state == GameState::Paused) {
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
        sine_animation_system(world, timer.elapsed);
        animation_system(world, dt);

        // Update player animation state
        if (world.animators.has(player)) {
            auto& animator = world.animators.get(player);
            if (!player_collider.grounded && player_body.velocity.y > 0.5f)
                animator.set_state(AnimState::Jump);
            else if (!player_collider.grounded && player_body.velocity.y < -0.5f)
                animator.set_state(AnimState::Fall);
            else if (std::abs(player_body.velocity.x) > 0.1f)
                animator.set_state(AnimState::Walk);
            else
                animator.set_state(AnimState::Idle);
        }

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
        draw_call_count = (int)g.draw_list.size();

        float screen_w = (float)g.sc_extent.width;
        float screen_h = (float)g.sc_extent.height;

        // ── Title Screen ─────────────────────────────────────────────
        if (state == GameState::Menu) {
            draw_rect(0, 0, screen_w, screen_h, {0.0f, 0.0f, 0.0f, 0.4f});
            draw_text_centered("EDUCATION AL", screen_w * 0.5f,
                               screen_h * 0.25f, 6.0f, {1.0f, 0.85f, 0.2f, 1.0f});
            draw_text_centered("A 2.5D Platformer", screen_w * 0.5f,
                               screen_h * 0.40f, 2.5f, {0.9f, 0.9f, 0.9f, 0.8f});

            // Pulsing "Press SPACE" text
            float pulse = 0.5f + 0.5f * std::sin(title_time * 3.0f);
            draw_text_centered("Press SPACE to start", screen_w * 0.5f,
                               screen_h * 0.60f, 3.0f, {1.0f, 1.0f, 1.0f, pulse});

            draw_text_centered("WASD: Move  |  SPACE: Jump  |  P: Pause", screen_w * 0.5f,
                               screen_h * 0.78f, 2.0f, {0.7f, 0.7f, 0.7f, 0.6f});
            return;
        }

        // ── On-screen HUD ───────────────────────────────────────────
        float base_scale = 3.0f;
        float padding = 6.0f;

        std::string coin_text = "Coins: " + std::to_string(score) + "/" + std::to_string(total_coins);
        std::string lives_text = "Lives: " + std::to_string(lives);
        std::string time_text = "Time: " + std::to_string((int)timer.elapsed) + "s";

        // Coin pulse animation: scale bumps up on pickup then eases back
        float coin_anim = coin_pulse_timer / HUD_ANIM_DURATION;  // 1→0
        float coin_scale = base_scale + 1.0f * coin_anim;        // 4→3
        float coin_glyph = 8.0f * coin_scale;

        // Lives flash animation: color flashes white on death then fades to red
        float lives_anim = lives_flash_timer / HUD_ANIM_DURATION;
        float lives_scale = base_scale + 0.6f * lives_anim;
        float lives_glyph = 8.0f * lives_scale;
        glm::vec4 lives_color = glm::mix(
            glm::vec4(1.0f, 0.3f, 0.3f, 1.0f),   // base red
            glm::vec4(1.0f, 1.0f, 1.0f, 1.0f),    // flash white
            lives_anim
        );

        float time_glyph = 8.0f * base_scale;

        float hud_y = 10.0f;
        float lives_x = 10.0f;
        float coin_x = screen_w - coin_text.size() * coin_glyph - 10.0f;
        float time_x = screen_w * 0.5f - time_text.size() * time_glyph * 0.5f;

        // Dark background panels behind HUD text (draw rects first, text on top)
        draw_rect(lives_x - padding, hud_y - padding,
                  lives_text.size() * lives_glyph + padding * 2, lives_glyph + padding * 2,
                  {0.0f, 0.0f, 0.0f, 0.6f});
        draw_rect(coin_x - padding, hud_y - padding,
                  coin_text.size() * coin_glyph + padding * 2, coin_glyph + padding * 2,
                  {0.0f, 0.0f, 0.0f, 0.6f});
        draw_rect(time_x - padding, hud_y - padding,
                  time_text.size() * time_glyph + padding * 2, time_glyph + padding * 2,
                  {0.0f, 0.0f, 0.0f, 0.6f});

        draw_text(lives_text.c_str(), lives_x, hud_y, lives_scale, lives_color);
        draw_text(coin_text.c_str(), coin_x, hud_y, coin_scale, {1.0f, 0.9f, 0.2f, 1.0f});
        draw_text(time_text.c_str(), time_x, hud_y, base_scale, {1.0f, 1.0f, 1.0f, 1.0f});

        if (state == GameState::Paused) {
            // Semi-transparent overlay
            draw_rect(0, 0, screen_w, screen_h, {0.0f, 0.0f, 0.0f, 0.5f});
            draw_text_centered("PAUSED", screen_w * 0.5f,
                               screen_h * 0.4f, 5.0f, {1.0f, 1.0f, 1.0f, 0.9f});
            draw_text_centered("P to resume  |  ESC to quit", screen_w * 0.5f,
                               screen_h * 0.55f, 2.5f, {0.8f, 0.8f, 0.8f, 0.8f});
        }
        if (state == GameState::GameOver) {
            draw_rect(0, 0, screen_w, screen_h, {0.0f, 0.0f, 0.0f, 0.5f});
            const char* title = (score >= total_coins) ? "YOU WIN!" : "GAME OVER";
            glm::vec4 title_color = (score >= total_coins)
                ? glm::vec4(0.2f, 1.0f, 0.3f, 1.0f)
                : glm::vec4(1.0f, 0.2f, 0.2f, 1.0f);
            draw_text_centered(title, screen_w * 0.5f,
                               screen_h * 0.35f, 5.0f, title_color);
            std::string final_score = "Score: " + std::to_string(score) + "/" + std::to_string(total_coins);
            draw_text_centered(final_score.c_str(), screen_w * 0.5f,
                               screen_h * 0.5f, 3.0f, {1.0f, 1.0f, 1.0f, 1.0f});
            draw_text_centered("R: Restart  |  T: Title  |  ESC: Quit", screen_w * 0.5f,
                               screen_h * 0.6f, 2.5f, {0.8f, 0.8f, 0.8f, 0.8f});
        }

        // ── Debug Overlay (F3) ──────────────────────────────────────────
        if (debug_overlay) {
            float ds = 1.5f;  // debug text scale
            float dg = 8.0f * ds;  // debug glyph size
            float dy = screen_h - 10.0f;  // start from bottom
            float dx = 10.0f;
            glm::vec4 debug_color = {0.0f, 1.0f, 0.5f, 0.9f};  // green

            // Build stat lines
            char buf[128];
            std::vector<std::string> lines;

            snprintf(buf, sizeof(buf), "FPS: %.0f  (%.1f ms)", fps_display, frame_time_ms);
            lines.emplace_back(buf);

            snprintf(buf, sizeof(buf), "Entities: %u", world.entities.alive_count());
            lines.emplace_back(buf);

            snprintf(buf, sizeof(buf), "Draw calls: %d", draw_call_count);
            lines.emplace_back(buf);

            snprintf(buf, sizeof(buf), "Camera: (%.1f, %.1f, %.1f) -> (%.1f, %.1f, %.1f)",
                     g.camera_pos.x, g.camera_pos.y, g.camera_pos.z,
                     g.camera_target.x, g.camera_target.y, g.camera_target.z);
            lines.emplace_back(buf);

            snprintf(buf, sizeof(buf), "Sun: az=%.1f  el=%.1f",
                     glm::degrees(g.sun_azimuth), glm::degrees(g.sun_elevation));
            lines.emplace_back(buf);

            snprintf(buf, sizeof(buf), "Fog: %.0f - %.0f", g.fog_start, g.fog_end);
            lines.emplace_back(buf);

            if (player != NULL_ENTITY && world.transforms.has(player)) {
                const auto& pos = world.transforms.get(player).position;
                const auto& vel = world.rigidbodies.get(player).velocity;
                bool grounded = world.colliders.has(player) && world.colliders.get(player).grounded;
                snprintf(buf, sizeof(buf), "Player: (%.1f, %.1f) vel=(%.1f, %.1f) %s",
                         pos.x, pos.y, vel.x, vel.y, grounded ? "GROUNDED" : "AIR");
                lines.emplace_back(buf);
            }

            // Draw background panel + text (bottom-left, growing upward)
            float panel_width = 0.0f;
            for (const auto& line : lines)
                panel_width = std::max(panel_width, (float)line.size() * dg);

            float panel_height = lines.size() * (dg + 2.0f) + 8.0f;
            float panel_y = dy - panel_height;
            draw_rect(dx - 4.0f, panel_y, panel_width + 12.0f, panel_height + 4.0f,
                      {0.0f, 0.0f, 0.0f, 0.5f});

            for (size_t i = 0; i < lines.size(); ++i) {
                float line_y = panel_y + 4.0f + i * (dg + 2.0f);
                draw_text(lines[i].c_str(), dx, line_y, ds, debug_color);
            }
        }

        // ── Camera Debug Legend (on-screen when ~ is active) ────────────
        if (is_camera_debug()) {
            float ds = 1.5f;
            float dg = 8.0f * ds;
            float dx = screen_w - 320.0f;
            float dy = screen_h - 10.0f;
            glm::vec4 legend_color = {1.0f, 0.8f, 0.3f, 0.9f};

            const char* controls[] = {
                "~ Camera Debug ON",
                "Arrows: height/angle",
                "+/-: distance",
                "*/div: look Y",
                "1/2: sun azimuth",
                "3/4: sun elevation",
                "5/6: fog start",
                "7/8: fog end",
            };
            int num_controls = sizeof(controls) / sizeof(controls[0]);
            float panel_height = num_controls * (dg + 2.0f) + 8.0f;
            float panel_y = dy - panel_height;

            draw_rect(dx - 4.0f, panel_y, 316.0f, panel_height + 4.0f,
                      {0.0f, 0.0f, 0.0f, 0.5f});

            for (int i = 0; i < num_controls; ++i) {
                float line_y = panel_y + 4.0f + i * (dg + 2.0f);
                draw_text(controls[i], dx, line_y, ds, legend_color);
            }
        }
    }

    void on_shutdown() override {}
};

int main() {
    PlatformerApp app;
    engine_run(app);
    return 0;
}
