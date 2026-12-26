# ホスト開発一巡（hostscc／pasmo／TLINK／tostools）

ホスト（PC／Termux）でソースを編集し、ホストでビルドして、
作業盤へ入れて RetroArch／xmil でテストする一巡の手順です。
SmallC は `tools/hostscc`、Z80 アセンブリは pasmo、リンクは
`tools/tlink.py`、盤への出し入れは `tools/tostools` が担います。

## ホストビルド（make）

全体ビルドは `make` が入口です（POSIX 互換 Makefile。GNU make／
BSD make／Termux の make いずれも可）。実体は従来どおり
`./build.sh` で、Makefile は `src/`・`tools/`・`config/`・
`dict/`・`docs/programs/`・`build.sh`・`Makefile` の更新時刻を
`build/.make-stamp` と比べ、変更が無ければ `build.sh` を
再実行しません（G64 のような遅い環境で毎回全ビルドにならない
ため）。

```sh
make          # build/ へ生成（差分。変更なしなら即終了）
make images   # images/ へ配布イメージ（.d88/.img/.cmt/.wav/tos-ipl.bin）も生成
make check    # CI と同じ検査一式（契約・ROM台帳・盤文書/fscompat鮮度・smoke・コメント）
make clean    # build/ と images/ 生成物を削除（font.d88・persona-*.d88 は保持）
```

環境変数は `build.sh` へ素通しします（`PASMO=`／`GCC=`／
`KCFG=`）。`KCFG=` 指定時は常に再ビルドして stamp を残しません
（stamp は既定構成のもの）。`PASMO=`／`GCC=` を変えたら
`make clean` してから回してください。`./build.sh` 直接実行も
従来どおり可能ですが stamp は更新されません。

## 一巡（SmallC）

```sh
# 1. ホストで編集（任意のエディタ）
# 2. ホストでコンパイル（TOSR ができる）
tools/hostscc hello.c -o HELLO;
# 3. 作業盤へ入れる（盤はコピーして使うのが安全です）
cp images/smallc.d88 work.d88;
tools/tostools put work.d88 HELLO HELLO --load 0x8000 --replace;
# 4. RetroArch（xmil コア）／xmil で work.d88 を起動して実行
#    r hello 4000
#    g 4000
```

生成物は TOSR（自己再配置スタブ付き）なので、配置先は
ページ境界なら自由です。ただし 0x8000 配置で実行すると
本体が 0x9000 プール席にかかる場合があるため、テストは
`r 名前 4000` → `g 4000` の 0x4000 配置が正規です。

`hostscc` は実 SCC バイナリ（`build/scc.bin`＋
`build/sccovl.bin`）そのものを Python の Z80 コア上で
回し、SCC が呼ぶ IOCS 9 接口（CONOUT／PRTMSG／CRLF／
GETLIN／DREAD／RREAD／MINFO／SHLSVC／SVC_FS_WRITE）だけを
トラップして、合成した仮想ディスク（目録レコード 32・
15 件まで）からソースと `#include` 先を供給します。
コンパイラ自体が機上と同一バイナリなので、生成 TOSR は
機上 SCC の生成物とバイト一致します（2026-12-22 実証：
単純形 HELLO 580 バイト、struct＋`#include` 形 STRUCT
640 バイト、どちらも xmil 実走の機上生成物と `cmp` 一致。
実機未検証）。

前提として一度 `make`（実体は `./build.sh`。変更が無ければ再実行されません）を回し、`build/scc.bin` と
`build/sccovl.bin` があることが必要です（本体と
オーバーレイは同一ビルドの組でなければなりません。
オーバーレイのマジック `SCCW` を検査し、SCI 用 `SCIW`
は拒否します）。別の場所のバイナリは `--scc`／`--ovl`
で指定できます。

### hostscc の引数

```
tools/hostscc SRC.c [-o OUT] [-I dir]... [-v] [-V]
              [--scc PATH] [--ovl PATH] [--limit N]
```

- 引数形式は無言です（フィルター原則）。標準出力は
  データのみで、診断は標準エラーへ出ます。`-o -` で
  TOSR 像を標準出力へ書きます。`-v` でゲストの
  コンソール記録（バナー／`SRC:`／`OUT:`／`OK サイズ`）と
  ステージング対応・命令数・所要秒を標準エラーへ出し、
  `-V` はバナーを出して終了します。
- `-o` 省略時はソース名の幹を大文字化した名前
  （`hello.c` → `HELLO`）をカレントへ書きます。
