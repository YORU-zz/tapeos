# ホストツール リファレンス

`tools/` 配下のホスト側（PC 上で動く）コマンド全件の一覧です。
TapeOS 上で動くコマンドは
[コマンドリファレンス](command-reference.md) を参照してください。

全ツールは実行形式です（`#!/usr/bin/env -S python3`、拡張子なし）。
リポジトリのルートから `tools/<名前> ...` で直接実行できます。
Python 3 が必要です。一部は pasmo（Z80 アセンブラ）を呼びます。

## ディスクイメージ操作

### tostools

既存の .d88 イメージをその場で編集する汎用 CLI（mtools 風）。
旧形式・FS1 ver.0・FS2（§3.7.2）対応。詳細は
[tostools](tostools.md)。

```
tools/tostools dir    <image.d88> [PATH]
tools/tostools info   <image.d88>
tools/tostools get    <image.d88> <NAME|PATH> [outfile|-]
tools/tostools put    <image.d88> <file> [NAME|PATH] [--load 0x4000] [--replace]
tools/tostools del    <image.d88> <NAME|PATH>
tools/tostools create <image.d88> [--legacy|--fs0|--fs1|--fs2|--ver1] [--2hd] [--label NAME] [--force]
```

制限：名前は旧形式・FS1 ver.0 で 1〜10 文字、FS2 では
`/` 区切り PATH の各成分 1〜16 文字（`dir` の PATH は
FS2 のみ、省略時はルート）。いずれも大文字で保存し、
上書きには `--replace` が要ります。FS2 の判定は記述子
世代 3＋フラグ bit0/bit1＋`TOS1` スーパーブロックの三点で、
主張しながら壊れた像は書き換えずに拒否します。FS2 操作と
`create --ver1` は同階層の `tools/fs1v1` を読み込んで委譲
するため、tostools 単体コピーでは旧形式・FS1 ver.0 のみ動きます。
`create` は単体では起動しないデータディスクを作ります
（起動可能化は `mkd88` のブートスタブ＋ルート `.TOSBODY`
配置、またはゲスト側 MKTOSD。FS2 階層盤も同じ手順で
起動可能になります、interface-spec §3.7.2）。`--2hd` で 2HD 形状（総レコード数 2464）の
データディスクを作ります。既存イメージの編集は 2D／2HD
どちらの形状でも可能です。

### mkd88

互換 IPL で起動できる X1 2D D88 イメージを作ります。

```
tools/mkd88 program.bin out.d88 [loadaddr] [execaddr] [full] [2hd] [raw] [tp=XX]
```

`full` で全トラック／サイドを実体化します（putfile / putfiles の
前提）。`tp=XX` はテンプレート中のマーカー置換用で、通常は
build.sh が使います。`2hd` で 2HD 形状（154 ユニット×26 セクタ、
fd_type=2HD、利用可能容量は総レコード数 2464）のイメージを
作り、`raw` を併記すると生イメージ（1,025,024 バイト）を
書きます。互換 IPL は 2HD システムディスク単独では起動
できないため、2HD イメージはデータディスク用、または
2D 起動後の媒体交換用です。

### putfiles

空の full 形式イメージへ複数ファイルを一括投入します。
ビルド時のイメージ生成の主力です。

```
tools/putfiles <image.d88> [--fs0|--fs1] [--append] [--rawname] [--total=N] \
    <file> <NAME> <loadaddr> [<file> <NAME> <loadaddr> ...]
```

- `--fs0`：平坦 FS0 形式（目録 8 ブロック・最大 127 件、階層なし）で
  書きます。`--fs1`：階層 FS1 形式（TOSD＋1段階・127件）で書きます。
  無指定は旧形式（最大 15 件）。
- `--append`：既存の TOSD 目録へ追加します（重複名は拒否）。
  無指定時は目録セクタが空でなければ拒否します。
- 総レコード数はイメージ形状から決まります（2HD は 2464、
  それ以外は 1280）。`--total=N` で明示指定もできます。
