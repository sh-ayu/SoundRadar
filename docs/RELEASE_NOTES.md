## 修正内容

- 欠落していた 6 件のサウンド分類ルール（`Bow`、`Fall`、`Deny`、`AbsorbBlock`、`Activate`、`AddChest`）を復元し、`lodestone_compass.link_compass_to_lodestone`・`beacon.power`・`game.player.die` の分類優先順位を修正しました。
- `config.json` の保存を原子化し、ホットリロード時の一時的な読み込み失敗でも既存設定を維持するようにしました。
- HUD ラベルの二重シャドウ描画を解消し、ON/OFF トグル表示を `scale` に追従させ、HUD 非表示中の未処理サウンド滞留を防ぎました。

**対応環境**は Minecraft Bedrock 1.26.60.5（Windows x64）と **LeviLamina Client 26.60.10** です。更新時は既存の設定を引き継げます。

## Changes

- Restore 6 missing level sound classification rules (`Bow`, `Fall`, `Deny`, `AbsorbBlock`, `Activate`, `AddChest`) and fix rule precedence for `lodestone_compass.link_compass_to_lodestone`, `beacon.power`, and `game.player.die`.
- Save `config.json` atomically and keep the active configuration if a hot-reload fails to read or parse the file.
- Remove double drop-shadow rendering on HUD labels, scale the ON/OFF toggle pill with `scale`, and drain pending sounds while the HUD is hidden.

**Requirements** are Minecraft Bedrock 1.26.60.5 for Windows x64 and **LeviLamina Client 26.60.10**. Existing settings carry over when updating.

[Install with LeviLauncher](levilauncher://install/github.com/sh-ayu/SoundRadar?version=1.0.2) · [Installation and configuration](https://github.com/sh-ayu/SoundRadar/blob/v1.0.2/README.ja.md)
