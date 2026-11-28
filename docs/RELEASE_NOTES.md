# SoundRadar 1.0.0

Released 2026-11-28 for **Minecraft: Bedrock Edition 1.26.60.5** with **LeviLamina Client 26.60.9** on Windows x64.

## See where sounds come from

SoundRadar turns the sounds around you into small HUD markers, for players who are hard of hearing, play muted, or want to stay aware of the world.

- **Direction at a glance**: every nearby sound gets a marker that points the right way relative to where you are looking, with an up/down hint when the source is clearly above or below.
- **Category colours and letters**: hostile `H`, neutral `N`, passive `P`, player `p`, explosion `X`, projectile `A`, block `B`, footstep `F`, ambient `E`, other `*`.
- **Distance feels right**: closer sounds are bigger and more opaque, and every marker fades out over `fadeSeconds`.
- **No clutter**: repeated sounds from the same source are merged, and your own footsteps, attacks and voice are ignored, as are UI, music and jukebox sounds.
- **Two styles**: a ring around the crosshair (`ring`, default) or arrows at the screen edge (`edge`).
- **Quick toggle**: press F10 (configurable) to switch the HUD on or off, with a short "SoundRadar: ON/OFF" text.

## Settings

`mods/SoundRadar/config/config.json` is created on first run. Set the detection range, marker count, fade time, style, scale, opacity, hotkey and enabled categories. Use `ringRadius` for the distance from the crosshair, `arcThickness` for the thickness multiplier, and keys such as `hostileColor` for custom `#RRGGBB` colours. Missing settings are filled with defaults.

## Fairness

SoundRadar draws markers from client-side sound events. On PvP servers you can turn off the `players` setting to hide other players' markers.

## Install

- LeviLauncher: [Install SoundRadar](levilauncher://install/github.com/sh-ayu/SoundRadar?version=1.0.0)
- lip: `lip install github.com/sh-ayu/SoundRadar`
- Manual: extract `SoundRadar-client-windows-x64.zip` and place the `SoundRadar` folder in `mods`.

## 日本語

**Minecraft Bedrock 1.26.60.5 / LeviLamina Client 26.60.9（Windows x64）** 向けの SoundRadar 1.0.0 です。

- 周囲の音の方向を HUD のマーカーで表示します。耳が不自由な方や、ミュートでプレイする方が、ワールドの様子を把握しやすくなります。
- カテゴリごとの色と文字（敵対 `H`、中立 `N`、友好 `P`、プレイヤー `p`、爆発 `X`、投射物 `A`、ブロック `B`、足音 `F`、環境音 `E`、その他 `*`）で識別できます。
- 近い音ほど大きく・濃く表示し、`fadeSeconds` の間でフェードアウトします。同じ音源の繰り返しは 1 つのマーカーにまとまります。
- 自分の足音・攻撃・声、UI・音楽・レコードの音は表示しません。
- 表示スタイルは照準周りの円（`ring`、既定）と画面端の矢印（`edge`）から選べます。
- F10（変更可能）で HUD をオン／オフできます。
- PvP サーバーでは `players` をオフにすると、他プレイヤーのマーカーを非表示にできます。
- 設定は `mods/SoundRadar/config/config.json` で変更できます。古い設定ファイルもそのまま使えます。
- `ringRadius` で照準から円までの距離、`arcThickness` で弧の太さ、`hostileColor` などのキーでカテゴリ別の色を変えられます。無音の投擲イベントは表示から除外します。