- `--rawname`：名前をそのまま保存します。無指定時は大文字化
  します（既定）。注意：TOS 側の名前解決には大文字折り畳みが
  前提の経路があり、小文字名のファイルは標準シェルから名前で
  辿れない場合があります。`--rawname` は完全一致スキャンで
  読む消費者（.SCMCORE ローダ等）向けの例外口です。

### putfile

空ディスクへの最初の 1 ファイル専用です。目録が空でないと
拒否します。複数ファイルの初期化と追記は putfiles の役目です。

```
tools/putfile <image.d88> <file.bin> <NAME> <loadaddr> [--fs1] [--rawname]
```

`--fs1`（第 5 引数以降）で階層 FS1 形式を書けますが、役割は
「空ディスクへの最初の 1 ファイル」のままです。`--rawname` の
意味と注意は putfiles と同じです。

putfiles の `--fs1` は階層 FS1（TOSD＋1段階・127件。
`DIR/FILE` 形式の名前でサブディレクトリを自動作成し、
15件を超えると31件・63件へ段階成長）の
意味です（2026-12-21 意味変更。従来の平坦形式は
`--fs0`）。append 時は既存記述子から形式を判定します。
tostools は FS1 の dir／info／get／put／del（`DIR/FILE`。
put が満杯のサブディレクトリに当たると31件・63件へ
段階成長）、mkdir／rmdir、create `--fs1`、convert `--fs1|--fs0`
（FS0→FS1 は記述子＋スーパーブロック書換え、FS1→FS0 は
サブディレクトリ無しの場合のみ）に対応します。
fs1check の分類は fs0／fs1／fs2／invalid／legacy です
（2026-12-21 変更）。

### fs1check

TOSD／FS1 イメージの目録と空き目次を検査します。

```
tools/fs1check <image.d88> dump
tools/fs1check <image.d88> validate
tools/fs1check <image.d88> file <NAME>
tools/fs1check <image.d88> data <NAME> <out.bin>
```

`validate` は整合した FS1（または旧形式）なら終了コード 0 で
`fs1`／`legacy` を、FS2 像なら `fs1-ver1` を
（深い検証は fs1v1 check。file/data は fs1v1/tostools へ
案内して拒否）、不整合なら理由付きで `fs1-invalid` を
表示します。2D／2HD どちらの形状でも使えます。

### fs1v1

FS2（一般階層・名前16文字・日時・ハードリンク、
interface-spec §3.7.2）のホスト側最小ツールです。検証用に
FS2 ボリュームを作成・編集・検査します。tostools も
FS2 に対応し（上記）、実処理はこの fs1v1 を再利用します。

```
tools/fs1v1 create <image.d88> [--2hd] [--label NAME] [--force]
tools/fs1v1 create <image.raw> --raw --total=N [--label NAME]
tools/fs1v1 info  <image>
tools/fs1v1 dir   <image> [path]
tools/fs1v1 put   <image> <file> <path> [--load 0x4000]
tools/fs1v1 get   <image> <path> [outfile]
tools/fs1v1 mkdir <image> <path>
tools/fs1v1 rmdir <image> <path>
tools/fs1v1 del   <image> <path>
tools/fs1v1 link  <image> <path> <newpath>
tools/fs1v1 check <image>
tools/fs1v1 rebuild <image>
```

`check` は空き目次の昇順・範囲・重なりと、走査による
再計算との一致（ハードリンク重複占有の和集合、ディレクトリ・
目次チェーン占有含む）を検査します。`put` は上書き COW
（共有区間は差し替え）、ホスト mtime を FAT 形式へ変換します。
旧 putfiles は FS2 像を拒否して書き換えません。`SOURCE_DATE_EPOCH` を設定すると create／mkdir／put の mtime がその epoch（UTC）に固定され、像がバイト再現可能になります（build.sh の tools.d88 生成で使用）。


### fs1t

