#include "Radar.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <numbers>

namespace sound_radar {
namespace {

constexpr auto MergeWindow = std::chrono::milliseconds(350);
constexpr std::size_t MaxTrackedSounds = 256;
constexpr float Radians = std::numbers::pi_v<float> / 180;

float seconds(Clock::duration duration) {
    return std::chrono::duration<float>(duration).count();
}

bool sameSource(SoundSample const& a, SoundSample const& b) {
    if (a.category != b.category) return false;
    if (a.actorId && b.actorId) return a.actorId == b.actorId;
    return distanceSquared(a.position, b.position) <= 1;
}

} // namespace

float distanceSquared(Point3 a, Point3 b) {
    float x = a.x - b.x;
    float y = a.y - b.y;
    float z = a.z - b.z;
    return x * x + y * y + z * z;
}

void Radar::add(SoundSample const& sample, float fadeSeconds) {
    if (sample.category == Category::Ignore || !std::isfinite(distanceSquared({}, sample.position))) return;
    auto matching = std::find_if(sounds.rbegin(), sounds.rend(), [&](SoundSample const& current) {
        auto age = sample.time - current.time;
        return age >= Clock::duration::zero() && age <= MergeWindow && seconds(age) < fadeSeconds
            && sameSource(current, sample);
    });
    if (matching != sounds.rend()) {
        auto updated = sample;
        if (!updated.actorId) updated.actorId = matching->actorId;
        sounds.erase(std::prev(matching.base()));
        sounds.push_back(updated);
        return;
    }
    if (sounds.size() == MaxTrackedSounds) sounds.erase(sounds.begin());
    sounds.push_back(sample);
}

void Radar::clear() {
    sounds.clear();
}

std::vector<Indicator> Radar::indicators(
    CameraView const& camera, RadarSettings const& settings, float width, float height, Clock::time_point now
) {
    std::erase_if(sounds, [&](SoundSample const& sound) {
        return seconds(now - sound.time) >= settings.fadeSeconds;
    });
    std::vector<Indicator> result;
    if (!(settings.range > 0 && settings.fadeSeconds > 0 && settings.opacity > 0 && settings.scale > 0
          && settings.maxIndicators > 0 && width > 0 && height > 0)
        || !std::isfinite(camera.yawDegrees) || !std::isfinite(camera.pitchDegrees)) return result;

    float yaw = camera.yawDegrees * Radians;
    for (auto const& sound : sounds) {
        float distance = std::sqrt(distanceSquared(sound.position, camera.position));
        float age = seconds(now - sound.time);
        if (!(distance > 0.01f && distance <= settings.range && age >= 0)) continue;

        float x = sound.position.x - camera.position.x;
        float y = sound.position.y - camera.position.y;
        float z = sound.position.z - camera.position.z;
        float horizontal = std::hypot(x, z);
        float bearing = horizontal > 0.01f ? std::atan2(-x, z) - yaw : 0;
        float dx = std::sin(bearing);
        float dy = -std::cos(bearing);
        float elevation = std::atan2(y, horizontal) + camera.pitchDegrees * Radians;
        auto hint = Elevation::Level;
        if (y > 1 && elevation > 15 * Radians) hint = Elevation::Above;
        if (y < -1 && elevation < -15 * Radians) hint = Elevation::Below;
        if (horizontal <= 0.01f && y < 0) dy = 1;

        float proximity = 1 - distance / settings.range;
        float strength = 0.5f + 0.5f * proximity; // far sounds stay readable
        float size = std::min(12 * settings.scale * (0.65f + 0.35f * proximity), std::min(width, height) / 4);
        float alpha = settings.opacity * strength * (1 - age / settings.fadeSeconds);
        float halfWidth = width / 2;
        float halfHeight = height / 2;
        // Allow room outside the ring for the pulse, category badge and elevation arrow.
        float halfViewport = std::min(halfWidth, halfHeight);
        float ringPadding = (26 + 2.4f * settings.arcThickness) * settings.scale;
        float radius = std::min(settings.ringRadius * settings.scale, halfViewport - std::min(ringPadding, halfViewport * 0.75f));
        if (settings.style == Style::Edge) {
            float margin = size / 2 + 4 * settings.scale;
            float edgeX = dx == 0 ? std::numeric_limits<float>::infinity()
                                 : std::max(0.f, halfWidth - margin) / std::abs(dx);
            float edgeY = dy == 0 ? std::numeric_limits<float>::infinity()
                                 : std::max(0.f, halfHeight - margin) / std::abs(dy);
            radius = std::min(edgeX, edgeY);
        }
        result.push_back(
            {sound.category, hint, halfWidth + dx * radius, halfHeight + dy * radius, dx, dy, size, alpha, proximity, age}
        );
    }

    // When the HUD is crowded, retain the strongest markers and draw them on top.
    std::stable_sort(result.begin(), result.end(), [](Indicator const& a, Indicator const& b) {
        return a.opacity > b.opacity;
    });
    if (result.size() > settings.maxIndicators) result.resize(settings.maxIndicators);
    std::reverse(result.begin(), result.end());
    return result;
}

} // namespace sound_radar
