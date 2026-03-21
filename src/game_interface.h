#pragma once

// ── Game ↔ Engine Interface ─────────────────────────────────────────
// This header is the ONLY thing the game library includes from the engine.
// Game code MUST NOT include engine.h, vulkan.h, or any Vulkan types.

#include "handles.h"      // MeshHandle, TextureHandle, MaterialHandle, SoundHandle, TileAsset
#include "ecs.h"          // Entity, NULL_ENTITY
#include "components.h"   // Transform, MeshRenderer, RigidBody, BoxCollider, etc.
#include "events.h"       // EventType, Event, EventCallback

#include <glm/glm.hpp>
#include <functional>
#include <vector>

// ── Game API (engine services exposed to game code) ────────────────
// The engine fills this struct and passes it to the game library.
// Game code calls engine services ONLY through these function pointers.
struct GameAPI {
    // Rendering
    void (*submit_draw)(MeshHandle mesh, MaterialHandle material, const glm::mat4& transform);

    // Resources
    TextureHandle  (*load_texture)(const char* path);
    TextureHandle  (*upload_texture)(const unsigned char* pixels, uint32_t width, uint32_t height);
    MaterialHandle (*create_material)(TextureHandle diffuse);

    // Input
    bool (*key_held)(int key);

    // Audio
    SoundHandle (*load_sound)(const char* path);
    void        (*play_sound)(SoundHandle handle);
    void        (*play_sound_looping)(SoundHandle handle);
    void        (*stop_sound)(SoundHandle handle);

    // Procedural sounds
    SoundHandle (*generate_jump_sound)();
    SoundHandle (*generate_land_sound)();
    SoundHandle (*generate_coin_sound)();
    SoundHandle (*generate_background_music)();

    // UI
    void (*draw_text)(const char* text, float x, float y, float scale,
                      glm::vec4 color);
    void (*draw_text_centered)(const char* text, float center_x, float y, float scale,
                               glm::vec4 color);
    void (*draw_rect)(float x, float y, float width, float height, glm::vec4 color);

    // Asset loading
    TileAsset (*load_glb_asset)(const char* path);
    void      (*load_glb_tile)(const char* path, glm::vec3 position, bool is_static);

    // Window info
    float (*get_screen_width)();
    float (*get_screen_height)();
    void  (*set_window_title)(const char* title);

    // Camera
    void (*camera_system)(const glm::vec3& target, float dt);

    // Deletion queue (for deferred GPU resource cleanup)
    void (*queue_deletion)(std::function<void()> deleter);
};

// ── World API (ECS operations exposed to game code) ────────────────
// The engine owns the World. Game code accesses it through this interface.
struct WorldAPI {
    // Entity management
    Entity (*create_entity)();
    void   (*destroy_entity)(Entity entity);

    // Transform
    void       (*add_transform)(Entity entity, const Transform& transform);
    bool       (*has_transform)(Entity entity);
    Transform& (*get_transform)(Entity entity);

    // MeshRenderer
    void (*add_renderer)(Entity entity, const MeshRenderer& renderer);
    bool (*has_renderer)(Entity entity);

    // RigidBody
    void       (*add_rigidbody)(Entity entity, const RigidBody& body);
    bool       (*has_rigidbody)(Entity entity);
    RigidBody& (*get_rigidbody)(Entity entity);

    // BoxCollider
    void         (*add_collider)(Entity entity, const BoxCollider& collider);
    bool         (*has_collider)(Entity entity);
    BoxCollider& (*get_collider)(Entity entity);

    // ParallaxLayer
    void (*add_parallax)(Entity entity, const ParallaxLayer& layer);

    // TriggerVolume
    void (*add_trigger)(Entity entity, const TriggerVolume& trigger);

    // SineAnimation
    void (*add_sine_animation)(Entity entity, const SineAnimation& anim);

    // Systems (called by game code during update)
    void (*save_prev_transforms)();
    void (*physics_system)(float dt);
    void (*collision_system)();
    void (*trigger_system)(Entity player);
    void (*sine_animation_system)(float time);
    void (*render_system)(float alpha);

    // Event bus
    void (*subscribe)(EventType type, EventCallback callback);
    void (*publish)(const Event& event);
    void (*dispatch_events)();
};

// ── Game State (owned by engine, passed to game) ───────────────────
// All mutable game data lives here. Survives hot-reload because the
// engine heap-allocates it and only refreshes code pointers.
struct GameState {
    uint32_t version = 1;  // bump when struct layout changes

    // Player
    Entity    player        = NULL_ENTITY;
    glm::vec3 spawn_position = {0.0f, 1.5f, 0.0f};

    // Scoring
    int score       = 0;
    int total_coins = 0;
    int lives       = 3;

    // Coins
    std::vector<Entity>    coins;
    std::vector<glm::vec3> coin_spawn_positions;

    // Game state machine
    enum class Screen { Menu, Playing, Paused, GameOver };
    Screen screen = Screen::Menu;

    // Timers
    float title_time       = 0.0f;
    float elapsed_time     = 0.0f;
    bool  timer_paused     = false;
    bool  space_was_pressed = false;
    bool  pause_was_pressed = false;
    bool  was_grounded     = false;

    // HUD animation
    float coin_pulse_timer  = 0.0f;
    float lives_flash_timer = 0.0f;

    // Shared assets (loaded once)
    TileAsset  star_asset;
    MeshHandle platform_mesh;
    MeshHandle billboard_mesh;

    // Sounds
    SoundHandle jump_sound;
    SoundHandle land_sound;
    SoundHandle coin_sound;
    SoundHandle music;

    // Initialization flag
    bool initialized = false;
};

// ── Game Library Exports (C linkage for dlsym) ─────────────────────
// The game shared library must export exactly these 4 functions.

#ifdef _WIN32
    #define GAME_EXPORT extern "C" __declspec(dllexport)
#else
    #define GAME_EXPORT extern "C" __attribute__((visibility("default")))
#endif

// Called once on first load, or on full restart
using GameInitFn     = void (*)(GameState* state, const GameAPI* api, const WorldAPI* world);
// Called every fixed timestep
using GameUpdateFn   = void (*)(GameState* state, const GameAPI* api, const WorldAPI* world, float dt);
// Called every frame for rendering
using GameRenderFn   = void (*)(GameState* state, const GameAPI* api, const WorldAPI* world, float alpha);
// Called on shutdown
using GameShutdownFn = void (*)(GameState* state, const GameAPI* api, const WorldAPI* world);
