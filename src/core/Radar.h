#pragma once

#include "Classifier.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace sound_radar {

using Clock = std::chrono::steady_clock;

struct Point3 {
    float x = 0;
    float y = 0;
    float z = 0;
};

struct CameraView {
    Point3 position;
    float yawDegrees = 0;
    float pitchDegrees = 0;
};

enum class Style { Ring, Edge, Subtitle };
enum class Elevation { Below, Level, Above };

struct RadarSettings {
    float range = 24;
    std::size_t maxIndicators = 12;
    float fadeSeconds = 2;
    Style style = Style::Ring;
    float scale = 1;
    float opacity = 1;
    float ringRadius = 34;
    float arcThickness = 1;
    // Java-style subtitles (Style::Subtitle): display time and background opacity.
    float subtitleSeconds = 3;
    float subtitleBackground = 0.5f;
};

struct SoundSample {
    Point3 position;
    Category category;
    std::int64_t actorId = 0;
    Clock::time_point time;
    std::string caption; // Java-style subtitle text; empty for plain radar samples
};

struct Indicator {
    Category category;
    Elevation elevation;
    float x;
    float y;
    float directionX;
    float directionY;
    float size;
    float opacity;
    float proximity = 0;  // 1 at the camera, 0 at the range limit
    float ageSeconds = 0; // time since the latest sound from this source
};

float distanceSquared(Point3 a, Point3 b);

class Radar {
public:
    void add(SoundSample const& sample, float fadeSeconds);
    void clear();
    std::vector<Indicator> indicators(
        CameraView const& camera, RadarSettings const& settings, float width, float height, Clock::time_point now
    );

private:
    std::vector<SoundSample> sounds;
};

} // namespace sound_radar
