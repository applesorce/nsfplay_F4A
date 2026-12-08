# nsfplay_F4A

[HoppingTappy/nsfplay](https://github.com/HoppingTappy/nsfplay) に、架空の拡張音源 **F4A**(Famicom 4bit ADPCM)を追加したフォークと、F4A 用のツール類。

## 構成

- `nsfplay/` : HoppingTappy/nsfplay のフォーク(F4A 追加)。ライセンスと著作権は、元の nsfplay に従う。
- `tools/` : PVI 作成ツール(`pvitool/`)、GUI(`gui/`、F4A Studio)、検証ツール。
  - `tools/gui/third_party/imgui/` は Dear ImGui(MIT、同梱の LICENSE.txt)。
- `doc/` : 仕様(NSFP)、説明書(`F4A_STUDIO_MANUAL.md`、MML は `F4A_MML_MANUAL.md`)、元セッション宛の報告。
- **F4A ドライバ**(MML から F4A を鳴らす)は、別のリポジトリ:
  - NSD.Lib 版: [applesorce/nsdlib_F4A](https://github.com/applesorce/nsdlib_F4A)(Shaw02/nsdlib の fork、ブランチ `develop`)
  - ppmck 版: [applesorce/ppmck_F4A](https://github.com/applesorce/ppmck_F4A)(munshkr/ppmck の fork、ブランチ `master`)
  - この親リポジトリの中に `nsdlib/` と `ppmck/` として clone して使う(親では git の管理から除外してある)。
  - ライセンスと著作権は、それぞれ元のリポジトリに従う。
- `f4a_ref/` : F4A の参照モデル。

## ライセンス

- このリポジトリの自作部分(`tools/`、`doc/`、`f4a_ref/` など)は **BSD-2-Clause**(`LICENSE`)。
- `nsfplay/` は元の nsfplay の条件、`tools/gui/third_party/imgui/` は Dear ImGui(MIT)に従う。
- F4A の音源コア(`nes_f4a.{h,cpp}`)は、ymfm(BSD-3-Clause、Copyright (c) 2021 Aaron Giles)の ADPCM-B の処理を元にしています。ライセンス表示は、各ファイルの先頭にあります。
- fork 2 つ(nsdlib_F4A、ppmck_F4A)は、それぞれ元のリポジトリの条件に従う。
