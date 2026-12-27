#include "Config.h"
#include "core/Caption.h"
#include "core/Subtitles.h"
#include "mod/LLCompat.h"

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
#include <mc/client/gui/ScreenRenderer.h>
#include <mc/client/gui/screens/ScreenContext.h>
#include <mc/client/renderer/Tessellator.h>
#include <mc/client/renderer/screen/MinecraftUIRenderContext.h>
#include <mc/common/client/renderer/helpers/MeshHelpers.h>
#include <mc/deps/minecraft_renderer/renderer/MaterialPtr.h>
#include <mc/deps/minecraft_renderer/resources/OffscreenCaptureDescription.h>
#include <mc/deps/renderer/ShaderColor.h>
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
#include <mc/world/gamemode/GameMode.h>

#include <algorithm>
#include <atomic>
#include <unordered_map>
#include <vector>
#include <array>
#include <cmath>
#include <mutex>
#include <numbers>
#include <optional>
#include <utility>

using llcompat::raw;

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
    std::vector<Point3> ownProjectiles; // current or last-seen positions of projectiles we threw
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
    SubtitleOverlay subtitles;
    Clock::time_point toggleUntil{};
    bool active = false;
    bool enabled = true;
    bool keyHeld = false;

    // Blocks the local player just placed, broke or is mining. Their sounds can arrive late (server
    // echo) after the crosshair has moved on, so match them by position for a short while.
    std::vector<std::pair<Point3, Clock::time_point>> ownBlocks;

    struct ThrowRay {
        Point3 origin;
        Point3 direction; // unit vector
        Clock::time_point time;
    };
    std::vector<ThrowRay> ownThrows; // items the local player used recently (throws, wind charges)

    void clearSounds() {
        count = 0;
        pending = 0;
        radar.clear();
        subtitles.clear();
        ownBlocks.clear();
        ownThrows.clear();
    }
};

State state;

// True when both SoundEngine::$play overloads are hooked. While true, a level sound event that never
// reaches the sound engine (ItemUseOn, Disappeared, Fly...) made no audible sound and is not shown.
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
    if (state.config.hideRain && source.soundName.starts_with("ambient.weather.rain")) return;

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
    char const* reason = dropped ? "body" : "";
    // Our own mining, placing and container use happen at the block we are looking at.
    if (!dropped && category == Category::Block && maybeLocal && listener.targetBlock
        && distanceSquared(*listener.targetBlock, position) <= 1.8f * 1.8f) {
        dropped = true;
        reason = "target";
    }
    if (!dropped && category == Category::Block && maybeLocal) {
        auto now = Clock::now();
        for (auto const& [block, time] : state.ownBlocks) {
            if (now - time <= 1500ms && distanceSquared(block, position) <= 1.f) {
                dropped = true;
                reason = "action";
                break;
            }
        }
    }
    // Our own throws (wind charges, snowballs, pearls...) land along the line we threw them. The
    // projectile can be too fast to be sampled near its impact, so also match against that line.
    if (!dropped && maybeLocal && (category == Category::Projectile || category == Category::Other
                                   || category == Category::Block)) {
        auto now = Clock::now();
        for (auto const& throwRay : state.ownThrows) {
            if (now - throwRay.time > 4s) continue;
            float vx = position.x - throwRay.origin.x;
            float vy = position.y - throwRay.origin.y;
            float vz = position.z - throwRay.origin.z;
            float along = vx * throwRay.direction.x + vy * throwRay.direction.y + vz * throwRay.direction.z;
            if (along < -1.5f) continue;
            float ax = vx - throwRay.direction.x * along;
            float ay = vy - throwRay.direction.y * along;
            float az = vz - throwRay.direction.z * along;
            float off = std::sqrt(ax * ax + ay * ay + az * az);
            if (off <= 2.5f + 0.1f * std::max(0.f, along)) {
                dropped = true;
                reason = "throw";
                break;
            }
        }
    }
    // Impacts of our own arrows, wind charges, pearls... (the burst itself carries no actor).
    if (!dropped && (category == Category::Explosion || category == Category::Projectile
                     || category == Category::Block || category == Category::Other)) {
        for (auto const& projectile : listener.ownProjectiles) {
            if (distanceSquared(projectile, position) <= 3.f * 3.f) {
                dropped = true;
                reason = "projectile";
                break;
            }
        }
    }
    if (state.config.debug && horizontal <= 12 && std::abs(dy) <= 6) {
        ll::mod::NativeMod::current()->getLogger().info(
            "[debug] {}{} path={} event={} name={} type={} id={} local={} player={} cat={} d=({:.2f},{:.2f},{:.2f})",
            dropped ? "DROP:" : "SHOW", reason, path == CapturePath::Level ? "level" : "named", source.levelSoundEvent,
            source.soundName, source.actorTypeId, id, listener.localActorId, source.actorIsPlayer,
            categoryKey(category), dx, dy, dz
        );
    }
    if (dropped) return;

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

    state.buffer[state.next] = {{position, category, id, now, captionFor(source, category)}, path};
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
        type = raw(identifier->mIdentifier.mFullName);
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
using NamedPlay = uint64 (SoundEngine::*)(
    std::string const&, Vec3 const&, float, float, std::optional<ServerSoundHandle>);
