#include "Config.h"

#include <ll/api/Config.h>
#include <ll/api/mod/NativeMod.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <fstream>
#include <limits>

namespace sound_radar {
namespace {

using Json = nlohmann::ordered_json;

constexpr std::array ColorFields{
    &Config::hostileColor, &Config::neutralColor, &Config::passiveColor, &Config::playersColor,
    &Config::explosionColor, &Config::projectileColor, &Config::blockColor, &Config::footstepColor,
    &Config::ambientColor, &Config::otherColor,
};
static_assert(ColorFields.size() == MarkerColors{}.size());

bool parseColor(std::string const& text, std::uint32_t& rgb) {
    if (text.size() != 7 || text.front() != '#') return false;
    auto end = text.data() + text.size();
    auto [ptr, error] = std::from_chars(text.data() + 1, end, rgb, 16);
    return error == std::errc{} && ptr == end;
}

bool readField(Json const& data, std::string_view key, Json& value) {
    auto field = data.find(key);
    if (field == data.end()) return false;
    if (field->type() != value.type() && !(field->is_number() && value.is_number())) return false;
    if (value.is_number_integer()) {
        if (field->is_number_float()) {
            // Accept integral floats such as 121.0, which are valid JSON for an integer setting.
            auto number = field->get<double>();
            if (!std::isfinite(number) || std::trunc(number) != number || number < std::numeric_limits<int>::min()
                || number > std::numeric_limits<int>::max()) return false;
            value = static_cast<std::int64_t>(number);
            return true;
        }
        if (field->is_number_unsigned()) {
            if (field->get<std::uint64_t>() > std::numeric_limits<int>::max()) return false;
        } else {
            auto number = field->get<std::int64_t>();
            if (number < std::numeric_limits<int>::min() || number > std::numeric_limits<int>::max()) return false;
        }
    }
    value = *field;
    return true;
}

bool writeFileAtomic(std::filesystem::path const& path, std::string_view content) {
    std::error_code error;
    if (auto parent = path.parent_path(); !parent.empty()) {
        std::filesystem::create_directories(parent, error);
        if (error) return false;
    }
    auto temp = path;
    temp += ".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
        out.flush();
        if (!out) {
            out.close();
            std::filesystem::remove(temp, error);
            return false;
        }
    }
    std::filesystem::rename(temp, path, error);
    if (error) {
        std::error_code removeError;
        std::filesystem::remove(temp, removeError);
        return false;
    }
    return true;
}

} // namespace

bool Config::shows(Category category) const {
    switch (category) {
    case Category::Hostile: return hostile;
    case Category::Neutral: return neutral;
    case Category::Passive: return passive;
    case Category::Player: return players;
    case Category::Explosion: return explosion;
    case Category::Projectile: return projectile;
    case Category::Block: return block;
    case Category::Footstep: return footstep;
    case Category::Ambient: return ambient;
    case Category::Other: return other;
    case Category::Ignore: return false;
    }
    return false;
}

RadarSettings Config::radarSettings() const {
    RadarSettings settings;
    settings.range = range;
    settings.maxIndicators = static_cast<std::size_t>(maxIndicators);
    settings.fadeSeconds = fadeSeconds;
    settings.style = style == "edge" ? Style::Edge : style == "subtitle" ? Style::Subtitle : Style::Ring;
    settings.scale = scale;
    settings.opacity = opacity;
    settings.ringRadius = ringRadius;
    settings.arcThickness = arcThickness;
    settings.subtitleSeconds = subtitleSeconds;
    settings.subtitleBackground = subtitleBackground;
    return settings;
}

std::string Config::defaultColor(Category category) {
    return std::format("#{:06X}", categoryColor(category) & 0xFFFFFFu);
}

MarkerColors Config::markerColors() const {
    MarkerColors colors{};
    for (std::size_t index = 0; index < colors.size(); ++index) {
        std::uint32_t rgb = 0;
        auto fallback = categoryColor(static_cast<Category>(index));
        colors[index] = parseColor(this->*ColorFields[index], rgb) ? (fallback & 0xFF000000u) | rgb : fallback;
    }
    return colors;
}

