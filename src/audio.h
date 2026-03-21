#pragma once

#include "handles.h"

// ── Audio System ────────────────────────────────────────────────────
void init_audio();
void cleanup_audio();

SoundHandle load_sound(const char* path);
void play_sound(SoundHandle handle);
void play_sound_looping(SoundHandle handle);
void stop_sound(SoundHandle handle);
bool is_sound_playing(SoundHandle handle);

// ── Procedural Sound Generation ─────────────────────────────────────
SoundHandle generate_jump_sound();
SoundHandle generate_land_sound();
SoundHandle generate_coin_sound();
SoundHandle generate_background_music();
