#include "engine.h"
#include "audio.h"
#include "geometry.h"
#include "world.h"
#include "gltf_loader.h"
#include "ui.h"
#include "game_interface.h"
#include "dynamic_lib.h"
#include "file_watcher.h"
#include <chrono>

// ── Global World (engine-owned, game accesses via WorldAPI) ────────
static World game_world;
static EventBus game_events;

// ── Game library file name (platform-specific) ─────────────────────
#ifdef _WIN32
    static constexpr const char* GAME_LIB_NAME = "game.dll";
#elif __APPLE__
    static constexpr const char* GAME_LIB_NAME = "libgame.dylib";
#else
    static constexpr const char* GAME_LIB_NAME = "libgame.so";
#endif

// ── Build GameAPI (bridge engine functions to function pointers) ────
static GameAPI build_game_api() {
    GameAPI api{};

    api.submit_draw = [](MeshHandle mesh, MaterialHandle material, const glm::mat4& transform) {
        submit_draw(mesh, material, transform);
    };

    api.load_texture = [](const char* path) -> TextureHandle {
        return ::load_texture(path);
    };
    api.upload_texture = [](const unsigned char* pixels, uint32_t width, uint32_t height) -> TextureHandle {
        return ::upload_texture(pixels, width, height);
    };
    api.create_material = [](TextureHandle diffuse) -> MaterialHandle {
        return ::create_material(diffuse);
    };

    api.key_held = [](int key) -> bool {
        return ::key_held(key);
    };

    api.load_sound = [](const char* path) -> SoundHandle {
        return ::load_sound(path);
    };
    api.play_sound = [](SoundHandle handle) {
        ::play_sound(handle);
    };
    api.play_sound_looping = [](SoundHandle handle) {
        ::play_sound_looping(handle);
    };
    api.stop_sound = [](SoundHandle handle) {
        ::stop_sound(handle);
    };

    api.generate_jump_sound = []() -> SoundHandle { return ::generate_jump_sound(); };
    api.generate_land_sound = []() -> SoundHandle { return ::generate_land_sound(); };
    api.generate_coin_sound = []() -> SoundHandle { return ::generate_coin_sound(); };
    api.generate_background_music = []() -> SoundHandle { return ::generate_background_music(); };

    api.draw_text = [](const char* text, float x, float y, float scale, glm::vec4 color) {
        ::draw_text(text, x, y, scale, color);
    };
    api.draw_text_centered = [](const char* text, float center_x, float y, float scale, glm::vec4 color) {
        ::draw_text_centered(text, center_x, y, scale, color);
    };
    api.draw_rect = [](float x, float y, float width, float height, glm::vec4 color) {
        ::draw_rect(x, y, width, height, color);
    };

    api.load_glb_asset = [](const char* path) -> TileAsset {
        return ::load_glb_asset(path);
    };
    api.load_glb_tile = [](const char* path, glm::vec3 position, bool is_static) {
        ::load_glb_tile(path, game_world, position, is_static);
    };

    api.get_screen_width = []() -> float { return (float)g.sc_extent.width; };
    api.get_screen_height = []() -> float { return (float)g.sc_extent.height; };
    api.set_window_title = [](const char* title) {
        glfwSetWindowTitle(g.window, title);
    };

    api.camera_system = [](const glm::vec3& target, float dt) {
        ::camera_system(target, dt);
    };

    api.queue_deletion = [](std::function<void()> deleter) {
        ::queue_deletion(std::move(deleter));
    };

    return api;
}