- エラー時は終了コード 1 で、ゲストの
  `ERR LINE 行 Eコード` を標準エラーへそのまま出し、
  出力ファイルは作りません（既存ファイルにも触れません）。
  エラーコードの意味は
  [SmallC 言語仕様](lang-smallc.md) を参照してください。
- `#include "名前"` の解決順は、取り込むファイルの
  ディレクトリ → `-I` の順 → カレントです。各
  ディレクトリでは完全一致を先に、無ければ大文字小文字を
  区別しない一致を探します（機上盤の `ALGO.C` に対し
  ホスト側 `algo.c` が見つかります）。解決できない
  include は即エラーにはしません（死んだ `#ifdef` 枝の
  中なら SCC は開かないためです）。SCC が失敗した時に
  未解決名を併せて報告します。

### 名前の写像（10 文字大文字化）

仮想ディスク上の名前は TOSD 名（最大 10 文字・大文字）
です。ホストのファイル名は大文字化して 10 文字で切り、
その名前でステージし、`SRC:`／`OUT:` の答えも同じ写像を
使います。切り捨てが起きたら標準エラーへ注記します。
別々のホストファイルが同じ TOSD 名へ写る場合は
衝突としてエラーにします（黙って上書きしません）。

### 速度（実測、2026-12-22、純 Python）

| ソース | 生成サイズ | 命令数 | 所要 |
|---|---|---|---|
| hello.c（85 バイト） | 580 | 約 9.5 万 | 0.10 秒 |
| struct.c＋cfg.h | 640 | 約 25 万 | 0.29 秒 |
| algosamp.c（ALGO.C 10,040 バイト取込み） | 7,717 | 約 451 万 | 4.9 秒 |
| sccself1.c（4,312 バイト） | 12,317 | 約 732 万 | 8.5 秒 |
| sccself5.c（5,161 バイト） | 10,832 | 約 525 万 | 6.1 秒 |

約 90 万命令／秒です。日常の小さいソースは即時、
最大級でも 10 秒弱です。`--limit` は暴走時の命令数上限
（既定 5 億）です。

## 役割分担

| 道具 | 場所 | 入力 | 出力 | 備考 |
|---|---|---|---|---|
| hostscc | ホスト | SmallC ソース＋include | TOSR 実行ファイル／TOSOBJ（`-o 名前.obj`、語幹6文字まで） | 実 SCC を回すため機上とバイト一致。TOSR は TLINK 不要（完成形）、OBJ は TLINK＋SCCLIB.A でリンク |
| SCC／SCI | 機上 | 同上 | TOSR／即実行 | SCI（対話 JIT）のホスト版は無い（下記空きセル） |
| pasmo | ホスト | Z80 アセンブリ | 平坦バイナリ | ORG 固定の平坦像はこれで足りる。`PASMO=` で場所指定（build.sh 冒頭） |
| NEWASM／EDAS | 機上 | Z80 アセンブリ | 平坦／TOSR（RELOC）／TOSOBJ（EXT／PUB） | TOSOBJ・EXT・PUB・RELOC は NEWASM 専用で pasmo には無い |
| mkreloc | ホスト | アセンブリ（多重 ORG 差分法） | TOSR | 核／TMSH の再配置像生成。pasmo を内部で呼ぶ |
| tlink.py（TLINK） | ホスト（機上版もあり） | TOSOBJ＋TOSAR アーカイブ | 平坦／TOSR（`--reloc`） | CC 系と SCC OBJ 系のリンク用。RELB は16ビットデルタ意味論（2026-12-22、機上版と同一）。pasmo 平坦 bin を直接受ける口は無い |
| mksccclib | ホスト | build/clibtab.inc | build/sccclib.a（TOSAR） | SCC clib のリンク可能アーカイブ生成。機上収録名は SCCLIB.A |
| sar.py（SAR） | ホスト（機上版もあり） | TOSOBJ 群 | TOSAR アーカイブ | ライブラリ作成 |
| tostools | ホスト | .d88 盤＋ホストファイル | 編集済み .d88／取り出しファイル | dir／info／get／put／del／mkdir／rmdir／create／convert、FS0／FS1／FS2 対応、`put --load`／`--replace` |

Z80 アセンブリの一巡は、平坦でよいものは pasmo で
組み、`tostools put --load 配置アドレス` で盤へ入れます。
再配置可能な独立プログラムが要る場合は機上 NEWASM の
`RELOC`、複数モジュール＋ライブラリのリンクが要る場合は
NEWASM の TOSOBJ 出力 → `tools/tlink.py --reloc` です。
CC（フル K&R C）は `tools/ccbuild.py` がホスト側で
第一世代クロスビルドを行います（[CC 言語仕様](lang-cc.md)）。
SmallC の分割コンパイルは、hostscc で各モジュールを
`.obj` 化し、`tools/mksccclib` の `sccclib.a` と一緒に
`tlink.py --reloc` でリンクします（実証スクリプト
`tools/check-scc-static-extern-obj-link-20261222.py`）。

