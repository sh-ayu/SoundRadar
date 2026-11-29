# Changelog

All notable changes to **SoundRadar for LeviLamina** are documented in this file.

## [1.0.1] - 2026-11-29

- Ignore experience pickup and level-up sounds in the radar HUD.
- Hook the sound engine through the symbols exposed in LeviLamina Client 26.60.10, now required for this release.

### 日本語

- 経験値取得音とレベルアップ音をレーダー表示から除外しました。
- LeviLamina Client 26.60.10 で公開された音声シンボルを直接使用します。この版の導入には 26.60.10 が必要です。

## [1.0.0] - 2026-11-28

First public release for **Minecraft: Bedrock Edition 1.26.60.5 / LeviLamina Client 26.60.9** (Windows x64).

### Added

- **Directional sound markers (`src/mod/`, `src/core/Radar.*`)**:
  - Captures the sounds the client already plays (legacy `LevelSoundEvent` sounds, named sounds from `/playsound`, PlaySoundPacket and server sounds) with their world position and source actor.
  - Draws one marker per recent sound, oriented relative to the camera, with an up/down hint when the source is clearly above or below.
  - Distance scaling (closer = larger and more opaque), fading over `fadeSeconds`, and merging of repeated sounds from the same source and category.
  - Two styles: `ring` around the crosshair (default) and `edge` arrows.
  - The local player's own sounds and UI, music and jukebox sounds are ignored.
- **Classifier (`src/core/Classifier.*`)**: pure C++20, no LeviLamina dependency. Categories: hostile, neutral, passive, player, explosion, projectile, block, footstep, ambient, other, ignore. Tables are built from the LeviLamina 26.60.9 `LevelSoundEvent` and `ActorType` headers plus the Mojang `bedrock-samples` sound definitions.
- **Configuration (`mods/SoundRadar/config/config.json`)**: `range`, `maxIndicators`, `fadeSeconds`, `style`, `scale`, `opacity`, `hotkey` and one flag per category. Missing fields are filled with defaults and old files keep working; a `version` field tracks the schema.
- **HUD appearance** can be edited with `ringRadius`, `arcThickness` and a `#RRGGBB` colour for each sound category. Silent projectile events are filtered out.
- **Hotkey**: toggles the HUD (default F10, configurable; F8 is left to ModMenuBE) and shows a short "SoundRadar: ON/OFF" text.
- **Fairness**: client-only and visual only. No packets are sent, modified or synthesised. The `player` category can be turned off for PvP servers.
- **ModMenuBE metadata** and `lip.toml` / `tooth.json` package manifests.
- **Tests and documentation**: standalone radar and classifier tests, bilingual README (`README.md`, `README.ja.md`), icon generator (`scripts/generate_icon.py`) and release notes.

### 日本語

Windows x64 の **Minecraft Bedrock 1.26.60.5 / LeviLamina Client 26.60.9** 向けの初回リリースです。

- 周囲の音の方向を HUD のマーカーで表示します。カテゴリ別の色と文字、上下のヒント、距離に応じた大きさと濃さ、フェード、同じ音のまとめ表示に対応します。
- 表示スタイルは照準周りの円（`ring`、既定）と画面端の矢印（`edge`）の 2 種類です。
- 自分の足音や攻撃、UI・音楽・レコードの音は表示しません。
- 分類器は純粋な C++20 で、LeviLamina の `LevelSoundEvent` / `ActorType` ヘッダーと Mojang `bedrock-samples` のサウンド定義を基にしています。
- `mods/SoundRadar/config/config.json` で距離・最大表示数・フェード時間・スタイル・大きさ・不透明度・ホットキー・カテゴリ別のオン／オフを設定できます。古い設定ファイルも既定値で補完されて動作します。
- 照準から円までの距離、弧の太さ、カテゴリ別の色を設定できます。無音の投擲イベントは表示から除外します。
- ホットキー（既定 F10）で HUD を切り替えます。F8 は ModMenuBE 用に空けています。
- 完全にクライアント側の視覚効果で、パケットは一切送信しません。PvP サーバー向けに `player` カテゴリはオフにできます。
