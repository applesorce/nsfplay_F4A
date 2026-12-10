# nsfplay_F4A

[HoppingTappy/nsfplay](https://github.com/HoppingTappy/nsfplay) に、架空の拡張音源 **F4A**(Famicom 4bit ADPCM)を追加したフォークと、F4A 用のツール類。

## ダウンロード

ビルド済みの F4A Studio と各ツールは、[Releases](https://github.com/applesorce/nsfplay_F4A/releases) から入手できます。

## 構成

- `nsfplay/` : HoppingTappy/nsfplay のフォーク(F4A 追加)。ライセンスと著作権は、元の nsfplay に従う。
- `tools/` : PVI 作成ツール(`pvitool/`)、GUI(`gui/`、F4A Studio)、検証ツール。
  - `tools/gui/third_party/imgui/` は Dear ImGui(MIT、同梱の LICENSE.txt)。
  - `tools/third_party/minimp3/` は minimp3(CC0、MP3 のデコード用)。
- `doc/` : 音源の仕様(`F4A_CHIP_SPEC.md`)、NSFP の仕様、説明書(`F4A_STUDIO_MANUAL.md`、英語版は `F4A_STUDIO_MANUAL.en.md`、MML は `F4A_MML_MANUAL.md`)。
- **F4A ドライバ**(MML から F4A を鳴らす)は、別のリポジトリ:
  - NSD.Lib 版: [applesorce/nsdlib_F4A](https://github.com/applesorce/nsdlib_F4A)(Shaw02/nsdlib の fork、ブランチ `develop`)
  - ppmck 版: [applesorce/ppmck_F4A](https://github.com/applesorce/ppmck_F4A)(munshkr/ppmck の fork、ブランチ `master`)
  - Dn-FamiTracker 版(トラッカー): [N-SPC700/Dn-FamiTracker](https://github.com/N-SPC700/Dn-FamiTracker)(F4A 対応、NSF/NSFP 書き出し付き)
  - この親リポジトリの中に `nsdlib/` と `ppmck/` として clone して使う(親では git の管理から除外してある)。
  - ライセンスと著作権は、それぞれ元のリポジトリに従う(Dn-FamiTracker 版は N-SPC700/Dn-FamiTracker のライセンス)。
- `f4a_ref/` : F4A の参照モデル。

## ライセンス

このリポジトリは、出所の違うコードの集まりです。**部分ごとに、それぞれのライセンスが適用されます。** 全体を 1 つのライセンスにはしていません。

| 部分 | ライセンス |
|---|---|
| 自作部分(`tools/`、`doc/`、`f4a_ref/` など、下に挙げた以外) | **BSD-2-Clause**(`LICENSE`) |
| F4A の音源コア(`nsfplay/xgm/devices/Sound/nes_f4a.{h,cpp}`、`f4a_ref/sim/f4a/nes_f4a.{h,cpp}`) | ymfm の ADPCM-B の処理を元にしているので、**ymfm の BSD-3-Clause**(Copyright (c) 2021 Aaron Giles)。表示は、各ファイルの先頭にある |
| `nsfplay/` | 下の「nsfplay の出所」を参照 |
| `nsfplay/contrib/nlohmann/` | nlohmann/json(MIT) |
| `tools/third_party/minimp3/` | minimp3(lieff、CC0 1.0、同梱の `LICENSE`)。MP3 のデコードに使う |
| `tools/gui/third_party/imgui/` | Dear ImGui(MIT、同梱の `LICENSE.txt`)。中の stb 系のファイルは、各ファイルの表記に従う(ライセンス名がないものは、元のソースのライセンスに従う) |
| fork 2 つ(nsdlib_F4A、ppmck_F4A) | それぞれ元のリポジトリの条件に従う |
| Dn-FamiTracker 版(N-SPC700/Dn-FamiTracker) | [N-SPC700/Dn-FamiTracker](https://github.com/N-SPC700/Dn-FamiTracker) のライセンス(`LICENSE.md`)に従う。本体は GPLv3 以降 |

### nsfplay の出所

`nsfplay/` は、次の順に引き継がれたコードに、F4A を足したものです。

1. **NSFPlay/NSFPlug**(Brezza、Digital Sound Antiques)。元のコード。
2. **bbbradsmith/nsfplay**(Brad Smith)。1 のフォーク。`nsfplay/readme.txt` で、「元のコードは自由に配布してよいと解釈する。同じ寛容なライセンスをこの版にも適用する。制限なく再利用してよい」と表明している。
3. **HoppingTappy/nsfplay**。2 のフォーク。ライセンスの表明は、追加されていない。
4. このリポジトリ。3 に F4A を足したもの。

注意:
- `nsfplay/readme.txt` は、2(Brad Smith)の文面のままです。「This code is maintained by Brad Smith」の部分は、このリポジトリには当てはまりません。許諾の文は、Brad Smith 本人の表明です。
- 3 と 4 の追加分には、独自のライセンス表明がありません。4 の F4A 関連の追加は、このリポジトリの自作部分と同じ **BSD-2-Clause** とします。
- `nsfplay/` に同梱されている第三者のコードは、それぞれ元の条件に従います。**ファイルにライセンス名が書かれていないものは、元のソースのライセンスに従います。**
  - `km6502`(`xgm/devices/CPU/km6502/`): `nsfplay/xgm/readme.txt` に、パブリックドメインと書かれている。
  - `emu2149`、`emu2212`、`emu2413`(Mitsutaka Okazaki): `xgm/devices/Sound/legacy/` の各ファイルの表記に従う(ライセンス名がないものは、元のソースのライセンスに従う)。
  - Winamp 2 の SDK のヘッダ(Nullsoft)と、KbMedia Player の SDK(Kobarin): 著作権は、それぞれ元の作者にある(`nsfplay/xgm/readme.txt`)。