FS1T テープ・ブロックデバイス（interface-spec §4.7）の容器
（クラシック速度 .cmt ビット列）と raw FS2 イメージの
相互変換です。WAV との変換は `tools/wavclean` 経由です。

```
tools/fs1t create <out.cmt> [--blocks=N | --2d | --2hd] [--label=NAME] [--force]
tools/fs1t pack <in.raw> <out.cmt> [--blocks=N] [--force]
tools/fs1t extract <in.cmt> <out.raw> [--force]
tools/fs1t info <in.cmt>
tools/fs1t check <in.cmt>
tools/fs1t rewrite <in.cmt> <block> <datafile> [-o <out.cmt>]
```

- 既定容量は 80 ブロック（2D 相当）、`--2hd` は 154 ブロック
  （2HD 相当）、`--blocks=N` は 2–1024 です。1 ブロックは
  256B レコード×16 で、ボリュームの中身は raw 幾何の FS1
  FS2 イメージそのものです。
- `check` は情報ブロックのチェックサム、ヘッダ項目、連番、
  総数、データ CRC-16 を検査し、さらに隣接する
  `tools/fs1v1 check --raw` で FS2 構造も検査します。
- `extract` した raw イメージは `tools/fs1v1 --raw` でそのまま
  操作でき、`pack` でテープ容器へ戻せます。
- `rewrite` は 1 ブロック（4096B）だけを差し替えて再符号化
  します。他ブロックは不変です。

### hddimg

SASI HDD イメージ（interface-spec §2.17）の作成・
照会ツールです。イメージは 256 バイトセクタの
生ファイルで、xmil コアへ `XMIL_HDD_IMAGE` で
接続します。FS2 を載せる場合は fs1v1 の
raw 形状で整形します。

```
tools/hddimg create <image> <MB> [--force]
tools/hddimg format <image> [--label=NAME]
tools/hddimg info <image>
```

ドライバ容量上限は 2,097,152 ブロック（512MB）です。`format` は FS2 ボリュームを書き、総量は FS2 ファイル層の上限 65,535 ブロック（16MB 弱）で頭打ちになります（大きな像の残りは生ストリーム／32 ビット接口の領分）。配布像 `images/tapeos-hd.img` は `build.sh` がこの手順で生成します。

### mksrcdisk（展示用ソースコードディスク、2026-12-25）

`src/` の全ファイルを FS2 ボリュームへ収録する展示用ソースコードディスクの生成ツールです。本命は HD イメージ形で、`build.sh` が `build/tapeos-src.img`（16MB、`/SRC`＋対応表 `SRCINDEX.TXT`＋`README.TXT`）を生成します。FD のみの環境向けに 2D 複数枚形も用意しています（現行ソースでは 47 枚）。

```
python3 tools/mksrcdisk hd <out.img> [--mb=16]
python3 tools/mksrcdisk 2d <outdir>   # src01.d88, src02.d88, ...
```

収録名は大文字化し、FS2 の成分 16 文字上限を超える名前は拡張子を保って `~NN` 付きに短縮します。元のリポジトリパスとバイト数は各ボリュームの `SRCINDEX.TXT` に対応表として残ります。HD 形は FD／テープから起動して HDDRV を導入すれば `DIR HD0:/SRC` で読めます（実機未検証）。

### cpmfs

CP/M X1-2D 形式（interface-spec §3.8、.CPMOD と同じ形状）の
ホスト側最小ツールです。D88 2D 像のみで、raw 形式はありません。
目次がヒューリスティクス判定を通らない像は check 以外拒否します。

```
tools/cpmfs create <image> [--force]
tools/cpmfs info   <image>
tools/cpmfs dir    <image> [user]
tools/cpmfs put    <image> <file> [NAME.EXT|u:NAME.EXT]
tools/cpmfs get    <image> <NAME.EXT|u:NAME.EXT> [outfile|-]
tools/cpmfs del    <image> <NAME.EXT|u:NAME.EXT>
tools/cpmfs check  <image>
```

