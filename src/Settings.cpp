#include "Settings.h"

#include "SKSEMCP/SKSEMenuFramework.hpp"
#include "rapidjson/document.h"
#include "rapidjson/prettywriter.h"
#include "rapidjson/stringbuffer.h"

#include <fstream>
#include <sstream>

namespace ImGui = ImGuiMCP;

namespace {
    constexpr const char* kModDirectory = "Data/Viny Mods/Free Fall";
    constexpr const char* kSettingsPath = "Data/Viny Mods/Free Fall/Settings.json";
    constexpr const char* kLanguagePath = "Data/Viny Mods/Free Fall/Language.json";
    constexpr float kMinimumFallTime = 0.0F;
    constexpr float kMaximumFallTime = 30.0F;

    FreeFall::Settings::Config config;
    std::unordered_map<std::string, std::string> language;

    bool RenderFloatSliderWithInput(const char* label, float* value, float minimum, float maximum)
    {
        bool changed = false;
        ImGui::PushID(label);

        ImGui::SetNextItemWidth(200.0F);
        if (ImGui::SliderFloat("##slider", value, minimum, maximum, "%.2f")) {
            changed = true;
        }

        ImGui::SameLine();
        ImGui::SetNextItemWidth(160.0F);
        if (ImGui::InputFloat(label, value, 0.05F, 0.5F, "%.2f")) {
            changed = true;
        }

        const float clamped = std::clamp(
            std::isfinite(*value) ? *value : FreeFall::Settings::Config{}.fallTimeSeconds,
            minimum,
            maximum);
        if (*value != clamped) {
            *value = clamped;
            changed = true;
        }

        ImGui::PopID();
        return changed;
    }

    void FlattenLanguageObject(
        const rapidjson::Value& object,
        const std::string& prefix)
    {
        for (auto member = object.MemberBegin(); member != object.MemberEnd(); ++member) {
            const std::string key = prefix.empty() ?
                member->name.GetString() :
                prefix + "." + member->name.GetString();

            if (member->value.IsString()) {
                language[key] = member->value.GetString();
            } else if (member->value.IsObject()) {
                FlattenLanguageObject(member->value, key);
            }
        }
    }
}

FreeFall::Settings::Config& FreeFall::Settings::Get()
{
    return config;
}

bool FreeFall::Settings::IsEnabled()
{
    return config.enabled;
}

float FreeFall::Settings::GetFallTimeSeconds()
{
    return config.fallTimeSeconds;
}

void FreeFall::Settings::Clamp()
{
    if (!std::isfinite(config.fallTimeSeconds)) {
        config.fallTimeSeconds = Config{}.fallTimeSeconds;
    }
    config.fallTimeSeconds = std::clamp(
        config.fallTimeSeconds,
        kMinimumFallTime,
        kMaximumFallTime);
}

void FreeFall::Settings::Load()
{
    std::ifstream file(kSettingsPath, std::ios::binary);
    if (!file.is_open()) {
        Clamp();
        logger::info("Free Fall settings not found; using defaults.");
        return;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string json = buffer.str();
    if (json.size() >= 3 &&
        static_cast<unsigned char>(json[0]) == 0xEF &&
        static_cast<unsigned char>(json[1]) == 0xBB &&
        static_cast<unsigned char>(json[2]) == 0xBF) {
        json.erase(0, 3);
    }

    rapidjson::Document document;
    document.Parse(json.c_str());
    if (document.HasParseError() || !document.IsObject()) {
        logger::error("Could not parse '{}'; keeping current/default settings.", kSettingsPath);
        Clamp();
        return;
    }

    if (document.HasMember("enabled") && document["enabled"].IsBool()) {
        config.enabled = document["enabled"].GetBool();
    }
    if (document.HasMember("fallTimeSeconds") && document["fallTimeSeconds"].IsNumber()) {
        config.fallTimeSeconds = document["fallTimeSeconds"].GetFloat();
    }
    Clamp();

    logger::info(
        "Loaded Free Fall settings: enabled={}, fallTimeSeconds={:.2f}.",
        config.enabled,
        config.fallTimeSeconds);
}

void FreeFall::Settings::Save()
{
    Clamp();
    std::error_code error;
    std::filesystem::create_directories(kModDirectory, error);
    if (error) {
        logger::error("Could not create Free Fall settings directory: {}.", error.message());
        return;
    }

    rapidjson::Document document;
    document.SetObject();
    auto& allocator = document.GetAllocator();
    document.AddMember("enabled", config.enabled, allocator);
    document.AddMember("fallTimeSeconds", config.fallTimeSeconds, allocator);

    rapidjson::StringBuffer buffer;
    rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(buffer);
    document.Accept(writer);

    std::ofstream file(kSettingsPath, std::ios::binary | std::ios::trunc);
    if (!file.is_open()) {
        logger::error("Could not open '{}' for writing.", kSettingsPath);
        return;
    }
    file << buffer.GetString();
}

void FreeFall::Settings::LoadLanguage()
{
    language.clear();
    std::ifstream file(kLanguagePath, std::ios::binary);
    if (!file.is_open()) {
        logger::info("Free Fall language file not found; using English fallbacks.");
        return;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string json = buffer.str();
    if (json.size() >= 3 &&
        static_cast<unsigned char>(json[0]) == 0xEF &&
        static_cast<unsigned char>(json[1]) == 0xBB &&
        static_cast<unsigned char>(json[2]) == 0xBF) {
        json.erase(0, 3);
    }

    rapidjson::Document document;
    document.Parse(json.c_str());
    if (document.HasParseError() || !document.IsObject()) {
        logger::error("Could not parse '{}'; using English fallbacks.", kLanguagePath);
        return;
    }
    FlattenLanguageObject(document, {});
}

const char* FreeFall::Settings::GetLoc(std::string_view key, const char* fallback)
{
    const auto found = language.find(std::string(key));
    return found != language.end() ? found->second.c_str() : fallback;
}

void FreeFall::Settings::RenderMenu()
{
    bool changed = false;
    if (ImGui::Checkbox(GetLoc("menu.enabled", "Enable Free Fall"), &config.enabled)) {
        changed = true;
    }

    if (config.enabled) {
        ImGui::Separator();
        if (RenderFloatSliderWithInput(
                GetLoc("menu.fall_time", "Fall time before ragdoll (seconds)"),
                &config.fallTimeSeconds,
                kMinimumFallTime,
                kMaximumFallTime)) {
            changed = true;
        }
        ImGui::TextWrapped(
            "%s",
            GetLoc(
                "menu.fall_time_help",
                "Only continuous downward movement after JumpFall counts toward this time."));
    }

    Clamp();
    if (changed) {
        Save();
    }
}

void FreeFall::Settings::RegisterMenu()
{
    if (!SKSEMenuFramework::IsInstalled()) {
        logger::info("SKSE Menu Framework is not installed; Free Fall will use JSON/default settings.");
        return;
    }

    LoadLanguage();
    Load();
    SKSEMenuFramework::SetSection(GetLoc("menu.section", "Free Fall"));
    SKSEMenuFramework::AddSectionItem(GetLoc("menu.settings", "Settings"), RenderMenu);
    logger::info("Free Fall SKSE menu registered.");
}
