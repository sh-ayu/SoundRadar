# JavaSubtitles for LeviLamina

[English README (README.md)](README.md)

**Minecraft: Bedrock Edition**（**LeviLamina Client 26.60.x**）向けのクライアント専用 Mod です。**Java Edition 風の音字幕**を画面右下に表示し、照準の周りや画面端の方向マーカーにも切り替えられます。耳が不自由な方、音量を下げてプレイする方、ミュートで遊ぶ方のためのアクセシビリティ Mod です。もちろん、周囲の Mob や動きを把握したい全プレイヤーにも役立ちます。

パケットを送信・改変・合成することは一切なく、ゲームの状態も読み書きしません。クライアントが既に再生している音を監視して、字幕やマーカーを描くだけです。

![JavaSubtitles のアイコン：方向矢印付きの字幕キャプション](assets/icon.png)

---

## 表示内容

- `range` ブロック以内で再生された音は、**向き**（今見ている方向に対する相対方向）を示すマーカーになります。音源がはっきり上または下にある場合は上下のヒントも表示します。
- マーカーはカテゴリごとの**色と文字**（下の表）で識別でき、クリーパーのヒス音・爆発・足音をひと目で区別できます。
- マーカーは `fadeSeconds` の間で**フェードアウト**し、**距離に応じて小さく・薄く**なります。近い音源ほど目立ちます。
- 同じ音源・同じカテゴリの繰り返し（ゾンビのうなり声、繰り返す牛の声など）は、積み重ならず**1 つのマーカーにまとめ**られます。
- **ローカルプレイヤー自身**の音（自分の足音・攻撃・声）と **UI・音楽・レコード**の音は**表示しません**。
- 表示スタイルは 3 種類：**`subtitle`**（既定。Java Edition 風の字幕ボックスを右下に表示）、**`ring`**（照準の周りの円）、**`edge`**（画面端の矢印）。
- **`subtitle`** スタイルでは、近くの音が「Zombie groans」「Creeper hisses」「Block placed」のような字幕 1 行になります。同じ字幕の繰り返しは 1 行にまとめられ、`subtitleSeconds` の間で白から灰色へフェードし、音が左右にあるときは枠の端に `<` / `>` が付きます。カテゴリ・範囲・自分自身の音の除外はマーカー表示と同じです。字幕は取得したイベント名・サウンド名・アクター種別から生成します（英語）。
- 切替ホットキー（既定は **F10**）を押すと HUD をオン／オフできます。約 1.5 秒間「JavaSubtitles: ON/OFF」と表示されます。
- 設定で各カテゴリを個別に無効化できます。他プレイヤー（`players`）も対象で、オフにすると他プレイヤーのマーカーを隠せます（PvP サーバー向け）。オンに戻せば再表示されます。

## カテゴリ・色・文字

表の色は既定値です。色を変えるには、カテゴリの設定キーに `Color` を付けます。敵対モブなら `hostileColor`、他プレイヤーなら `playersColor` です。

| 設定キー | 文字 | 色 | 主な音 |
| --- | :---: | --- | --- |
| `hostile` | `H` | `#E53935` 赤 | ゾンビ、スケルトン、クリーパーのヒス音、クモ、ファントム、ウォーデン、ブレイズ、ガスト、ウィッチなど |
| `neutral` | `N` | `#FFB300` 琥珀 | エンダーマン、オオカミ、アイアンゴーレム、ミツバチ、ピグリン、ヤギ、ホグリン、シロクマなど |
| `passive` | `P` | `#7CB342` 緑 | 牛、羊、ニワトリ、村人、ウマ、ネコ、カメなど |
| `players` | `p` | `#26C6DA` 水色 | 他プレイヤーの声・攻撃・足音（オフにできます） |
| `explosion` | `X` | `#FF7043` 橙赤 | 爆発、クリーパーや TNT の導火、エンドクリスタル、花火の破裂 |
| `projectile` | `A` | `#FFEB3B` 黄 | 弓・クロスボウの発射、矢の着弾、トライデント、火球、ウィンドチャージ |
| `block` | `B` | `#B0BEC5` 青灰 | ブロックの破壊・設置、ドア、チェスト、ピストン、ボタン、ヴォルト |
| `footstep` | `F` | `#BCAAA4` 灰茶 | すべてのエンティティの足音・着地音（Mob を含む） |
| `ambient` | `E` | `#64B5F6` 青 | 洞窟、雨、雷、水と溶岩、ポータル、アメジストの音 |
| `other` | `*` | `#E0E0E0` 明灰 | カテゴリを判定できなかった音 |
| `ignore` | (なし) | 透明 | UI・音楽・レコード。表示されません |

