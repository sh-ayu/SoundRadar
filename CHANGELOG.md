# Changelog

All notable changes to **JavaSubtitles for LeviLamina** are documented in this file.

## [1.0.5] - 2026-12-20

- Add `hideRain` (default `true`): rain sounds are no longer shown, because they come from all around the player while it rains.
- Hide sounds of the local player's own block placing and mining, even when they arrive after the crosshair has moved (jump bridging).
- Hide impacts of the local player's own throws such as wind charges, matched along the throw direction and by tracking the projectile.
- Fix migration of `config.json`: new settings were not written back because the file was still open while being replaced (Windows). Defaults were still used in memory.
- Reduce HUD draw calls by about two thirds (fixed 36-dot guide ring, sparser arc dots, fewer badge strips, single-pass elevation marks). The UI render cost was measured at about 7 ms per frame.
- Draw all HUD rectangles as one mesh per frame instead of one draw per rectangle.
- Retry a config file that failed to load (for example while an editor is still saving) instead of waiting for the next change; give up on that version after three tries.
- Add a Java Edition style subtitle overlay as the new `style` choice `"subtitle"`: captions such as "Zombie groans" / "Creeper hisses" / "Block placed" stack in the bottom-right corner, merge repeats, fade from white to grey over `subtitleSeconds` (default 3), and show `<` / `>` arrows for sounds to the left or right. New `subtitleSeconds` and `subtitleBackground` settings.
- Make `subtitle` the default display style for new configs (existing configs keep their saved `style`).
- Remove only the hooks that were installed when enabling fails part-way, and log the name of each hook that could not be installed.
- Rename the mod to **JavaSubtitles** and replace the icon with the attached subtitle overlay screenshot made square. The folder, DLL and ZIP are now named `JavaSubtitles`, the config lives in `mods/JavaSubtitles/config/config.json`, and the old `SoundRadar` config is copied once on first launch if the new one is missing. If you update from v1.0.4 or earlier, remove the old `mods/SoundRadar` folder before launching so both versions do not load; move its `config/config.json` first to keep settings. The lip/tooth package ID stays `github.com/sh-ayu/SoundRadar`.

### 日本語

- `hideRain`（既定 `true`）を追加し、雨の音を表示しないようにしました。雨の間はプレイヤーの周り全体から鳴るためです。
- 自分のブロック設置・採掘の音を、視点が移った後に届いた場合（ジャンプブリッジなど）も表示しないようにしました。
- ウィンドチャージなど自分が投げた物の着弾音を、投げた方向と投擲物の追跡で判定して表示しないようにしました。
- `config.json` に新しい設定項目が書き足されない不具合を修正しました（Windows で、読み込み中のファイルを置き換えようとして失敗していました）。メモリ上では既定値が使われていました。
- HUD の描画命令を約3分の2減らしました（ガイドリングを36点に固定、弧の点の間隔を拡大、バッジの帯を削減、上下の三角の影を廃止）。UI 描画の計測で1フレーム約7 msかかっていたためです。
- HUD の四角形を、1つずつ描くのをやめて1フレーム1回の描画にまとめました。
- 設定ファイルの読み込みに失敗したとき（エディタの保存途中など）、次の変更を待たずに読み直すようにしました。同じ内容で3回失敗したらあきらめます。
- 有効化の途中でフックの取り付けに失敗したとき、取り付けたフックだけを外すようにしました。取り付けられなかったフックの名前をログに出します。
- Java Edition 風の字幕オーバーレイを `style` の新しい選択肢 `"subtitle"` として追加しました。「Zombie groans」「Creeper hisses」「Block placed」などの字幕が右下に積み重なり、繰り返しはまとめられ、`subtitleSeconds`（既定 3 秒）で白から灰色へフェードし、左右の音には `<` / `>` の矢印が付きます。設定に `subtitleSeconds` と `subtitleBackground` を追加しました。
- 新規設定の既定の表示スタイルを `subtitle` に変更しました（既存の設定ファイルは保存済みの `style` のままです）。
- Mod 名を **JavaSubtitles** に変更し、アイコンを字幕オーバーレイのスクリーンショットを正方形にした画像に差し替えました。フォルダー・DLL・ZIP の名前も `JavaSubtitles` になり、設定は `mods/JavaSubtitles/config/config.json` に置かれます。新しい設定が無ければ初回起動時に旧 `SoundRadar` の設定を一度コピーします。v1.0.4 以前から更新する場合は、両方が読み込まれないようゲーム起動前に古い `mods/SoundRadar` フォルダーを削除してください（設定を引き継ぐには先に `config/config.json` を移動）。lip/tooth のパッケージ ID は `github.com/sh-ayu/SoundRadar` のままです。

## [1.0.4] - 2026-12-14

### Fixed

- Fix `lip install`: depend on `github.com/LiteLDev/LeviLamina` with a version range instead of the removed `#client` variant / an exact version. No code changes; the DLL is the same as in v1.0.3.

## [1.0.3] - 2026-11-29

- Accept whole-number floats such as `121.0` for integer settings in `config.json`. Previously such values were rejected and the setting fell back to its default.

### 日本語

- `config.json` の整数の設定項目で、`121.0` のような小数点付きの整数値も受け付けるようにしました。これまでは読み込まれず、既定値に戻っていました。

## [1.0.2] - 2026-11-29

- Restore 6 level sound event classification rules (`AbsorbBlock`, `Activate`, `AddChest`, `Bow`, `Deny`, `Fall`) that were previously commented out, and fix prefix rule precedence for `lodestone_compass.link_compass_to_lodestone`, `beacon.power`, and `game.player.die`.
- Save `config.json` atomically via a temporary file and preserve the active configuration if a hot-reload temporarily fails to read or parse the file.
- Remove redundant double drop-shadow rendering on HUD labels, scale the ON/OFF toggle pill with `scale`, and drain pending sound events while the HUD is hidden.

### 日本語

- コメントアウトされていた 6 件のレベルサウンド分類ルール（`AbsorbBlock`、`Activate`、`AddChest`、`Bow`、`Deny`、`Fall`）を復元し、`lodestone_compass.link_compass_to_lodestone`・`beacon.power`・`game.player.die` の優先順位を修正しました。
- `config.json` の保存を一時ファイル経由の原子的な置換に変更し、ホットリロード時に一時的な読み込み・パース失敗が起きても既存の設定を維持するようにしました。
- HUD ラベルの二重シャドウ描画を解消し、ON/OFF トグル表示を `scale` に追従させ、HUD 非表示中に未処理イベントが滞留しないようにしました。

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
