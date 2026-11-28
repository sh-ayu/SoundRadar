#include "Config.h"

#include <ll/api/event/EventBus.h>
#include <ll/api/event/client/ClientExitLevelEvent.h>
#include <ll/api/event/input/KeyInputEvent.h>
#include <ll/api/event/render/UIRenderEvent.h>
#include <ll/api/event/world/ClientLevelTickEvent.h>
#include <ll/api/memory/Hook.h>
#include <ll/api/mod/NativeMod.h>
#include <ll/api/mod/RegisterHelper.h>
#include <ll/api/service/TargetedBedrock.h>
#include <magic_enum/magic_enum.hpp>
#include <mc/client/game/ClientInstance.h>
#include <mc/client/gui/CaretMeasureData.h>
#include <mc/client/gui/TextMeasureData.h>
#include <mc/client/options/IOptionRegistry.h>
#include <mc/client/player/LocalPlayer.h>
#include <mc/client/renderer/game/LevelRenderer.h>
#include <mc/client/renderer/game/LevelRendererPlayer.h>
#include <mc/client/sound/SoundEngine.h>
#include <mc/deps/audio/PlaySoundOptions.h>
#include <mc/deps/core/math/Color.h>
#include <mc/deps/input/RectangleArea.h>
#include <mc/deps/shared_types/legacy/LevelSoundEvent.h>
#include <mc/entity/components/ActorUniqueIDComponent.h>
#include <mc/world/actor/ActorDefinitionIdentifier.h>
#include <mc/world/actor/ActorSoundIdentifier.h>
#include <mc/world/level/Level.h>

#include <mc/world/phys/HitResult.h>

#include <algorithm>
#include <atomic>
#include <array>
#include <cmath>
#include <cstring>
#include <mutex>
#include <numbers>
#include <optional>
#include <utility>

template <>
struct magic_enum::customize::enum_range<SharedTypes::Legacy::LevelSoundEvent> {
    static constexpr int min = 0;
    static constexpr int max = static_cast<int>(SharedTypes::Legacy::LevelSoundEvent::Undefined);
};

namespace sound_radar {
namespace {

using LevelEvent = SharedTypes::Legacy::LevelSoundEvent;
using namespace std::chrono_literals;

enum class CapturePath { Level, Named };

struct BufferedSound {
    SoundSample sample;
    CapturePath path;
};

struct Listener {
    Level const* level = nullptr;
    std::optional<DimensionType> dimension;
    std::int64_t localActorId = 0;
    Point3 localFeet;
    Point3 localHead;
    std::optional<Point3> targetBlock; // centre of the block under the crosshair
};

struct State {
    std::mutex mutex;
    std::array<BufferedSound, 256> buffer{};
    std::size_t next = 0;
    std::size_t count = 0;
    std::size_t pending = 0;
    Listener listener;
    Config config;
    MarkerColors colors{};
    Radar radar;
    Clock::time_point toggleUntil{};
    bool active = false;
    bool enabled = true;
    bool keyHeld = false;

