## 更新内容

- **Mod 名を JavaSubtitles に変更**し、アイコンを字幕オーバーレイのスクリーンショットを正方形にした画像に差し替えました。フォルダー・DLL・ZIP も `JavaSubtitles` になり、設定は `mods/JavaSubtitles/config/config.json` に置かれます。lip/tooth のパッケージ ID は `github.com/sh-ayu/SoundRadar` のままです。
  - **v1.0.4 以前から更新する場合**：旧版と新版が同時に読み込まれないよう、ゲーム起動前に古い `mods/SoundRadar` フォルダーを削除してください。設定を残すには、先に `mods/SoundRadar/config/config.json` を `mods/JavaSubtitles/config/config.json` へ移動します（新しい設定が無ければ初回起動時に旧設定を一度コピーします）。
- **Java Edition 風の字幕オーバーレイを追加**：`style` に `"subtitle"` を追加し、新規設定の既定にしました。近くの音が「Zombie groans」「Creeper hisses」「Block placed」のような英語字幕として右下に積み重なり、繰り返しはまとめられます。`subtitleSeconds`（既定 3 秒）で白から灰色へフェードし、左右の音には `<` / `>` が付きます。既存の設定ファイルは保存済みの `style` を維持します。
- 雨の音を表示しない `hideRain`（既定 `true`）を追加しました。
- 自分のブロック設置・採掘や、ウィンドチャージなど自分が投げた物の着弾音を表示しないようにしました。
- `config.json` の設定移行が書き戻されない不具合を修正し、読み込み失敗時に再試行するようにしました。
- HUD の描画を1フレーム1メッシュにまとめ、描画命令を約3分の2削減しました。
- 有効化の途中でフックの取り付けに失敗したとき、取り付けたフックだけを外すようにしました。

**対応環境**は Minecraft Bedrock 1.26.60.5（Windows x64）と **LeviLamina Client 26.60.10** です。更新時は既存の設定を引き継げます（上記のフォルダー移動に注意してください）。

## Changes

- **Rename the mod to JavaSubtitles** and replace the icon with the subtitle overlay screenshot made square. The folder, DLL and ZIP are now `JavaSubtitles`, and the config lives in `mods/JavaSubtitles/config/config.json`. The lip/tooth package ID stays `github.com/sh-ayu/SoundRadar`.
  - **Updating from v1.0.4 or earlier:** remove the old `mods/SoundRadar` folder before starting the game so both versions do not load. To keep your settings, move `mods/SoundRadar/config/config.json` to `mods/JavaSubtitles/config/config.json` first (the new version also copies the old config once on first launch if the new one is missing).
- **Java Edition style subtitle overlay**: new `style` choice `"subtitle"`, now the default for new configs. Nearby sounds stack in the bottom-right corner as captions such as "Zombie groans", "Creeper hisses" and "Block placed", merging repeats. They fade from white to grey over `subtitleSeconds` (default 3), with `<` / `>` arrows for sounds to the left or right. Existing configs keep their saved `style`.
- Add `hideRain` (default `true`) to hide rain sounds.
- Hide the local player's own block placing and mining sounds, and impacts of their own throws such as wind charges.
- Fix `config.json` migration not being written back, and retry failed config reloads.
- Batch all HUD rectangles into one mesh per frame and cut HUD draw calls by about two thirds.
- Remove only the hooks that were installed when enabling fails part-way.

**Requirements** are Minecraft Bedrock 1.26.60.5 for Windows x64 and **LeviLamina Client 26.60.10**. Existing settings carry over when updating (see the folder move above).

Built for Minecraft Bedrock 1.26.60.5 and LeviLamina 26.60.x on Windows x64.

**SHA256** (`JavaSubtitles-client-windows-x64.zip`):
`8E5C86F1A8C058DE5AE58527193F55D4925A9797438CC1DA3705D51F56BF2E0A`

[Install with LeviLauncher](levilauncher://install/github.com/sh-ayu/SoundRadar?version=1.0.5) · [Installation and configuration](https://github.com/sh-ayu/SoundRadar/blob/v1.0.5/README.ja.md)
