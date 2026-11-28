#pragma once
#include <cstdint>
#include <string_view>

namespace sound_radar {

enum class Category : std::uint8_t {
    Hostile,     // zombie, skeleton, creeper hiss, spider, phantom, warden, ...
    Neutral,     // enderman, wolf, iron golem, bee, piglin, ...
    Passive,     // cow, sheep, villager, chicken, ...
    Player,      // other players (not the local player)
    Explosion,   // explode, creeper/tnt fuse, end crystal, ...
    Projectile,  // bow/crossbow shot, arrow hit, trident, fireball, ...
    Block,       // break, place, door, chest, piston, ...
    Footstep,    // step/land sounds of any actor
    Ambient,     // cave, rain, thunder, water, lava pop, portal, ...
    Other,
    Ignore,      // UI, music, local-only noise — never shown
};

struct SoundSource {
    std::string_view levelSoundEvent; // magic_enum name of LevelSoundEvent, e.g. "Ambient", "Hurt", "Step", "Fuse"; empty if unknown
    std::string_view soundName;       // named sound, e.g. "mob.zombie.say", "random.explode"; empty if unknown
    std::string_view actorTypeId;     // e.g. "minecraft:zombie"; empty if no actor
    bool             actorIsPlayer = false;
};

Category       classify(SoundSource const& src);
std::string_view categoryKey(Category c);   // "hostile", "neutral", ... used in config
char           categoryGlyph(Category c);   // one ASCII letter for the HUD marker, e.g. 'H'
std::uint32_t  categoryColor(Category c);   // 0xAARRGGBB default colour

} // namespace sound_radar