    void clearSounds() {
        count = 0;
        pending = 0;
        radar.clear();
    }
};

State state;

// Set once SoundEngine::play is hooked. From then on a level sound event that never reaches the
// sound engine (ItemUseOn, Disappeared, Fly...) made no audible sound and is not shown.
std::atomic<bool> namedHooksReady = false;

Point3 point(Vec3 const& position) { return {position.x, position.y, position.z}; }

std::int64_t actorId(ActorUniqueID const& id) {
    return id != ActorUniqueID::INVALID_ID() ? id.rawID : 0;
}

std::int64_t actorId(Actor const& actor) {
    auto id = actor.getEntityContext().tryGetComponent<ActorUniqueIDComponent>();
    return id ? actorId(id->mActorUniqueID) : 0;
}

void enqueue(Level const* level, std::optional<DimensionType> dimension, SoundSource source, Point3 position,
             std::int64_t id, CapturePath path) {
    if (source.soundName.starts_with("ui.") || source.soundName.starts_with("music.")
        || source.soundName.starts_with("record.")) return;
    auto category = classify(source);
    if (category == Category::Ignore || !std::isfinite(distanceSquared({}, position))) return;

    std::lock_guard lock(state.mutex);
    auto const& listener = state.listener;
    if (!state.active || !state.enabled || !listener.level || (level && listener.level != level)
        || (dimension && listener.dimension != dimension) || (id && id == listener.localActorId)
        || !state.config.shows(category)) return;
    if (source.actorIsPlayer && !state.config.players) return;

    // Some local sounds arrive without an actor ID (named sounds, server echoes in local worlds) or
    // with an ID that does not match our own. Drop sounds from a box around the local player's body
    // unless they clearly belong to another, non-player actor. The box is generous horizontally
    // because the listener position is sampled once per tick while the player moves.
    auto const& feet = listener.localFeet;
    float dx = position.x - feet.x;
    float dy = position.y - feet.y;
    float dz = position.z - feet.z;
    float horizontal = std::hypot(dx, dz);
    bool playerType = source.actorTypeId.find("player") != std::string_view::npos;
    bool maybeLocal = !id || source.actorIsPlayer || playerType || source.actorTypeId.empty();
    bool nearBody = horizontal <= 1.25f && dy >= -2.25f && dy <= listener.localHead.y - feet.y + 0.75f;
    bool dropped = category != Category::Explosion && maybeLocal && nearBody;
    if (state.config.debug && horizontal <= 4 && std::abs(dy) <= 4) {
        ll::mod::NativeMod::current()->getLogger().info(
            "[debug] {} path={} event={} name={} type={} id={} local={} player={} cat={} d=({:.2f},{:.2f},{:.2f})",
            dropped ? "DROP" : "SHOW", path == CapturePath::Level ? "level" : "named", source.levelSoundEvent,
            source.soundName, source.actorTypeId, id, listener.localActorId, source.actorIsPlayer,
            categoryKey(category), dx, dy, dz
        );
    }
    if (dropped) return;

    // Our own mining, placing and container use happen at the block we are looking at.
    if (category == Category::Block && maybeLocal && listener.targetBlock
        && distanceSquared(*listener.targetBlock, position) <= 1.8f * 1.8f) return;

    auto now = Clock::now();
    for (std::size_t i = 0; i < state.count; ++i) {
        auto index = (state.next + state.buffer.size() - 1 - i) % state.buffer.size();
        auto& candidate = state.buffer[index];
        if (now - candidate.sample.time > 100ms) break;
        if (candidate.sample.category != category || candidate.path == path
            || (candidate.sample.actorId && id && candidate.sample.actorId != id)
            || distanceSquared(candidate.sample.position, position) > 0.25f) continue;
        if (!candidate.sample.actorId) candidate.sample.actorId = id;
        return;
    }

    state.buffer[state.next] = {{position, category, id, now}, path};
    state.next = (state.next + 1) % state.buffer.size();
    state.count = std::min(state.count + 1, state.buffer.size());
    state.pending = std::min(state.pending + 1, state.buffer.size());
}

struct LevelSound {
    Level const* level;
    std::optional<DimensionType> dimension;
    Point3 position;
    SoundSource source;
    std::int64_t id;
    bool local;
    bool captured = false;
};

thread_local LevelSound* currentLevelSound = nullptr;

class LevelSoundScope {
public:
    explicit LevelSoundScope(LevelSound& sound) : previous(std::exchange(currentLevelSound, &sound)) {}
    ~LevelSoundScope() { currentLevelSound = previous; }

private:
    LevelSound* previous;
};

template <class Play>
void playLevel(Level const& level, LevelEvent event, Vec3 const& pos, ActorSoundIdentifier const* identifier,
               Actor const* actor, std::optional<DimensionType> dimension, Play&& play) {
    auto position = point(pos);
    if (!level.isClientSide() || (currentLevelSound
        && distanceSquared(currentLevelSound->position, position) <= 0.25f)) {
        play();
        return;
    }

    std::string_view type;
    std::int64_t id = 0;
    bool isPlayer = false;
    bool isLocal = false;
    if (actor) {
        type = actor->getTypeName();
        type = type.substr(0, type.find('<'));
        id = actorId(*actor);
        isPlayer = actor->isPlayer();
        isLocal = actor->isLocalPlayer();
    } else if (identifier) {
        type = identifier->mIdentifier.mFullName.get();
        // Full names carry an init-event suffix such as "minecraft:sheep<>".
        type = type.substr(0, type.find('<'));
        id = actorId(identifier->mActorId);
        isPlayer = type == "minecraft:player" || type == "player";
    }
    LevelSound sound{&level, dimension, position, {magic_enum::enum_name(event), {}, type, isPlayer}, id, isLocal};
    LevelSoundScope scope(sound);
    play();
    if (!sound.local && !sound.captured && !namedHooksReady.load(std::memory_order_relaxed)) {
        enqueue(sound.level, sound.dimension, sound.source, sound.position, sound.id, CapturePath::Level);
    }
}

void captureNamed(std::string_view name, Vec3 const& pos) {
    auto position = point(pos);
    auto* sound = currentLevelSound;
    if (sound && sound->local) return;
    if (name.empty()) {
        // Level events without a sound definition (Fly, Disappeared, ItemUseOn...) still call the engine
        // with an empty name. Nothing is heard, so mark the event handled and show nothing.
        if (sound) sound->captured = true;
        return;
    }
    if (sound && distanceSquared(sound->position, position) <= 0.25f
        && distanceSquared({}, position) > 0) {
        if (sound->captured) return;
        sound->captured = true;
        auto source = sound->source;
        source.soundName = name;
        enqueue(sound->level, sound->dimension, source, sound->position, sound->id, CapturePath::Level);
    } else if (distanceSquared({}, position) > 0) {
        enqueue(nullptr, {}, {{}, name, {}, false}, position, 0, CapturePath::Named);
    }
}

thread_local bool playingNamed = false;

class NamedSoundScope {
public:
    NamedSoundScope() : previous(std::exchange(playingNamed, true)) {}
    ~NamedSoundScope() { playingNamed = previous; }

private:
    bool previous;
};

std::uintptr_t namedSoundTarget = 0;
std::uintptr_t namedOptionsTarget = 0;
std::uintptr_t uiSoundTarget = 0;

LL_TYPE_INSTANCE_HOOK(PlayLevelSound, ll::memory::HookPriority::Normal, Level, &Level::$playSound, void,
                      LevelEvent event, Vec3 const& pos, int data, ActorSoundIdentifier const& identifier, bool global) {
    playLevel(*this, event, pos, &identifier, nullptr, {}, [&] { origin(event, pos, data, identifier, global); });
}

LL_TYPE_INSTANCE_HOOK(PlayRegionSound, ll::memory::HookPriority::Normal, Level, &Level::$playSound, void,
                      IConstBlockSource const& region, LevelEvent event, Vec3 const& pos, int data,
                      ActorSoundIdentifier const& identifier, bool global) {
    playLevel(*this, event, pos, &identifier, nullptr, {},
              [&] { origin(region, event, pos, data, identifier, global); });
}

LL_TYPE_INSTANCE_HOOK(PlayDimensionSound, ll::memory::HookPriority::Normal, Level, &Level::$playSound, void,
                      DimensionType dimension, LevelEvent event, Vec3 const& pos, int data,
                      ActorSoundIdentifier const& identifier, bool global) {
    playLevel(*this, event, pos, &identifier, nullptr, dimension,
              [&] { origin(dimension, event, pos, data, identifier, global); });
}

LL_TYPE_INSTANCE_HOOK(PlayActorSound, ll::memory::HookPriority::Normal, Actor, &Actor::playSound, void,
                      IConstBlockSource const& region, LevelEvent event, Vec3 const& pos, int data) {
    playLevel(getLevel(), event, pos, nullptr, this, {},
              [&] { origin(region, event, pos, data); });
}

LL_TYPE_INSTANCE_HOOK(PlaySyncedActorSound, ll::memory::HookPriority::Normal, Actor,
                      &Actor::playSynchronizedSound, void, LevelEvent event, Vec3 const& pos, int data,
                      bool global, std::optional<Vec3> const& listenerPosition) {
    playLevel(getLevel(), event, pos, nullptr, this, {},
              [&] { origin(event, pos, data, global, listenerPosition); });
}

// The Windows x64 ABI passes these nontrivial by-value arguments indirectly.
// Forward the original storage to the engine, which owns parameter destruction.
static_assert(sizeof(std::optional<ServerSoundHandle>) > sizeof(std::uintptr_t));
static_assert(sizeof(PlaySoundOptions) > sizeof(std::uintptr_t));
LL_TYPE_INSTANCE_HOOK(PlayNamedSound, ll::memory::HookPriority::Normal, SoundEngine, namedSoundTarget, uint64,
                      std::string const& name, Vec3 const& pos, float volume, float pitch,
                      std::optional<ServerSoundHandle>& handle) {
    if (playingNamed) return origin(name, pos, volume, pitch, handle);
    NamedSoundScope scope;
    captureNamed(name, pos);
    return origin(name, pos, volume, pitch, handle);
}

LL_TYPE_INSTANCE_HOOK(PlayNamedSoundOptions, ll::memory::HookPriority::Normal, SoundEngine, namedOptionsTarget, uint64,
                      PlaySoundOptions& options) {
    if (playingNamed) return origin(options);
    NamedSoundScope scope;
    captureNamed(options.mName.get(), options.mPosition.get());
    return origin(options);
}

LL_TYPE_INSTANCE_HOOK(PlayUiSound, ll::memory::HookPriority::Normal, SoundEngine, uiSoundTarget, uint64,
                      std::string const& name, float volume, float pitch) {
    NamedSoundScope scope;
    return origin(name, volume, pitch);
}

template <class Method>
std::uintptr_t virtualTarget(SoundEngine const& engine, Method method) {
    auto slot = ll::memory::getVtableIndex(method);
    if (!slot) {
        // clang-cl emits the short-displacement form for these slots.
        auto const* code = static_cast<unsigned char const*>(ll::memory::toFuncPtr(method));
        constexpr unsigned char load[]{0x48, 0x8b, 0x01, 0x48, 0x8b, 0x40};
        constexpr unsigned char jump[]{0x48, 0xff, 0xe0};
        if (code && std::memcmp(code, load, sizeof(load)) == 0
            && code[sizeof(load)] < 0x80 && code[sizeof(load)] % sizeof(void*) == 0
            && std::memcmp(code + sizeof(load) + 1, jump, sizeof(jump)) == 0) {
            slot = code[sizeof(load)] / sizeof(void*);
        }
    }
    if (!slot) return 0;
    std::uintptr_t const* table = nullptr;
    std::memcpy(&table, static_cast<void const*>(&engine), sizeof(table));
    return table ? table[*slot] : 0;
}

CameraView cameraView(ClientInstance& client, LocalPlayer const& player) {
    constexpr float Degrees = 180 / std::numbers::pi_v<float>;
    auto* renderer = client.getLevelRenderer();
    if (renderer && renderer->mLevelRendererPlayer.get()) {
        auto const& camera = *renderer->mLevelRendererPlayer.get();
        auto const& forward = camera.mCameraForward.get();
        float horizontal = std::hypot(forward.x, forward.z);
        if (std::isfinite(horizontal) && std::isfinite(forward.y) && (horizontal > 0.001f || std::abs(forward.y) > 0.001f)) {
            auto const& up = camera.mCameraUp.get();
            float yaw = std::atan2(-forward.x, forward.z) * Degrees;
            if (horizontal <= 0.001f) {
                float sign = forward.y > 0 ? -1.f : 1.f;
                yaw = std::atan2(-up.x * sign, up.z * sign) * Degrees;
            }
            return {point(camera.mCameraPos.get()), yaw, -std::atan2(forward.y, horizontal) * Degrees};
        }
    }
    auto const& rotation = player.getRotation();
    return {point(player.getPosition()), rotation.y, rotation.x};
}

RectangleArea area(float x, float y, float width, float height) {
    RectangleArea rect;
    rect._x0 = x;
    rect._x1 = x + width;
    rect._y0 = y;
    rect._y1 = y + height;
    return rect;
}

void drawText(MinecraftUIRenderContext& context, float x, float y, float width, std::string value,
              mce::Color const& color, float alpha, float scale) {
    constexpr auto align = ui::TextAlignment::Center;
    TextMeasureData measure{scale, 0.f, true, false, false, align};
    CaretMeasureData caret{0, false};
    context.drawDebugText(area(x, y, width, 10 * scale), std::move(value), color, alpha, align, measure, caret);
}

constexpr float PulseSeconds = 0.22f;
constexpr float RadiansPerDegree = std::numbers::pi_v<float> / 180;
constexpr float Tau = 2 * std::numbers::pi_v<float>;

float easeOut(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return 1 - (1 - t) * (1 - t);
}

void dot(MinecraftUIRenderContext& context, float x, float y, float size, mce::Color const& color, float alpha) {
    context.fillRectangle(area(x - size / 2, y - size / 2, size, size), color, alpha);
}

// Text centred on (x, y) with a drop shadow so it reads on bright and dark terrain alike.
void drawLabel(MinecraftUIRenderContext& context, float x, float y, std::string const& value,
               mce::Color const& color, float alpha, float scale) {
    float box = 60 * scale;
    float top = y - 4.5f * scale;
    float shadow = std::max(0.5f, 0.7f * scale);
    drawText(context, x - box / 2 + shadow, top + shadow, box, value, mce::Color(0u), alpha * 0.7f, scale);
    drawText(context, x - box / 2, top, box, value, color, alpha, scale);
}

// Small solid triangle pointing up (source above) or down (source below).
void drawElevation(MinecraftUIRenderContext& context, float x, float y, bool up, mce::Color const& color,
                   float alpha, float scale) {
    float px = std::max(0.6f, 0.9f * scale);
    for (int pass = 0; pass < 2; ++pass) {
        float offset = pass == 0 ? 0.5f * px : 0;
        for (int row = 0; row < 3; ++row) {
            float rowY = y + static_cast<float>(up ? row - 1 : 1 - row) * px + offset;
            float half = static_cast<float>(row) * px + px / 2;
            context.fillRectangle(area(x - half + offset, rowY - px / 2, 2 * half, px),
                                  pass == 0 ? mce::Color(0u) : color, pass == 0 ? alpha * 0.45f : alpha);
        }
    }
}

// Filled disc made of one horizontal strip per row.
void fillDisc(MinecraftUIRenderContext& context, float cx, float cy, float radius, mce::Color const& color,
              float alpha) {
    float row = std::max(0.5f, radius / 8);
    for (float y = -radius + row / 2; y < radius; y += row) {
        float half = std::sqrt(std::max(0.f, radius * radius - y * y));
        context.fillRectangle(area(cx - half, cy + y - row / 2, 2 * half, row), color, alpha);
    }
}

constexpr float BadgeRadius = 5.5f;

// Category letter on a dark disc with a coloured rim: readable on sky, snow, grass and caves alike.
void drawTag(MinecraftUIRenderContext& context, Indicator const& marker, float x, float y, float scale,
             mce::Color const& tint, float alpha) {
    float radius = BadgeRadius * scale;
    fillDisc(context, x, y, radius + 1.1f * scale, tint, alpha);
    fillDisc(context, x, y, radius, mce::Color(0x101418u), alpha * 0.92f);
    drawLabel(context, x + 0.3f * scale, y + 0.4f * scale, std::string(1, categoryGlyph(marker.category)), tint,
              alpha, 0.85f * scale);
    if (marker.elevation != Elevation::Level) {
        float side = radius + 3.5f * scale;
        drawElevation(context, x + side, y, marker.elevation == Elevation::Above, tint, alpha, scale * 1.2f);
    }
}

// Faint dotted guide circle so the arcs have a visual anchor.
void drawBaseRing(MinecraftUIRenderContext& context, float cx, float cy, float radius, float alpha, float scale) {
    if (alpha <= 0.01f || radius <= 1) return;
    float px = std::max(0.6f, 0.8f * scale);
    int count = std::max(24, static_cast<int>(Tau * radius / (3.5f * px)));
    for (int i = 0; i < count; ++i) {
        float a = Tau * static_cast<float>(i) / static_cast<float>(count);
        dot(context, cx + std::sin(a) * radius, cy - std::cos(a) * radius, px, mce::Color(0xFFFFFFu), alpha);
    }
}

// Ring style: a tapered arc on the guide circle facing the source, wider and thicker when close,
// popping outward briefly each time the source makes a sound. The category letter sits just outside.
void drawRingMarker(MinecraftUIRenderContext& context, Indicator const& marker, float cx, float cy, float x,
                    float y, RadarSettings const& settings, mce::Color const& tint, float alpha) {
    float scale = settings.scale;
    float bearing = std::atan2(marker.directionX, -marker.directionY);
    float pulse = 1 - easeOut(marker.ageSeconds / PulseSeconds);
    float radius = std::hypot(x - cx, y - cy) + pulse * 5 * scale;
    if (radius <= 1) return;
    float halfArc = (11 + 14 * marker.proximity) * RadiansPerDegree;
    float thickness = (2.6f + 2.2f * marker.proximity) * scale * settings.arcThickness;
    float step = std::max(0.3f * thickness, 0.5f) / radius;

    for (int pass = 0; pass < 2; ++pass) {
        bool shadow = pass == 0;
        for (float a = -halfArc; a <= halfArc + step / 2; a += step) {
            float edge = std::min(1.f, std::abs(a) / halfArc);
            float taper = 1 - edge * edge;
            float size = thickness * (0.5f + 0.5f * taper);
            float px = cx + std::sin(bearing + a) * radius;
            float py = cy - std::cos(bearing + a) * radius;
            if (shadow) dot(context, px, py, size + 2 * scale, mce::Color(0u), alpha * 0.55f * (0.4f + 0.6f * taper));
            else dot(context, px, py, size, tint, alpha * (0.55f + 0.45f * taper));
        }
    }

    float labelRadius = radius + thickness / 2 + (BadgeRadius + 3) * scale;
    drawTag(context, marker, cx + marker.directionX * labelRadius, cy + marker.directionY * labelRadius, scale, tint,
            alpha);
}

// Edge style: a chevron at the screen edge pointing at the source, letter just inside it.
void drawEdgeMarker(MinecraftUIRenderContext& context, Indicator const& marker, float x, float y, float scale,
                    mce::Color const& tint, float alpha) {
    float dx = marker.directionX;
    float dy = marker.directionY;
    float grow = 1 + 0.35f * (1 - easeOut(marker.ageSeconds / PulseSeconds));
    float length = (4.5f + 2.5f * marker.proximity) * scale * grow;
    float halfWidth = (5 + 2.5f * marker.proximity) * scale * grow;
    float thickness = (2.4f + 1.4f * marker.proximity) * scale;
    float tipX = x + dx * length / 2;
    float tipY = y + dy * length / 2;
    float armLength = std::hypot(length, halfWidth);
    float step = std::max(0.35f * thickness, 0.5f);

    for (int pass = 0; pass < 2; ++pass) {
        bool shadow = pass == 0;
        float offset = shadow ? 0.6f * scale : 0;
        for (float s = 0; s <= armLength + step / 2; s += step) {
            float u = std::min(1.f, s / armLength);
            for (float side : {-1.f, 1.f}) {
                float px = tipX - dx * length * u - dy * halfWidth * u * side + offset;
                float py = tipY - dy * length * u + dx * halfWidth * u * side + offset;
                if (shadow) dot(context, px, py, thickness + 1.6f * scale, mce::Color(0u), alpha * 0.55f);
                else dot(context, px, py, thickness, tint, alpha);
            }
        }
    }

    float inset = length / 2 + (BadgeRadius + 4) * scale;
    drawTag(context, marker, x - dx * inset, y - dy * inset, scale, tint, alpha);
}

void drawMarker(MinecraftUIRenderContext& context, Indicator const& marker, RectangleArea const& clip,
                RadarSettings const& settings, std::uint32_t argb) {
    mce::Color tint(argb & 0xFFFFFFu);
    float alpha = marker.opacity * static_cast<float>(argb >> 24) / 255;
    if (alpha <= 0.01f) return;
    float x = clip._x0 + marker.x;
    float y = clip._y0 + marker.y;
    if (settings.style == Style::Edge) {
        drawEdgeMarker(context, marker, x, y, settings.scale, tint, alpha);
        return;
    }
    float cx = (clip._x0 + clip._x1) / 2;
    float cy = (clip._y0 + clip._y1) / 2;
    drawRingMarker(context, marker, cx, cy, x, y, settings, tint, alpha);
}

// "SoundRadar ON/OFF" pill under the crosshair, fading out at the end.
void drawToggle(MinecraftUIRenderContext& context, RectangleArea const& clip, bool enabled, float remaining,
                float scale) {
    float width = clip._x1 - clip._x0;
    float height = clip._y1 - clip._y0;
    float alpha = std::clamp(remaining / 0.3f, 0.f, 1.f);
    float cx = clip._x0 + width / 2;
    float cy = clip._y0 + std::clamp(height / 2 + 48 * scale, 8.f, std::max(8.f, height - 8));
    constexpr float PillWidth = 72;
    constexpr float PillHeight = 12;
    mce::Color accent(enabled ? 0x66BB6Au : 0xEF5350u);
    context.fillRectangle(area(cx - PillWidth / 2, cy - PillHeight / 2, PillWidth, PillHeight), mce::Color(0u),
                          alpha * 0.6f);
    context.fillRectangle(area(cx - PillWidth / 2, cy - PillHeight / 2, 2, PillHeight), accent, alpha);
    drawLabel(context, cx - 9, cy, "SoundRadar", mce::Color(0xFFFFFFu), alpha, 0.75f);
    drawLabel(context, cx + 24, cy, enabled ? "ON" : "OFF", accent, alpha, 0.75f);
}

void render(ll::event::AfterUIRenderEvent& event) {
    if (event.screenView().getScreenName() != "hud_screen") return;
    auto client = ll::service::getClientInstance();
    if (!client || !client->isInWorldAndNotShowingAnyMenuScreens() || client->getOptions().getHideHud()) return;
    auto* player = client->getLocalPlayer();
    if (!player) return;

    auto& context = event.uiRenderContext();
    auto clip = context.getFullClippingRectangle();
    float width = clip._x1 - clip._x0;
    float height = clip._y1 - clip._y0;
    if (!(width > 0 && height > 0)) return;
    auto camera = cameraView(*client, *player);
    auto now = Clock::now();
    RadarSettings settings;
    MarkerColors colors;
    std::vector<Indicator> markers;
    bool enabled = false;
    float announce = 0;
    {
        std::lock_guard lock(state.mutex);
        if (!state.active) return;
        settings = state.config.radarSettings();
        colors = state.colors;
        enabled = state.enabled;
        if (now < state.toggleUntil) announce = std::chrono::duration<float>(state.toggleUntil - now).count();
        if (enabled && state.listener.level == &player->getLevel()) {
            auto first = state.next + state.buffer.size() - state.pending;
            for (std::size_t i = 0; i < state.pending; ++i) {
                auto const& sound = state.buffer[(first + i) % state.buffer.size()];
                state.radar.add(sound.sample, settings.fadeSeconds);
            }
            state.pending = 0;
            markers = state.radar.indicators(camera, settings, width, height, now);
        }
    }
    if (settings.style == Style::Ring && !markers.empty()) {
        float strongest = 0;
        for (auto const& marker : markers) strongest = std::max(strongest, marker.opacity);
        auto const& any = markers.front();
        float radius = std::hypot(any.x - width / 2, any.y - height / 2);
        drawBaseRing(context, clip._x0 + width / 2, clip._y0 + height / 2, radius, 0.22f * strongest, settings.scale);
    }
    for (auto const& marker : markers) {
        drawMarker(context, marker, clip, settings, colors[static_cast<std::size_t>(marker.category)]);
    }
    if (announce > 0) drawToggle(context, clip, enabled, announce, settings.scale);
    if (!markers.empty() || announce > 0) context.flushText(0, std::nullopt);
}

void onKey(ll::event::KeyInputEvent& event) {
    auto client = ll::service::getClientInstance();
    std::lock_guard lock(state.mutex);
    if (!state.active || event.keyCode() != state.config.hotkey) return;
    auto alreadyHeld = std::exchange(state.keyHeld, event.isDown());
    if (!event.isDown() || alreadyHeld || event.isCancelled() || !client
        || !client->isInWorldAndNotShowingAnyMenuScreens()) return;
    state.enabled = !state.enabled;
    state.clearSounds();
    state.toggleUntil = Clock::now() + 1500ms;
}

class Mod {
public:
    bool load() {
        configPath = self().getConfigDir() / "config.json";
        reloadConfig();
        return true;
    }