## 対称性・網羅性・ユースケース

| 観点 | 状態 | 備考・空きセルの理由 |
|---|---|---|
| SmallC: 機上 SCC ⇄ ホスト hostscc | ○ | 同一バイナリ実行でバイト一致を実証。TOSR／OBJ 両出力とも |
| SmallC: 分割コンパイル（OBJ＋SCCLIB.A＋TLINK） | ○ | 機上・ホストとも同じ TOSOBJ／TOSAR 意味論。SCC 自体の OBJ 入力は ×（リンクは TLINK） |
| SmallC: 機上 SCI（対話 JIT）⇄ ホスト版 | × | 対話 REPL は機上体験そのもの。ホストでは編集→hostscc→実行の一巡で代替。必要になれば同じトラップ方式で SCI 本体も回せるが未実施 |
| アセンブリ: 機上 NEWASM 平坦 ⇄ ホスト pasmo 平坦 | ○ | 同じ平坦像の世界 |
| アセンブリ: TOSR 生成 | △ | 機上は NEWASM `RELOC`、ホストは mkreloc（多重 ORG 差分法、核／TMSH 用）。任意の単体ソースをホストで TOSR 化する汎用口は無い。pasmo に RELOC 相当が無いため |
| アセンブリ: TOSOBJ（EXT／PUB）生成 | ×（ホスト） | NEWASM 専用。ホストでアセンブリ部品を書いて CC ライブラリとリンクする経路は無い。部品は機上 NEWASM で TOSOBJ 化するか、C で書く |
| リンク: 機上 TLINK ⇄ ホスト tlink.py | ○ | 同じ意味論（TOSOBJ＋TOSAR、`--reloc` で TOSR） |
| リンク: pasmo 平坦 bin の入力 | × | 平坦像にはシンボル／再配置情報が無い。リンクが要るなら TOSOBJ 経路 |
| 盤の出し入れ: put ⇄ get | ○ | tostools 両方向。dir／info／del／mkdir／rmdir／create／convert もあり |
| 生成物の実行確認 | ○ | 作業盤へ put → RetroArch／xmil。実機確認は別途（未検証） |
| ソース名: 長いホスト名 ⇄ TOSD 10 文字 | △ | 大文字化＋切り捨て＋衝突検出。元の長い名前は盤に残らない（FS2 盤へ入れる場合も生成物名は利用者が決める） |
| include: 深さ・件数 | △ | SCC の上限どおり入れ子 2 段。ステージ総数は仮想目録 15 件（ソース＋include 群＋.SCCOVL）まで |
| エラー診断 | ○ | ゲストの `ERR LINE 行 Eコード` をそのまま中継。ホスト側の名前解決失敗も併記 |
| 文字コード | △ | ソースはバイト列のまま渡す。日本語文字列リテラルは機上と同じ SJIS で書くこと（UTF-8 のままでは UTF-8 バイトが像に入る） |

ユースケースの歩き方：小さい実験は hostscc 即時
（0.1 秒級）→ 作業盤 put → RetroArch 入替テスト。
大きな教材ソース（ALGO.C 級）でも 5 秒級で回ります。
機上で編集したい場合は従来どおり SCED／MCED＋SCC／SCI
の経路がそのまま使えます（hostscc は置き換えではなく
追加の口です）。

## 制限まとめ

- 名前は TOSD 10 文字大文字へ写像（切り捨て注記・衝突エラー）。
- `#include` 入れ子は SCC 上限の 2 段まで。ステージは
  合計 15 ファイルまで（.SCCOVL を含む）。
- 速度は純 Python で約 90 万命令／秒（最大級ソースで
  10 秒弱）。
- SCC 本体＋オーバーレイは同一ビルドの組必須。
  `build/` が古いと生成物もその世代の SCC の出力に
  なります（機上盤の SCC と揃えたい場合は盤と build を
  同じ世代にしてください）。
- 生成プログラムの上限（生成ファイル 12,992 バイト等）は
  SCC 自体の制限どおりです（[SmallC 言語仕様](lang-smallc.md)）。

関連文書：[SmallC 言語仕様](lang-smallc.md)、
[SmallC プログラム個別文書](programs/smallc.md)、
[tostools](tostools.md)、
[ホストツール リファレンス](host-tools.md)、
[自分用のディスクイメージを作る](make-your-own-disk.md)。