using OptionsPlay = uint64 (SoundEngine::*)(PlaySoundOptions);
static_assert(sizeof(std::optional<ServerSoundHandle>) > sizeof(std::uintptr_t));
static_assert(sizeof(PlaySoundOptions) > sizeof(std::uintptr_t));
LL_TYPE_INSTANCE_HOOK(PlayNamedSound, ll::memory::HookPriority::Normal, SoundEngine,
                      ll::memory::unchecked(static_cast<NamedPlay>(&SoundEngine::$play)), uint64,
                      std::string const& name, Vec3 const& pos, float volume, float pitch,
                      std::optional<ServerSoundHandle>& handle) {
    if (playingNamed) return origin(name, pos, volume, pitch, handle);
    NamedSoundScope scope;
    captureNamed(name, pos);
    return origin(name, pos, volume, pitch, handle);
}

LL_TYPE_INSTANCE_HOOK(PlayNamedSoundOptions, ll::memory::HookPriority::Normal, SoundEngine,
                      ll::memory::unchecked(static_cast<OptionsPlay>(&SoundEngine::$play)), uint64,
                      PlaySoundOptions& options) {
    if (playingNamed) return origin(options);
    NamedSoundScope scope;
    captureNamed(raw(options.mName), raw(options.mPosition));
    return origin(options);
}

LL_TYPE_INSTANCE_HOOK(PlayUiSound, ll::memory::HookPriority::Normal, SoundEngine, &SoundEngine::$playUI, uint64,
                      std::string const& name, float volume, float pitch) {
    NamedSoundScope scope;
    return origin(name, volume, pitch);
}

Point3 blockCentre(BlockPos const& pos) {
    return {static_cast<float>(pos.x) + 0.5f, static_cast<float>(pos.y) + 0.5f, static_cast<float>(pos.z) + 0.5f};
}

