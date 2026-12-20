// Java-style subtitle captions for sounds captured by JavaSubtitles.
// Pure C++20, standard library only (tested without LeviLamina).
//
// Java Edition reads the caption text from the sound definition's "subtitle" translation key.
// Bedrock sound definitions do not carry one, so captions are derived from the level event,
// the named sound key and the actor type: enough to tell "Zombie groans", "Creeper hisses" or
// "Chest opens" apart without a full translation table for every block.

#include "Caption.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <string_view>

namespace sound_radar {
namespace {

using namespace std::string_view_literals;

struct Phrase {
    std::string_view key;
    std::string_view text;
};

// Named sound keys whose Java caption says more than the generic action rule would.
constexpr std::array kExactNames{
    Phrase{"ambient.cave"sv, "Cave sounds"sv},
    Phrase{"ambient.weather.rain"sv, "Rain falls"sv},
    Phrase{"ambient.weather.thunder"sv, "Thunder rumbles"sv},
    Phrase{"fire.fire"sv, "Fire crackles"sv},
    Phrase{"fire.ignite"sv, "Fire ignites"sv},
    Phrase{"firework.blast"sv, "Firework blasts"sv},
    Phrase{"firework.large_blast"sv, "Firework blasts"sv},
    Phrase{"firework.launch"sv, "Firework launched"sv},
    Phrase{"firework.shoot"sv, "Firework launched"sv},
    Phrase{"liquid.lava"sv, "Lava pops"sv},
    Phrase{"liquid.lavapop"sv, "Lava pops"sv},
    Phrase{"liquid.water"sv, "Water flows"sv},
    Phrase{"random.anvil_break"sv, "Anvil breaks"sv},
    Phrase{"random.anvil_land"sv, "Anvil lands"sv},
    Phrase{"random.anvil_use"sv, "Anvil used"sv},
    Phrase{"random.bow"sv, "Bow shoots"sv},
    Phrase{"random.bowhit"sv, "Arrow hits"sv},
    Phrase{"random.break"sv, "Block broken"sv},
    Phrase{"random.burp"sv, "Burp"sv},
    Phrase{"random.chestclosed"sv, "Chest closes"sv},
    Phrase{"random.chestopen"sv, "Chest opens"sv},
    Phrase{"random.click"sv, "Click"sv},
    Phrase{"random.door_close"sv, "Door closes"sv},
    Phrase{"random.door_open"sv, "Door creaks"sv},
    Phrase{"random.drink"sv, "Drinking"sv},
    Phrase{"random.drink_honey"sv, "Drinking"sv},
    Phrase{"random.eat"sv, "Eating"sv},
    Phrase{"random.enderchestclosed"sv, "Ender chest closes"sv},
    Phrase{"random.enderchestopen"sv, "Ender chest opens"sv},
    Phrase{"random.explode"sv, "Explosion"sv},
    Phrase{"random.fizz"sv, "Fizz"sv},
    Phrase{"random.fuse"sv, "Fuse hisses"sv},
    Phrase{"random.glass"sv, "Glass breaks"sv},
    Phrase{"random.hurt"sv, "Hurt"sv},
    Phrase{"random.lever_click"sv, "Lever clicks"sv},
    Phrase{"random.pop"sv, "Item picked up"sv},
    Phrase{"random.pop2"sv, "Item picked up"sv},
    Phrase{"random.potion.brewed"sv, "Potion brewed"sv},
    Phrase{"random.splash"sv, "Splashing"sv},
    Phrase{"random.stone_click"sv, "Click"sv},
    Phrase{"random.swim"sv, "Swimming"sv},
    Phrase{"random.totem"sv, "Totem activates"sv},
    Phrase{"random.wood_click"sv, "Click"sv},
};

struct Alias {
    std::string_view id;
    std::string_view name;
};

constexpr std::array kActorAliases{
    Alias{"zombie_pigman"sv, "Zombified Piglin"sv},
    Alias{"evocation_illager"sv, "Evoker"sv},
    Alias{"evocation_fangs"sv, "Evoker Fangs"sv},
    Alias{"vindicator"sv, "Vindicator"sv},
    Alias{"villager_v2"sv, "Villager"sv},
    Alias{"zombie_villager_v2"sv, "Zombie Villager"sv},
};

// Ambient / idle sounds of common mobs, as Java's subtitles word them.
constexpr std::array kMobVerbs{
    Alias{"allay"sv, "chimes"sv},
    Alias{"armadillo"sv, "rolls"sv},
    Alias{"axolotl"sv, "chirps"sv},
    Alias{"bat"sv, "squeaks"sv},
    Alias{"bee"sv, "buzzes"sv},
    Alias{"blaze"sv, "breathes"sv},
    Alias{"bogged"sv, "rattles"sv},
    Alias{"breeze"sv, "whistles"sv},
    Alias{"camel"sv, "grunts"sv},
    Alias{"camel_husk"sv, "groans"sv},
    Alias{"cat"sv, "meows"sv},
    Alias{"cave_spider"sv, "hisses"sv},
    Alias{"chicken"sv, "clucks"sv},
    Alias{"cod"sv, "splashes"sv},
    Alias{"cow"sv, "moos"sv},
    Alias{"creaking"sv, "creaks"sv},
    Alias{"creeper"sv, "hisses"sv},
    Alias{"dolphin"sv, "chirps"sv},
    Alias{"donkey"sv, "neighs"sv},
    Alias{"drowned"sv, "groans"sv},
    Alias{"elder_guardian"sv, "flops"sv},
    Alias{"ender_dragon"sv, "roars"sv},
    Alias{"enderman"sv, "vwoops"sv},
    Alias{"endermite"sv, "hisses"sv},
    Alias{"fox"sv, "yelps"sv},
    Alias{"frog"sv, "croaks"sv},
    Alias{"ghast"sv, "cries"sv},
    Alias{"glow_squid"sv, "splashes"sv},
    Alias{"goat"sv, "bleats"sv},
    Alias{"guardian"sv, "flops"sv},
    Alias{"happy_ghast"sv, "sings"sv},
    Alias{"hoglin"sv, "grunts"sv},
    Alias{"horse"sv, "neighs"sv},
    Alias{"husk"sv, "groans"sv},
    Alias{"iron_golem"sv, "clanks"sv},
    Alias{"llama"sv, "bleats"sv},
    Alias{"magma_cube"sv, "squishes"sv},
    Alias{"mooshroom"sv, "moos"sv},
    Alias{"mule"sv, "neighs"sv},
    Alias{"nautilus"sv, "clicks"sv},
    Alias{"npc"sv, "mumbles"sv},
    Alias{"ocelot"sv, "meows"sv},
    Alias{"panda"sv, "bleats"sv},
    Alias{"parched"sv, "rattles"sv},
    Alias{"parrot"sv, "squawks"sv},
    Alias{"phantom"sv, "swoops"sv},
    Alias{"pig"sv, "oinks"sv},
    Alias{"piglin"sv, "grunts"sv},
    Alias{"piglin_brute"sv, "grunts"sv},
    Alias{"pillager"sv, "grunts"sv},
    Alias{"polar_bear"sv, "growls"sv},
    Alias{"pufferfish"sv, "puffs"sv},
    Alias{"rabbit"sv, "squeaks"sv},
    Alias{"ravager"sv, "growls"sv},
    Alias{"salmon"sv, "splashes"sv},
    Alias{"sheep"sv, "baas"sv},
    Alias{"shulker"sv, "clicks"sv},
    Alias{"silverfish"sv, "hisses"sv},
    Alias{"skeleton"sv, "rattles"sv},
    Alias{"skeleton_horse"sv, "neighs"sv},
    Alias{"slime"sv, "squishes"sv},
    Alias{"sniffer"sv, "sniffs"sv},
    Alias{"snow_golem"sv, "clunks"sv},
    Alias{"spider"sv, "hisses"sv},
    Alias{"squid"sv, "splashes"sv},
    Alias{"stray"sv, "rattles"sv},
    Alias{"strider"sv, "grunts"sv},
    Alias{"sulfur_cube"sv, "squishes"sv},
    Alias{"tadpole"sv, "chirps"sv},
    Alias{"trader_llama"sv, "bleats"sv},
    Alias{"trading_llama"sv, "bleats"sv},
    Alias{"tropical_fish"sv, "splashes"sv},
    Alias{"turtle"sv, "flaps"sv},
    Alias{"vex"sv, "buzzes"sv},
    Alias{"villager"sv, "mumbles"sv},
    Alias{"villager_v2"sv, "mumbles"sv},
    Alias{"vindicator"sv, "grunts"sv},
    Alias{"wandering_trader"sv, "mumbles"sv},
    Alias{"warden"sv, "groans"sv},
    Alias{"witch"sv, "laughs"sv},
    Alias{"wither"sv, "growls"sv},
    Alias{"wither_skeleton"sv, "rattles"sv},
    Alias{"wolf"sv, "barks"sv},
    Alias{"zoglin"sv, "grunts"sv},
    Alias{"zombie"sv, "groans"sv},
    Alias{"zombie_horse"sv, "neighs"sv},
    Alias{"zombie_nautilus"sv, "clicks"sv},
    Alias{"zombie_pigman"sv, "grunts"sv},
    Alias{"zombie_villager"sv, "groans"sv},
    Alias{"zombie_villager_v2"sv, "groans"sv},
};

std::string lower(std::string_view text) {
    std::string out(text);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

std::string titleCase(std::string_view id) {
    for (auto const& alias : kActorAliases) {
        if (alias.id == id) return std::string(alias.name);
    }
    std::string out;
    out.reserve(id.size() + 4);
    bool start = true;
    for (std::size_t i = 0; i < id.size(); ++i) {
        signed char c = id[i];
        if (c == '_' || c == '-' || c == '.') {
            if (!out.empty() && out.back() != ' ') out.push_back(' ');
            start = true;
            continue;
        }
        if (start) {
            out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
            start = false;
        } else {
            out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }
    }
    // Drop a trailing _v2 style suffix left by alias-free ids.
    auto suffix = out.rfind(" V2");
    if (suffix != std::string::npos && suffix + 3 == out.size()) out.erase(suffix);
    return out;
}

std::string humanize(std::string_view key) {
    std::string out;
    out.reserve(key.size() + 4);
    bool start = true;
    for (std::size_t i = 0; i < key.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(key[i]);
        if (c == '_' || c == '.' || c == '-') {
            if (!out.empty() && out.back() != ' ') out.push_back(' ');
            start = true;
            continue;
        }
        if (std::isupper(c) && i > 0 && std::islower(static_cast<unsigned char>(key[i - 1]))) {
            out.push_back(' ');
            start = true;
        }
        if (start) {
            out.push_back(static_cast<char>(std::toupper(c)));
            start = false;
        } else {
            out.push_back(static_cast<char>(std::tolower(c)));
        }
    }
    return out;
}

std::string thirdPerson(std::string_view words) {
    if (words.empty()) return {};
    std::string out(words);
    if (out.size() >= 2 && out.back() == 'y' && std::string_view("aeiou").find(out[out.size() - 2]) == std::string_view::npos) {
        out.pop_back();
        out += "ies";
        return out;
    }
    auto endsWith = [&](std::string_view suffix) {
        return out.size() >= suffix.size() && out.compare(out.size() - suffix.size(), suffix.size(), suffix) == 0;
    };
    if (endsWith("s") || endsWith("x") || endsWith("z") || endsWith("ch") || endsWith("sh")) {
        out += "es";
    } else {
        out.push_back('s');
    }
    return out;
}

std::string_view stripNamespace(std::string_view id) {
    auto colon = id.find(':');
    if (colon != std::string_view::npos) id.remove_prefix(colon + 1);
    auto suffix = id.find('<');
    if (suffix != std::string_view::npos) id = id.substr(0, suffix);
    return id;
}

bool splitNamed(std::string_view name, std::string_view& actor, std::string_view& action) {
    for (auto prefix : {"mob."sv, "entity."sv}) {
        if (name.starts_with(prefix)) {
            auto rest = name.substr(prefix.size());
            auto dot = rest.find('.');
            if (dot == std::string_view::npos || dot == 0 || dot + 1 >= rest.size()) return false;
            actor = rest.substr(0, dot);
            action = rest.substr(dot + 1);
            return true;
        }
    }
    return false;
}

std::string_view mobVerb(std::string_view actor) {
    for (auto const& entry : kMobVerbs) {
        if (entry.id == actor) return entry.name;
    }
    return {};
}

bool isAttack(std::string_view word) {
    static constexpr std::array words{
        "attack"sv, "attack_strong"sv, "melee"sv, "melee_attack"sv, "swing"sv, "bite"sv, "peck"sv,
        "ram_attack"sv, "sonic_boom"sv, "sonic_charge"sv, "charge"sv, "lunge"sv, "stab"sv, "slash"sv,
    };
    for (auto value : words) {
        if (word == value) return true;
    }
    return false;
}

std::string withActor(std::string const& actor, std::string_view verb) {
    if (actor.empty()) {
        std::string out(verb);
        if (!out.empty()) out.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(out.front())));
        return out;
    }
    std::string out = actor;
    out.push_back(' ');
    out += verb;
    return out;
}

std::string phraseForAction(std::string const& actor, std::string_view actionKey) {
    auto action = lower(actionKey);
    if (action.empty() || action == "say" || action == "ambient" || action == "idle") {
        auto verb = mobVerb(lower(actor));
        if (!verb.empty()) return withActor(actor, verb);
        return actor.empty() ? "Ambient sounds" : withActor(actor, "makes a sound");
    }
    if (action == "hurt" || action == "damage" || action == "death_hurt") return withActor(actor, "hurts");
    if (action == "death" || action == "die") return withActor(actor, "dies");
    if (isAttack(action)) return withActor(actor, "attacks");
    if (action == "step" || action == "walk" || action == "run" || action == "gallop" || action == "heavy_step"
        || action == "footstep") return withActor(actor, "steps");
    if (action == "land" || action == "fall" || action == "fall_big" || action == "fall_small")
        return withActor(actor, "lands");
    if (action == "shoot" || action == "bow" || action == "crossbow" || action == "launch")
        return withActor(actor, "shoots");
    if (action == "throw") return actor.empty() ? "Item thrown" : withActor(actor, "throws");
    if (action == "fuse" || action == "ignite" || action == "hiss") return withActor(actor, "hisses");
    if (action == "explode" || action == "explosion") return withActor(actor, "explodes");
    if (action == "eat" || action == "graze") return withActor(actor, "eats");
    if (action == "drink") return withActor(actor, "drinks");
    if (action == "fly" || action == "flap") return withActor(actor, "flaps");
    if (action == "roar" || action == "growl" || action == "snarl") return withActor(actor, "growls");
    if (action == "swim") return withActor(actor, "swims");
    if (actor.empty()) return humanize(actionKey);
    return withActor(actor, thirdPerson(humanize(actionKey)));
}

std::string phraseForEvent(std::string const& actor, std::string_view eventKey) {
    std::string event = lower(eventKey);
    std::erase(event, '_');
    if (event.empty()) return {};
    if (event == "ambient" || event == "ambientinair" || event == "ambientinwater")
        return phraseForAction(actor, "ambient");
    if (event == "hurt" || event == "hurtitem" || event == "hurtreduction") return withActor(actor, "hurts");
    if (event == "death") return withActor(actor, "dies");
    if (event == "attack" || event == "meleeattack" || event == "mobattack" || event == "swing" || event == "stab"
        || event == "sonicboom" || event == "ramattack" || event == "bite" || event == "peck")
        return withActor(actor, "attacks");
    if (event == "explode" || event == "blast" || event == "largeblast" || event == "fireworkblast"
        || event == "fireworksrocket")
        return actor.empty() ? "Explosion" : withActor(actor, "explodes");
    if (event == "fuse") return actor.empty() ? "Fuse hisses" : withActor(actor, "hisses");
    if (event == "step" || event == "heavystep" || event == "gallop" || event == "jump" || event == "jumptoblock")
        return withActor(actor, "steps");
    if (event == "land" || event == "fall" || event == "fallbig" || event == "fallsmall")
        return actor.empty() ? "Footsteps" : withActor(actor, "lands");
    if (event == "break" || event == "breakblock" || event == "breakbaby") return "Block broken";
    if (event == "place" || event == "bambusaplingplace" || event == "itemuseon") return "Block placed";
    if (event == "dooropen") return "Door creaks";
    if (event == "doorclose") return "Door closes";
    if (event == "chestopen" || event == "enderchestopen") return "Chest opens";
    if (event == "chestclosed" || event == "enderchestclosed") return "Chest closes";
    if (event == "barrelopen") return "Barrel opens";
    if (event == "barrelclose") return "Barrel closes";
    if (event == "shulkeropen" || event == "shulkerboxopen") return "Shulker opens";
    if (event == "shulkerclose" || event == "shulkerboxclosed") return "Shulker closes";
    if (event == "bow") return "Bow shoots";
    if (event == "bowhit" || event == "arrowhit") return "Arrow hits";
    if (event == "shoot" || event == "crossbowshoot" || event == "throw" || event == "itemthrown"
        || event == "crossbowloadingstart" || event == "crossbowloadingmiddle" || event == "crossbowloadingend"
        || event == "crossbowquickchargestart" || event == "crossbowquickchargemiddle"
        || event == "crossbowquickchargeend")
        return actor.empty() ? "Projectile shot" : withActor(actor, "shoots");
    if (event == "eat" || event == "eatblock" || event == "eatplant") return "Eating";
    if (event == "drink" || event == "drinkmilk" || event == "honeybottledrink") return "Drinking";
    if (event == "burp") return "Burp";
    if (event == "click" || event == "blockclick" || event == "buttonclickon" || event == "buttonclickoff"
        || event == "leverclick" || event == "stoneclick" || event == "woodclick")
        return "Click";
    if (event == "activate" || event == "deactivate") return "Ambient sounds";
    if (event == "lava" || event == "lavapop") return "Lava pops";
    if (event == "fire" || event == "ignite" || event == "extinguishfire") return "Fire crackles";
    if (event == "splash" || event == "swim") return "Splashing";
    if (event == "fizz") return "Fizz";
    if (event == "glass") return "Glass breaks";
    if (event == "anviluse") return "Anvil used";
    if (event == "equipgeneric" || event == "equipiron" || event == "equipgold" || event == "equipdiamond"
        || event == "equipleather" || event == "equipchain" || event == "equipnetherite" || event == "equipcopper"
        || event == "equipelytra" || event == "equipwolf")
        return "Armor equipped";
    if (event == "pop") return "Item picked up";
    return phraseForAction(actor, event);
}

std::string categoryFallback(Category category) {
    switch (category) {
    case Category::Hostile: return "Hostile mob";
    case Category::Neutral: return "Neutral mob";
    case Category::Passive: return "Mob sounds";
    case Category::Player: return "Player";
    case Category::Explosion: return "Explosion";
    case Category::Projectile: return "Projectile";
    case Category::Block: return "Block sounds";
    case Category::Footstep: return "Footsteps";
    case Category::Ambient: return "Ambient sounds";
    case Category::Other: return "Sound";
    case Category::Ignore: return {};
    }
    return "Sound";
}

} // namespace

