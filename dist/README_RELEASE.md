# F4A ツール一式(配布版)

この中身は、`bin/` に入っています。ソースのリポジトリにある `tools/...` のパスは、配布版では `bin/` の中の同名の実行ファイルに読み替えてください。

| 実行ファイル | 役目 |
|---|---|
| `f4a_studio` | PVI の作成と試聴をする画面付きのツール(使い方は `doc/F4A_STUDIO_MANUAL.md`) |
| `nsfplay_sdl` | NSF / NSFP のプレイヤー(`nsfplay_sdl file.nsf|file.nsfp [file.pvi]`) |
| `nsf2wav` | NSF を WAV に書き出す |
| `nsfmeta` | NSF のタグ情報を読む |
| `pvi_make` | WAV / MP3 から PVI を作る(`pvi_make -o out.pvi a.wav b.mp3 ...`) |
| `pvi_play` | PVI の中のサンプルを WAV に書き出して確かめる |
| `nsfp_pack` | NSF と PVI から NSFP を作る(`nsfp_pack out.nsfp in.nsf [in.pvi]`) |

説明書は `doc/` にあります。NSFP の形式は `doc/NSFP_FORMAT.md` です。

## Windows

`bin/` の中の `.dll` は、実行ファイルと同じ場所に置いたままにしてください(SDL2、SDL3 など)。

## Linux

次のライブラリが、システムに必要です。無ければ、実行ファイルが起動しません。

```
sudo apt install libsdl2-2.0-0 libgl1
```

(Debian / Ubuntu の場合。他のディストリビューションでは、SDL2 と OpenGL のランタイムを入れてください。)

## ライセンス

`LICENSE` を見てください。部分ごとのライセンスは、リポジトリの README に書いてあります。
