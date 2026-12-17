#pragma once

#include "core/Radar.h"

#include <array>
#include <filesystem>
#include <optional>
#include <string>

namespace ll::mod {
class NativeMod;
}

namespace sound_radar {

using MarkerColors = std::array<std::uint32_t, static_cast<std::size_t>(Category::Ignore)>;

struct Config {
    int version = 1;
    bool enabled = true;
    bool hostile = true;
    bool neutral = true;
    bool passive = true;
    bool players = true;
    bool explosion = true;
    bool projectile = true;
    bool block = true;
    bool footstep = true;
    bool ambient = true;
    bool hideRain = true; // rain falls everywhere around the player, so it is hidden by default
    bool other = true;
    float range = RadarSettings{}.range;
    int maxIndicators = static_cast<int>(RadarSettings{}.maxIndicators);
    float fadeSeconds = RadarSettings{}.fadeSeconds;
    float subtitleSeconds = RadarSettings{}.subtitleSeconds;
    float subtitleBackground = RadarSettings{}.subtitleBackground;
    std::string style = "subtitle";
    float scale = RadarSettings{}.scale;
    float opacity = RadarSettings{}.opacity;
    float ringRadius = RadarSettings{}.ringRadius;
    float arcThickness = RadarSettings{}.arcThickness;
    std::string hostileColor = defaultColor(Category::Hostile);
    std::string neutralColor = defaultColor(Category::Neutral);
    std::string passiveColor = defaultColor(Category::Passive);
    std::string playersColor = defaultColor(Category::Player);
    std::string explosionColor = defaultColor(Category::Explosion);
    std::string projectileColor = defaultColor(Category::Projectile);
    std::string blockColor = defaultColor(Category::Block);
    std::string footstepColor = defaultColor(Category::Footstep);
    std::string ambientColor = defaultColor(Category::Ambient);
    std::string otherColor = defaultColor(Category::Other);
    int hotkey = 121; // Windows virtual-key code for F10.
    bool debug = false; // log captured sounds near the player to the console

    bool shows(Category category) const;
    RadarSettings radarSettings() const;
    MarkerColors markerColors() const;

private:
    static std::string defaultColor(Category category);
};

std::optional<Config> loadConfig(ll::mod::NativeMod& mod, std::filesystem::path const& path);

} // namespace sound_radar
