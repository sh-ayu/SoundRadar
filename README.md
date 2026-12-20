# JavaSubtitles for LeviLamina

[日本語 README はこちら (README.ja.md)](README.ja.md)

JavaSubtitles is a client-only mod for **Minecraft: Bedrock Edition** (**LeviLamina Client 26.60.x**) that brings **Java Edition-style sound subtitles** to the bottom-right corner of the HUD, with optional directional markers around the crosshair or at the screen edge. It is made for players who are hard of hearing, who play with the volume low or muted, or who simply want extra awareness of mobs and activity around them.

It never sends, changes or synthesises a packet, and it does not read or write gameplay state: it only watches the sounds your client already plays and draws captions or markers for them.

![JavaSubtitles icon: Minecraft subtitle captions with direction arrows](assets/icon.png)

---

## What it shows

- Every sound your client plays within `range` blocks becomes a marker with **direction** (relative to where you are looking) and, when the source is clearly above or below, a small up/down hint.
- Each marker has a **colour and a letter** for its category (see the table below), so a creeper hiss, an explosion and a footstep are easy to tell apart at a glance.
- Markers **fade** over `fadeSeconds` and **shrink and fade with distance**, so the closest source is the strongest.
- Repeated sounds from the same source and category (a zombie groaning, a cow that keeps mooing) are **merged into one marker** instead of piling up.
- Sounds the **local player** makes (own footsteps, own attacks, own voice) and **UI, music and jukebox** sounds are **ignored**.
- Three display styles: **`subtitle`** (default; a Java Edition style closed-caption box in the bottom-right corner), **`ring`** (a circle around the crosshair), and **`edge`** (arrows at the screen edge, pointing towards the sound).
- In **`subtitle`** style, each nearby sound becomes a caption such as "Zombie groans", "Creeper hisses" or "Block placed". Repeats merge into one line, the text fades from white to grey over `subtitleSeconds`, and `<` / `>` appears at the box edge when the sound is to your left or right. Category, range and own-sound filters apply as in the marker styles. Captions are generated from the captured event, sound name and actor type (English).
- Press the toggle hotkey (**F10** by default) to switch the HUD on or off. A short "JavaSubtitles: ON/OFF" text shows for about 1.5 seconds.
- Every category can be disabled in the config, including other players (`players`). Turning that flag off hides other players' markers (for PvP servers), and turning it back on shows them again.

## Categories, colours and glyphs

The table lists the default colours. Append `Color` to a category's config key to customise it, for example `hostileColor` or `playersColor`.

| Config key | Glyph | Colour | Typical sounds |
| --- | :---: | --- | --- |
| `hostile` | `H` | `#E53935` red | zombie, skeleton, creeper hiss, spider, phantom, warden, blaze, ghast, witch … |
| `neutral` | `N` | `#FFB300` amber | enderman, wolf, iron golem, bee, piglin, goat, hoglin, polar bear … |
| `passive` | `P` | `#7CB342` green | cow, sheep, chicken, villager, horse, cat, turtle … |
| `players` | `p` | `#26C6DA` cyan | another player's voice, attacks or footsteps (can be disabled) |
| `explosion` | `X` | `#FF7043` orange-red | explosions, creeper/TNT fuses, end crystals, firework blasts |
| `projectile` | `A` | `#FFEB3B` yellow | bow and crossbow shots, arrow hits, tridents, fireballs, wind charges |
| `block` | `B` | `#B0BEC5` blue-grey | breaking and placing blocks, doors, chests, pistons, buttons, vaults |
| `footstep` | `F` | `#BCAAA4` warm grey | step and landing sounds of any actor, including mobs |
| `ambient` | `E` | `#64B5F6` blue | cave, rain, thunder, water and lava, portal, amethyst chimes |
| `other` | `*` | `#E0E0E0` light grey | sounds we cannot place in a category |
| `ignore` | (none) | transparent | UI, music, jukebox records: never drawn |

Sound names are classified from real data. `LevelSoundEvent` names come from the LeviLamina 26.60.9 headers, actor ids from `ActorType.h`, and named sounds (`mob.*`, `block.*`, `random.*`, `step.*`, `dig.*`, `ambient.*`, `ui.*`, `music.*`, …) from the Mojang `bedrock-samples` `sound_definitions.json`.

## Installation

This release targets **Minecraft Bedrock for Windows x64 1.26.60.5** with **LeviLamina Client 26.60.10**.