名前は 8.3 大文字、ユーザー番号 0〜31（省略時 0）。サイズは
レコード数×128 で、読み取り時に最終レコード末尾の 0x1A を
切り落とし、書き込み時は 0x1A で埋めます（§3.8 の規則）。
check は目次ヒューリスティクスと二重割当てブロックを検査します。

### fatfs

DOS-FAT16 形式（interface-spec §3.8 TOSFAT16、.FATMOD／
FATUTL と同じ形状）のホスト側最小ツールです。D88 2D／2HD
像のみで、raw 形式はありません。EBPB 型文字列が
`"FAT16   "` でない像（FS1／CP/M／FAT12 等）は全コマンド
拒否し、書き換えません。BPB が定義と異なる像も通常
コマンドは拒否します（check は差分を列挙します）。

```
tools/fatfs create <image> [--force] [--2hd]
tools/fatfs info   <image>
tools/fatfs dir    <image> [PATH]
tools/fatfs put    <image> <file> [PATH]
tools/fatfs get    <image> <PATH> [outfile|-]
tools/fatfs del    <image> <PATH>
tools/fatfs mkdir  <image> <PATH>
tools/fatfs rmdir  <image> <PATH>
tools/fatfs check  <image>
```

PATH は `/` 区切りの 8.3 名（大文字化、`.`／`..` 解決）。
サブディレクトリ対応（`.`／`..` エントリ維持）、LFN と
ボリュームラベルは読み飛ばします。put は既存置換で、
日時はホスト mtime を DOS 日時へ変換します。check は BPB
全フィールド・FAT 2 本一致・チェーンの循環／範囲外／
二重割当て・lost cluster・重複名等を検査します。
クラスタ数は 4085 未満ですが、型文字列と 16 ビット
エントリで FAT16 として扱います（§3.8 の割り切り）。

### sosfs

S-OS 形式（interface-spec §3.8、.SOSMOD／.SOSUTL と同じ
Hu-BASIC 系形状）のホスト側最小ツールです。D88 2D 像のみで、
raw 形式はありません。レコード 0 の `"Sys"` 署名か
グループ表が構造検証を通らない像は check 以外拒否し、
書き換えません。

```
tools/sosfs create <image> [--force]
tools/sosfs info   <image>
tools/sosfs dir    <image>
tools/sosfs put    <image> <file> [NAME.EXT]
tools/sosfs get    <image> <NAME.EXT> [outfile|-]
tools/sosfs del    <image> <NAME.EXT>
tools/sosfs check  <image>
```

名前は 13+3 大文字（照合は大小文字を畳みます）。書込み形式は
拡張子で決まります（BAS＝Bas、TXT／ASC／BAT／ASM／RND＝Asc、
他＝Bin）。Asc は 00h 終端を付け、読み取りは最初の 00h／1Ah
までです。Bin／Bas は 65,535 バイト上限です。create は
SOSMOD FORMAT と同じ初期状態（`TAPEOS.Sys` ヘッダ、空の
グループ表・目次、レコード 32 消去）のデータ専用盤を作ります。
check は署名・グループ表・チェーン循環／二重割当て・
lost group・記録サイズに対する容量を検査します。

### minixfs

minix-fs 形式（interface-spec §3.8、.MNXMOD と
オーバーレイ群と同じ形状）のホスト側ツールです。v1
（名前 14／30）／v2（名前 14／30）／v3（名前 60、
blocksize 1024 のみ）に対応し、媒体は D88 2D（320
ブロック）／D88 2HD（616 ブロック）／raw イメージです。
ゲスト側も書込み・作成・削除・整形・REBUILD に対応し、
このツールは盤の作成・投入と両方向検証（ゲスト書込み盤の
check／get、ホスト作成盤のゲスト書込み）に使います。
形式不一致・不健全な
superblock の像は全コマンド拒否し、書き換えません
（保存は成功時のみ tmp＋rename の原子保存）。

