// Standalone classifier tests: plain main(), no framework. Returns non-zero when anything fails.
//
// Build from the SoundRadar folder (Developer/LLVM shell):
//   clang-cl /std:c++20 /EHsc /utf-8 /W4 /I src\core src\core\Classifier.cpp tests\ClassifierTest.cpp /Fe:build-tests\classifier_test.exe
// Or with MSVC:  cl /nologo /std:c++20 /EHsc /utf-8 /W4 /Isrc\core src\core\Classifier.cpp tests\ClassifierTest.cpp /Fe:build-tests\classifier_test.exe
// Run:
//   build-tests\classifier_test.exe

#include "../src/core/Classifier.h"

#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

using namespace sound_radar;
using namespace std::string_view_literals;

namespace {

int g_failures = 0;
int g_checks   = 0;

constexpr char const* kCategoryName[] = {
    "hostile", "neutral", "passive", "player", "explosion", "projectile", "block", "footstep", "ambient", "other", "ignore",
};

char const* nameOf(Category c) {
    const auto index = static_cast<std::size_t>(c);
    return index < std::size(kCategoryName) ? kCategoryName[index] : "?";
}

std::string show(std::string_view s) {
    return s.empty() ? std::string{"-"} : std::string{s};
}

void checkCategory(char const* label, SoundSource const& src, Category expected) {
    ++g_checks;
    const Category actual = classify(src);
    if (actual != expected) {
        ++g_failures;
        std::printf("FAIL %-40s event=%-22s name=%-26s actor=%-28s player=%d -> %s (expected %s)\n",
                    label,
                    show(src.levelSoundEvent).c_str(),
                    show(src.soundName).c_str(),
                    show(src.actorTypeId).c_str(),
                    src.actorIsPlayer ? 1 : 0,
                    nameOf(actual),
                    nameOf(expected));
    }
}

void check(bool ok, char const* what) {
    ++g_checks;
    if (!ok) {
        ++g_failures;
        std::printf("FAIL %s\n", what);
    }
}

// Event-only case.
void eventCase(char const* label, std::string_view event, Category expected) {
    checkCategory(label, SoundSource{event, {}, {}, false}, expected);
}

// Named-sound-only case.
void nameCase(char const* label, std::string_view name, Category expected) {
    checkCategory(label, SoundSource{{}, name, {}, false}, expected);
}

// Actor-only case.
void actorCase(char const* label, std::string_view actor, Category expected) {
    checkCategory(label, SoundSource{{}, {}, actor, false}, expected);
}

} // namespace