    bool enable() {
        auto& bus = ll::event::EventBus::getInstance();
        auto owner = ll::mod::NativeMod::current();
        if (PlayLevelSound::hook() != 0 || PlayRegionSound::hook() != 0 || PlayDimensionSound::hook() != 0
            || PlayActorSound::hook() != 0 || PlaySyncedActorSound::hook() != 0) {
            self().getLogger().error("Could not install the SoundRadar sound hooks");
            disable();
            return false;
        }
        tick = bus.emplaceListener<ll::event::ClientLevelTickEvent>([this](auto& event) {
            auto client = ll::service::getClientInstance();
            Listener listener;
            if (auto* player = client ? client->getLocalPlayer() : nullptr) {
                listener = {&event.level(), player->getDimensionId(), actorId(*player), point(player->getFeetPos()),
                            point(player->getHeadPos()), {}};
                auto const& hit = player->getLevel().getHitResult();
                if (hit.mType == HitResultType::Tile) {
                    auto const& block = hit.mBlock;
                    listener.targetBlock = Point3{static_cast<float>(block.x) + 0.5f, static_cast<float>(block.y) + 0.5f,
                                                  static_cast<float>(block.z) + 0.5f};
                }
            }
            {
                std::lock_guard lock(state.mutex);
                if (!state.active) return;
                if (listener.level != state.listener.level || listener.dimension != state.listener.dimension) {
                    state.clearSounds();
                }
                state.listener = listener;
            }
            if (client && listener.level) installNamedHooks(*client);
            auto now = Clock::now();
            if (now >= nextConfigCheck) {
                nextConfigCheck = now + 1s;
                std::error_code error;
                auto modified = std::filesystem::last_write_time(configPath, error);
                if (!error && modified != configModified) reloadConfig();
            }
        }, ll::event::EventPriority::Normal, owner);
        exit = bus.emplaceListener<ll::event::ClientExitLevelEvent>([](auto&) {
            std::lock_guard lock(state.mutex);
            state.listener = {};
            state.clearSounds();
            state.keyHeld = false;
            state.toggleUntil = {};
        }, ll::event::EventPriority::Normal, owner);
        hud = bus.emplaceListener<ll::event::AfterUIRenderEvent>(render, ll::event::EventPriority::Low, owner);
        key = bus.emplaceListener<ll::event::KeyInputEvent>(onKey, ll::event::EventPriority::Normal, owner);
        std::lock_guard lock(state.mutex);
        state.active = true;
        return true;
    }

