#include "core/Radar.h"

#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {

using namespace sound_radar;
using namespace std::chrono_literals;

constexpr Clock::time_point Start{};
constexpr CameraView Origin{};

void require(bool condition, char const* description) {
    if (!condition) throw std::runtime_error(description);
}

bool near(float actual, float expected) {
    return std::abs(actual - expected) < 0.01f;
}

auto show(Radar& radar, CameraView camera = Origin, RadarSettings settings = {}, Clock::time_point now = Start) {
    return radar.indicators(camera, settings, 320, 180, now);
}

void cardinalDirections() {
    Radar radar;
    radar.add({{0, 0, 8}, Category::Hostile, 0, Start}, 2);
    auto front = show(radar);
    auto right = show(radar, {{}, -90, 0});
    auto behind = show(radar, {{}, 180, 0});
    auto left = show(radar, {{}, 90, 0});
    require(front.size() == 1 && near(front.front().x, 160) && near(front.front().y, 56), "front is top");
    require(right.size() == 1 && near(right.front().x, 194) && near(right.front().y, 90), "right bearing");
    require(behind.size() == 1 && near(behind.front().x, 160) && near(behind.front().y, 124), "behind is bottom");
    require(left.size() == 1 && near(left.front().x, 126) && near(left.front().y, 90), "left bearing");
}

void elevationAndCameraPosition() {
    Radar radar;
    radar.add({{5, 4, 13}, Category::Hostile, 1, Start}, 2);
    radar.add({{5, -4, 13}, Category::Passive, 2, Start}, 2);
    auto markers = show(radar, {{5, 0, 5}, 0, 0});
    require(markers.size() == 2 && near(markers[0].x, 160) && near(markers[1].x, 160), "camera position");
    require(markers[0].elevation == Elevation::Below && markers[1].elevation == Elevation::Above, "elevation signs");
    auto lookingUp = show(radar, {{5, 0, 5}, 0, -30});
    require(lookingUp[1].elevation == Elevation::Level, "pitch compensates elevation");
}

void verticalSources() {
    Radar radar;
    radar.add({{0, -4, 0}, Category::Hostile, 1, Start}, 2);
    auto below = show(radar);
    require(below.size() == 1 && below[0].directionY == 1 && below[0].elevation == Elevation::Below,
            "vertically below appears at bottom");
}

void rangeAndStrength() {
    Radar radar;
    radar.add({{0, 0, 4}, Category::Hostile, 1, Start}, 2);
    radar.add({{0, 0, 24}, Category::Passive, 2, Start}, 2);
    radar.add({{0, 0, 25}, Category::Neutral, 3, Start}, 2);
    radar.add({{0, 0, 0}, Category::Projectile, 4, Start}, 2);
    radar.add({{0, 0, 5}, Category::Ignore, 5, Start}, 2);
    auto markers = show(radar);
    require(markers.size() == 2 && markers[0].category == Category::Passive, "range includes the boundary");
    require(markers[1].opacity > markers[0].opacity && markers[1].size > markers[0].size, "near sounds are stronger");
}

void fadeAndExpiry() {
    Radar radar;
    radar.add({{0, 0, 5}, Category::Hostile, 1, Start}, 2);
    auto initial = show(radar);
    auto halfway = show(radar, Origin, {}, Start + 1s);
    require(initial.size() == 1 && halfway.size() == 1 && near(halfway[0].opacity, initial[0].opacity / 2), "half fade");
    require(show(radar, Origin, {}, Start + 2s).empty(), "expiry");
}

void mergeMovingSource() {
    Radar radar;
    radar.add({{0, 0, 5}, Category::Hostile, 1, Start}, 2);
    radar.add({{-5, 0, 0}, Category::Hostile, 1, Start + 100ms}, 2);
    auto markers = show(radar, Origin, {}, Start + 100ms);
    require(markers.size() == 1 && markers[0].x > 160, "moving actor updates its marker");
    radar.add({{-5, 0, 0}, Category::Hostile, 1, Start + 451ms}, 2);
    require(show(radar, Origin, {}, Start + 451ms).size() == 2, "outside the merge window");
}