```
tools/minixfs create <image> [--force] [-1|-2|-3]
                     [--namelen 14|30] [--2hd] [--raw]
                     [--inodes N] [--blocks N]
tools/minixfs info   <image>
tools/minixfs dir    <image> [path] [-r]
tools/minixfs get    <image> <path> [outfile|-]
tools/minixfs put    <image> <file> [path]
tools/minixfs mkdir  <image> <path>
tools/minixfs link   <image> <existing> <new>
tools/minixfs del    <image> <path>
tools/minixfs check  <image>
```

既定は v2・名前 30 です。create は mkfs.minix 互換の
初期状態（superblock、bitmap、inode 表、ルート
inode 1）を作り、log_zone_size は 0 のみ作成します
（読取り・書込みは log>0 も解釈します）。名前はケース
保持・UTF-8 バイト列で、パス区切りは `/`、`.`／`..` を
解決します。put は単・二重・三重間接に対応し、mtime は
ホスト時刻、mode 0100644、既存ファイルは同一 inode で
置換します（ハードリンク先にも反映）。check は
superblock 整合、bitmap と実使用の一致、循環、
`.`／`..` 整合、重複名、nlinks 数え上げ、zone 二重
割当て等を検査します。mkfs.minix 製像の読取り、
minixfs 書込み後の fsck.minix clean、ゲスト書込み盤の
check／get バイト一致と fsck.minix clean、ホスト作成
v1／v2／v3 盤へのゲスト書込み後の check clean を
確認済みです。なおゲストの上書きは copy-on-write で
ハードリンクを切断しますが、put は同一 inode 置換で
ハードリンク先にも反映されます。

### putfont

putfile の旧版で、ロードアドレスを持たないファイル
（フォント等）を 1 件だけ入れる用途です。新規用途では
putfile / putfiles を使ってください。

```
tools/putfont <image.d88> <file.bin> <NAME>
```

## テープイメージ操作

### mkcmt

プログラム 1 本を互換 IPL が読める .cmt テープイメージにします。

```
tools/mkcmt program.bin out.cmt [loadaddr] [execaddr]
tools/mkcmt program.bin out.cmt [loadaddr] [execaddr] \
    [--file NAME:EXT:LOADHEX:PATH ...]
```

`--file` を繰り返すと、核プログラムの後ろに通常の
テーププログラムを続けて収録できます（TOS 標準セット
テープ `images/tos.cmt` の生成に使用、2026-12-21）。
`--file` なしの出力は従来とバイト同一です。

### mktape

Tiny Scheme 起動テープ（TSLOAD＋SCRIPT＋任意ファイル）を作ります。

```
tools/mktape --loader BIN --script SCM --out CMT \
    [--file NAME:EXT:LOADHEX:BIN ...] [--corrupt-script]
```

`--corrupt-script` はフォールバック経路のテスト用です。

### lstape

.cmt のビットストリームを解析して収録ファイルを一覧します。

```
tools/lstape FILE.cmt [--expect-script-text TEXTFILE]
```

データブロック末尾に TOSR トレーラ（interface-spec §5）が
あるファイルは、フラグ／原点ページ／入口／ヒープ要求／
本体サイズも表示します。テープ標識は拡張 `"Sys"` ではなく
トレーラ自体である、という確定（§5.6）のホスト側消費者です。

### checkmktape

MKTAPE が記録した .cmt のプログラム一式を検査します
（build.sh の検証用）。

```
tools/checkmktape recorded.cmt reference-nucleus.bin
```

### wavclean

実カセットの WAV をクリーニングして正規 WAV 化、または
.cmt との相互変換をします。

```
tools/wavclean in.wav out.wav [--4800]
tools/wavclean in.cmt out.wav [--4800]
tools/wavclean in.wav out.cmt [--4800]
```

無指定はクラシック速度、`--4800` は 4800 bps。検証に失敗した
場合はもう一方の速度も自動で試します。

