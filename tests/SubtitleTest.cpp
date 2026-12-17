#include "core/Caption.h"
#include "core/Subtitles.h"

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

bool near(float actual, float expected, float tolerance = 0.01f) {
    return std::abs(actual - expected) < tolerance;
}

SoundSample sample(Point3 at, std::string caption, Clock::time_point time = Start) {
    return {at, Category::Hostile, 0, time, std::move(caption)};
}

auto lines(SubtitleOverlay& overlay, CameraView camera = Origin, RadarSettings settings = {},
           Clock::time_point now = Start) {
    return overlay.lines(camera, settings, 320, 180, now);
}

void captionsForCommonSounds() {
    require(captionFor({"Ambient", "mob.zombie.say", "minecraft:zombie", false}, Category::Hostile) ==
                "Zombie groans", "zombie say");
    require(captionFor({"Hurt", "mob.skeleton.hurt", "minecraft:skeleton", false}, Category::Hostile) ==
                "Skeleton hurts", "skeleton hurt");
    require(captionFor({"Fuse", "", "minecraft:creeper", false}, Category::Explosion) == "Creeper hisses",
            "creeper fuse");
    require(captionFor({"Explode", "random.explode", "", false}, Category::Explosion) == "Explosion",
            "explosion");
    require(captionFor({"Place", "", "", false}, Category::Block) == "Block placed", "place event");
    require(captionFor({"", "place.stone", "", false}, Category::Block) == "Block placed", "place name");
    require(captionFor({"", "random.chestopen", "", false}, Category::Block) == "Chest opens", "chest opens");
    require(captionFor({"Step", "", "minecraft:zombie", false}, Category::Footstep) == "Zombie steps",
            "zombie steps");
    require(captionFor({"Hurt", "", "minecraft:player", true}, Category::Player) == "Player hurts",
            "player hurts");
    require(captionFor({"", "ambient.weather.rain", "", false}, Category::Ambient) == "Rain falls", "rain");
    require(captionFor({}, Category::Footstep) == "Footsteps", "category fallback");
    require(captionFor({}, Category::Ignore).empty(), "ignored sounds have no caption");
}

void mergesByCaptionAndKeepsExtraLocations() {
    SubtitleOverlay overlay;
    overlay.add(sample({0, 0, 5}, "Zombie groans", Start), {});
    overlay.add(sample({-5, 0, 0}, "Zombie groans", Start + 1s), {});
    auto current = lines(overlay, Origin, {}, Start + 1s);
    require(current.size() == 1 && current[0].caption == "Zombie groans", "same caption is one line");
    require(current[0].arrowRight, "the latest play decides the direction");

    // The latest play is out of range; an earlier in-range play keeps the caption audible.
    SubtitleOverlay rangeOverlay;
    rangeOverlay.add(sample({0, 0, 5}, "Steps", Start), {});
    rangeOverlay.add(sample({0, 0, 100}, "Steps", Start + 1s), {});
    auto inRange = lines(rangeOverlay, Origin, {}, Start + 1s);
    require(inRange.size() == 1 && !inRange[0].arrowLeft && !inRange[0].arrowRight,
            "an earlier in-range play is still audible");
}

void directionArrows() {
    SubtitleOverlay overlay;
    overlay.add(sample({0, 0, 5}, "Ahead"), {});
    auto front = lines(overlay);
    require(front.size() == 1 && !front[0].arrowLeft && !front[0].arrowRight, "in front has no arrow");

    SubtitleOverlay rightOverlay;
    rightOverlay.add(sample({-5, 0, 0}, "Right"), {});
    auto right = lines(rightOverlay);
    require(right.size() == 1 && right[0].arrowRight && !right[0].arrowLeft, "right arrow");

    SubtitleOverlay leftOverlay;
    leftOverlay.add(sample({5, 0, 0}, "Left"), {});
    auto left = lines(leftOverlay);
    require(left.size() == 1 && left[0].arrowLeft && !left[0].arrowRight, "left arrow");

    SubtitleOverlay behindOverlay;
    behindOverlay.add(sample({0, 0, -5}, "Behind"), {});
    auto behind = lines(behindOverlay);
    require(behind.size() == 1 && !behind[0].arrowLeft && !behind[0].arrowRight, "straight behind has no arrow");

    SubtitleOverlay aboveOverlay;
    aboveOverlay.add(sample({0, 5, 0}, "Above"), {});
    auto above = lines(aboveOverlay);
    require(above.size() == 1 && !above[0].arrowLeft && !above[0].arrowRight, "above has no arrow");

    // Camera turned 90 degrees: a sound ahead in world +Z is now on the left.
    SubtitleOverlay turned;
    turned.add(sample({0, 0, 5}, "Side"), {});
    auto side = lines(turned, {{}, 90, 0});
    require(side.size() == 1 && side[0].arrowLeft, "arrow follows camera yaw");
}

