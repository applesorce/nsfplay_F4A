# nsfplay_F4A

[HoppingTappy/nsfplay](https://github.com/HoppingTappy/nsfplay) に、架空の拡張音源 **F4A**(Famicom 4bit ADPCM)を追加したフォークと、F4A 用のツール類。

## 構成

- `nsfplay/` : HoppingTappy/nsfplay のフォーク(F4A 追加)。ライセンスと著作権は、元の nsfplay に従う。
- `tools/` : PVI 作成ツール(`pvitool/`)、GUI(`gui/`、F4A Studio)、検証ツール。**ライセンスは特に指定しない。**
  - `tools/gui/third_party/imgui/` は Dear ImGui(MIT、同梱の LICENSE.txt)。
- `doc/` : 仕様(NSFP)、説明書(`F4A_STUDIO_MANUAL.md`)、元セッション宛の報告。
- `f4a_ref/` : F4A の参照モデル。

PVI サンプル(808/909)と、それから作ったテストデータは、権利が未確認のため、このリポジトリに含めていない。