std::string captionFor(SoundSource const& source, Category category) {
    if (category == Category::Ignore) return {};

    auto event = source.levelSoundEvent;
    auto name = source.soundName;
    std::string_view actorId = stripNamespace(source.actorTypeId);
    std::string_view actorAction;
    std::string_view mobActor;
    bool namedMob = splitNamed(name, mobActor, actorAction);
    if (actorId.empty() && namedMob) actorId = mobActor;

    std::string actor = titleCase(actorId);
    if (source.actorIsPlayer && actor.empty()) actor = "Player";

    // 1. Exact named keys cover the common non-mob captions ("Chest opens", "Explosion").
    for (auto const& phrase : kExactNames) {
        if (name == phrase.key) return std::string(phrase.text);
    }

    // 2. Mob named sounds: "mob.zombie.say" -> "Zombie groans".
    if (namedMob) {
        auto phrase = phraseForAction(actor, actorAction);
        if (!phrase.empty()) return phrase;
    }

    // 3. Named world sounds: prefix rules for footsteps, digging, placing and ambience.
    if (!name.empty()) {
        if (name.starts_with("step."sv) || name.starts_with("footfall.step."sv)) {
            return actor.empty() ? "Footsteps" : withActor(actor, "steps");
        }
        if (name.starts_with("land."sv) || name.starts_with("fall."sv) || name.starts_with("jump."sv)) {
            return actor.empty() ? "Footsteps" : withActor(actor, "lands");
        }
        if (name.starts_with("dig."sv) || name.starts_with("break."sv)) return "Block broken";
        if (name.starts_with("place."sv)) return "Block placed";
        if (name.starts_with("hit."sv)) return "Block hit";
        if (name.starts_with("open_door."sv)) return "Door creaks";
        if (name.starts_with("close_door."sv) || name.starts_with("close."sv)) return "Door closes";
        if (name.starts_with("open."sv)) return "Container opens";
        if (name.starts_with("random.chest") || name.starts_with("random.enderchest")) {
            return name.ends_with("open"sv) ? "Chest opens" : "Chest closes";
        }
        if (name.starts_with("random.door")) return name.ends_with("open"sv) ? "Door creaks" : "Door closes";
        if (name.starts_with("ambient."sv)) {
            if (name.starts_with("ambient.weather.thunder"sv)) return "Thunder rumbles";
            if (name.starts_with("ambient.weather"sv)) return "Rain falls";
            if (name.starts_with("ambient.cave"sv)) return "Cave sounds";
            return "Ambient sounds";
        }
        if (name.starts_with("liquid."sv)) return name.find("lava"sv) != std::string_view::npos ? "Lava pops" : "Water flows";
        if (name.starts_with("fire."sv)) return "Fire crackles";
        if (name.starts_with("bubble."sv) || name.starts_with("drip."sv)) return "Dripping";
        if (name.starts_with("portal."sv)) return "Portal hums";
        if (name.starts_with("mob."sv) || name.starts_with("entity."sv)) {
            if (!actor.empty()) return withActor(actor, "makes a sound");
        }
    }

    // 4. Level sound event names (CamelCase enum names from LevelSoundEvent).
    if (!event.empty()) {
        auto phrase = phraseForEvent(actor, event);
        if (!phrase.empty()) return phrase;
    }

    // 5. Fallback to the most readable remaining identifier, then the category.
    if (!name.empty()) return humanize(name);
    if (!event.empty()) return humanize(event);
    return categoryFallback(category);
}

} // namespace sound_radar
