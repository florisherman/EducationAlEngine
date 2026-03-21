#pragma once

// ── Game Settings (loaded from settings.ini) ────────────────────────
struct Settings {
    bool audio_muted = false;
};

void load_settings();
void save_settings();

extern Settings settings;
