#pragma once

#include <cstdint>

// ── Sound Handle ────────────────────────────────────────────────────
struct SoundHandle { uint32_t id = UINT32_MAX; };

// ── Audio System ────────────────────────────────────────────────────
void init_audio();
void cleanup_audio();

SoundHandle load_sound(const char* path);
void play_sound(SoundHandle handle);
void play_sound_looping(SoundHandle handle);
void stop_sound(SoundHandle handle);
void stop_all_sounds();
bool is_sound_playing(SoundHandle handle);

// ── Procedural Sound Generation ─────────────────────────────────────
SoundHandle generate_jump_sound();
SoundHandle generate_land_sound();
SoundHandle generate_coin_sound();
SoundHandle generate_background_music();