    bool disable() {
        {
            std::lock_guard lock(state.mutex);
            state.active = false;
            state.listener = {};
            state.clearSounds();
            state.keyHeld = false;
            state.toggleUntil = {};
        }
        auto& bus = ll::event::EventBus::getInstance();
        if (tick) bus.removeListener<ll::event::ClientLevelTickEvent>(std::exchange(tick, {}));
        if (exit) bus.removeListener<ll::event::ClientExitLevelEvent>(std::exchange(exit, {}));
        if (hud) bus.removeListener<ll::event::AfterUIRenderEvent>(std::exchange(hud, {}));
        if (key) bus.removeListener<ll::event::KeyInputEvent>(std::exchange(key, {}));
        PlayLevelSound::unhook();
        PlayRegionSound::unhook();
        PlayDimensionSound::unhook();
        PlayActorSound::unhook();
        PlaySyncedActorSound::unhook();
        {
            std::lock_guard lock(namedHooksMutex);
            PlayNamedSound::unhook();
            PlayNamedSoundOptions::unhook();
            PlayUiSound::unhook();
            namedHooksAttempted = false;
        }
        return true;
    }

private:
    static ll::mod::NativeMod& self() { return *ll::mod::NativeMod::current(); }

    void installNamedHooks(ClientInstance& client) {
        std::lock_guard lock(namedHooksMutex);
        if (namedHooksAttempted) return;
        {
            std::lock_guard stateLock(state.mutex);
            if (!state.active) return;
        }
        namedHooksAttempted = true;

        // These virtual methods have no 26.60.9 prelink exports. Resolve the
        // concrete implementation via its vtable once the client owns an engine.
        auto const& engine = *client.getSoundEngine();
        using NamedPlay = uint64 (SoundEngine::*)(
            std::string const&, Vec3 const&, float, float, std::optional<ServerSoundHandle>);
        using OptionsPlay = uint64 (SoundEngine::*)(PlaySoundOptions);
        namedSoundTarget = virtualTarget(engine, static_cast<NamedPlay>(&SoundEngine::play));
        namedOptionsTarget = virtualTarget(engine, static_cast<OptionsPlay>(&SoundEngine::play));
        uiSoundTarget = virtualTarget(engine, &SoundEngine::playUI);
        bool named = namedSoundTarget && PlayNamedSound::hook() == 0;
        bool options = namedOptionsTarget && PlayNamedSoundOptions::hook() == 0;
        if (!named) self().getLogger().warn("Could not hook SoundEngine::play by name and position");
        if (!options) self().getLogger().warn("Could not hook SoundEngine::play with options");
        namedHooksReady = named && options;
        if (!uiSoundTarget || PlayUiSound::hook() != 0)
            self().getLogger().warn("Could not hook SoundEngine::playUI for UI filtering");
    }

    void reloadConfig() {
        auto settings = loadConfig(self(), configPath);
        auto colors = settings.markerColors();
        std::error_code error;
        configModified = std::filesystem::last_write_time(configPath, error);
        std::lock_guard lock(state.mutex);
        if (state.config.enabled != settings.enabled) state.enabled = settings.enabled;
        if (state.config.hotkey != settings.hotkey) state.keyHeld = false;
        state.config = std::move(settings);
        state.colors = colors;
        state.clearSounds();
    }

    std::filesystem::path configPath;
    std::filesystem::file_time_type configModified{};
    Clock::time_point nextConfigCheck{};
    ll::event::ListenerPtr tick, exit, hud, key;
    std::mutex namedHooksMutex;
    bool namedHooksAttempted = false;
};

Mod mod;

} // namespace
} // namespace sound_radar

LL_REGISTER_MOD(sound_radar::Mod, sound_radar::mod)