void recordOwnBlock(GameMode const& mode, BlockPos const& pos, std::optional<uchar> face) {
    if (!mode.mPlayer.isLocalPlayer()) return; // the integrated server runs its own GameMode too
    auto now = Clock::now();
    std::lock_guard lock(state.mutex);
    if (!state.active) return;
    std::erase_if(state.ownBlocks, [&](auto const& entry) { return now - entry.second > 1500ms; });
    state.ownBlocks.emplace_back(blockCentre(pos), now);
    if (face && *face < 6) {
        // A placed block goes next to the clicked face.
        constexpr int offsets[6][3]{{0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {-1, 0, 0}, {1, 0, 0}};
        auto const& o = offsets[*face];
        state.ownBlocks.emplace_back(blockCentre(BlockPos{pos.x + o[0], pos.y + o[1], pos.z + o[2]}), now);
    }
    if (state.ownBlocks.size() > 64) state.ownBlocks.erase(state.ownBlocks.begin());
}

LL_TYPE_INSTANCE_HOOK(OwnUseItem, ll::memory::HookPriority::Normal, GameMode, &GameMode::$useItem, bool,
                      ItemStack& item, HandSlot handSlot) {
    auto& player = static_cast<Player&>(mPlayer);
    if (player.isLocalPlayer()) {
        auto eye = point(player.getHeadPos());
        auto view = player.getViewVector();
        float length = std::sqrt(view.x * view.x + view.y * view.y + view.z * view.z);
        if (std::isfinite(length) && length > 0.001f) {
            auto now = Clock::now();
            std::lock_guard lock(state.mutex);
            if (state.active) {
                std::erase_if(state.ownThrows, [&](auto const& ray) { return now - ray.time > 4s; });
                state.ownThrows.push_back({eye, {view.x / length, view.y / length, view.z / length}, now});
                if (state.ownThrows.size() > 16) state.ownThrows.erase(state.ownThrows.begin());
            }
        }
    }
    return origin(item, handSlot);
}

LL_TYPE_INSTANCE_HOOK(OwnBuildBlock, ll::memory::HookPriority::Normal, GameMode, &GameMode::$buildBlock, bool,
                      BlockPos const& pos, uchar face, HandSlot handSlot, bool const isSimTick) {
    recordOwnBlock(*this, pos, face);
    return origin(pos, face, handSlot, isSimTick);
}

LL_TYPE_INSTANCE_HOOK(OwnStartDestroy, ll::memory::HookPriority::Normal, GameMode, &GameMode::$startDestroyBlock,
                      bool, BlockPos const& pos, uchar face, bool& hasDestroyedBlock) {
    recordOwnBlock(*this, pos, std::nullopt);
    return origin(pos, face, hasDestroyedBlock);
}

LL_TYPE_INSTANCE_HOOK(OwnContinueDestroy, ll::memory::HookPriority::Normal, GameMode,
                      &GameMode::$continueDestroyBlock, bool, BlockPos const& pos, uchar face, Vec3 const& playerPos,
                      bool& hasDestroyedBlock) {
    recordOwnBlock(*this, pos, std::nullopt);
    return origin(pos, face, playerPos, hasDestroyedBlock);
}

LL_TYPE_INSTANCE_HOOK(OwnDestroyBlock, ll::memory::HookPriority::Normal, GameMode, &GameMode::$destroyBlock, bool,
                      BlockPos const& pos, uchar face) {
    recordOwnBlock(*this, pos, std::nullopt);
    return origin(pos, face);
}

CameraView cameraView(ClientInstance& client, LocalPlayer const& player) {
    constexpr float Degrees = 180 / std::numbers::pi_v<float>;
    auto* renderer = client.getLevelRenderer();
    if (renderer && renderer->mLevelRendererPlayer.get()) {
        auto const& camera = *renderer->mLevelRendererPlayer.get();
        auto const& forward = raw(camera.mCameraForward);
        float horizontal = std::hypot(forward.x, forward.z);
        if (std::isfinite(horizontal) && std::isfinite(forward.y) && (horizontal > 0.001f || std::abs(forward.y) > 0.001f)) {
            auto const& up = raw(camera.mCameraUp);
            float yaw = std::atan2(-forward.x, forward.z) * Degrees;
            if (horizontal <= 0.001f) {
                float sign = forward.y > 0 ? -1.f : 1.f;
                yaw = std::atan2(-up.x * sign, up.z * sign) * Degrees;
            }
            return {point(raw(camera.mCameraPos)), yaw, -std::atan2(forward.y, horizontal) * Degrees};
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

void drawTextAligned(MinecraftUIRenderContext& context, float x, float y, float width, std::string value,
                     mce::Color const& color, float alpha, float scale, ui::TextAlignment align) {
    TextMeasureData measure{scale, 0.f, true, false, false, align};
    CaretMeasureData caret{0, false};
    context.drawDebugText(area(x, y, width, 10 * scale), std::move(value), color, alpha, align, measure, caret);
}

// Approximate width of the default Minecraft font in HUD units (scale 1: space 4, most glyphs 6,
// narrow glyphs 2-5, wide glyphs 7). Used only to size the subtitle box around the text.
float textWidth(std::string_view text, float scale) {
    float width = 0;
    for (unsigned char c : text) {
        float advance = 6;
        if (c == ' ') advance = 4;
        else if (c == 'i' || c == 'l' || c == 'I' || c == '!' || c == '.' || c == ',' || c == ':' || c == ';'
                 || c == '\'' || c == '|') advance = 2;
        else if (c == 't' || c == 'f' || c == 'k' || c == 'r' || c == '(' || c == ')' || c == '[' || c == ']'
                 || c == '<' || c == '>' || c == '{' || c == '}') advance = 5;
        else if (c == 'm' || c == 'w' || c == 'M' || c == 'W' || c == '@') advance = 7;
        width += advance;
    }
    return width * scale;
}

constexpr float PulseSeconds = 0.22f;
constexpr float RadiansPerDegree = std::numbers::pi_v<float> / 180;
constexpr float Tau = 2 * std::numbers::pi_v<float>;

float easeOut(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return 1 - (1 - t) * (1 - t);
}

// Every rectangle of a frame goes into one mesh. MinecraftUIRenderContext::fillRectangle issues a whole
// MeshHelpers::renderMeshImmediately per rectangle (colour passed as the shader colour), which cost ~7 ms
// per frame for a few hundred dots. The FillGradient screen material takes per-vertex colours instead,
// so the whole HUD becomes a single draw. Render thread only.
struct Quad {
    RectangleArea rect;
    mce::Color    color;
};
std::vector<Quad> quads;

// Offsets read from MinecraftUIRenderContext::fillRectangle and ScreenRenderer::fill in 1.26.60.5.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
static_assert(offsetof(MinecraftUIRenderContext, mScreenContext) == 0x10);
static_assert(offsetof(ScreenContext, currentShaderColor) == 0x30);
static_assert(offsetof(ScreenContext, tessellator) == 0xb0);
static_assert(offsetof(ShaderColor, dirty) == 0x10);
#pragma clang diagnostic pop

void fillQuad(MinecraftUIRenderContext&, RectangleArea const& rect, mce::Color const& color, float alpha) {
    quads.push_back({rect, mce::Color(color.r, color.g, color.b, alpha)});
}

void flushQuads(MinecraftUIRenderContext& context) {
    if (quads.empty()) return;
    ScreenContext& screen = context.mScreenContext;
    Tessellator&   tessellator = screen.tessellator;
    ShaderColor&   shader = screen.currentShaderColor;
    auto const&    material =
        ScreenRenderer::mScreenMaterials()[static_cast<int>(ScreenRenderer::ScreenMaterial::FillGradient)];
    auto previous = raw(shader.color);
    shader.color = mce::Color(1.f, 1.f, 1.f, 1.f);
    shader.dirty = true;
    tessellator.begin({}, mce::PrimitiveMode::QuadList, static_cast<int>(quads.size() * 4), false);
    for (auto const& [rect, color] : quads) {
        tessellator.color(color.r, color.g, color.b, color.a);
        // Same corner order as ScreenRenderer::fill.
        tessellator.vertex(rect._x0, rect._y1, 0);
        tessellator.vertex(rect._x1, rect._y1, 0);
        tessellator.vertex(rect._x1, rect._y0, 0);
        tessellator.vertex(rect._x0, rect._y0, 0);
    }
    MeshHelpers::renderMeshImmediately(screen, tessellator, material, OffscreenCaptureDescription{});
    shader.color = previous;
    shader.dirty = true;
    quads.clear();
}

void dot(MinecraftUIRenderContext& context, float x, float y, float size, mce::Color const& color, float alpha) {
    fillQuad(context, area(x - size / 2, y - size / 2, size, size), color, alpha);
}

// Text centred on (x, y); TextMeasureData.renderShadow adds the drop shadow for readability.
void drawLabel(MinecraftUIRenderContext& context, float x, float y, std::string value,
               mce::Color const& color, float alpha, float scale) {
    float box = 60 * scale;
    float top = y - 4.5f * scale;
    drawText(context, x - box / 2, top, box, std::move(value), color, alpha, scale);
}

// Small solid triangle pointing up (source above) or down (source below).
void drawElevation(MinecraftUIRenderContext& context, float x, float y, bool up, mce::Color const& color,
                   float alpha, float scale) {
    float px = std::max(0.6f, 0.9f * scale);
    for (int row = 0; row < 3; ++row) {
        float rowY = y + static_cast<float>(up ? row - 1 : 1 - row) * px;
        float half = static_cast<float>(row) * px + px / 2;
        fillQuad(context, area(x - half, rowY - px / 2, 2 * half, px), color, alpha);
    }
}

// Filled disc made of one horizontal strip per row.
void fillDisc(MinecraftUIRenderContext& context, float cx, float cy, float radius, mce::Color const& color,
              float alpha) {
    float row = std::max(0.5f, radius / 3);
    for (float y = -radius + row / 2; y < radius; y += row) {
        float half = std::sqrt(std::max(0.f, radius * radius - y * y));
        fillQuad(context, area(cx - half, cy + y - row / 2, 2 * half, row), color, alpha);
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
    constexpr int count = 36;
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
    float outline = 2 * scale;

    for (int pass = 0; pass < 2; ++pass) {
        bool shadow = pass == 0;
        // Dots overlap just enough to read as a solid band; spacing is tied to the smallest dot of the pass.
        float step = std::max(0.7f * (thickness + (shadow ? outline : 0)), 0.5f) / radius;
        for (float a = -halfArc; a <= halfArc + step / 2; a += step) {
            float edge = std::min(1.f, std::abs(a) / halfArc);
            float taper = 1 - edge * edge;
            float size = thickness * (0.75f + 0.25f * taper);
            float px = cx + std::sin(bearing + a) * radius;
            float py = cy - std::cos(bearing + a) * radius;
            if (shadow) dot(context, px, py, size + outline, mce::Color(0u), alpha * 0.55f * (0.4f + 0.6f * taper));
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
    float step = std::max(0.6f * thickness, 0.5f);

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

// "JavaSubtitles ON/OFF" pill under the crosshair, fading out at the end.
void drawToggle(MinecraftUIRenderContext& context, RectangleArea const& clip, bool enabled, float remaining,
                float scale) {
    float width = clip._x1 - clip._x0;
    float height = clip._y1 - clip._y0;
    float alpha = std::clamp(remaining / 0.3f, 0.f, 1.f);
    float textScale = 0.75f * scale;
    std::string_view name = "JavaSubtitles";
    std::string_view stateText = enabled ? "ON" : "OFF";
    float nameWidth = textWidth(name, textScale);
    float stateWidth = textWidth(stateText, textScale);
    float padding = 8 * scale;
    float gap = 4 * textScale;
    float pillWidth = nameWidth + stateWidth + gap + padding * 2;
    float pillHeight = 12 * scale;
    float pad = std::max(8.f, pillHeight / 2 + 2);
    float cx = clip._x0 + width / 2;
    float cy = clip._y0 + std::clamp(height / 2 + 48 * scale, pad, std::max(pad, height - pad));
    mce::Color accent(enabled ? 0x66BB6Au : 0xEF5350u);
    fillQuad(context, area(cx - pillWidth / 2, cy - pillHeight / 2, pillWidth, pillHeight), mce::Color(0u),
                          alpha * 0.6f);
    fillQuad(context, area(cx - pillWidth / 2, cy - pillHeight / 2, 2 * scale, pillHeight), accent, alpha);
    float left = cx - pillWidth / 2 + padding;
    float textY = cy - 4.5f * textScale;
    drawTextAligned(context, left, textY, nameWidth, std::string(name), mce::Color(0xFFFFFFu), alpha, textScale,
                    ui::TextAlignment::Left);
    drawTextAligned(context, left + nameWidth + gap, textY, stateWidth, std::string(stateText), accent, alpha,
                    textScale, ui::TextAlignment::Left);
}

// Java Edition's closed-caption overlay (SubtitleOverlay): a stack of black boxes anchored at the
// bottom right, one line per distinct caption, white text fading from 255 to 75 grey, and "<"/">"
// arrows at the box edges when the sound is outside the forward view cone.
void drawSubtitles(MinecraftUIRenderContext& context, RectangleArea const& clip,
                   std::vector<SubtitleLine> const& lines, RadarSettings const& settings) {
    if (lines.empty() || settings.opacity <= 0.01f) return;
    float scale = settings.scale;
    float viewWidth = clip._x1 - clip._x0;
    float viewHeight = clip._y1 - clip._y0;
    float maxText = 0;
    for (auto const& line : lines) maxText = std::max(maxText, textWidth(line.caption, scale));
    float arrowWidth = std::max(textWidth("<", scale), textWidth(">", scale));
    float spaceWidth = textWidth(" ", scale);
    float boxWidth = maxText + 2 * arrowWidth + 2 * spaceWidth;
    float halfWidth = boxWidth / 2;
    constexpr float RowStep = 10; // 9 px text plus 1 px gap
    float backgroundAlpha = std::clamp(settings.subtitleBackground, 0.f, 1.f) * settings.opacity;
    for (auto const& line : lines) {
        float centerX = clip._x0 + viewWidth - halfWidth - 2 * scale;
        float centerY = clip._y0 + viewHeight - 35 * scale - line.row * RowStep * scale;
        if (centerY + 5 * scale < clip._y0) break;
        float alpha = std::clamp(line.opacity, 0.f, 1.f);
        fillQuad(context, area(centerX - halfWidth - scale, centerY - 5 * scale, boxWidth + 2 * scale, 10 * scale),
                 mce::Color(0u), backgroundAlpha * alpha);
        float brightness = std::clamp(std::floor(line.brightness * 255.f) / 255.f, 0.f, 1.f);
        mce::Color color(brightness, brightness, brightness);
        float textY = centerY - 4.5f * scale;
        if (line.arrowRight) {
            drawTextAligned(context, centerX + halfWidth - arrowWidth, textY, arrowWidth, ">", color, alpha, scale,
                            ui::TextAlignment::Left);
        } else if (line.arrowLeft) {
            drawTextAligned(context, centerX - halfWidth, textY, arrowWidth, "<", color, alpha, scale,
                            ui::TextAlignment::Left);
        }
        drawTextAligned(context, centerX - halfWidth, textY, boxWidth, line.caption, color, alpha, scale,
                        ui::TextAlignment::Center);
    }
}

void render(ll::event::AfterUIRenderEvent& event) {
    if (event.screenView().getScreenName() != "hud_screen") return;
    auto client = ll::service::getClientInstance();
    if (!client || !client->isInWorldAndNotShowingAnyMenuScreens()) return;
    if (client->getOptions().getHideHud()) {
        std::lock_guard lock(state.mutex);
        state.pending = 0;
        return;
    }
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
    std::vector<SubtitleLine> subtitles;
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
                if (settings.style == Style::Subtitle) {
                    state.subtitles.add(sound.sample, settings);
                } else {
                    state.radar.add(sound.sample, settings.fadeSeconds);
                }
            }
            state.pending = 0;
            if (settings.style == Style::Subtitle) {
                subtitles = state.subtitles.lines(camera, settings, width, height, now);
            } else {
                markers = state.radar.indicators(camera, settings, width, height, now);
            }
        }
    }
    if (settings.style == Style::Subtitle) {
        drawSubtitles(context, clip, subtitles, settings);
    } else {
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
    }
    if (announce > 0) drawToggle(context, clip, enabled, announce, settings.scale);
    flushQuads(context);
    if (!markers.empty() || !subtitles.empty() || announce > 0) context.flushText(0, std::nullopt);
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
        migrateLegacyConfig();
        reloadConfig(true);
        return true;
    }

    bool enable() {
        auto& bus = ll::event::EventBus::getInstance();
        auto owner = ll::mod::NativeMod::current();
        bool level = install<PlayLevelSound>("Level::playSound (block position)")
                   & install<PlayRegionSound>("Level::playSound (region)")
                   & install<PlayDimensionSound>("Level::playSound (dimension)")
                   & install<PlayActorSound>("Actor::playSound")
                   & install<PlaySyncedActorSound>("Actor::playSynchronizedSound");
        if (!level) {
            self().getLogger().error("Could not install the JavaSubtitles sound hooks");
            disable();
            return false;
        }
        bool named = install<PlayNamedSound>("SoundEngine::play (name and position)");
        bool options = install<PlayNamedSoundOptions>("SoundEngine::play (options)");
        namedHooksReady.store(named && options, std::memory_order_relaxed);
        if (!install<PlayUiSound>("SoundEngine::playUI")) {
            self().getLogger().warn("UI sounds may show on the radar");
        }
        bool gameMode = install<OwnUseItem>("GameMode::useItem") & install<OwnBuildBlock>("GameMode::buildBlock")
                      & install<OwnStartDestroy>("GameMode::startDestroyBlock")
                      & install<OwnContinueDestroy>("GameMode::continueDestroyBlock")
                      & install<OwnDestroyBlock>("GameMode::destroyBlock");
        if (!gameMode) self().getLogger().warn("Own block and throw sounds may show on the radar");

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
                trackOwnProjectiles(event.level(), *player, listener.ownProjectiles);
            } else {
                ownProjectiles.clear();
            }
            {
                std::lock_guard lock(state.mutex);
                if (!state.active) return;
                if (listener.level != state.listener.level || listener.dimension != state.listener.dimension) {
                    state.clearSounds();
                }
                state.listener = listener;
            }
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
        // Only remove hooks this mod actually installed; a failed enable() stops part-way.
        for (auto* unhook : installedHooks) unhook();
        installedHooks.clear();
        namedHooksReady.store(false, std::memory_order_relaxed);
        return true;
    }

private:
    static ll::mod::NativeMod& self() { return *ll::mod::NativeMod::current(); }

    // v1.0.4 and earlier stored config under mods/SoundRadar/config/. Carry it over once when the
    // new config does not exist yet, so an update keeps the user's settings.
    void migrateLegacyConfig() {
        std::error_code error;
        if (std::filesystem::exists(configPath, error) || error) return;
        auto modsDir = self().getConfigDir().parent_path().parent_path();
        auto legacy = modsDir / "SoundRadar" / "config" / "config.json";
        if (!std::filesystem::is_regular_file(legacy, error) || error) return;
        std::filesystem::create_directories(configPath.parent_path(), error);
        if (error) return;
        std::filesystem::copy_file(legacy, configPath, std::filesystem::copy_options::overwrite_existing, error);
        if (!error) {
            self().getLogger().info("Migrated config from {}", legacy.string());
        }
    }

    // Installs one hook, records it for disable() and names it in the log when it fails.
    template <class Hook>
    bool install(char const* name) {
        if (Hook::hook() != 0) {
            self().getLogger().warn("Could not hook {}", name);
            return false;
        }
        installedHooks.push_back(+[] { Hook::unhook(); });
        return true;
    }

    // A failed read (for example while an editor is still writing) is retried on the next checks while the
    // file keeps the same timestamp; after a few failures that version is skipped until the file changes,
    // so a broken file does not repeat the warning every second.
    static constexpr int ConfigRetries = 3;

    void reloadConfig(bool initial = false) {
        std::error_code error;
        auto modified = std::filesystem::last_write_time(configPath, error);
        auto loaded = loadConfig(self(), configPath);
        if (!loaded) {
            if (!error && ++configFailures >= ConfigRetries) {
                configModified = modified;
                configFailures = 0;
            }
            if (!initial) return;
            loaded = Config{};
        } else {
            configFailures = 0;
            // Re-read the timestamp: loading can write a migrated config.
            configModified = std::filesystem::last_write_time(configPath, error);
        }
        auto settings = std::move(*loaded);
        auto colors = settings.markerColors();
        std::lock_guard lock(state.mutex);
        if (state.config.enabled != settings.enabled) state.enabled = settings.enabled;
        if (state.config.hotkey != settings.hotkey) state.keyHeld = false;
        state.config = std::move(settings);
        state.colors = colors;
        state.clearSounds();
    }

    struct TrackedProjectile {
        Point3 position;
        Clock::time_point lastSeen;
        bool own = false;
    };

    // Projectiles thrown by the local player: owned by us, or first seen right at our eyes (the owner
    // field is not always synced to the client). Mobs (pets) and dropped items are never projectiles.
    // Impact sounds play a moment after the entity is removed, so keep the last position briefly.
    void trackOwnProjectiles(Level& level, LocalPlayer const& player, std::vector<Point3>& out) {
        auto now = Clock::now();
        auto owner = player.getOrCreateUniqueID();
        auto head = point(player.getHeadPos());
        for (auto* actor : level.getRuntimeActorList()) {
            if (!actor || actor == &player || actor->isPlayer() || actor->hasCategory(ActorCategory::Mob)
                || actor->hasCategory(ActorCategory::Item)) continue;
            auto id = actorId(*actor);
            if (!id) continue;
            auto position = point(actor->getPosition());
            auto [entry, added] = ownProjectiles.try_emplace(id);
            if (added) entry->second.own = actor->getOwnerId() == owner || distanceSquared(position, head) <= 2.5f * 2.5f;
            entry->second.position = position;
            entry->second.lastSeen = now;
        }
        std::erase_if(ownProjectiles, [&](auto const& entry) { return now - entry.second.lastSeen > 1s; });
        out.clear();
        for (auto const& [id, projectile] : ownProjectiles) {
            if (projectile.own) out.push_back(projectile.position);
        }
    }

    std::unordered_map<std::int64_t, TrackedProjectile> ownProjectiles;
    std::filesystem::path configPath;
    std::filesystem::file_time_type configModified{};
    int configFailures = 0;
    std::vector<void (*)()> installedHooks;
    Clock::time_point nextConfigCheck{};
    ll::event::ListenerPtr tick, exit, hud, key;
};

Mod mod;

} // namespace
} // namespace sound_radar

LL_REGISTER_MOD(sound_radar::Mod, sound_radar::mod)
