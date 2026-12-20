// JavaSubtitles classifier: pure C++20, standard library only.
// No LeviLamina includes — this file must build on its own (tests/ClassifierTest.cpp).
//
// Data sources (see NOTES-deepseek.md for details):
//   * LevelSoundEvent enumerator names: LeviLamina 26.60.9 headers
//     include/mc/deps/shared_types/legacy/LevelSoundEvent.h
//   * Actor type ids: LeviLamina 26.60.9 headers include/mc/world/actor/ActorType.h,
//     mapped to vanilla "minecraft:<id>" identifiers.
//   * Named sound keys: Mojang/bedrock-samples resource_pack/sounds/sound_definitions.json
//     plus the long-standing legacy keys (random.*, mob.*, entity.*, ...).
//
// Lookups are O(log n) or O(1) over constexpr tables; no allocation per call.

#include "Classifier.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>

namespace sound_radar {
namespace {

using namespace std::string_view_literals;

constexpr Category kHostile    = Category::Hostile;
constexpr Category kNeutral    = Category::Neutral;
constexpr Category kPassive    = Category::Passive;
constexpr Category kPlayer     = Category::Player;
constexpr Category kExplosion  = Category::Explosion;
constexpr Category kProjectile = Category::Projectile;
constexpr Category kBlock      = Category::Block;
constexpr Category kFootstep   = Category::Footstep;
constexpr Category kAmbient    = Category::Ambient;
constexpr Category kOther      = Category::Other;
constexpr Category kIgnore     = Category::Ignore;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

constexpr bool startsWith(std::string_view s, std::string_view prefix) noexcept {
    return s.size() >= prefix.size() && s.substr(0, prefix.size()) == prefix;
}

constexpr bool endsWith(std::string_view s, std::string_view suffix) noexcept {
    return s.size() >= suffix.size() && s.substr(s.size() - suffix.size()) == suffix;
}

// ---------------------------------------------------------------------------
// LevelSoundEvent rules — decisive event types only.
// Sorted by name (magic_enum name == enumerator name) so we can binary search;
// the static_asserts below keep the tables honest.
// ---------------------------------------------------------------------------

struct EventRule {
    std::string_view name;
    Category         category;
};

constexpr std::array kEventRules{
    // --- blocks, containers, redstone, workstations ---
    EventRule{"AbsorbBlock"sv, kBlock},
    // --- ambient world noise ---
    EventRule{"Activate"sv, kAmbient},
    // --- non-positional or self-inflicted actions ---
    EventRule{"AddChest"sv, kOther},
    EventRule{"Ambient"sv, kAmbient},
    EventRule{"AmbientAdditionBasaltDeltas"sv, kAmbient},
    EventRule{"AmbientAdditionCrimsonForest"sv, kAmbient},
    EventRule{"AmbientAdditionNetherWastes"sv, kAmbient},
    EventRule{"AmbientAdditionSoulsandValley"sv, kAmbient},
    EventRule{"AmbientAdditionWarpedForest"sv, kAmbient},
    EventRule{"AmbientCandle"sv, kAmbient},
    EventRule{"AmbientCave"sv, kAmbient},
    EventRule{"AmbientInAir"sv, kAmbient},
    EventRule{"AmbientInWater"sv, kAmbient},
    EventRule{"AmbientLoopBasaltDeltas"sv, kAmbient},
    EventRule{"AmbientLoopCrimsonForest"sv, kAmbient},
    EventRule{"AmbientLoopNetherWastes"sv, kAmbient},
    EventRule{"AmbientLoopSoulsandValley"sv, kAmbient},
    EventRule{"AmbientLoopWarpedForest"sv, kAmbient},
    EventRule{"AmbientMoodBasaltDeltas"sv, kAmbient},
    EventRule{"AmbientMoodCrimsonForest"sv, kAmbient},
    EventRule{"AmbientMoodNetherWastes"sv, kAmbient},
    EventRule{"AmbientMoodSoulsandValley"sv, kAmbient},
    EventRule{"AmbientMoodWarpedForest"sv, kAmbient},
    EventRule{"AmbientUnderwaterEnter"sv, kAmbient},
    EventRule{"AmbientUnderwaterExit"sv, kAmbient},
    EventRule{"AmethystBlockChime"sv, kAmbient},
    EventRule{"AnvilUse"sv, kBlock},
    EventRule{"ApplyEffectBadOmen"sv, kOther},
    EventRule{"ApplyEffectRaidOmen"sv, kOther},
    EventRule{"ApplyEffectTrialOmen"sv, kOther},
    EventRule{"ArmadilloBrush"sv, kOther},
    EventRule{"Armor"sv, kOther},
    EventRule{"ArmorPlace"sv, kOther},
    EventRule{"Attach"sv, kOther},
    EventRule{"BambooSaplingPlace"sv, kBlock},
    EventRule{"BarrelClose"sv, kBlock},
    EventRule{"BarrelOpen"sv, kBlock},
    EventRule{"BeaconActivate"sv, kBlock},
    EventRule{"BeaconAmbient"sv, kAmbient},
    EventRule{"BeaconDeactivate"sv, kBlock},
    EventRule{"BeehiveDrip"sv, kAmbient},
    EventRule{"BeehiveEnter"sv, kAmbient},
    EventRule{"BeehiveExit"sv, kAmbient},
    EventRule{"BeehiveShear"sv, kAmbient},
    EventRule{"BeehiveWork"sv, kAmbient},
    EventRule{"Bell"sv, kOther},
    EventRule{"BigDripleafTiltDown"sv, kBlock},
    EventRule{"BigDripleafTiltUp"sv, kBlock},
    EventRule{"Blast"sv, kExplosion},
    EventRule{"BlastFurnaceUse"sv, kBlock},
    EventRule{"BlockClick"sv, kBlock},
    EventRule{"BlockClickFail"sv, kBlock},
    EventRule{"BottleDragonBreath"sv, kOther},
    EventRule{"BottleEmpty"sv, kOther},
    EventRule{"BottleFill"sv, kOther},
    EventRule{"Bounce"sv, kOther},
    // --- projectiles ---
    EventRule{"Bow"sv, kProjectile},
    EventRule{"BowHit"sv, kProjectile},
    EventRule{"Break"sv, kBlock},
    EventRule{"BreakBaby"sv, kBlock},
    EventRule{"BreakBlock"sv, kBlock},
    EventRule{"BreakDecoratedPot"sv, kBlock},
    EventRule{"BreakLeashKnot"sv, kOther},
    EventRule{"BreezeWindChargeBurst"sv, kProjectile},
    EventRule{"Brush"sv, kOther},
    EventRule{"BrushCompleted"sv, kOther},
    EventRule{"BubbleColumnDownwards"sv, kAmbient},
    EventRule{"BubbleColumnUpwards"sv, kAmbient},
    EventRule{"BubbleDownInside"sv, kAmbient},
    EventRule{"BubblePop"sv, kAmbient},
    EventRule{"BubbleUpInside"sv, kAmbient},
    EventRule{"BucketEmptyFish"sv, kOther},
    EventRule{"BucketEmptyLandAnimal"sv, kOther},
    EventRule{"BucketEmptyLava"sv, kOther},
    EventRule{"BucketEmptyPowderSnow"sv, kOther},
    EventRule{"BucketEmptyWater"sv, kOther},
    EventRule{"BucketFillFish"sv, kOther},
    EventRule{"BucketFillLandAnimal"sv, kOther},
    EventRule{"BucketFillLava"sv, kOther},
    EventRule{"BucketFillPowderSnow"sv, kOther},
    EventRule{"BucketFillWater"sv, kOther},
    EventRule{"BulletHit"sv, kProjectile},
    EventRule{"BundleDropContents"sv, kBlock},
    EventRule{"BundleInsert"sv, kBlock},
    EventRule{"BundleRemoveOne"sv, kBlock},
    EventRule{"Burp"sv, kOther},
    EventRule{"ButtonClickOff"sv, kBlock},
    EventRule{"ButtonClickOn"sv, kBlock},
    EventRule{"CakeAddCandle"sv, kBlock},
    EventRule{"CampfireCrackle"sv, kAmbient},
    EventRule{"CartographyTableUse"sv, kBlock},
    EventRule{"CaveVinesPickBerries"sv, kBlock},
    EventRule{"ChestClosed"sv, kBlock},
    EventRule{"ChestOpen"sv, kBlock},
    EventRule{"ComposterEmpty"sv, kBlock},
    EventRule{"ComposterFill"sv, kBlock},
    EventRule{"ComposterFillLayer"sv, kBlock},
    EventRule{"ComposterReady"sv, kBlock},
    EventRule{"ConduitActivate"sv, kBlock},
    EventRule{"ConduitAmbient"sv, kAmbient},
    EventRule{"ConduitDeactivate"sv, kBlock},
    EventRule{"ConduitShort"sv, kAmbient},
    EventRule{"CopperBulbTurnOff"sv, kBlock},
    EventRule{"CopperBulbTurnOn"sv, kBlock},
    EventRule{"CopperWaxOff"sv, kBlock},
    EventRule{"CopperWaxOn"sv, kBlock},
    EventRule{"CrafterCraft"sv, kBlock},
    EventRule{"CrafterDisableSlot"sv, kBlock},
    EventRule{"CrafterFail"sv, kBlock},
    EventRule{"CreakingHeartTrail"sv, kAmbient},
    EventRule{"CrossbowLoadingEnd"sv, kProjectile},
    EventRule{"CrossbowLoadingMiddle"sv, kProjectile},
    EventRule{"CrossbowLoadingStart"sv, kProjectile},
    EventRule{"CrossbowQuickChargeEnd"sv, kProjectile},
    EventRule{"CrossbowQuickChargeMiddle"sv, kProjectile},
    EventRule{"CrossbowQuickChargeStart"sv, kProjectile},
    EventRule{"CrossbowShoot"sv, kProjectile},
    EventRule{"Deactivate"sv, kAmbient},
    EventRule{"DecoratedPotInsert"sv, kBlock},
    // --- local-only: UI, music, jukebox discs ---
    EventRule{"Deny"sv, kIgnore},
    EventRule{"Detach"sv, kOther},
    EventRule{"Dismount"sv, kOther},
    EventRule{"DoorClose"sv, kBlock},
    EventRule{"DoorOpen"sv, kBlock},
    EventRule{"Drink"sv, kOther},
    EventRule{"DrinkMilk"sv, kOther},
    EventRule{"Eat"sv, kOther},
    EventRule{"EjectBlock"sv, kBlock},
    EventRule{"EnchantingTableUse"sv, kOther},
    EventRule{"EndPortalCreated"sv, kBlock},
    EventRule{"EnderChestClosed"sv, kBlock},
    EventRule{"EnderChestOpen"sv, kBlock},
    EventRule{"EnderEyePlaced"sv, kBlock},
    EventRule{"EquipChain"sv, kOther},
    EventRule{"EquipCopper"sv, kOther},
    EventRule{"EquipDiamond"sv, kOther},
    EventRule{"EquipElytra"sv, kOther},
    EventRule{"EquipGeneric"sv, kOther},
    EventRule{"EquipGold"sv, kOther},
    EventRule{"EquipIron"sv, kOther},
    EventRule{"EquipLeather"sv, kOther},
    EventRule{"EquipNetherite"sv, kOther},
    EventRule{"EquipWolf"sv, kOther},
    EventRule{"Explode"sv, kExplosion},
    EventRule{"ExtinguishCandle"sv, kBlock},
    EventRule{"ExtinguishFire"sv, kAmbient},
    // --- footsteps / landings ---
    EventRule{"Fall"sv, kFootstep},
    EventRule{"FallBig"sv, kFootstep},
    EventRule{"FallSmall"sv, kFootstep},
    EventRule{"FenceGateClose"sv, kBlock},
    EventRule{"FenceGateOpen"sv, kBlock},
    EventRule{"Fire"sv, kAmbient},
    EventRule{"FireworkBlast"sv, kExplosion},
    EventRule{"FireworksRocket"sv, kExplosion},
    EventRule{"Fizz"sv, kAmbient},
    EventRule{"FletchingTableUse"sv, kBlock},
    EventRule{"Fly"sv, kOther},
    EventRule{"FurnaceUse"sv, kBlock},
    EventRule{"Fuse"sv, kExplosion},
    EventRule{"Gallop"sv, kFootstep},
    EventRule{"GeyserContinuousEruptionActive"sv, kAmbient},
    EventRule{"GeyserContinuousEruptionStart"sv, kAmbient},
    EventRule{"GeyserEruptionActive"sv, kAmbient},
    EventRule{"GeyserEruptionStart"sv, kAmbient},
    EventRule{"Glass"sv, kBlock},
    EventRule{"GrindstoneUse"sv, kBlock},
    EventRule{"HeavyStep"sv, kFootstep},
    EventRule{"HoneybottleDrink"sv, kOther},
    EventRule{"HornBreak"sv, kOther},
    EventRule{"IceBallBreak"sv, kProjectile},
    EventRule{"IceBombHit"sv, kProjectile},
    EventRule{"Ignite"sv, kAmbient},
    EventRule{"ItemFizz"sv, kOther},
    EventRule{"ItemGiven"sv, kOther},
    EventRule{"ItemTaken"sv, kOther},
    EventRule{"ItemThrown"sv, kOther},
    EventRule{"ItemUseOn"sv, kOther},
    EventRule{"Jump"sv, kOther},
    EventRule{"JumpPrevent"sv, kOther},
    EventRule{"JumpToBlock"sv, kOther},
    EventRule{"LTReactionMiscExplosion"sv, kExplosion},
    EventRule{"Land"sv, kFootstep},
    EventRule{"LargeBlast"sv, kExplosion},
    EventRule{"Lava"sv, kAmbient},
    EventRule{"LavaPop"sv, kAmbient},
    EventRule{"LeadBreak"sv, kOther},
    EventRule{"LeadLeash"sv, kOther},
    EventRule{"LeadUnleash"sv, kOther},
    EventRule{"LecternBookPlace"sv, kBlock},
    EventRule{"LeverClick"sv, kBlock},
    EventRule{"LinkCompassToLodestone"sv, kBlock},
    EventRule{"LoomUse"sv, kBlock},
    EventRule{"Milk"sv, kOther},
    EventRule{"MilkSuspiciously"sv, kOther},
    EventRule{"Mount"sv, kOther},
    EventRule{"Note"sv, kOther},
    EventRule{"OminousBottleEndUse"sv, kOther},
    EventRule{"OminousItemSpawnerAboutToSpawnItem"sv, kIgnore},
    EventRule{"OminousItemSpawnerSpawnItem"sv, kBlock},
    EventRule{"OminousItemSpawnerSpawnItemBegin"sv, kBlock},
    EventRule{"PauseGrowth"sv, kOther},
    EventRule{"PistonIn"sv, kBlock},
    EventRule{"PistonOut"sv, kBlock},
    EventRule{"Place"sv, kBlock},
    EventRule{"PlaceInWater"sv, kBlock},
    EventRule{"PlaceLeashKnot"sv, kOther},
    EventRule{"Plop"sv, kAmbient},
    EventRule{"PointedDripstoneCauldronDripLava"sv, kAmbient},
    EventRule{"PointedDripstoneCauldronDripWater"sv, kAmbient},
    EventRule{"PointedDripstoneDripLava"sv, kAmbient},
    EventRule{"PointedDripstoneDripWater"sv, kAmbient},
    EventRule{"Portal"sv, kAmbient},
    EventRule{"PortalTravel"sv, kAmbient},
    EventRule{"PotionBrewed"sv, kOther},
    EventRule{"PowerOff"sv, kBlock},
    EventRule{"PowerOn"sv, kBlock},
    EventRule{"PressurePlateClickOff"sv, kBlock},
    EventRule{"PressurePlateClickOn"sv, kBlock},
    EventRule{"PumpkinCarve"sv, kBlock},
    EventRule{"PushedByPlayer"sv, kOther},
    EventRule{"RaidHorn"sv, kOther},
    EventRule{"Record11"sv, kIgnore},
    EventRule{"Record13"sv, kIgnore},
    EventRule{"Record5"sv, kIgnore},
    EventRule{"RecordBlocks"sv, kIgnore},
    EventRule{"RecordBounce"sv, kIgnore},
    EventRule{"RecordCat"sv, kIgnore},
    EventRule{"RecordChirp"sv, kIgnore},
    EventRule{"RecordCreator"sv, kIgnore},
    EventRule{"RecordCreatorMusicBox"sv, kIgnore},
    EventRule{"RecordFar"sv, kIgnore},
    EventRule{"RecordLavaChicken"sv, kIgnore},
    EventRule{"RecordMall"sv, kIgnore},
    EventRule{"RecordMellohi"sv, kIgnore},
    EventRule{"RecordNull"sv, kIgnore},
    EventRule{"RecordOtherside"sv, kIgnore},
    EventRule{"RecordPigstep"sv, kIgnore},
    EventRule{"RecordPlaying"sv, kIgnore},
    EventRule{"RecordPrecipice"sv, kIgnore},
    EventRule{"RecordRelic"sv, kIgnore},
    EventRule{"RecordStal"sv, kIgnore},
    EventRule{"RecordStrad"sv, kIgnore},
    EventRule{"RecordTears"sv, kIgnore},
    EventRule{"RecordWait"sv, kIgnore},
    EventRule{"RecordWard"sv, kIgnore},
    EventRule{"Reflect"sv, kProjectile},
    EventRule{"ResetGrowth"sv, kOther},
    EventRule{"RespawnAnchorAmbient"sv, kAmbient},
    EventRule{"RespawnAnchorCharge"sv, kBlock},
    EventRule{"RespawnAnchorDeplete"sv, kBlock},
    EventRule{"RespawnAnchorSetSpawn"sv, kBlock},
    EventRule{"Saddle"sv, kOther},
    EventRule{"SaddleInWater"sv, kOther},
    EventRule{"Scrape"sv, kBlock},
    EventRule{"SculkCatalystBloom"sv, kAmbient},
    EventRule{"SculkCharge"sv, kAmbient},
    EventRule{"SculkSensorPlace"sv, kBlock},
    EventRule{"SculkSensorPowerOff"sv, kBlock},
    EventRule{"SculkSensorPowerOn"sv, kBlock},
    EventRule{"SculkShriekerPlace"sv, kBlock},
    EventRule{"SculkShriekerShriek"sv, kAmbient},
    EventRule{"SculkSpread"sv, kAmbient},
    EventRule{"ShatterDecoratedPot"sv, kBlock},
    EventRule{"Shear"sv, kOther},
    EventRule{"Shoot"sv, kProjectile},
    EventRule{"ShulkerBoxClosed"sv, kBlock},
    EventRule{"ShulkerBoxOpen"sv, kBlock},
    EventRule{"SlimeLanding"sv, kFootstep},
    EventRule{"SmithingTableUse"sv, kBlock},
    EventRule{"SmokerUse"sv, kBlock},
    EventRule{"SonicBoom"sv, kProjectile},
    EventRule{"SoulEscapeLoud"sv, kAmbient},
    EventRule{"SoulEscapeQuiet"sv, kAmbient},
    EventRule{"Splash"sv, kAmbient},
    EventRule{"SpongeAbsorb"sv, kBlock},
    EventRule{"SquishBig"sv, kOther},
    EventRule{"SquishSmall"sv, kOther},
    EventRule{"StateChange"sv, kOther},
    EventRule{"Step"sv, kFootstep},
    EventRule{"StepBaby"sv, kFootstep},
    EventRule{"StepLava"sv, kFootstep},
    EventRule{"StepSand"sv, kFootstep},
    EventRule{"StonecutterUse"sv, kBlock},
    EventRule{"StopUsingSpyglass"sv, kOther},
    EventRule{"StrawBedBreakLeave"sv, kBlock},
    EventRule{"Swim"sv, kOther},
    EventRule{"TakePicture"sv, kOther},
    EventRule{"TheEndLightFlash"sv, kAmbient},
    EventRule{"Throw"sv, kProjectile},
    EventRule{"Thunder"sv, kAmbient},
    EventRule{"TrapdoorClose"sv, kBlock},
    EventRule{"TrapdoorOpen"sv, kBlock},
    EventRule{"TrialSpawnerAmbient"sv, kBlock},
    EventRule{"TrialSpawnerAmbientOminous"sv, kBlock},
    EventRule{"TrialSpawnerChargeActivate"sv, kBlock},
    EventRule{"TrialSpawnerCloseShutter"sv, kBlock},
    EventRule{"TrialSpawnerDetectPlayer"sv, kBlock},
    EventRule{"TrialSpawnerEjectItem"sv, kBlock},
    EventRule{"TrialSpawnerOpenShutter"sv, kBlock},
    EventRule{"TrialSpawnerSpawnMob"sv, kBlock},
    EventRule{"TridentHit"sv, kProjectile},
    EventRule{"TridentHitGround"sv, kProjectile},
    EventRule{"TridentReturn"sv, kProjectile},
    EventRule{"TridentRiptide1"sv, kProjectile},
    EventRule{"TridentRiptide2"sv, kProjectile},
    EventRule{"TridentRiptide3"sv, kProjectile},
    EventRule{"TridentThrow"sv, kProjectile},
    EventRule{"TridentThunder"sv, kProjectile},
    EventRule{"TurtleEggBreak"sv, kBlock},
    EventRule{"TurtleEggCrack"sv, kBlock},
    EventRule{"Twinkle"sv, kOther},
    EventRule{"UICartographyTableUse"sv, kIgnore},
    EventRule{"UILoomUse"sv, kIgnore},
    EventRule{"UIStonecutterUse"sv, kIgnore},
    EventRule{"UnequipGeneric"sv, kOther},
    EventRule{"UnequipWolf"sv, kOther},
    EventRule{"Unsaddle"sv, kOther},
    EventRule{"UseSmithingTable"sv, kOther},
    EventRule{"UseSpyglass"sv, kOther},
    EventRule{"VaultActivate"sv, kBlock},
    EventRule{"VaultAmbient"sv, kBlock},
    EventRule{"VaultCloseShutter"sv, kBlock},
    EventRule{"VaultDeactivate"sv, kBlock},
    EventRule{"VaultEjectItem"sv, kBlock},
    EventRule{"VaultInsertItem"sv, kBlock},
    EventRule{"VaultOpenShutter"sv, kBlock},
    EventRule{"Water"sv, kAmbient},
    EventRule{"WaxedSignInteractFail"sv, kBlock},
    EventRule{"WindChargeBurst"sv, kProjectile},
};

template <std::size_t N>
constexpr bool isSortedByName(std::array<EventRule, N> const& table) noexcept {
    for (std::size_t i = 1; i < N; ++i) {
        if (!(table[i - 1].name < table[i].name)) {
            return false;
        }
    }
    return true;
}

static_assert(isSortedByName(kEventRules), "kEventRules must be sorted by name");

// ---------------------------------------------------------------------------
// actor types: ActorType enumerator -> vanilla name -> category
// ---------------------------------------------------------------------------

struct ActorEntry {
    std::string_view id; // vanilla id without the "minecraft:" prefix
    Category         category;
};

constexpr std::array kActorTable{
    ActorEntry{"agent"sv, kPassive},
    ActorEntry{"allay"sv, kPassive},
    ActorEntry{"armadillo"sv, kPassive},
    ActorEntry{"armor_stand"sv, kNeutral},
    ActorEntry{"arrow"sv, kProjectile},
    ActorEntry{"axolotl"sv, kPassive},
    ActorEntry{"bat"sv, kPassive},
    ActorEntry{"bee"sv, kNeutral},
    ActorEntry{"blaze"sv, kHostile},
    ActorEntry{"boat"sv, kOther},
    ActorEntry{"bogged"sv, kHostile},
    ActorEntry{"breeze"sv, kHostile},
    ActorEntry{"breeze_wind_charge"sv, kProjectile},
    ActorEntry{"camel"sv, kPassive},
    ActorEntry{"camel_husk"sv, kHostile},
    ActorEntry{"cat"sv, kPassive},
    ActorEntry{"cave_spider"sv, kHostile},
    ActorEntry{"chalkboard"sv, kOther},
    ActorEntry{"chest_boat"sv, kOther},
    ActorEntry{"chicken"sv, kPassive},
    ActorEntry{"cod"sv, kPassive},
    ActorEntry{"copper_golem"sv, kPassive},
    ActorEntry{"cow"sv, kPassive},
    ActorEntry{"creaking"sv, kHostile},
    ActorEntry{"creeper"sv, kHostile},
    ActorEntry{"dolphin"sv, kPassive},
    ActorEntry{"donkey"sv, kPassive},
    ActorEntry{"dragon_fireball"sv, kProjectile},
    ActorEntry{"drowned"sv, kHostile},
    ActorEntry{"egg"sv, kProjectile},
    ActorEntry{"elder_guardian"sv, kHostile},
    ActorEntry{"end_crystal"sv, kExplosion},
    ActorEntry{"ender_dragon"sv, kHostile},
    ActorEntry{"ender_pearl"sv, kProjectile},
    ActorEntry{"enderman"sv, kNeutral},
    ActorEntry{"endermite"sv, kHostile},
    ActorEntry{"evocation_fang"sv, kHostile},
    ActorEntry{"evocation_illager"sv, kHostile},
    ActorEntry{"experience_bottle"sv, kProjectile},
    ActorEntry{"experience_orb"sv, kOther},
    ActorEntry{"eye_of_ender_signal"sv, kProjectile},
    ActorEntry{"falling_block"sv, kOther},
    ActorEntry{"fireball"sv, kProjectile},
    ActorEntry{"fireworks_rocket"sv, kExplosion},
    ActorEntry{"fishing_hook"sv, kOther},
    ActorEntry{"fox"sv, kPassive},
    ActorEntry{"frog"sv, kPassive},
    ActorEntry{"ghast"sv, kHostile},
    ActorEntry{"glow_squid"sv, kPassive},
    ActorEntry{"goat"sv, kNeutral},
    ActorEntry{"guardian"sv, kHostile},
    ActorEntry{"happy_ghast"sv, kPassive},
    ActorEntry{"hoglin"sv, kNeutral},
    ActorEntry{"horse"sv, kPassive},
    ActorEntry{"husk"sv, kHostile},
    ActorEntry{"ice_bomb"sv, kProjectile},
    ActorEntry{"iron_golem"sv, kNeutral},
    ActorEntry{"item"sv, kOther},
    ActorEntry{"leash_knot"sv, kOther},
    ActorEntry{"lightning_bolt"sv, kAmbient},
    ActorEntry{"lingering_potion"sv, kProjectile},
    ActorEntry{"llama"sv, kNeutral},
    ActorEntry{"llama_spit"sv, kProjectile},
    ActorEntry{"magma_cube"sv, kHostile},
    ActorEntry{"minecart"sv, kOther},
    ActorEntry{"mooshroom"sv, kPassive},
    ActorEntry{"moving_block"sv, kOther},
    ActorEntry{"mule"sv, kPassive},
    ActorEntry{"nautilus"sv, kPassive},
    ActorEntry{"npc"sv, kNeutral},
    ActorEntry{"ocelot"sv, kPassive},
    ActorEntry{"painting"sv, kOther},
    ActorEntry{"panda"sv, kPassive},
    ActorEntry{"parched"sv, kHostile},
    ActorEntry{"parrot"sv, kPassive},
    ActorEntry{"phantom"sv, kHostile},
    ActorEntry{"pig"sv, kPassive},
    ActorEntry{"piglin"sv, kNeutral},
    ActorEntry{"piglin_brute"sv, kHostile},
    ActorEntry{"pillager"sv, kHostile},
    ActorEntry{"player"sv, kPlayer},
    ActorEntry{"polar_bear"sv, kNeutral},
    ActorEntry{"pufferfish"sv, kPassive},
    ActorEntry{"rabbit"sv, kPassive},
    ActorEntry{"ravager"sv, kHostile},
    ActorEntry{"salmon"sv, kPassive},
    ActorEntry{"sheep"sv, kPassive},
    ActorEntry{"shulker"sv, kHostile},
    ActorEntry{"shulker_bullet"sv, kProjectile},
    ActorEntry{"silverfish"sv, kHostile},
    ActorEntry{"skeleton"sv, kHostile},
    ActorEntry{"skeleton_horse"sv, kNeutral},
    ActorEntry{"slime"sv, kHostile},
    ActorEntry{"small_fireball"sv, kProjectile},
    ActorEntry{"sniffer"sv, kPassive},
    ActorEntry{"snow_golem"sv, kNeutral},
    ActorEntry{"snowball"sv, kProjectile},
    ActorEntry{"spider"sv, kHostile},
    ActorEntry{"squid"sv, kPassive},
    ActorEntry{"stray"sv, kHostile},
    ActorEntry{"strider"sv, kPassive},
    ActorEntry{"sulfur_cube"sv, kHostile},
    ActorEntry{"tadpole"sv, kPassive},
    ActorEntry{"thrown_egg"sv, kProjectile},
    ActorEntry{"thrown_potion"sv, kProjectile},
    ActorEntry{"tnt"sv, kExplosion},
    ActorEntry{"tnt_minecart"sv, kExplosion},
    ActorEntry{"trader_llama"sv, kNeutral},
    ActorEntry{"trading_llama"sv, kNeutral},
    ActorEntry{"trident"sv, kProjectile},
    ActorEntry{"tropical_fish"sv, kPassive},
    ActorEntry{"turtle"sv, kPassive},
    ActorEntry{"vex"sv, kHostile},
    ActorEntry{"villager"sv, kPassive},
    ActorEntry{"villager_v2"sv, kPassive},
    ActorEntry{"vindicator"sv, kHostile},
    ActorEntry{"wandering_trader"sv, kPassive},
    ActorEntry{"warden"sv, kHostile},
    ActorEntry{"wind_charge"sv, kProjectile},
    ActorEntry{"witch"sv, kHostile},
    ActorEntry{"wither"sv, kHostile},
    ActorEntry{"wither_skeleton"sv, kHostile},
    ActorEntry{"wither_skull"sv, kProjectile},
    ActorEntry{"wither_skull_dangerous"sv, kProjectile},
    ActorEntry{"wolf"sv, kNeutral},
    ActorEntry{"zoglin"sv, kHostile},
    ActorEntry{"zombie"sv, kHostile},
    ActorEntry{"zombie_horse"sv, kNeutral},
    ActorEntry{"zombie_nautilus"sv, kHostile},
    ActorEntry{"zombie_pigman"sv, kNeutral},
    ActorEntry{"zombie_villager"sv, kNeutral},
    ActorEntry{"zombie_villager_v2"sv, kNeutral},
};

// ---------------------------------------------------------------------------
// named sound keys
// ---------------------------------------------------------------------------

// Actions that show up as the third segment of "mob.<id>.<action>". They prevent a server-invented
// "mob.dirt.step" from being read as a mob id.
constexpr std::array<std::string_view, 57> kActionSegments{
    "ambient"sv,   "angry"sv,     "attack"sv,    "bark"sv,      "bite"sv,      "break"sv,     "breathe"sv,   "celebrate"sv, "charge"sv,
    "death"sv,     "dig"sv,       "dirt"sv,      "eat"sv,       "flap"sv,      "flop"sv,      "freeze"sv,    "gallop"sv,    "grass"sv,
    "gravel"sv,    "growl"sv,     "hit"sv,       "hop"sv,       "hurt"sv,      "idle"sv,      "ink_squirt"sv, "jump"sv,      "land"sv,
    "landing"sv,   "loop"sv,      "meow"sv,      "milk"sv,      "moan"sv,      "place"sv,     "pollinate"sv, "purr"sv,      "purreow"sv,
    "retreat"sv,   "roar"sv,      "sand"sv,      "say"sv,       "scream"sv,    "screech"sv,   "shear"sv,     "shoot"sv,     "sit"sv,
    "sniff"sv,     "spawn"sv,     "spin"sv,      "splash"sv,    "stand"sv,     "stare"sv,     "step"sv,      "stone"sv,     "swim"sv,
    "throw"sv,     "walk"sv,      "wood"sv,
};

// Action words that mean someone is walking, for unknown mob ids.
constexpr std::array<std::string_view, 5> kStepWords{
    "land"sv,     "landing"sv,  "step"sv,     "step_lava"sv, "step_sand"sv,
};

// "mob.<id>.*" ids present in sound_definitions.json (and the legacy spellings).
struct MobSoundRule {
    std::string_view id;
    Category         category;
};

constexpr std::array kMobSoundTable{
    MobSoundRule{"agent"sv, kNeutral},
    MobSoundRule{"allay"sv, kPassive},
    MobSoundRule{"armadillo"sv, kPassive},
    MobSoundRule{"armor_stand"sv, kOther},
    MobSoundRule{"axolotl"sv, kPassive},
    MobSoundRule{"baby_cat"sv, kPassive},
    MobSoundRule{"baby_chicken"sv, kPassive},
    MobSoundRule{"baby_cow"sv, kPassive},
    MobSoundRule{"baby_horse"sv, kPassive},
    MobSoundRule{"baby_nautilus"sv, kPassive},
    MobSoundRule{"baby_pig"sv, kPassive},
    MobSoundRule{"baby_sheep"sv, kPassive},
    MobSoundRule{"baby_wolf"sv, kNeutral},
    MobSoundRule{"baby_zombie"sv, kHostile},
    MobSoundRule{"bat"sv, kPassive},
    MobSoundRule{"bee"sv, kNeutral},
    MobSoundRule{"big_pig"sv, kPassive},
    MobSoundRule{"blaze"sv, kHostile},
    MobSoundRule{"bogged"sv, kHostile},
    MobSoundRule{"breeze"sv, kHostile},
    MobSoundRule{"camel"sv, kPassive},
    MobSoundRule{"camel_husk"sv, kHostile},
    MobSoundRule{"cat"sv, kPassive},
    MobSoundRule{"chicken"sv, kPassive},
    MobSoundRule{"cod"sv, kPassive},
    MobSoundRule{"copper_golem"sv, kPassive},
    MobSoundRule{"cow"sv, kPassive},
    MobSoundRule{"creaking"sv, kHostile},
    MobSoundRule{"creeper"sv, kHostile},
    MobSoundRule{"dolphin"sv, kPassive},
    MobSoundRule{"donkey"sv, kPassive},
    MobSoundRule{"dragon"sv, kHostile},
    MobSoundRule{"drowned"sv, kHostile},
    MobSoundRule{"elder_guardian"sv, kHostile},
    MobSoundRule{"elderguardian"sv, kHostile},
    MobSoundRule{"ender_dragon"sv, kHostile},
    MobSoundRule{"enderdragon"sv, kHostile},
    MobSoundRule{"enderman"sv, kNeutral},
    MobSoundRule{"endermen"sv, kNeutral},
    MobSoundRule{"endermite"sv, kHostile},
    MobSoundRule{"evocation_fangs"sv, kHostile},
    MobSoundRule{"evocation_illager"sv, kHostile},
    MobSoundRule{"fish"sv, kPassive},
    MobSoundRule{"fox"sv, kPassive},
    MobSoundRule{"frog"sv, kPassive},
    MobSoundRule{"ghast"sv, kHostile},
    MobSoundRule{"ghastling"sv, kPassive},
    MobSoundRule{"glow_squid"sv, kPassive},
    MobSoundRule{"goat"sv, kNeutral},
    MobSoundRule{"guardian"sv, kHostile},
    MobSoundRule{"happy_ghast"sv, kPassive},
    MobSoundRule{"hoglin"sv, kNeutral},
    MobSoundRule{"horse"sv, kPassive},
    MobSoundRule{"husk"sv, kHostile},
    MobSoundRule{"iron_golem"sv, kNeutral},
    MobSoundRule{"irongolem"sv, kNeutral},
    MobSoundRule{"llama"sv, kNeutral},
    MobSoundRule{"magma_cube"sv, kHostile},
    MobSoundRule{"magmacube"sv, kHostile},
    MobSoundRule{"mini_pig"sv, kPassive},
    MobSoundRule{"moody_cow"sv, kPassive},
    MobSoundRule{"mooshroom"sv, kPassive},
    MobSoundRule{"mule"sv, kPassive},
    MobSoundRule{"nautilus"sv, kPassive},
    MobSoundRule{"ocelot"sv, kPassive},
    MobSoundRule{"panda"sv, kPassive},
    MobSoundRule{"panda_baby"sv, kPassive},
    MobSoundRule{"parched"sv, kHostile},
    MobSoundRule{"parrot"sv, kPassive},
    MobSoundRule{"phantom"sv, kHostile},
    MobSoundRule{"picky_chicken"sv, kPassive},
    MobSoundRule{"pig"sv, kPassive},
    MobSoundRule{"piglin"sv, kNeutral},
    MobSoundRule{"piglin_brute"sv, kHostile},
    MobSoundRule{"pillager"sv, kHostile},
    MobSoundRule{"polar_bear"sv, kNeutral},
    MobSoundRule{"polarbear"sv, kNeutral},
    MobSoundRule{"polarbear_baby"sv, kNeutral},
    MobSoundRule{"pufferfish"sv, kPassive},
    MobSoundRule{"rabbit"sv, kPassive},
    MobSoundRule{"ravager"sv, kHostile},
    MobSoundRule{"royal_cat"sv, kPassive},
    MobSoundRule{"salmon"sv, kPassive},
    MobSoundRule{"sheep"sv, kPassive},
    MobSoundRule{"shulker"sv, kHostile},
    MobSoundRule{"silverfish"sv, kHostile},
    MobSoundRule{"skeleton"sv, kHostile},
    MobSoundRule{"slime"sv, kHostile},
    MobSoundRule{"sniffer"sv, kPassive},
    MobSoundRule{"snow_golem"sv, kNeutral},
    MobSoundRule{"snowgolem"sv, kNeutral},
    MobSoundRule{"spider"sv, kHostile},
    MobSoundRule{"squid"sv, kPassive},
    MobSoundRule{"stray"sv, kHostile},
    MobSoundRule{"strider"sv, kPassive},
    MobSoundRule{"sulfur_cube"sv, kHostile},
    MobSoundRule{"tadpole"sv, kPassive},
    MobSoundRule{"tropical_fish"sv, kPassive},
    MobSoundRule{"turtle"sv, kPassive},
    MobSoundRule{"turtle_baby"sv, kPassive},
    MobSoundRule{"vex"sv, kHostile},
    MobSoundRule{"villager"sv, kPassive},
    MobSoundRule{"vindicator"sv, kHostile},
    MobSoundRule{"wandering_trader"sv, kPassive},
    MobSoundRule{"wanderingtrader"sv, kPassive},
    MobSoundRule{"warden"sv, kHostile},
    MobSoundRule{"witch"sv, kHostile},
    MobSoundRule{"wither"sv, kHostile},
    MobSoundRule{"wolf"sv, kNeutral},
    MobSoundRule{"zoglin"sv, kHostile},
    MobSoundRule{"zombie"sv, kHostile},
    MobSoundRule{"zombie_nautilus"sv, kHostile},
    MobSoundRule{"zombie_pigman"sv, kNeutral},
    MobSoundRule{"zombie_villager"sv, kNeutral},
    MobSoundRule{"zombiepig"sv, kNeutral},
};

// "imitate.<id>.*" keys describe a mob-ish sound played by sculk, so they keep the mob category.
constexpr std::array kImitateTable{
    MobSoundRule{"blaze"sv, kHostile},
    MobSoundRule{"bogged"sv, kHostile},
    MobSoundRule{"breeze"sv, kHostile},
    MobSoundRule{"camel_husk"sv, kHostile},
    MobSoundRule{"creaking"sv, kHostile},
    MobSoundRule{"drowned"sv, kHostile},
    MobSoundRule{"elder_guardian"sv, kHostile},
    MobSoundRule{"enderdragon"sv, kHostile},
    MobSoundRule{"endermen"sv, kNeutral},
    MobSoundRule{"endermite"sv, kHostile},
    MobSoundRule{"evocation_illager"sv, kHostile},
    MobSoundRule{"ghast"sv, kHostile},
    MobSoundRule{"guardian"sv, kHostile},
    MobSoundRule{"happy_ghast"sv, kPassive},
    MobSoundRule{"husk"sv, kHostile},
    MobSoundRule{"magmacube"sv, kHostile},
    MobSoundRule{"parched"sv, kHostile},
    MobSoundRule{"phantom"sv, kHostile},
    MobSoundRule{"pillager"sv, kHostile},
    MobSoundRule{"polarbear"sv, kNeutral},
    MobSoundRule{"ravager"sv, kHostile},
    MobSoundRule{"silverfish"sv, kHostile},
    MobSoundRule{"skeleton"sv, kHostile},
    MobSoundRule{"slime"sv, kHostile},
    MobSoundRule{"spider"sv, kHostile},
    MobSoundRule{"stray"sv, kHostile},
    MobSoundRule{"vex"sv, kHostile},
    MobSoundRule{"vindicator"sv, kHostile},
    MobSoundRule{"warden"sv, kHostile},
    MobSoundRule{"witch"sv, kHostile},
    MobSoundRule{"wither"sv, kHostile},
    MobSoundRule{"wither_skeleton"sv, kHostile},
    MobSoundRule{"wolf"sv, kNeutral},
    MobSoundRule{"zoglin"sv, kHostile},
    MobSoundRule{"zombie"sv, kHostile},
    MobSoundRule{"zombie_villager"sv, kNeutral},
    MobSoundRule{"zombiepig"sv, kNeutral},
};

// Event words that describe the acting entity itself (its voice, a hit it took or gave, a step).
// Anything else combined with a known mob actor is a world action (door, fuse, explosion...).
constexpr std::array kActorOwnEventWords{
    "Activate"sv,          "Admire"sv,            "Agitated"sv,          "Ambient"sv,           "AmbientAggressive"sv, "AmbientBaby"sv,
    "AmbientGrowl"sv,      "AmbientPant"sv,       "AmbientPurr"sv,       "AmbientWhine"sv,      "AmbientWorried"sv,    "Angry"sv,
    "Attack"sv,            "AttackCritical"sv,    "AttackNoDamage"sv,    "AttackStrong"sv,      "Born"sv,              "Bounce"sv,
    "Break"sv,             "Breathe"sv,           "Bump"sv,              "Burp"sv,              "CantBreed"sv,         "Celebrate"sv,
    "Charge"sv,            "Close"sv,             "CloseLong"sv,         "Convert"sv,           "DashReady"sv,         "Deactivate"sv,
    "Death"sv,             "DeathBaby"sv,         "DeathInWater"sv,      "DeathMidVolume"sv,    "DeathMinVolume"sv,    "DeathScreamer"sv,
    "Dig"sv,               "Drink"sv,             "Eat"sv,               "EquipGeneric"sv,      "Fall"sv,              "FallBig"sv,
    "FallSmall"sv,         "Flap"sv,              "Flop"sv,              "Fly"sv,               "Freeze"sv,            "Fury"sv,
    "Gallop"sv,            "GlowSquidInkSquirt"sv, "Haggle"sv,            "HaggleIdle"sv,        "HaggleNo"sv,          "HaggleYes"sv,
    "Heartbeat"sv,         "HeavyStep"sv,         "Hit"sv,               "Hurt"sv,              "HurtBaby"sv,          "HurtInWater"sv,
    "HurtReduced"sv,       "HurtScreamer"sv,      "Idle"sv,              "Jump"sv,              "JumpToBlock"sv,       "Land"sv,
    "Listening"sv,         "ListeningAngry"sv,    "Lunge1"sv,            "Lunge2"sv,            "Lunge3"sv,            "Mad"sv,
    "Milk"sv,              "Open"sv,              "OpenLong"sv,          "Panic"sv,             "Pollinate"sv,         "PreRam"sv,
    "PreRamScreamer"sv,    "PreSneeze"sv,         "PushedByPlayer"sv,    "RamImpact"sv,         "RamImpactScreamer"sv, "Retreat"sv,
    "Roar"sv,              "Saddle"sv,            "Scared"sv,            "Screech"sv,           "Shake"sv,             "Shear"sv,
    "Sneeze"sv,            "Sniff"sv,             "Spawn"sv,             "SpawnBaby"sv,         "SquidInkSquirt"sv,    "SquishBig"sv,
    "SquishSmall"sv,       "Stare"sv,             "StateChange"sv,       "Step"sv,              "Stun"sv,              "Swim"sv,
    "Swoop"sv,             "TakePicture"sv,       "Takeoff"sv,           "Teleport"sv,          "Tempt"sv,             "UnequipGeneric"sv,
    "Unfreeze"sv,          "Wander"sv,            "Warn"sv,
};

// Full-key rules, sorted by name.
struct NameRule {
    std::string_view name;
    Category         category;
};

constexpr std::array kNameRules{
    NameRule{"ambient.basalt_deltas.loop"sv, kAmbient},
    NameRule{"ambient.cave"sv, kAmbient},
    NameRule{"camera.take_picture"sv, kIgnore},
    NameRule{"chime.amethyst_block"sv, kAmbient},
    NameRule{"fire.fire"sv, kAmbient},
    NameRule{"fire.ignite"sv, kAmbient},
    NameRule{"firework.blast"sv, kExplosion},
    NameRule{"firework.large_blast"sv, kExplosion},
    NameRule{"firework.launch"sv, kProjectile},
    NameRule{"firework.shoot"sv, kProjectile},
    NameRule{"liquid.lava"sv, kAmbient},
    NameRule{"liquid.lavapop"sv, kAmbient},
    NameRule{"liquid.water"sv, kAmbient},
    NameRule{"random.anvil_break"sv, kBlock},
    NameRule{"random.anvil_land"sv, kBlock},
    NameRule{"random.anvil_use"sv, kBlock},
    NameRule{"random.bow"sv, kProjectile},
    NameRule{"random.bowhit"sv, kProjectile},
    NameRule{"random.break"sv, kBlock},
    NameRule{"random.burp"sv, kOther},
    NameRule{"random.chestclosed"sv, kBlock},
    NameRule{"random.chestopen"sv, kBlock},
    NameRule{"random.click"sv, kBlock},
    NameRule{"random.door_close"sv, kBlock},
    NameRule{"random.door_open"sv, kBlock},
    NameRule{"random.drink"sv, kOther},
    NameRule{"random.drink_honey"sv, kOther},
    NameRule{"random.eat"sv, kOther},
    NameRule{"random.enderchestclosed"sv, kBlock},
    NameRule{"random.enderchestopen"sv, kBlock},
    NameRule{"random.explode"sv, kExplosion},
    NameRule{"random.fizz"sv, kAmbient},
    NameRule{"random.fuse"sv, kExplosion},
    NameRule{"random.glass"sv, kBlock},
    NameRule{"random.hurt"sv, kOther},
    NameRule{"random.lever_click"sv, kBlock},
    NameRule{"random.pop"sv, kOther},
    NameRule{"random.pop2"sv, kOther},
    NameRule{"random.potion.brewed"sv, kOther},
    NameRule{"random.screenshot"sv, kIgnore},
    NameRule{"random.shulkerboxclosed"sv, kBlock},
    NameRule{"random.shulkerboxopen"sv, kBlock},
    NameRule{"random.splash"sv, kAmbient},
    NameRule{"random.stone_click"sv, kBlock},
    NameRule{"random.swim"sv, kAmbient},
    NameRule{"random.toast"sv, kIgnore},
    NameRule{"random.totem"sv, kOther},
    NameRule{"random.wood_click"sv, kBlock},
    NameRule{"resonate.amethyst_block"sv, kAmbient},
    NameRule{"scrape"sv, kBlock},
    NameRule{"sign.dye.use"sv, kIgnore},
    NameRule{"sign.ink_sac.use"sv, kIgnore},
    NameRule{"vr.stutterturn"sv, kIgnore},
};

// Prefix rules, checked in order after the exact tables. First match wins.
struct PrefixRule {
    std::string_view prefix;
    Category         category;
};

constexpr std::array kPrefixRules{
    // local-only noise first: these must never reach the HUD
    PrefixRule{"ui."sv, kIgnore},
    PrefixRule{"music."sv, kIgnore},
    PrefixRule{"record."sv, kIgnore},
    PrefixRule{"hud."sv, kIgnore},
    PrefixRule{"vr."sv, kIgnore},
    PrefixRule{"camera."sv, kIgnore},
    PrefixRule{"lodestone_compass.link_compass_to_lodestone"sv, kBlock},
    PrefixRule{"lodestone_compass."sv, kIgnore},
    PrefixRule{"elytra."sv, kIgnore},
    PrefixRule{"item.book."sv, kIgnore},
    PrefixRule{"game.player.die"sv, kIgnore},

    // steps and landings
    PrefixRule{"step."sv, kFootstep},
    PrefixRule{"footfall.step."sv, kFootstep}, // Footfall mod
    PrefixRule{"footfall.land."sv, kFootstep},
    PrefixRule{"land."sv, kFootstep},
    PrefixRule{"jump."sv, kFootstep},
    PrefixRule{"fall."sv, kFootstep},
    PrefixRule{"block.stone.step"sv, kFootstep},
    PrefixRule{"block.wood.step"sv, kFootstep},
    PrefixRule{"block.gravel.step"sv, kFootstep},
    PrefixRule{"block.sand.step"sv, kFootstep},
    PrefixRule{"block.grass.step"sv, kFootstep},

    // projectiles
    PrefixRule{"crossbow."sv, kProjectile},
    PrefixRule{"breeze_wind_charge."sv, kProjectile},
    PrefixRule{"wind_charge."sv, kProjectile},
    PrefixRule{"trident."sv, kProjectile},
    PrefixRule{"item.trident."sv, kProjectile},
    PrefixRule{"item.spear."sv, kProjectile},
    PrefixRule{"item.wooden_spear."sv, kProjectile},
    PrefixRule{"item.firecharge.use"sv, kProjectile},
    PrefixRule{"item.enchant.lunge"sv, kProjectile},
    PrefixRule{"mace."sv, kProjectile},

    // block-class legacy names
    PrefixRule{"break."sv, kBlock},
    PrefixRule{"place."sv, kBlock},
    PrefixRule{"dig."sv, kBlock},
    PrefixRule{"hit."sv, kBlock},
    PrefixRule{"use."sv, kBlock},
    PrefixRule{"open."sv, kBlock},
    PrefixRule{"close."sv, kBlock},
    PrefixRule{"open_door."sv, kBlock},
    PrefixRule{"close_door."sv, kBlock},
    PrefixRule{"open_trapdoor."sv, kBlock},
    PrefixRule{"player_open_door"sv, kBlock},
    PrefixRule{"player_close_door"sv, kBlock},
    PrefixRule{"click_on."sv, kBlock},
    PrefixRule{"click_off."sv, kBlock},
    PrefixRule{"note."sv, kBlock},
    PrefixRule{"cauldron."sv, kBlock},
    PrefixRule{"cauldron_drip."sv, kBlock},
    PrefixRule{"tile.wood_button"sv, kBlock},
    PrefixRule{"wood_pressure_plate."sv, kBlock},
    PrefixRule{"metal_pressure_plate."sv, kBlock},
    PrefixRule{"stone_pressure_plate."sv, kBlock},
    PrefixRule{"insert."sv, kBlock},
    PrefixRule{"pickup."sv, kBlock},
    PrefixRule{"insert_enchanted."sv, kBlock},
    PrefixRule{"pickup_enchanted."sv, kBlock},
    PrefixRule{"brush."sv, kBlock},
    PrefixRule{"brush_completed."sv, kBlock},
    PrefixRule{"bundle."sv, kBlock},
    PrefixRule{"crafter."sv, kBlock},
    PrefixRule{"decorated_pot."sv, kBlock},
    PrefixRule{"sponge."sv, kBlock},
    PrefixRule{"beacon.power"sv, kAmbient},
    PrefixRule{"beacon."sv, kBlock},
    PrefixRule{"conduit."sv, kBlock},
    PrefixRule{"copper.wax."sv, kBlock},
    PrefixRule{"cake."sv, kBlock},
    PrefixRule{"pick_berries."sv, kBlock},
    PrefixRule{"component."sv, kBlock},
    PrefixRule{"block."sv, kBlock},
    PrefixRule{"tile."sv, kBlock},
    PrefixRule{"entity.cushion."sv, kBlock},
    PrefixRule{"leashknot."sv, kBlock},
    PrefixRule{"lead.break"sv, kBlock},
    PrefixRule{"tilt_down."sv, kBlock},
    PrefixRule{"tilt_up."sv, kBlock},
    PrefixRule{"ominous_item_spawner."sv, kBlock},
    PrefixRule{"bloom.sculk_catalyst"sv, kAmbient},
    PrefixRule{"spread.sculk"sv, kAmbient},
    PrefixRule{"charge.sculk"sv, kAmbient},
    PrefixRule{"shriek.sculk_shrieker"sv, kAmbient},
    PrefixRule{"trial_spawner."sv, kBlock},
    PrefixRule{"vault."sv, kBlock},
    PrefixRule{"respawn_anchor."sv, kAmbient},
    PrefixRule{"smithing_table."sv, kBlock},
    PrefixRule{"enchanting_table.use"sv, kBlock},

    // world ambience
    PrefixRule{"ambient."sv, kAmbient},
    PrefixRule{"liquid."sv, kAmbient},
    PrefixRule{"portal."sv, kAmbient},
    PrefixRule{"bubble."sv, kAmbient},
    PrefixRule{"drip."sv, kAmbient},
    PrefixRule{"damage."sv, kAmbient},
    PrefixRule{"fire."sv, kAmbient},
    PrefixRule{"particle."sv, kAmbient},
    PrefixRule{"chime."sv, kAmbient},
    PrefixRule{"resonate."sv, kAmbient},
    PrefixRule{"hatch."sv, kAmbient},
    PrefixRule{"elytra"sv, kIgnore},

    // self-directed / non-positional
    PrefixRule{"armor."sv, kOther},
    PrefixRule{"bottle."sv, kOther},
    PrefixRule{"item."sv, kOther},
    PrefixRule{"game."sv, kOther},
    PrefixRule{"horn."sv, kOther},
    PrefixRule{"raid.horn"sv, kOther},
    PrefixRule{"minecart."sv, kOther},
    PrefixRule{"apply_effect."sv, kOther},
    PrefixRule{"ominous_bottle."sv, kOther},
    PrefixRule{"pumpkin.carve"sv, kBlock},
    PrefixRule{"entity.player.teleport"sv, kIgnore},
    PrefixRule{"entity.zombie.converted_to_drowned"sv, kIgnore},
    PrefixRule{"agent."sv, kIgnore},
};

template <std::size_t N>
constexpr bool isSortedIdList(std::array<std::string_view, N> const& table) noexcept {
    for (std::size_t i = 1; i < N; ++i) {
        if (!(table[i - 1] < table[i])) {
            return false;
        }
    }
    return true;
}

template <typename T, std::size_t N>
constexpr bool isSortedByIdTable(std::array<T, N> const& table) noexcept {
    for (std::size_t i = 1; i < N; ++i) {
        if (!(table[i - 1].id < table[i].id)) {
            return false;
        }
    }
    return true;
}

template <std::size_t N>
constexpr bool isSortedNameTable(std::array<NameRule, N> const& table) noexcept {
    for (std::size_t i = 1; i < N; ++i) {
        if (!(table[i - 1].name < table[i].name)) {
            return false;
        }
    }
    return true;
}

static_assert(isSortedByIdTable(kActorTable), "kActorTable must be sorted by id");
static_assert(isSortedByIdTable(kMobSoundTable), "kMobSoundTable must be sorted by id");
static_assert(isSortedByIdTable(kImitateTable), "kImitateTable must be sorted by id");
static_assert(isSortedNameTable(kNameRules), "kNameRules must be sorted by name");
static_assert(isSortedIdList(kActionSegments), "kActionSegments must be sorted");
static_assert(isSortedIdList(kStepWords), "kStepWords must be sorted");

template <typename T, std::size_t N>
constexpr T const* binaryFindName(std::array<T, N> const& table, std::string_view key) noexcept {
    std::size_t lo = 0;
    std::size_t hi = N;
    while (lo < hi) {
        const std::size_t mid = lo + (hi - lo) / 2;
        const std::string_view name = table[mid].name;
        if (name == key) {
            return &table[mid];
        }
        if (name < key) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return nullptr;
}

template <typename T, std::size_t N>
constexpr T const* binaryFindId(std::array<T, N> const& table, std::string_view key) noexcept {
    std::size_t lo = 0;
    std::size_t hi = N;
    while (lo < hi) {
        const std::size_t mid = lo + (hi - lo) / 2;
        if (table[mid].id == key) {
            return &table[mid];
        }
        if (table[mid].id < key) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// actions that can appear as the third segment of "mob.<id>.<action>"
// (guards the mob-id lookup when a server invents "mob.dirt.step"-style keys)
// ---------------------------------------------------------------------------

template <typename T, std::size_t N>
constexpr bool containsValue(std::array<T, N> const& table, std::string_view key) noexcept {
    for (auto const& value : table) {
        if (value == key) {
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// classification stages
// ---------------------------------------------------------------------------

// "zombie" -> table entry via the actor table and a plural-tolerant retry ("hoglins", "endermen").
std::optional<Category> classifyActorNormalized(std::string_view id) noexcept {
    if (auto const* entry = binaryFindId(kActorTable, id); entry != nullptr) {
        return entry->category;
    }
    if (endsWith(id, "endermen"sv)) {
        if (auto const* entry = binaryFindId(kActorTable, "enderman"sv); entry != nullptr) {
            return entry->category;
        }
    }
    if (endsWith(id, "s"sv)) {
        if (auto const* entry = binaryFindId(kActorTable, id.substr(0, id.size() - 1)); entry != nullptr) {
            return entry->category;
        }
    }
    return std::nullopt;
}

std::string_view stripNamespaces(std::string_view id) noexcept {
    constexpr std::string_view kNs = "minecraft:";
    while (startsWith(id, kNs)) {
        id.remove_prefix(kNs.size());
    }
    return id;
}

std::optional<Category> classifyActor(std::string_view actorTypeId) noexcept {
    if (actorTypeId.empty()) {
        return std::nullopt;
    }
    if (actorTypeId.find('/') != std::string_view::npos) {
        // Custom "namespace/mob" id: no table entry, but still a player or mob sound.
        return actorTypeId.find("player") != std::string_view::npos ? std::optional<Category>{kPlayer} : std::nullopt;
    }
    const std::string_view id = stripNamespaces(actorTypeId);
    if (id.empty()) {
        return std::nullopt;
    }
    return classifyActorNormalized(id);
}

// true when the event word describes the acting entity itself (a zombie's voice, a hit, a step...)
constexpr bool isActorOwnEvent(std::string_view event) noexcept {
    if (event.empty()) {
        return true;
    }
    if (event == "Step"sv || event == "Land"sv || event == "HeavyStep"sv || event == "Gallop"sv ||
        event == "FallBig"sv || event == "FallSmall"sv) {
        return true;
    }
    for (auto const& word : kActorOwnEventWords) {
        if (event == word) {
            return true;
        }
    }
    return false;
}

std::optional<Category> classifyMobKey(std::string_view rest) noexcept {
    const std::size_t dot = rest.find('.');
    if (dot == std::string_view::npos) {
        // "mob.<id>" with no action: still a mob sound (e.g. "mob.zombie").
        if (auto const* rule = binaryFindId(kMobSoundTable, rest); rule != nullptr) {
            return rule->category;
        }
        return kOther;
    }
    const std::string_view seg = rest.substr(0, dot);
    if (seg.empty()) {
        return kOther;
    }
    // "mob.zombie.step": the action word decides (someone walking nearby), not the mob id.
    const std::size_t last = rest.rfind('.');
    if (last != std::string_view::npos && containsValue(kStepWords, rest.substr(last + 1))) {
        return kFootstep;
    }
    if (auto const* rule = binaryFindId(kMobSoundTable, seg); rule != nullptr) {
        return rule->category;
    }
    // Unknown mob id ("mob.dirt.say" from a server): still a mob sound, but we cannot tell which.
    return kOther;
}

std::optional<Category> classifyNamed(std::string_view name) noexcept {
    if (name.empty()) {
        return std::nullopt;
    }
    if (startsWith(name, "mob."sv)) {
        return classifyMobKey(name.substr(4));
    }
    if (startsWith(name, "imitate."sv)) {
        const std::string_view rest = name.substr(8);
        const std::size_t dot = rest.find('.');
        const std::string_view id = (dot == std::string_view::npos) ? rest : rest.substr(0, dot);
        if (auto const* rule = binaryFindId(kImitateTable, id); rule != nullptr) {
            return rule->category;
        }
        return kOther;
    }
    if (auto const* rule = binaryFindName(kNameRules, name); rule != nullptr) {
        return rule->category;
    }
    for (auto const& rule : kPrefixRules) {
        if (startsWith(name, rule.prefix)) {
            return rule.category;
        }
    }
    return std::nullopt;
}

constexpr Category categorize(EventRule const* rule) noexcept {
    return rule != nullptr ? rule->category : kOther;
}


} // namespace

Category classify(SoundSource const& src) {
    // Experience feedback can arrive as a named sound or as a legacy level-up event.
    if (src.soundName == "random.orb"sv || src.soundName == "random.levelup"sv || src.levelSoundEvent == "LevelUp"sv) {
        return kIgnore;
    }

    const EventRule* eventRule = src.levelSoundEvent.empty() ? nullptr : binaryFindName(kEventRules, src.levelSoundEvent);
    const Category eventCategory = categorize(eventRule);
    const bool playerActor = src.actorIsPlayer || src.actorTypeId == "minecraft:player"sv;
    const bool playerName = (startsWith(src.soundName, "mob.player."sv) || startsWith(src.soundName, "game.player."sv))
        && !startsWith(src.soundName, "game.player.die"sv);

    // 1. Explosions and fuses are decisive no matter who caused them.
    if (eventCategory == kExplosion || startsWith(src.soundName, "random.explode"sv) ||
        startsWith(src.soundName, "random.fuse"sv) || startsWith(src.soundName, "firework.blast"sv) ||
        startsWith(src.soundName, "firework.large_blast"sv)) {
        return kExplosion;
    }

    // 2. The local player: own voice, own swings, own footsteps.
    if (playerActor) {
        return kPlayer;
    }

    // 3. Local-only paths: UI, music, jukebox discs.
    if (eventCategory == kIgnore || startsWith(src.soundName, "ui."sv) || startsWith(src.soundName, "music."sv) ||
        startsWith(src.soundName, "record."sv) || startsWith(src.soundName, "game.player.die"sv)) {
        return kIgnore;
    }

    // 4. Footsteps and projectiles name what happened, not who did it.
    if (eventCategory == kFootstep || eventCategory == kProjectile) {
        return eventCategory;
    }

    // 5. Actor type: hostile / neutral / passive / player.
    const auto actorCategory = classifyActor(src.actorTypeId);
    if (actorCategory == kPlayer || playerName) {
        return kPlayer;
    }
    if (actorCategory && *actorCategory != kOther && *actorCategory != kPlayer) {
        // The actor owns the sound unless the event clearly names a world action
        // (zombie + "door_open", creeper + "fuse").
        if (isActorOwnEvent(src.levelSoundEvent)) {
            return *actorCategory;
        }
        if (eventCategory == kExplosion || eventCategory == kBlock || eventCategory == kAmbient) {
            return eventCategory;
        }
        return *actorCategory;
    }

    // 6. Named sound keys ("mob.spider.say" with a generic "ambient" event, "ambient.weather.rain").
    //    A named mob key is more specific than a generic event word.
    if (auto named = classifyNamed(src.soundName); named && *named != kIgnore) {
        return *named;
    }

    // 7. Block and ambient events without a meaningful actor.
    if (eventCategory == kBlock || eventCategory == kAmbient) {
        return eventCategory;
    }

    // 8. Remaining local actions (Drink, Equip, ...) and unknown actor types.
    if (eventCategory != kOther) {
        return eventCategory;
    }
    if (actorCategory) {
        return *actorCategory;
    }
    if (auto named = classifyNamed(src.soundName)) {
        return *named;
    }
    return kOther;
}

std::string_view categoryKey(Category c) {
    switch (c) {
    case Category::Hostile: return "hostile"sv;
    case Category::Neutral: return "neutral"sv;
    case Category::Passive: return "passive"sv;
    case Category::Player: return "player"sv;
    case Category::Explosion: return "explosion"sv;
    case Category::Projectile: return "projectile"sv;
    case Category::Block: return "block"sv;
    case Category::Footstep: return "footstep"sv;
    case Category::Ambient: return "ambient"sv;
    case Category::Other: return "other"sv;
    case Category::Ignore: return "ignore"sv;
    }
    return "other"sv;
}

char categoryGlyph(Category c) {
    switch (c) {
    case Category::Hostile: return 'H';
    case Category::Neutral: return 'N';
    case Category::Passive: return 'P';
    case Category::Player: return 'p';
    case Category::Explosion: return 'X';
    case Category::Projectile: return 'A';
    case Category::Block: return 'B';
    case Category::Footstep: return 'F';
    case Category::Ambient: return 'E';
    case Category::Other: return '*';
    case Category::Ignore: return ' ';
    }
    return '*';
}

std::uint32_t categoryColor(Category c) {
    switch (c) {
    case Category::Hostile: return 0xFFE53935u;    // red
    case Category::Neutral: return 0xFFFFB300u;    // amber
    case Category::Passive: return 0xFF7CB342u;    // green
    case Category::Player: return 0xFF26C6DAu;     // cyan
    case Category::Explosion: return 0xFFFF7043u;  // orange-red
    case Category::Projectile: return 0xFFFFEB3Bu; // yellow
    case Category::Block: return 0xFFB0BEC5u;      // blue-grey
    case Category::Footstep: return 0xFFBCAAA4u;   // warm grey
    case Category::Ambient: return 0xFF64B5F6u;    // blue
    case Category::Other: return 0xFFE0E0E0u;      // light grey
    case Category::Ignore: return 0x00000000u;     // fully transparent: never drawn
    }
    return 0x00000000u;
}

} // namespace sound_radar