## ビルド生成器（build.sh が呼ぶもの）

通常は直接実行しません。入出力の契約だけ記します。

| ツール | 用途 | 呼び出し形 |
|---|---|---|
| mkreloc | 核／TMSHの TOSR 再配置イメージ生成（多重 ORG 差分法）。標準ビルドと同じ `--equ`（KernelConfig の `KCFG_RAMDISK_NOVEL64`／`TAPE4800` 等）を末尾に渡すこと（不一致は差分検査が拒否する） | `tools/mkreloc <entry.z80> <machine.inc> <std.bin> <out.tosr> [--heap ブロック数] [--pure] [--equ 名=値 ...]`（tapeos/ から実行、PASMO 環境変数可。`--heap` はヒープ要求＋bit6、`--pure` は純粋宣言 bit5。interface-spec §5.4） |
| mkrdbg | RDBG スタンドアロンデバッガの TOSR 化＋自己検証 | `tools/mkrdbg`（引数なし、build/ へ出力） |
| mklibtab | TinyBASIC ライブラリ表 libtab.inc 生成 | `tools/mklibtab <tblib.z80> <pasmo> <outdir>` |
| mkclibtab | Small-C ライブラリ表 libtab.inc 生成 | `tools/mkclibtab <clib.z80> <pasmo> <outdir>` |
| mkovl | OVLS オーバーレイ容器と OVLA オーバーレイ付き単一ファイルの生成・一覧・抽出・検証（spec §3.7.8） | `tools/mkovl pack OUT.ovl NAME=FILE... [--load PAGE]` / `attach OUT BODY NAME=FILE... [--body-load ADDR] [--variable]`（--variable は OVLA 版2可変スロット、2026-12-24） / `detach FILE BODYOUT [OUT.ovl]` / `list` / `extract`（`BODY` 可）/ `verify` |
| mkovlbase | オーバーレイ用シンボル等価 inc 生成 | `tools/mkovlbase [--tbi\|--sciovl\|--ovl2] <base.sym> <out.inc>` |
| genstub | 再配置スタブの db 行生成 | `tools/genstub <stub-template.bin> <out.inc>` |
| mkscmcore | 組み込み版 Scheme 核（.SCMCORE）の生成変種 | `tools/mkscmcore <src/tscore.inc> <build/scmcore-gen.inc>` |
| mktscm | 単体版 Scheme（TSCM）の生成変種 | `tools/mktscm <src/tscore.inc> <build/tscm-gen.inc>` |
| mksoswrap | SOSWRAP（SOSCRN＋SOSFIL＋ローダー）生成 | `tools/mksoswrap src/soscrn.z80 src/sosfil.z80 build/soswrap.z80` |
| mkfont | 美咲フォント BDF → MISAKI8 フォントファイル変換 | `tools/mkfont <misaki_gothic.bdf> [out.fnt]` |
| mkgaiji | RGCS シリーズ PCG エディタのデータ → GAIJI8 外字フォントファイル変換（区 85〜94） | `tools/mkgaiji [--planes] [--start-ku N] [--start-ten N] <pcg-data> [out.fnt]` |
| mkkjdict | SKK 辞書／TSV → KJDICT 辞書バイナリ生成・検証 | `tools/mkkjdict <input> <output.kjd> [--source-id N] [--license-id N]` / `tools/mkkjdict --verify <file.kjd> [--probe READING ...]` |
| address_ledger | ビルド座席アドレスの台帳照合・取得 | `tools/address_ledger check [listing ...]` / `get <seat>` / `emit-rhio <listing> <outdir>` / `check-size <listing> <start> <end> <seat>` |
| kcgen.py | KernelConfig コンフィギュレーター（ビルド段階の構成選択、spec §11.0）：`config/*.kcfg` プリセットを検証し `build/kcfg.sh`／`kcfg.inc`／`kcfg.json` を生成（write-if-changed）。`KCFG=config/tape4800.kcfg ./build.sh` で選択、既定は従来ビルドとバイト一致。RAMDISK キー（lifted／novel64、展示 A プリセット `config/exhibit-a.kcfg`）と TAPE_BAUD キー（1200／4800、4800 は核へ `TAPE4800` 定義。核サイズ・契約席は不変）配線済み。ペルソナ（cpm／sos）は本体配線済み（棚卸し B18）：`KCFG=config/cpm-persona.kcfg ./build.sh` で圧縮・シェル無しの `images/persona-cpm.d88`（sos は `persona-sos.d88`）だけを生成。`MODULES` 選択はペルソナ・ディスク収録に反映され両方向検証される（stdio は明示拒否） | `python3 tools/kcgen.py [--config config/default.kcfg] [--outdir build] [--check] [--show]` |
| mkpersona.py | KernelConfig ペルソナ・ビルダー（棚卸し B18、spec §11.0）：kcgen の検証済み選択（`build/kcfg.json`）から圧縮・シェル無しの FS0 平坦ディスク `images/persona-cpm.d88`／`persona-sos.d88` を生成（核 `.TOSBODY`＋ラッパー前面像 `.SHELL`＋既定ゲスト＋選択 `MODULES` のみ、選択外モジュール不在まで両方向検証）。`build.sh` のペルソナ分岐から呼ばれる | `KCFG=config/cpm-persona.kcfg ./build.sh` |
| ccbuild.py | CC（フル K&R C）の第一世代クロスビルド：gcc でホスト版 CC を作り全翻訳単位をコンパイル、常駐＋オーバーレイ12本とライブラリ（CLIB.A／MATHLIB.A／MATHLIB2.A／SCHEME.A）を `build/cc/` へ生成（常駐上限・席容量検査付き） | `python3 tools/ccbuild.py`（引数なし。`$GCC`／`$PASMO` 可） |
| tlink.py | TOSOBJ 1 モジュールと TOSAR 1 アーカイブのホスト側リンカー（機上 TLINK と同じ意味論で、アーカイブは未定義シンボルを定義するメンバーだけ引き込む。ccbuild.py が使う） | `python3 tools/tlink.py --out OUT [--reloc] [--map MAP] [--sym SYM] [--base ADDR] [--at ADDR mod.obj]... mod.obj... [lib.a...]`（`--reloc` は TOSR v1 スタブ無し形式、機上 TLINK `-r` とバイト一致。TOSOBJ `RELB` レコード対応、2026-12-18） |
| sar.py | TOSAR 1 オブジェクトアーカイブのホスト側 SAR（機上 SAR と同じ形式・操作） | `python3 tools/sar.py r\|t\|x\|d [-v] ARCHIVE.A [MEMBER...]` |

