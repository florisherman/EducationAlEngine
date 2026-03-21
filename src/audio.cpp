#include "audio.h"
#include "settings.h"
#include "../third_party/miniaudio.h"
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>

static ma_engine audio_engine;
static bool engine_initialized = false;

struct LoadedSound {
    ma_sound sound;
    bool     loaded = false;
};

// Use unique_ptr for stable addresses — ma_sound has internal pointers
static std::vector<std::unique_ptr<LoadedSound>> sounds;

// ── Init / Cleanup ──────────────────────────────────────────────────
void init_audio() {
    ma_engine_config config = ma_engine_config_init();
    if (ma_engine_init(&config, &audio_engine) != MA_SUCCESS) {
        std::cerr << "WARNING: Failed to initialize audio engine\n";
        return;
    }
    engine_initialized = true;
}

void cleanup_audio() {
    for (auto& loaded_sound : sounds) {
        if (loaded_sound && loaded_sound->loaded)
            ma_sound_uninit(&loaded_sound->sound);
    }
    sounds.clear();

    if (engine_initialized) {
        ma_engine_uninit(&audio_engine);
        engine_initialized = false;
    }
}

// ── Load Sound ──────────────────────────────────────────────────────
SoundHandle load_sound(const char* path) {
    if (!engine_initialized) return {};

    auto loaded_sound = std::make_unique<LoadedSound>();
    if (ma_sound_init_from_file(&audio_engine, path, 0, nullptr, nullptr, &loaded_sound->sound) != MA_SUCCESS) {
        std::cerr << "WARNING: Failed to load sound: " << path << "\n";
        return {};
    }
    loaded_sound->loaded = true;

    SoundHandle handle;
    handle.id = (uint32_t)sounds.size();
    sounds.push_back(std::move(loaded_sound));
    return handle;
}

// ── Playback ────────────────────────────────────────────────────────
static LoadedSound* get_sound(SoundHandle handle) {
    if (handle.id >= sounds.size() || !sounds[handle.id] || !sounds[handle.id]->loaded) return nullptr;
    return sounds[handle.id].get();
}

void play_sound(SoundHandle handle) {
    if (settings.audio_muted) return;
    auto* sound = get_sound(handle);
    if (!sound) return;
    ma_sound_seek_to_pcm_frame(&sound->sound, 0);
    ma_sound_set_looping(&sound->sound, MA_FALSE);
    ma_sound_start(&sound->sound);
}

void play_sound_looping(SoundHandle handle) {
    if (settings.audio_muted) return;
    auto* sound = get_sound(handle);
    if (!sound) return;
    ma_sound_set_looping(&sound->sound, MA_TRUE);
    ma_sound_start(&sound->sound);
}

void stop_sound(SoundHandle handle) {
    auto* sound = get_sound(handle);
    if (!sound) return;
    ma_sound_stop(&sound->sound);
}

void stop_all_sounds() {
    for (auto& loaded_sound : sounds) {
        if (loaded_sound && loaded_sound->loaded)
            ma_sound_stop(&loaded_sound->sound);
    }
}

bool is_sound_playing(SoundHandle handle) {
    auto* sound = get_sound(handle);
    if (!sound) return false;
    return ma_sound_is_playing(&sound->sound);
}

// ── WAV File Writing ────────────────────────────────────────────────
static void write_wav(const char* path, const std::vector<int16_t>& samples, uint32_t sample_rate) {
    uint32_t data_size = (uint32_t)(samples.size() * sizeof(int16_t));
    uint32_t file_size = 36 + data_size;

    std::ofstream file(path, std::ios::binary);
    file.write("RIFF", 4);
    file.write(reinterpret_cast<const char*>(&file_size), 4);
    file.write("WAVE", 4);

    // fmt chunk
    file.write("fmt ", 4);
    uint32_t fmt_size = 16;
    uint16_t audio_format = 1;  // PCM
    uint16_t channels = 1;
    uint32_t byte_rate = sample_rate * sizeof(int16_t);
    uint16_t block_align = sizeof(int16_t);
    uint16_t bits_per_sample = 16;

    file.write(reinterpret_cast<const char*>(&fmt_size), 4);
    file.write(reinterpret_cast<const char*>(&audio_format), 2);
    file.write(reinterpret_cast<const char*>(&channels), 2);
    file.write(reinterpret_cast<const char*>(&sample_rate), 4);
    file.write(reinterpret_cast<const char*>(&byte_rate), 4);
    file.write(reinterpret_cast<const char*>(&block_align), 2);
    file.write(reinterpret_cast<const char*>(&bits_per_sample), 2);

    // data chunk
    file.write("data", 4);
    file.write(reinterpret_cast<const char*>(&data_size), 4);
    file.write(reinterpret_cast<const char*>(samples.data()), data_size);
}

