#pragma once

#include "Radar.h"

#include <string>
#include <vector>

namespace sound_radar {

// One line of the Java-style subtitle overlay, already ordered from the bottom row up.
struct SubtitleLine {
    std::string caption;
    int row = 0;
    bool arrowLeft = false;
    bool arrowRight = false;
    float brightness = 1; // 1 = white, ~0.294 = Java's minimum brightness (75/255)
    float opacity = 1;
};

// Port of Minecraft Java Edition's SubtitleOverlay state machine (26.x):
// captions are merged by their text, each repeat records the position and time it played,
// a caption is audible while a recent play is in range, and its text fades from 255 to 75
// over the display time. Direction arrows appear when the source is outside the forward cone.
class SubtitleOverlay {
public:
    void add(SoundSample const& sample, RadarSettings const& settings);
    void clear();
    std::vector<SubtitleLine> lines(
        CameraView const& camera, RadarSettings const& settings, float width, float height, Clock::time_point now
    );

private:
    struct PlayedAt {
        Point3 position;
        Clock::time_point time;
    };
    struct Entry {
        std::string caption;
        std::vector<PlayedAt> plays;
    };
    std::vector<Entry> entries;
};

} // namespace sound_radar