void fadeAndExpiry() {
    SubtitleOverlay overlay;
    overlay.add(sample({0, 0, 5}, "Steps"), {});
    auto initial = lines(overlay);
    require(initial.size() == 1 && near(initial[0].brightness, 1), "full brightness at first");
    auto mid = lines(overlay, Origin, {}, Start + 1500ms);
    require(mid.size() == 1 && near(mid[0].brightness, 165.f / 255.f), "linear fade toward grey");
    auto almost = lines(overlay, Origin, {}, Start + 2990ms);
    require(almost.size() == 1 && almost[0].brightness <= 76.f / 255.f && almost[0].brightness >= 75.f / 255.f,
            "ends near Java's minimum brightness");
    require(lines(overlay, Origin, {}, Start + 3s).empty(), "expires after the display time");

    RadarSettings slower;
    slower.subtitleSeconds = 6;
    overlay.add(sample({0, 0, 5}, "Steps", Start + 4s), slower);
    require(lines(overlay, Origin, slower, Start + 5s).size() == 1, "display time comes from settings");
}

void rangeOrderAndCap() {
    SubtitleOverlay overlay;
    overlay.add(sample({0, 0, 30}, "Far"), {});
    require(lines(overlay).empty(), "out of range is not audible");
    overlay.add(sample({0, 0, 24}, "Edge"), {});
    auto edge = lines(overlay);
    require(edge.size() == 1 && edge[0].caption == "Edge", "range boundary is audible");

    overlay.add(sample({0, 0, 12}, "Second"), {});
    overlay.add(sample({0, 0, 6}, "Third"), {});
    auto all = lines(overlay);
    require(all.size() == 3 && all[0].caption == "Edge" && all[1].caption == "Second" && all[2].caption == "Third",
            "lines keep insertion order");
    require(all[1].row == 1 && all[2].row == 2, "rows count up from the bottom");

    RadarSettings capped;
    capped.maxIndicators = 2;
    require(lines(overlay, Origin, capped).size() == 2, "maxIndicators caps the rows");

    overlay.add({}, {});
    overlay.add({{std::numeric_limits<float>::quiet_NaN(), 0, 5}, Category::Hostile, 0, Start, "NaN"}, {});
    overlay.add({{0, 0, 5}, Category::Ignore, 0, Start, "Ignored"}, {});
    auto unchanged = lines(overlay);
    require(unchanged.size() == 3, "empty and invalid samples are ignored");

    overlay.clear();
    require(lines(overlay).empty(), "clear removes every caption");

    RadarSettings invalid;
    invalid.subtitleSeconds = 0;
    SubtitleOverlay fresh;
    fresh.add(sample({0, 0, 5}, "Steps"), invalid);
    require(lines(fresh, Origin, invalid).empty(), "invalid settings render nothing");
}

} // namespace

int main() {
    constexpr std::array tests{
        captionsForCommonSounds, mergesByCaptionAndKeepsExtraLocations,
        directionArrows, fadeAndExpiry, rangeOrderAndCap,
    };
    std::size_t passed = 0;
    for (auto test : tests) {
        try {
            test();
            ++passed;
        } catch (std::exception const& error) {
            std::cerr << "Subtitle test " << passed + 1 << " failed: " << error.what() << '\n';
            return 1;
        }
    }
    std::cout << passed << '/' << tests.size() << " Subtitle tests passed\n";
}