// ── Procedural Sound Generation ─────────────────────────────────────
static constexpr uint32_t SAMPLE_RATE = 44100;
static constexpr float PI = 3.14159265f;

SoundHandle generate_jump_sound() {
    // Rising pitch sweep (0.15s)
    uint32_t sample_count = (uint32_t)(SAMPLE_RATE * 0.15f);
    std::vector<int16_t> samples(sample_count);
    for (uint32_t i = 0; i < sample_count; ++i) {
        float time = (float)i / SAMPLE_RATE;
        float progress = (float)i / sample_count;
        float frequency = 300.0f + 400.0f * progress;  // 300 → 700 Hz
        float envelope = 1.0f - progress;               // fade out
        float sample = std::sin(2.0f * PI * frequency * time) * envelope * 0.4f;
        samples[i] = (int16_t)(sample * 32767.0f);
    }
    write_wav("sounds/jump.wav", samples, SAMPLE_RATE);
    return load_sound("sounds/jump.wav");
}

SoundHandle generate_land_sound() {
    // Short low thud (0.1s)
    uint32_t sample_count = (uint32_t)(SAMPLE_RATE * 0.1f);
    std::vector<int16_t> samples(sample_count);
    for (uint32_t i = 0; i < sample_count; ++i) {
        float time = (float)i / SAMPLE_RATE;
        float progress = (float)i / sample_count;
        float frequency = 150.0f - 80.0f * progress;  // 150 → 70 Hz (falling)
        float envelope = (1.0f - progress) * (1.0f - progress);  // fast decay
        float sample = std::sin(2.0f * PI * frequency * time) * envelope * 0.5f;
        samples[i] = (int16_t)(sample * 32767.0f);
    }
    write_wav("sounds/land.wav", samples, SAMPLE_RATE);
    return load_sound("sounds/land.wav");
}

SoundHandle generate_coin_sound() {
    // Two-tone chime (0.2s)
    uint32_t sample_count = (uint32_t)(SAMPLE_RATE * 0.2f);
    std::vector<int16_t> samples(sample_count);
    uint32_t half = sample_count / 2;
    for (uint32_t i = 0; i < sample_count; ++i) {
        float time = (float)i / SAMPLE_RATE;
        float frequency = (i < half) ? 800.0f : 1200.0f;  // low then high
        float local_progress = (i < half) ? (float)i / half : (float)(i - half) / half;
        float envelope = 1.0f - local_progress * 0.5f;     // gentle decay
        float sample = std::sin(2.0f * PI * frequency * time) * envelope * 0.3f;
        samples[i] = (int16_t)(sample * 32767.0f);
    }
    write_wav("sounds/coin.wav", samples, SAMPLE_RATE);
    return load_sound("sounds/coin.wav");
}

SoundHandle generate_background_music() {
    // Mellow ambient loop (~8 seconds, loopable)
    float duration = 8.0f;
    uint32_t sample_count = (uint32_t)(SAMPLE_RATE * duration);
    std::vector<int16_t> samples(sample_count);

    // Simple pentatonic melody notes (Hz) — pleasant and non-intrusive
    float melody_notes[] = {262.0f, 294.0f, 330.0f, 392.0f, 440.0f, 392.0f, 330.0f, 294.0f};
    uint32_t note_count = 8;
    uint32_t samples_per_note = sample_count / note_count;

    for (uint32_t i = 0; i < sample_count; ++i) {
        float time = (float)i / SAMPLE_RATE;

        // Pad: soft low drone chord
        float pad = std::sin(2.0f * PI * 131.0f * time) * 0.08f   // C3
                  + std::sin(2.0f * PI * 196.0f * time) * 0.06f   // G3
                  + std::sin(2.0f * PI * 165.0f * time) * 0.05f;  // E3

        // Melody: gentle sine plucks
        uint32_t note_index = (i / samples_per_note) % note_count;
        float note_progress = (float)(i % samples_per_note) / samples_per_note;
        float melody_envelope = (1.0f - note_progress) * (1.0f - note_progress);  // fast decay
        float melody = std::sin(2.0f * PI * melody_notes[note_index] * time) * melody_envelope * 0.1f;

        // Fade in/out at loop boundaries for seamless looping
        float loop_fade = 1.0f;
        float fade_samples = SAMPLE_RATE * 0.3f;
        if (i < (uint32_t)fade_samples) loop_fade = (float)i / fade_samples;
        if (i > sample_count - (uint32_t)fade_samples) loop_fade = (float)(sample_count - i) / fade_samples;

        float sample = (pad + melody) * loop_fade;
        samples[i] = (int16_t)(sample * 32767.0f);
    }
    write_wav("sounds/music.wav", samples, SAMPLE_RATE);
    return load_sound("sounds/music.wav");
}