mkkjdict の入力辞書データは各自のライセンスに従います
（SKK-JISYO.S 由来の KJDICT は GPL-2.0-or-later として
隔離同梱。[KJDICT 辞書形式](kjdict-format.md) 参照）。

## 言語処理系

### hostscc

実 SCC バイナリ（`build/scc.bin`＋`build/sccovl.bin`）を
Python Z80 コア＋IOCS トラップ＋合成仮想ディスクで回し、
ホストで SmallC ソースを TOSR へコンパイルします。生成物は
機上 SCC とバイト一致します。詳細は
[ホスト開発一巡](host-toolchain.md)。

```
tools/hostscc SRC.c [-o OUT] [-I dir]... [-v] [-V]
```

引数形式は無言（診断は標準エラー、`-o -` で像を標準出力へ、
`-v` 詳細、`-V` バナー）。`#include` はソースの
ディレクトリ→`-I`→カレントの順で解決します（大文字小文字
区別なしのフォールバック付き）。名前は TOSD 10 文字
大文字へ写像し、衝突はエラーにします。

## 変換・検証・その他

### tos-mdv

ゲスト側 MDV と同じ Markdown サブセットを表示するホスト用
ビューワー（ロードマップ108）。表示サイズ指定・テキスト枠・
端末リサイズ追従・リンク追随つき。詳細は [tos-mdv](tos-mdv.md)。