In LeviLauncher, use [Install JavaSubtitles](levilauncher://install/github.com/sh-ayu/SoundRadar?version=1.0.5). With lip:

```bash
lip install github.com/sh-ayu/SoundRadar
```

For a manual install, download `JavaSubtitles-client-windows-x64.zip` from [Releases](https://github.com/sh-ayu/SoundRadar/releases), extract the `JavaSubtitles` folder into your instance's `mods` folder, and start the game. The package ID and repository name stay `github.com/sh-ayu/SoundRadar` so existing LeviLauncher and lip installs can update.

**Updating from SoundRadar v1.0.4 or earlier:** the mod folder and manifest name changed to `JavaSubtitles`. Remove the old `mods/SoundRadar` folder before starting the game so the old and new versions do not both load. To keep your settings, move `mods/SoundRadar/config/config.json` to `mods/JavaSubtitles/config/config.json` first (when updating with lip, the new version also copies the old config once on first launch if the new file does not exist yet).

## Configuration

JavaSubtitles creates `mods/JavaSubtitles/config/config.json` on first run. The file is re-read about once a second while you are in a world; missing fields are filled with defaults and old config files keep working (a `version` field tracks the schema):

```json
{
  "version": 1,
  "enabled": true,
  "hostile": true,
  "neutral": true,
  "passive": true,
  "players": true,
  "explosion": true,
  "projectile": true,
  "block": true,
  "footstep": true,
  "ambient": true,
  "hideRain": true,
  "other": true,
  "range": 24,
  "maxIndicators": 12,
  "fadeSeconds": 2,
  "subtitleSeconds": 3,
  "subtitleBackground": 0.5,
  "style": "subtitle",
  "scale": 1,
  "opacity": 1,
  "ringRadius": 34,
  "arcThickness": 1,
  "hostileColor": "#E53935",
  "hotkey": 121
}
```

| Key | Default | Description |
| --- | --- | --- |
| `enabled` | `true` | Draw markers at all. Same switch as the hotkey. |
| `range` | `24` | Only sounds within this many blocks are shown. |
| `maxIndicators` | `12` | Maximum markers on screen at once; the strongest (closest and newest) are kept. Also caps the number of subtitle rows. |
| `fadeSeconds` | `2` | How long a marker stays after the sound before it has fully faded. |
| `style` | `"subtitle"` | `"subtitle"` (Java Edition style closed captions at the bottom right), `"ring"` around the crosshair, or `"edge"` at the screen edge. Existing configs keep their saved value. |
| `subtitleSeconds` | `3` | How long a subtitle stays before it disappears (0.5–10 s). Subtitle style only; Java Edition uses 3 seconds. |
| `subtitleBackground` | `0.5` | Opacity of each subtitle's black box (0–1). Subtitle style only. |
| `scale` | `1` | Overall marker size multiplier (also scales subtitle text and boxes). |
| `opacity` | `1` | Base marker opacity (0–1); distance and fading reduce it further. Also scales subtitle text and background opacity. |
| `ringRadius` | `34` | Distance from the crosshair in HUD units (12–120), multiplied by `scale` and limited by the available screen space. Ring style only. |
| `arcThickness` | `1` | Arc thickness multiplier (0.5–3). Ring style only. |
| Category colours | See the category table | Each category accepts a `#RRGGBB` string through its `…Color` key. Applies to both styles. |
| `hotkey` | `121` | Windows virtual-key code of the toggle key (121 = F10; F8 is left to ModMenuBE). The toggle lasts for the current session; `enabled` is the saved state. |
| `hostile` | `true` | Show hostile mob markers. |
| `neutral` | `true` | Show neutral mob markers. |
| `passive` | `true` | Show passive mob markers. |
| `players` | `true` | Show other players. Set `false` on PvP servers. |
| `explosion` | `true` | Show explosions and fuses. |
| `projectile` | `true` | Show arrows, tridents and fireballs. |
| `block` | `true` | Show block, door and container sounds. |
| `footstep` | `true` | Show footsteps and landings. |
| `ambient` | `true` | Show rain, thunder, cave, water and portal sounds. |
| `hideRain` | `true` | Hide rain sounds, which come from all around the player while it rains. Set `false` to show them as `ambient`. |
| `other` | `true` | Show everything that has no better category. |

## Fairness and server rules

- JavaSubtitles is **purely visual**. It sends **no packets**, modifies none, and does not read the server's world or entity lists beyond the sounds the client already receives.
- The **only** information it uses is what the vanilla client already plays: a server that does not send a sound for an entity produces no marker for it, and sounds beyond `range` are hidden.
- Some PvP servers consider any extra awareness of nearby players unfair. That is why the **`players`** flag can be turned off, and why it is a separate key from the mob categories.
- The mod does not react faster than the sound itself: it uses the same position and timing that the audio system receives.

## Compatibility

- **Minecraft: Bedrock Edition**: `1.26.60.5` (Windows x64)
- **LeviLamina Client SDK**: `26.60.10`. Builds from this source use the sound engine exports introduced in that version.
- **Multiplayer**: works on servers and Realms as long as they send sounds; nothing is transmitted.
- **Other client mods**: no game hooks are shared beyond the sound and HUD entry points; ModMenuBE can edit `config.json`. F8 is reserved for ModMenuBE, so the toggle defaults to F10.

## Build

Use xmake 3.x and clang-cl from a Windows x64 development environment.

```powershell
xmake f -m release -y
xmake build -y
```

The mod is staged in `bin/JavaSubtitles/`, and the release ZIP `JavaSubtitles-client-windows-x64.zip` is produced with the layout `JavaSubtitles/` → `mods/JavaSubtitles/`.

The classifier has standalone tests that need no LeviLamina:

```powershell
clang-cl /std:c++20 /EHsc /utf-8 /W4 /I src\core src\core\Classifier.cpp tests\ClassifierTest.cpp /Fe:build-tests\classifier_test.exe
build-tests\classifier_test.exe
```

To regenerate the icon from `assets/icon-source.png` (requires Python and Pillow):

```powershell
python scripts/generate_icon.py
```

## Credits and license

Original work by sh-ayu. This Windows client implementation is available under the [MIT License](LICENSE). See [third-party notices](THIRD_PARTY_NOTICES.md) for linked components and data sources.