int main() {
    // =====================================================================
    // Hostile
    // =====================================================================
    {
        struct Row {
            char const*      label;
            std::string_view event;
            std::string_view name;
            std::string_view actor;
            Category         expected;
        };
        static constexpr Row kRows[] = {
            {"zombie ambient", "Ambient", {}, "minecraft:zombie", Category::Hostile},
            {"creeper hiss", "Ambient", {}, "minecraft:creeper", Category::Hostile},
            {"skeleton hurt", "Hurt", {}, "minecraft:skeleton", Category::Hostile},
            {"phantom screech", "Screech", {}, "minecraft:phantom", Category::Hostile},
            {"warden roar", "Roar", {}, "minecraft:warden", Category::Hostile},
            {"blaze breathe", "Breathe", {}, "minecraft:blaze", Category::Hostile},
            {"wither shoot", "Shoot", {}, "minecraft:wither", Category::Projectile},
            {"enderman glare", "Stare", {}, "minecraft:enderman", Category::Neutral},
            {"creeper ignore fuse word", {}, {}, "minecraft:creeper", Category::Hostile},
            {"magma cube step", "Step", {}, "minecraft:magma_cube", Category::Footstep},
            {"drowned water death", "DeathInWater", {}, "minecraft:drowned", Category::Hostile},
            {"spider say", "Ambient", "mob.spider.say", {}, Category::Hostile},
            {"husk idle", {}, "mob.husk.ambient", {}, Category::Hostile},
            {"stray hurt", {}, "mob.stray.hurt", {}, Category::Hostile},
            {"pillager", {}, "mob.pillager.idle", {}, Category::Hostile},
            {"hoglin angry", {}, "mob.hoglin.angry", {}, Category::Neutral},
            {"warden sonic", {}, "mob.warden.sonic_boom", {}, Category::Hostile},
        };
        for (auto const& r : kRows) {
            checkCategory(r.label, SoundSource{r.event, r.name, r.actor, false}, r.expected);
        }
    }

    // =====================================================================
    // Neutral / passive
    // =====================================================================
    {
        struct Row {
            char const*      label;
            std::string_view name;
            std::string_view actor;
            Category         expected;
        };
        static constexpr Row kRows[] = {
            {"cow", "mob.cow.say", {}, Category::Passive},
            {"sheep", "mob.sheep.say", {}, Category::Passive},
            {"villager idle", "mob.villager.idle", {}, Category::Passive},
            {"chicken", "mob.chicken.say", {}, Category::Passive},
            {"pig", "mob.pig.say", {}, Category::Passive},
            {"wolf bark", "mob.wolf.bark", {}, Category::Neutral},
            {"iron golem hit", "mob.irongolem.hit", {}, Category::Neutral},
            {"bee loop", "mob.bee.loop", {}, Category::Neutral},
            {"goat", "mob.goat.ambient", {}, Category::Neutral},
            {"piglin", "mob.piglin.angry", {}, Category::Neutral},
            {"zombie pigman", "mob.zombiepig.zpig", {}, Category::Neutral},
            {"polar bear", "mob.polarbear.idle", {}, Category::Neutral},
            {"baby wolf", "mob.baby_wolf.bark", {}, Category::Neutral},
            {"actor horse", {}, "minecraft:horse", Category::Passive},
            {"actor axolotl", {}, "minecraft:axolotl", Category::Passive},
            {"actor villager", {}, "minecraft:villager_v2", Category::Passive},
            {"actor golem", {}, "minecraft:iron_golem", Category::Neutral},
            {"actor creeper", {}, "minecraft:creeper", Category::Hostile},
            {"actor piglin brute", {}, "minecraft:piglin_brute", Category::Hostile},
            {"actor happy ghast", {}, "minecraft:happy_ghast", Category::Passive},
        };
        for (auto const& r : kRows) {
            checkCategory(r.label, SoundSource{{}, r.name, r.actor, false}, r.expected);
        }
    }

    // =====================================================================
    // Player
    // =====================================================================
    checkCategory("player flag", SoundSource{"Hurt", {}, {}, true}, Category::Player);
    checkCategory("player actor step", SoundSource{"Step", "step.grass", "minecraft:player", false}, Category::Player);
    checkCategory("player actor break", SoundSource{"Break", {}, "minecraft:player", false}, Category::Player);
    checkCategory("mob.player.hurt", SoundSource{{}, "mob.player.hurt_on_fire", {}, false}, Category::Player);
    checkCategory("game.player.hurt", SoundSource{{}, "game.player.hurt", {}, false}, Category::Player);
    checkCategory("player by namespace only", SoundSource{{}, {}, "player", false}, Category::Player);

    // =====================================================================
    // Explosion
    // =====================================================================
    eventCase("Explode", "Explode", Category::Explosion);
    eventCase("Fuse", "Fuse", Category::Explosion);
    eventCase("LargeBlast", "LargeBlast", Category::Explosion);
    eventCase("Blast", "Blast", Category::Explosion);
    nameCase("random.explode", "random.explode", Category::Explosion);
    nameCase("random.fuse", "random.fuse", Category::Explosion);
    nameCase("firework.blast", "firework.blast", Category::Explosion);
    actorCase("tnt actor", "minecraft:tnt", Category::Explosion);
    actorCase("end crystal", "minecraft:end_crystal", Category::Explosion);
    actorCase("tnt minecart", "minecraft:tnt_minecart", Category::Explosion);
    checkCategory("creeper fuse", SoundSource{"Fuse", {}, "minecraft:creeper", false}, Category::Explosion);
    checkCategory("own tnt still explosion", SoundSource{"Explode", {}, "minecraft:player", false}, Category::Explosion);

    // =====================================================================
    // Projectile
    // =====================================================================
    eventCase("TridentThrow", "TridentThrow", Category::Projectile);
    eventCase("CrossbowShoot", "CrossbowShoot", Category::Projectile);
    eventCase("CrossbowLoadingStart", "CrossbowLoadingStart", Category::Projectile);
    eventCase("Bow", "Bow", Category::Projectile);
    eventCase("Bow hit", "BowHit", Category::Projectile);
    eventCase("Shoot", "Shoot", Category::Projectile);
    eventCase("WindChargeBurst", "WindChargeBurst", Category::Projectile);
    eventCase("SonicBoom", "SonicBoom", Category::Projectile);
    nameCase("crossbow.shoot", "crossbow.shoot", Category::Projectile);
    nameCase("random.bowhit", "random.bowhit", Category::Projectile);
    nameCase("item.trident.throw", "item.trident.throw", Category::Projectile);
    nameCase("firework.shoot", "firework.shoot", Category::Projectile);
    actorCase("arrow", "minecraft:arrow", Category::Projectile);
    actorCase("shulker bullet", "minecraft:shulker_bullet", Category::Projectile);
    actorCase("fireball", "minecraft:fireball", Category::Projectile);
    checkCategory("skeleton shoot", SoundSource{"Shoot", {}, "minecraft:skeleton", false}, Category::Projectile);
    checkCategory("throw snowball", SoundSource{"Throw", {}, "", false}, Category::Projectile);

    // =====================================================================
    // Block
    // =====================================================================
    eventCase("Break", "Break", Category::Block);
    eventCase("AbsorbBlock", "AbsorbBlock", Category::Block);
    eventCase("Place", "Place", Category::Block);
    eventCase("DoorOpen", "DoorOpen", Category::Block);
    eventCase("DoorClose", "DoorClose", Category::Block);
    eventCase("TrapdoorOpen", "TrapdoorOpen", Category::Block);
    eventCase("FenceGateClose", "FenceGateClose", Category::Block);
    eventCase("ChestOpen", "ChestOpen", Category::Block);
    eventCase("BarrelClose", "BarrelClose", Category::Block);
    eventCase("PistonOut", "PistonOut", Category::Block);
    eventCase("BreakBlock", "BreakBlock", Category::Block);
    eventCase("Glass", "Glass", Category::Block);
    eventCase("ButtonClickOn", "ButtonClickOn", Category::Block);
    eventCase("TrialSpawnerOpenShutter", "TrialSpawnerOpenShutter", Category::Block);
    eventCase("VaultActivate", "VaultActivate", Category::Block);
    eventCase("CaveVinesPickBerries", "CaveVinesPickBerries", Category::Block);
    nameCase("dig.stone", "dig.stone", Category::Block);
    nameCase("break.stone", "break.stone", Category::Block);
    nameCase("place.stone", "place.stone", Category::Block);
    nameCase("hit.stone", "hit.stone", Category::Block);
    nameCase("open.wooden_door", "open.wooden_door", Category::Block);
    nameCase("random.chestopen", "random.chestopen", Category::Block);
    nameCase("block.stone.place", "block.stone.place", Category::Block);
    nameCase("block.chest.open", "block.chest.open", Category::Block);
    nameCase("random.anvil_use", "random.anvil_use", Category::Block);
    nameCase("scrape", "scrape", Category::Block);
    nameCase("lodestone_compass.link_compass_to_lodestone", "lodestone_compass.link_compass_to_lodestone", Category::Block);
    nameCase("beacon.activate", "beacon.activate", Category::Block);
    checkCategory("zombie breaks a door", SoundSource{"DoorOpen", {}, "minecraft:zombie", false}, Category::Block);
    checkCategory("villager opens door", SoundSource{"DoorOpen", {}, "minecraft:villager", false}, Category::Block);

    // =====================================================================
    // Footstep
    // =====================================================================
    eventCase("Step", "Step", Category::Footstep);
    eventCase("Fall", "Fall", Category::Footstep);
    eventCase("Land", "Land", Category::Footstep);
    eventCase("StepBaby", "StepBaby", Category::Footstep);
    eventCase("Gallop", "Gallop", Category::Footstep);
    eventCase("HeavyStep", "HeavyStep", Category::Footstep);
    nameCase("step.grass", "step.grass", Category::Footstep);
    nameCase("footfall.step.grass", "footfall.step.grass", Category::Footstep);
    nameCase("step.stone", "step.stone", Category::Footstep);
    nameCase("land.stone", "land.stone", Category::Footstep);
    nameCase("block.stone.step", "block.stone.step", Category::Footstep);
    nameCase("block.wood.step", "block.wood.step", Category::Footstep);
    nameCase("jump.wool", "jump.wool", Category::Footstep);
    nameCase("mob.zombie.step", "mob.zombie.step", Category::Footstep);
    nameCase("unknown mob step", "mob.unknownthing.step", Category::Footstep);
    checkCategory("zombie step", SoundSource{"Step", {}, "minecraft:zombie", false}, Category::Footstep);
    checkCategory("horse gallop", SoundSource{"Gallop", {}, "minecraft:horse", false}, Category::Footstep);

    // =====================================================================
    // Ambient
    // =====================================================================
    eventCase("AmbientCave", "AmbientCave", Category::Ambient);
    eventCase("Activate", "Activate", Category::Ambient);
    eventCase("Thunder", "Thunder", Category::Ambient);
    eventCase("LavaPop", "LavaPop", Category::Ambient);
    eventCase("Portal", "Portal", Category::Ambient);
    eventCase("PointedDripstoneDripWater", "PointedDripstoneDripWater", Category::Ambient);
    eventCase("BubblePop", "BubblePop", Category::Ambient);
    eventCase("SculkShriekerShriek", "SculkShriekerShriek", Category::Ambient);
    nameCase("ambient.weather.rain", "ambient.weather.rain", Category::Ambient);
    nameCase("ambient.weather.thunder", "ambient.weather.thunder", Category::Ambient);
    nameCase("ambient.cave", "ambient.cave", Category::Ambient);
    nameCase("liquid.lava", "liquid.lava", Category::Ambient);
    nameCase("liquid.water", "liquid.water", Category::Ambient);
    nameCase("random.fizz", "random.fizz", Category::Ambient);
    nameCase("random.splash", "random.splash", Category::Ambient);
    nameCase("portal.portal", "portal.portal", Category::Ambient);
    nameCase("fire.fire", "fire.fire", Category::Ambient);
    nameCase("bubble.pop", "bubble.pop", Category::Ambient);
    nameCase("bloom.sculk_catalyst", "bloom.sculk_catalyst", Category::Ambient);
    nameCase("beacon.power", "beacon.power", Category::Ambient);

    // =====================================================================
    // Other
    // =====================================================================
    eventCase("Drink", "Drink", Category::Other);
    eventCase("Eat", "Eat", Category::Other);
    eventCase("EquipChain", "EquipChain", Category::Other);
    nameCase("random.eat", "random.eat", Category::Other);
    nameCase("armor.equip_iron", "armor.equip_iron", Category::Other);
    nameCase("mob.mymob.say", "mob.mymob.say", Category::Other);
    checkCategory("empty source", SoundSource{{}, {}, {}, false}, Category::Other);
    checkCategory("Undefined event", SoundSource{"Undefined", {}, {}, false}, Category::Other);

    // =====================================================================
    // Ignore
    // =====================================================================
    eventCase("UICartographyTableUse", "UICartographyTableUse", Category::Ignore);
    eventCase("Deny", "Deny", Category::Ignore);
    eventCase("RecordCat", "RecordCat", Category::Ignore);
    eventCase("RecordNull", "RecordNull", Category::Ignore);
    nameCase("ui.reject", "ui.reject", Category::Ignore);
    nameCase("ui.drawer_open", "ui.drawer_open", Category::Ignore);
    nameCase("music.game", "music.game", Category::Ignore);
    nameCase("record.cat", "record.cat", Category::Ignore);
    nameCase("hud.bubble.pop", "hud.bubble.pop", Category::Ignore);
    nameCase("random.toast", "random.toast", Category::Ignore);
    nameCase("experience pickup", "random.orb", Category::Ignore);
    nameCase("level-up sound", "random.levelup", Category::Ignore);
    eventCase("level-up event without a name", "LevelUp", Category::Ignore);
    checkCategory("experience pickup attributed to player",
                  SoundSource{"Pop", "random.orb", "minecraft:player", true}, Category::Ignore);
    nameCase("item pickup pop", "random.pop", Category::Other);
    nameCase("camera.take_picture", "camera.take_picture", Category::Ignore);
    nameCase("sign.dye.use", "sign.dye.use", Category::Ignore);
    nameCase("game.player.die", "game.player.die", Category::Ignore);
    nameCase("lodestone_compass.other", "lodestone_compass.other", Category::Ignore);

    // =====================================================================
    // Priority between conflicting signals
    // =====================================================================
    checkCategory("zombie + Explode", SoundSource{"Explode", {}, "minecraft:zombie", false}, Category::Explosion);
    checkCategory("zombie + Step", SoundSource{"Step", {}, "minecraft:zombie", false}, Category::Footstep);
    checkCategory("creeper + Ambient", SoundSource{"Ambient", {}, "minecraft:creeper", false}, Category::Hostile);
    checkCategory("zombie + UI", SoundSource{"UICartographyTableUse", {}, "minecraft:zombie", false}, Category::Ignore);
    checkCategory("player + mob.spider.say", SoundSource{{}, "mob.spider.say", "minecraft:player", false}, Category::Player);
    checkCategory("creeper + fuse", SoundSource{"Fuse", {}, "minecraft:creeper", false}, Category::Explosion);

    // =====================================================================
    // Actor id robustness
    // =====================================================================
    actorCase("unqualified id", "zombie", Category::Hostile);
    actorCase("double namespace", "minecraft:minecraft:zombie", Category::Hostile);
    actorCase("plural id", "minecraft:hoglins", Category::Neutral);
    actorCase("endermen plural", "minecraft:endermen", Category::Neutral);
    actorCase("unknown id", "minecraft:mymob", Category::Other);
    checkCategory("custom namespace + mob sound", SoundSource{{}, "mob.spider.say", "customns/zombie", false},
                  Category::Hostile);
    eventCase("unknown event", "SomeFutureEvent", Category::Other);

    // =====================================================================
    // categoryKey / categoryGlyph / categoryColor
    // =====================================================================
    bool keysUnique   = true;
    bool glyphsUnique = true;
    bool coloursOpaque = true;
    for (int i = 0; i < 11; ++i) {
        for (int j = i + 1; j < 11; ++j) {
            if (categoryKey(static_cast<Category>(i)) == categoryKey(static_cast<Category>(j))) {
                keysUnique = false;
            }
            if (categoryGlyph(static_cast<Category>(i)) == categoryGlyph(static_cast<Category>(j))) {
                glyphsUnique = false;
            }
        }
    }
    for (int i = 0; i < 11; ++i) {
        const auto c = static_cast<Category>(i);
        const std::uint32_t colour = categoryColor(c);
        if (categoryKey(c).empty()) {
            keysUnique = false;
        }
        if (c != Category::Ignore && (colour >> 24) != 0xFFu) {
            coloursOpaque = false;
        }
        const char glyph = categoryGlyph(c);
        if (c != Category::Ignore && (glyph <= ' ' || glyph > '~')) {
            glyphsUnique = false;
        }
    }
    check(keysUnique, "categoryKey: every category has a distinct, non-empty key");
    check(glyphsUnique, "categoryGlyph: every category has a distinct glyph");
    check(coloursOpaque, "categoryColor: every drawn category is opaque");
    check(categoryColor(Category::Ignore) == 0u, "categoryColor(Ignore) is fully transparent");
    check(categoryKey(Category::Hostile) == "hostile"sv, "categoryKey(Hostile) == hostile");
    check(categoryKey(Category::Neutral) == "neutral"sv, "categoryKey(Neutral) == neutral");
    check(categoryKey(Category::Passive) == "passive"sv, "categoryKey(Passive) == passive");
    check(categoryKey(Category::Player) == "player"sv, "categoryKey(Player) == player");
    check(categoryKey(Category::Explosion) == "explosion"sv, "categoryKey(Explosion) == explosion");
    check(categoryKey(Category::Projectile) == "projectile"sv, "categoryKey(Projectile) == projectile");
    check(categoryKey(Category::Block) == "block"sv, "categoryKey(Block) == block");
    check(categoryKey(Category::Footstep) == "footstep"sv, "categoryKey(Footstep) == footstep");
    check(categoryKey(Category::Ambient) == "ambient"sv, "categoryKey(Ambient) == ambient");
    check(categoryKey(Category::Other) == "other"sv, "categoryKey(Other) == other");
    check(categoryKey(Category::Ignore) == "ignore"sv, "categoryKey(Ignore) == ignore");
    check(categoryGlyph(Category::Hostile) == 'H', "glyph H");
    check(categoryGlyph(Category::Neutral) == 'N', "glyph N");
    check(categoryGlyph(Category::Passive) == 'P', "glyph P");
    check(categoryGlyph(Category::Player) == 'p', "glyph p");
    check(categoryGlyph(Category::Explosion) == 'X', "glyph X");
    check(categoryGlyph(Category::Projectile) == 'A', "glyph A");
    check(categoryGlyph(Category::Block) == 'B', "glyph B");
    check(categoryGlyph(Category::Footstep) == 'F', "glyph F");
    check(categoryGlyph(Category::Ambient) == 'E', "glyph E");
    check(categoryGlyph(Category::Other) == '*', "glyph *");

    // =====================================================================
    // Mutation safety: views into a local buffer must not be stored.
    // =====================================================================
    {
        std::string const cookie = "mob.zombie.say";
        const Category first = classify(SoundSource{{}, std::string_view{cookie}, {}, false});
        const Category second = classify(SoundSource{{}, std::string_view{cookie}, {}, false});
        check(first == second && first == Category::Hostile, "repeated calls are stable");
    }

    std::printf("%d checks, %d failed\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