```
tools/tos-mdv [--size WxH] [--frame|--no-frame] [--nowrap] [FILE]
```

### wav1bit

8000Hz・8 ビット・モノラルの 1 ビット矩形波 WAV と、
圧縮形式 T1B1 の相互変換です。機上の
[WAVTAPE](programs/wavtape.md) `pack`／`unpack`／`info`
と同じ形式で、3 分級の WAV をホストで詰めてから
`music` で再生する用途を想定しています。

```
tools/wav1bit pack IN.WAV OUT.T1B
tools/wav1bit unpack IN.T1B OUT.WAV
tools/wav1bit info IN.T1B
```

### bascvt

TinyBASIC（TBC/TBI）と Small-C（SCC/SCI）の共通部分集合の
双方向変換。部分集合外は黙って落とさずコメントマーカー＋
レポートに残し、終了コード 1 になります。

```
tools/bascvt to-c  INPUT.tb OUTPUT.c
tools/bascvt to-tb INPUT.c  OUTPUT.tb
```

レポートは `OUTPUT.report.txt` と標準出力へ。

### dualdrive

2 層リモートデバッガ用の 2 インスタンスセッション駆動
（xmil 2 台を PTY ヌルモデムで接続、故障注入モード付き）。

```
tools/dualdrive MODE CORE SYSDIR HOSTD88 TARGETD88 \
    HOSTKEYS TARGETKEYS EVIDPREFIX TIMEOUT_S
```

MODE は clean / garbage / flip / drop。

### ppm2png

バイナリ PPM（P6）を標準ライブラリだけで PNG に変換します
（エミュレータのスクリーンショット用）。

```
tools/ppm2png in.ppm out.png
```

### mkdiskdocs

同梱 `images/*.d88` 全盤を `tools/tostools` で走査し、
[盤毎概要](disk-overview.md) と
[逆引き目次](disk-reverse-index.md) を生成します。
盤の用途文だけが生成器内の台帳で、新しい盤に用途文が
無いとエラーになります。`--check` は文書が実イメージと
食い違う場合に失敗する陳腐化検査で、CI で実行します。

```
python3 tools/mkdiskdocs
python3 tools/mkdiskdocs --check
```

### check-rom-ledger

リポジトリ内の全バイナリが `tools/rom-ledger.tsv` に
登録済みか（ハッシュ一致含む）を検査します。CI で実行。

```
python3 tools/check-rom-ledger
```

### check-source-comments

ソースコメントが ASCII 英語のみかを検査します（UTF-8 漢字等の
非 ASCII がコメントに入ると不合格）。文字列リテラルや SJIS
データ、日本語ドキュメントは対象外です。build.sh の冒頭と
CI で実行。

```
python3 tools/check-source-comments
```

### smoke-check

ビルド成果物と同梱イメージの最小限の健全性検査。CI で実行。

```
python3 tools/smoke-check
```

### contract-check.sh

インターフェース契約（`tools/contract-manifest.txt`）との
照合。シェルスクリプトのため拡張子が残っています。

```
sh tools/contract-check.sh
```

## データファイル（コマンドではないもの）

- `tools/address-ledger.json` ― 座席アドレス台帳
  （address_ledger が読む）。
- `tools/contract-manifest.txt` / `tools/contract-changes.md` ―
  契約ベースラインと変更記録。
- `tools/rom-ledger.tsv` ― バイナリ出自台帳。
- `tools/stub-template.bin` ― genstub の入力テンプレート。
- `tools/dualrun.c` ― dualdrive が使う xmil 起動用 C ソース。
- `tools/ccovl.z80.tmpl` ― CC オーバーレイ管理者の
  アセンブリ雛形（ccbuild.py が席アドレス等を埋めて使う）。
