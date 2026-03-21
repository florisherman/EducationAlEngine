#include "settings.h"
#include <fstream>
#include <string>
#include <iostream>

Settings settings;

static const char* SETTINGS_PATH = "settings.ini";

void load_settings() {
    std::ifstream file(SETTINGS_PATH);
    if (!file.is_open()) return;

    std::string line;
    while (std::getline(file, line)) {
        // Skip comments and section headers
        if (line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '[') continue;

        auto eq = line.find('=');
        if (eq == std::string::npos) continue;

        std::string key = line.substr(0, eq);
        std::string value = line.substr(eq + 1);

        if (key == "muted") settings.audio_muted = (value == "true");
    }
}

void save_settings() {
    std::ofstream file(SETTINGS_PATH);
    if (!file.is_open()) {
        std::cerr << "WARNING: Could not save settings.ini\n";
        return;
    }

    file << "[audio]\n";
    file << "muted=" << (settings.audio_muted ? "true" : "false") << "\n";
}