音の分類は実データに基づいています。`LevelSoundEvent` の名前は LeviLamina 26.60.9 のヘッダー、アクター ID は `ActorType.h`、名前付きサウンド（`mob.*`、`block.*`、`random.*`、`step.*`、`dig.*`、`ambient.*`、`ui.*`、`music.*` など）は Mojang の `bedrock-samples` の `sound_definitions.json` から取得しています。

## 導入方法

本リリースは Windows x64 の **Minecraft Bedrock 1.26.60.5** と **LeviLamina Client 26.60.10** を対象としています。

LeviLauncher からは [JavaSubtitles を導入](levilauncher://install/github.com/sh-ayu/SoundRadar?version=1.0.5)できます。lip を使う場合：

```bash
lip install github.com/sh-ayu/SoundRadar
```

手動で導入する場合は、[Releases](https://github.com/sh-ayu/SoundRadar/releases) から `JavaSubtitles-client-windows-x64.zip` を取得し、展開した `JavaSubtitles` フォルダーをインスタンスの `mods` フォルダーに置いてゲームを起動します。パッケージ ID とリポジトリ名は既存の LeviLauncher／lip 導入が更新できるよう `github.com/sh-ayu/SoundRadar` のままです。

**SoundRadar v1.0.4 以前からの更新:** Mod フォルダーとマニフェスト名が `JavaSubtitles` に変わりました。旧版と新版が同時に読み込まれないよう、ゲーム起動前に古い `mods/SoundRadar` フォルダーを削除してください。設定を引き継ぐには、先に `mods/SoundRadar/config/config.json` を `mods/JavaSubtitles/config/config.json` へ移動します（lip で更新する場合は、新しい設定ファイルが無ければ初回起動時に旧設定を一度コピーします）。

## 設定

初回起動時に `mods/JavaSubtitles/config/config.json` が作成されます。ワールドにいる間は約1秒ごとに読み直されるほか、不足している項目は既定値で補完され、古い設定ファイルでも動作し続けます（スキーマのバージョンは `version` に記録されます）。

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

| キー | 既定値 | 説明 |
| --- | --- | --- |
| `enabled` | `true` | マーカーを表示するか。ホットキーと同じスイッチです。 |
| `range` | `24` | この距離（ブロック）以内の音だけを表示します。 |
| `maxIndicators` | `12` | 同時に表示するマーカーの最大数。近い順に残します。字幕の行数の上限にもなります。 |
| `fadeSeconds` | `2` | 鳴ってからマーカーが完全に消えるまでの時間（秒）。 |
| `style` | `"subtitle"` | `"subtitle"`（Java Edition 風の字幕を右下に表示）、`"ring"`（照準の周り）、または `"edge"`（画面端の矢印）。既存の設定ファイルは保存済みの値のままです。 |
| `subtitleSeconds` | `3` | 字幕が消えるまでの時間（0.5〜10 秒）。字幕スタイル専用。Java Edition は 3 秒です。 |
| `subtitleBackground` | `0.5` | 字幕の黒い背景ボックスの不透明度（0〜1）。字幕スタイル専用。 |
| `scale` | `1` | マーカーの大きさの倍率（字幕の文字とボックスにも掛かります）。 |
| `opacity` | `1` | マーカーの基本不透明度（0–1）。距離とフェードでさらに下がります。字幕の文字と背景の不透明度にも掛かります。 |
| `ringRadius` | `34` | 照準から円までの距離（HUD 単位で 12〜120）。`scale` を掛けた値を画面内に収まるように調整します。円表示専用。 |
| `arcThickness` | `1` | 弧の太さの倍率（0.5〜3）。円表示専用。 |
| カテゴリ別の色 | カテゴリ表を参照 | 各 `…Color` キーに `#RRGGBB` を指定します。円表示と画面端表示の両方に反映されます。 |
| `hotkey` | `121` | HUD を切り替えるキーの Windows 仮想キーコード（121 = F10。F8 は ModMenuBE 用に空けています）。キーでの切り替えはそのセッション中だけ有効で、保存される状態は `enabled` です。 |
| `hostile` | `true` | 敵対 Mob を表示します。 |
| `neutral` | `true` | 中立 Mob を表示します。 |
| `passive` | `true` | 友好 Mob を表示します。 |
| `players` | `true` | 他プレイヤーを表示します。PvP サーバーでは `false` にしてください。 |
| `explosion` | `true` | 爆発と導火を表示します。 |
| `projectile` | `true` | 矢、トライデント、火球を表示します。 |
| `block` | `true` | ブロック、ドア、チェストの音を表示します。 |
| `footstep` | `true` | 足音と着地音を表示します。 |
| `ambient` | `true` | 雨、雷、洞窟、水、ポータルの音を表示します。 |
| `hideRain` | `true` | 雨の音を表示しません。雨の間はプレイヤーの周り全体から鳴るためです。`false` にすると `ambient` として表示します。 |
| `other` | `true` | 分類できない音を表示します。 |

## 公平性とサーバールール

- JavaSubtitles は**完全に視覚的な** Mod です。パケットは**一切送信せず**、改変もしません。サーバーのワールドやエンティティ一覧を読み取ることもなく、クライアントが既に受け取っている音だけを使います。
- 使う情報は**バニラのクライアントが既に再生している音**だけです。サーバーが音を送らないエンティティにはマーカーが出ず、`range` を超えた音も表示しません。
- PvP サーバーでは、周囲のプレイヤーを察知できること自体を不公平とみなす場合があります。そのため **`players`** フラグはオフにでき、Mob のカテゴリとは別のキーになっています。
- 音そのものより早く反応することはありません。オーディオシステムが受け取る位置とタイミングをそのまま使います。

## 対応環境

- **Minecraft: Bedrock Edition**: `1.26.60.5` (Windows x64)
- **LeviLamina Client SDK**: `26.60.10`。このソースからのビルドは同版で公開された音声エンジンのシンボルを使用します。
- **マルチプレイ**: サーバーが音を送る限り、サーバーや Realms でも動作します。何も送信しません。
- **他のクライアント Mod**: サウンドと HUD のエントリポイント以外に共有するフックはありません。F8 は ModMenuBE 用に予約されているため、切替キーの既定は F10 です。

## ビルド

xmake 3.x と clang-cl を備えた Windows x64 開発環境で、プロジェクトのフォルダーから実行してください。

```powershell
xmake f -m release -y
xmake build -y
```

Mod は `bin/JavaSubtitles/` に配置され、リリース用 ZIP `JavaSubtitles-client-windows-x64.zip` は `JavaSubtitles/` → `mods/JavaSubtitles/` の構成で作られます。

分類器には LeviLamina を必要としない単体テストがあります。

```powershell
clang-cl /std:c++20 /EHsc /utf-8 /W4 /I src\core src\core\Classifier.cpp tests\ClassifierTest.cpp /Fe:build-tests\classifier_test.exe
build-tests\classifier_test.exe
```

`assets/icon-source.png` からアイコンを作り直す場合（Python と Pillow が必要です）。

```powershell
python scripts/generate_icon.py
```

## クレジットとライセンス

sh-ayu によるオリジナル実装です。本 Windows クライアント版は [MIT ライセンス](LICENSE) で公開されています。依存コンポーネントとデータの出典は [サードパーティ通知](THIRD_PARTY_NOTICES.md) を参照してください。