void keepKnownActorsAndCategoriesSeparate() {
    Radar radar;
    radar.add({{0, 0, 5}, Category::Hostile, 1, Start}, 2);
    radar.add({{0, 0, 5}, Category::Hostile, 2, Start}, 2);
    radar.add({{0, 0, 5}, Category::Footstep, 1, Start}, 2);
    radar.add({{0, 0, 5.5f}, Category::Hostile, 0, Start + 100ms}, 2);
    require(show(radar, Origin, {}, Start + 100ms).size() == 3, "only anonymous nearby samples merge by position");
}

void capAndClear() {
    Radar radar;
    RadarSettings settings;
    settings.maxIndicators = 1;
    radar.add({{0, 0, 4}, Category::Hostile, 1, Start}, 2);
    radar.add({{0, 0, 20}, Category::Passive, 2, Start}, 2);
    auto markers = show(radar, Origin, settings);
    require(markers.size() == 1 && markers[0].category == Category::Hostile, "strongest survives the cap");
    radar.clear();
    require(show(radar).empty(), "clearing resets the active markers");
}

void edgeLayout() {
    Radar radar;
    radar.add({{-5, 0, 0}, Category::Hostile, 1, Start}, 2);
    radar.add({{0, 0, 5}, Category::Passive, 2, Start}, 2);
    RadarSettings settings;
    settings.style = Style::Edge;
    settings.ringRadius = 70;
    settings.arcThickness = 3;
    auto markers = show(radar, Origin, settings);
    require(markers.size() == 2, "edge marker count");
    auto const& top = markers[0];
    auto const& right = markers[1];
    require(near(top.y, top.size / 2 + 4) && near(top.x, 160), "top inset");
    require(near(right.x, 320 - right.size / 2 - 4) && near(right.y, 90), "right inset");
}

void configurableRingRadius() {
    Radar radar;
    radar.add({{0, 0, 5}, Category::Hostile, 1, Start}, 2);
    RadarSettings settings;
    settings.ringRadius = 24;
    settings.scale = 1.5f;
    auto markers = show(radar, Origin, settings);
    require(markers.size() == 1 && near(markers[0].y, 54), "ring radius follows the configured scale");

    settings.ringRadius = 120;
    settings.arcThickness = 3;
    markers = show(radar, Origin, settings);
    require(markers.size() == 1 && markers[0].y > 40 && markers[0].y < 90,
            "a large ring leaves space for the pulse and badge");
}

void edgeCases() {
    constexpr float NaN = std::numeric_limits<float>::quiet_NaN();
    Radar radar;
    radar.add({{NaN, 0, 5}, Category::Hostile, 1, Start}, 2);
    radar.add({{0, 0, 5}, Category::Passive, 2, Start + 500ms}, 2);
    require(show(radar, Origin, {}, Start).empty(), "NaN sample and future timestamp are not shown");
    require(show(radar, Origin, {}, Start + 500ms).size() == 1, "valid sample appears at its timestamp");
    require(show(radar, {{}, NaN, 0}, {}, Start + 500ms).empty(), "NaN yaw produces no markers");
    require(show(radar, {{}, 0, NaN}, {}, Start + 500ms).empty(), "NaN pitch produces no markers");
}

} // namespace

int main() {
    constexpr std::array tests{
        cardinalDirections, elevationAndCameraPosition, verticalSources, rangeAndStrength, fadeAndExpiry,
        mergeMovingSource, keepKnownActorsAndCategoriesSeparate, capAndClear, edgeLayout, configurableRingRadius,
        edgeCases,
    };
    std::size_t passed = 0;
    for (auto test : tests) {
        try {
            test();
            ++passed;
        } catch (std::exception const& error) {
            std::cerr << "Radar test " << passed + 1 << " failed: " << error.what() << '\n';
            return 1;
        }
    }
    std::cout << passed << '/' << tests.size() << " Radar tests passed\n";
}
