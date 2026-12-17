#include "Subtitles.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace sound_radar {
namespace {

constexpr float Radians = std::numbers::pi_v<float> / 180;

float seconds(Clock::duration duration) {
    return std::chrono::duration<float>(duration).count();
}

bool sameLocation(Point3 a, Point3 b) {
    return distanceSquared(a, b) <= 0.0001f;
}

} // namespace

void SubtitleOverlay::add(SoundSample const& sample, RadarSettings const&) {
    if (sample.category == Category::Ignore || sample.caption.empty()) return;
    if (!std::isfinite(distanceSquared({}, sample.position))) return;
    for (auto& entry : entries) {
        if (entry.caption != sample.caption) continue;
        std::erase_if(entry.plays, [&](PlayedAt const& play) { return sameLocation(play.position, sample.position); });
        entry.plays.push_back({sample.position, sample.time});
        return;
    }
    entries.push_back({sample.caption, {{sample.position, sample.time}}});
}

void SubtitleOverlay::clear() {
    entries.clear();
}

std::vector<SubtitleLine> SubtitleOverlay::lines(
    CameraView const& camera, RadarSettings const& settings, float width, float height, Clock::time_point now
) {
    std::vector<SubtitleLine> result;
    const float displaySeconds = settings.subtitleSeconds;
    if (!(settings.range > 0 && displaySeconds > 0 && settings.opacity > 0 && settings.scale > 0
          && settings.maxIndicators > 0 && width > 0 && height > 0)
        || !std::isfinite(camera.yawDegrees) || !std::isfinite(camera.pitchDegrees)) return result;

    const float rangeSquared = settings.range * settings.range;
    const float yaw = camera.yawDegrees * Radians;
    const float pitch = camera.pitchDegrees * Radians;
    const float cosPitch = std::cos(pitch);
    // Minecraft yaw 0 looks along +Z; screen right is -X. Matches Radar's bearing convention.
    const float forwardX = -std::sin(yaw) * cosPitch;
    const float forwardY = -std::sin(pitch);
    const float forwardZ = std::cos(yaw) * cosPitch;
    const float rightX = -std::cos(yaw);
    const float rightZ = -std::sin(yaw);

    for (auto it = entries.begin(); it != entries.end();) {
        auto& plays = it->plays;
        std::erase_if(plays, [&](PlayedAt const& play) {
            auto age = seconds(now - play.time);
            return age < -0.25f || age >= displaySeconds;
        });
        if (plays.empty()) {
            it = entries.erase(it);
            continue;
        }

        // Java's getBestSubtitleCandidate: the latest play in range; on a tie, the farthest.
        PlayedAt const* best = nullptr;
        float bestDistance = 0;
        for (auto const& play : plays) {
            float distance = distanceSquared(play.position, camera.position);
            if (distance > rangeSquared) continue;
            if (!best || play.time > best->time || (play.time == best->time && distance >= bestDistance)) {
                best = &play;
                bestDistance = distance;
            }
        }
        if (!best) {
            ++it;
            continue;
        }
        float dx = best->position.x - camera.position.x;
        float dy = best->position.y - camera.position.y;
        float dz = best->position.z - camera.position.z;
        float length = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (length >= 0.00001f) {
            dx /= length;
            dy /= length;
            dz /= length;
        } else {
            dx = dy = dz = 0;
        }
        float rightness = rightX * dx + rightZ * dz;
        float forwardness = forwardX * dx + forwardY * dy + forwardZ * dz;

        float age = std::max(0.f, seconds(now - best->time));
        float t = std::clamp(age / displaySeconds, 0.f, 1.f);
        // Java brightness: 255 at first play, 75 at the end of the display time.
        float brightness = std::clamp((255.f + t * (75.f - 255.f)) / 255.f, 75.f / 255.f, 1.f);

        SubtitleLine line;
        line.caption = it->caption;
        line.row = static_cast<int>(result.size());
        line.brightness = brightness;
        line.opacity = settings.opacity;
        if (forwardness <= 0.5f) {
            if (rightness > 0) line.arrowRight = true;
            else if (rightness < 0) line.arrowLeft = true;
        }
        result.push_back(std::move(line));
        if (result.size() >= settings.maxIndicators) break;
        ++it;
    }
    return result;
}

} // namespace sound_radar