// ── Build WorldAPI (bridge World/ECS to function pointers) ─────────
static WorldAPI build_world_api() {
    WorldAPI world_api{};

    world_api.create_entity = []() -> Entity {
        return game_world.entities.create();
    };
    world_api.destroy_entity = [](Entity entity) {
        game_world.destroy(entity);
    };

    world_api.add_transform = [](Entity entity, const Transform& transform) {
        game_world.transforms.add(entity, transform);
    };
    world_api.has_transform = [](Entity entity) -> bool {
        return game_world.transforms.has(entity);
    };
    world_api.get_transform = [](Entity entity) -> Transform& {
        return game_world.transforms.get(entity);
    };

    world_api.add_renderer = [](Entity entity, const MeshRenderer& renderer) {
        game_world.renderers.add(entity, renderer);
    };
    world_api.has_renderer = [](Entity entity) -> bool {
        return game_world.renderers.has(entity);
    };

    world_api.add_rigidbody = [](Entity entity, const RigidBody& body) {
        game_world.rigidbodies.add(entity, body);
    };
    world_api.has_rigidbody = [](Entity entity) -> bool {
        return game_world.rigidbodies.has(entity);
    };
    world_api.get_rigidbody = [](Entity entity) -> RigidBody& {
        return game_world.rigidbodies.get(entity);
    };

    world_api.add_collider = [](Entity entity, const BoxCollider& collider) {
        game_world.colliders.add(entity, collider);
    };
    world_api.has_collider = [](Entity entity) -> bool {
        return game_world.colliders.has(entity);
    };
    world_api.get_collider = [](Entity entity) -> BoxCollider& {
        return game_world.colliders.get(entity);
    };

    world_api.add_parallax = [](Entity entity, const ParallaxLayer& layer) {
        game_world.parallax_layers.add(entity, layer);
    };

    world_api.add_trigger = [](Entity entity, const TriggerVolume& trigger) {
        game_world.triggers.add(entity, trigger);
    };

    world_api.add_sine_animation = [](Entity entity, const SineAnimation& anim) {
        game_world.sine_animations.add(entity, anim);
    };

    // Systems
    world_api.save_prev_transforms = []() {
        ::save_prev_transforms(game_world);
    };
    world_api.physics_system = [](float dt) {
        ::physics_system(game_world, dt);
    };
    world_api.collision_system = []() {
        ::collision_system(game_world);
    };
    world_api.trigger_system = [](Entity player) {
        ::trigger_system(game_world, player, game_events);
    };
    world_api.sine_animation_system = [](float time) {
        ::sine_animation_system(game_world, time);
    };
    world_api.render_system = [](float alpha) {
        ::render_system(game_world, alpha);
    };

    // Events
    world_api.subscribe = [](EventType type, EventCallback callback) {
        game_events.subscribe(type, std::move(callback));
    };
    world_api.publish = [](const Event& event) {
        game_events.publish(event);
    };
    world_api.dispatch_events = []() {
        game_events.dispatch();
    };

    return world_api;
}

// ── Hot-Reload App (replaces PlatformerApp) ────────────────────────
struct HotReloadApp : App {
    GameLibrary  game_lib;
    FileWatcher  watcher;
    GameState    game_state;
    GameAPI      game_api;
    WorldAPI     world_api;

    int reload_count = 0;
    float last_reload_time_ms = 0.0f;

    void on_init() override {
        create_game_meshes();

        // Store shared mesh handles in game state
        game_state.platform_mesh = game_meshes.platform;
        game_state.billboard_mesh = game_meshes.billboard;

        // Build API tables
        game_api  = build_game_api();
        world_api = build_world_api();

        // Load game library
        if (!game_lib.load(GAME_LIB_NAME)) {
            std::cerr << "FATAL: Could not load game library: " << GAME_LIB_NAME << "\n";
            std::exit(1);
        }

        // Start watching for changes
        watcher.start(game_lib.source_path);

        // Initialize game
        game_lib.game_init(&game_state, &game_api, &world_api);
    }

    void on_update(float dt) override {
        // Check for hot-reload
        if (watcher.check(dt)) {
            auto start = std::chrono::high_resolution_clock::now();
            if (game_lib.reload()) {
                auto end = std::chrono::high_resolution_clock::now();
                last_reload_time_ms = std::chrono::duration<float, std::milli>(end - start).count();
                reload_count++;
                std::cout << "[HOT RELOAD] Success #" << reload_count
                          << " (" << last_reload_time_ms << "ms)\n";
            }
        }

        // Manual reload: F5
        if (key_held(GLFW_KEY_F5)) {
            auto start = std::chrono::high_resolution_clock::now();
            if (game_lib.reload()) {
                auto end = std::chrono::high_resolution_clock::now();
                last_reload_time_ms = std::chrono::duration<float, std::milli>(end - start).count();
                reload_count++;
                std::cout << "[HOT RELOAD] Manual reload #" << reload_count
                          << " (" << last_reload_time_ms << "ms)\n";
            }
        }

        // Full restart: Shift+F5
        if (key_held(GLFW_KEY_LEFT_SHIFT) && key_held(GLFW_KEY_F5)) {
            game_lib.game_shutdown(&game_state, &game_api, &world_api);
            game_state = GameState{};
            game_state.platform_mesh = game_meshes.platform;
            game_state.billboard_mesh = game_meshes.billboard;
            game_lib.game_init(&game_state, &game_api, &world_api);
            std::cout << "[HOT RELOAD] Full restart\n";
        }

        // Call game update
        if (game_lib.game_update)
            game_lib.game_update(&game_state, &game_api, &world_api, dt);
    }

    void on_render(float alpha) override {
        if (game_lib.game_render)
            game_lib.game_render(&game_state, &game_api, &world_api, alpha);
    }

    void on_shutdown() override {
        if (game_lib.game_shutdown)
            game_lib.game_shutdown(&game_state, &game_api, &world_api);
        game_lib.unload();
    }
};

int main() {
    HotReloadApp app;
    engine_run(app);
    return 0;
}