std::optional<Config> loadConfig(ll::mod::NativeMod& mod, std::filesystem::path const& path) {
    Config defaults;
    try {
        std::error_code error;
        bool exists = std::filesystem::exists(path, error);
        if (error) {
            mod.getLogger().warn("Could not inspect JavaSubtitles config: {}", error.message());
            return std::nullopt;
        }
        if (!exists) {
            auto initial = ll::reflection::serialize<Json>(defaults).value().dump(4);
            if (!writeFileAtomic(path, initial)) mod.getLogger().warn("Could not create JavaSubtitles config");
            return defaults;
        }
        Json data;
        {
            // Close the file before a migration save: Windows cannot replace a file that is still open.
            std::ifstream stream(path);
            if (!stream) {
                mod.getLogger().warn("Could not open JavaSubtitles config.");
                return std::nullopt;
            }
            data = Json::parse(stream, nullptr, false, true);
        }
        if (!data.is_object()) {
            mod.getLogger().warn("Could not read JavaSubtitles config.");
            return std::nullopt;
        }

        // LeviLamina's deserializer requires every field even when the stored version matches.
        auto merged = ll::reflection::serialize<Json>(defaults).value();
        bool needsSave = false;
        for (auto& [key, value] : merged.items()) {
            if (key == "version") continue;
            if (readField(data, key, value)) continue;
            if (key == "players" && !data.contains(key)) readField(data, "player", value);
            needsSave = true;
        }
        Json version = defaults.version;
        bool hasVersion = readField(data, "version", version);
        auto storedVersion = data.find("version");
        bool futureVersion = (hasVersion && version.get<int>() > defaults.version)
            || (storedVersion != data.end() && storedVersion->is_number_unsigned()
                && storedVersion->get<std::uint64_t>() > static_cast<std::uint64_t>(defaults.version));
        needsSave |= !hasVersion || version != defaults.version;
        Config config;
        ll::reflection::deserialize(config, merged).value();

        auto clampFloat = [](float value, float low, float high, float fallback) {
            return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
        };
        config.range = clampFloat(config.range, 1, 128, defaults.range);
        config.maxIndicators = std::clamp(config.maxIndicators, 1, 64);
        config.fadeSeconds = clampFloat(config.fadeSeconds, 0.1f, 10, defaults.fadeSeconds);
        config.subtitleSeconds = clampFloat(config.subtitleSeconds, 0.5f, 10, defaults.subtitleSeconds);
        config.subtitleBackground = clampFloat(config.subtitleBackground, 0, 1, defaults.subtitleBackground);
        config.scale = clampFloat(config.scale, 0.5f, 3, defaults.scale);
        config.opacity = clampFloat(config.opacity, 0, 1, defaults.opacity);
        config.ringRadius = clampFloat(config.ringRadius, 12, 120, defaults.ringRadius);
        config.arcThickness = clampFloat(config.arcThickness, 0.5f, 3, defaults.arcThickness);
        for (auto field : ColorFields) {
            std::uint32_t rgb = 0;
            if (!parseColor(config.*field, rgb)) config.*field = defaults.*field;
        }
        if (config.style != "edge" && config.style != "subtitle") config.style = defaults.style;
        if (config.hotkey < 1 || config.hotkey > 254) config.hotkey = defaults.hotkey;

        auto normalized = ll::reflection::serialize<Json>(config).value();
        if (!futureVersion && (needsSave || normalized != merged)) {
            // Keep settings unknown to this build when supplementing known fields.
            data.update(normalized);
            if (!writeFileAtomic(path, data.dump(4))) {
                mod.getLogger().warn("Could not save migrated JavaSubtitles config");
            }
        }
        return config;
    } catch (std::exception const& error) {
        mod.getLogger().warn("Could not load JavaSubtitles config: {}", error.what());
        return std::nullopt;
    }
}

} // namespace sound_radar
