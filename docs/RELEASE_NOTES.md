## 修正内容

- `config.json` の整数の設定項目で、`121.0` のような小数点付きの整数値も受け付けるようにしました。これまでは読み込まれず、既定値に戻っていました。

**対応環境**は Minecraft Bedrock 1.26.60.5（Windows x64）と **LeviLamina Client 26.60.10** です。更新時は既存の設定を引き継げます。

## Changes

- Accept whole-number floats such as `121.0` for integer settings in `config.json` instead of falling back to the default.

**Requirements** are Minecraft Bedrock 1.26.60.5 for Windows x64 and **LeviLamina Client 26.60.10**. Existing settings carry over when updating.

[Install with LeviLauncher](levilauncher://install/github.com/sh-ayu/SoundRadar?version=1.0.3) · [Installation and configuration](https://github.com/sh-ayu/SoundRadar/blob/v1.0.3/README.ja.md)
