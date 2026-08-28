#pragma once

namespace FreeFall::Settings {
    struct Config {
        bool enabled{ true };
        float fallTimeSeconds{ 1.5F };
    };

    Config& Get();
    bool IsEnabled();
    float GetFallTimeSeconds();

    void Clamp();
    void Load();
    void Save();
    void LoadLanguage();
    const char* GetLoc(std::string_view key, const char* fallback);
    void RegisterMenu();
    void RenderMenu();
}
