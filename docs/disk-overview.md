# 盤毎概要（全 .d88 イメージ）

`build/*.d88` の配布盤と、追跡例外として同梱する `images/font.d88` について、用途・形式・収録物を一覧化したものです。収録物は実イメージを `tools/tostools` で走査して生成しているため、盤の中身と食い違いません（生成は `tools/mkdiskdocs`、陳腐化検査は `--check`）。コマンドやシステム要素から盤を引く場合は[逆引き目次](disk-reverse-index.md)、手組み盤に必要なファイルの組み合わせは[コマンド別 .d88 収録ガイド](disk-inclusion-guide.md) を参照してください。

空きは 256 バイト・レコード単位です。ロードアドレス `0x0000` は直接実行せず、プログラムがファイルとして読むデータ／モジュールであることを示します。

## 全盤一覧

| 盤 | 用途 | 形式 | 起動 | ファイル数 | 空き |
|---|---|---|---|---:|---:|
| [calc.d88](#calc-d88) | 表計算 CALC 専用盤 | FS0 | 可 | 24 | 665 レコード |
| [casl.d88](#casl-d88) | CASLⅡ／COMETⅡ専用盤 | FS0 | 可 | 17 | 859 レコード |
| [cc.d88](#cc-d88) | CC（フル K&R C）本体盤 | FS2 | 可 | 14 | 13 レコード |
| [cc2.d88](#cc2-d88) | CC 相方盤 | FS2 | 可 | 27 | 5 レコード |
| [cc3.d88](#cc3-d88) | CC 第3盤 | FS2 | 可 | 37 | 12 レコード |
| [cdev.d88](#cdev-d88) | C 開発補助ツール盤 | FS0 | 可 | 47 | 15 レコード |
| [ddmap.d88](#ddmap-d88) | dd-mmap 展示・実証盤 | FS0 | 可 | 55 | 35 レコード |
| [disasm.d88](#disasm-d88) | DISASM 専用盤 | FS0 | 可 | 5 | 1118 レコード |
| [edas.d88](#edas-d88) | EDAS 専用盤 | FS0 | 可 | 6 | 1085 レコード |
| [ep56.d88](#ep56-d88) | 二層リモートデバッガ盤 | FS0 | 可 | 17 | 991 レコード |
| [fd.d88](#fd-d88) | FS2 システム・実証盤 | FS2 | 可 | 78 | 1 レコード |
| [font.d88](#font-d88) | 漢字フォント盤 | FS0 | 可 | 7 | 921 レコード |
| [man.d88](#man-d88) | man ページ盤 1/4 | FS2 | 可 | 56 | 66 レコード |
| [man2.d88](#man2-d88) | man ページ盤 2/4 | FS2 | 可 | 56 | 66 レコード |
| [man3.d88](#man3-d88) | man ページ盤 3/4 | FS2 | 可 | 56 | 66 レコード |
| [man4.d88](#man4-d88) | man ページ盤 4/4 | FS2 | 可 | 57 | 65 レコード |
| [mced.d88](#mced-d88) | MCED 専用盤 | FS0 | 可 | 5 | 1106 レコード |
| [mdv.d88](#mdv-d88) | MDV／漢字エディタ盤 | FS0 | 可 | 20 | 525 レコード |
| [pagebin.d88](#pagebin-d88) | ページングバイナリ盤 | FS2 | 可 | 23 | 584 レコード |
| [prt.d88](#prt-d88) | PRT 専用盤 | FS0 | 可 | 7 | 1134 レコード |
| [rdbg.d88](#rdbg-d88) | RDBG 専用盤 | FS0 | 可 | 5 | 1106 レコード |
| [root.d88](#root-d88) | ルート盤 | FS2 | 可 | 57 | 40 レコード |
| [shell.d88](#shell-d88) | 標準シェル盤 | FS2 | 可 | 69 | 0 レコード |
| [smallc.d88](#smallc-d88) | SmallC 盤 | FS0 | 可 | 51 | 273 レコード |
| [tash.d88](#tash-d88) | TASH 専用盤 | FS2 | 可 | 19 | 669 レコード |
| [tclas.d88](#tclas-d88) | Tiny 古典言語盤 | FS0 | 可 | 21 | 631 レコード |
| [terl.d88](#terl-d88) | Tiny Erlang 専用盤 | FS0 | 可 | 24 | 728 レコード |
| [tforth.d88](#tforth-d88) | Tiny Forth 専用盤 | FS0 | 可 | 17 | 841 レコード |
| [tgo.d88](#tgo-d88) | Tiny Go 専用盤 | FS0 | 可 | 28 | 665 レコード |
| [thsp.d88](#thsp-d88) | Tiny HSP 専用盤 | FS0 | 可 | 17 | 839 レコード |
| [tiad.d88](#tiad-d88) | TIAD／TUPL 盤 | FS0 | 可 | 20 | 735 レコード |
| [tinybasic.d88](#tinybasic-d88) | TinyBASIC 盤 | FS0 | 可 | 25 | 782 レコード |
| [tjulia.d88](#tjulia-d88) | Tiny Julia 専用盤 | FS2 | 可 | 18 | 486 レコード |
| [tlua.d88](#tlua-d88) | Tiny Lua 専用盤 | FS2 | 可 | 18 | 704 レコード |
| [tlucid.d88](#tlucid-d88) | Tiny Lucid 専用盤 | FS0 | 可 | 17 | 832 レコード |
| [tools.d88](#tools-d88) | ツール盤（データ盤） | FS2 | 不可（データ盤） | 53 | 3 レコード |
| [tos.d88](#tos-d88) | TOS 標準セット盤 | FS1 | 可 | 38 | 456 レコード |
| [toz.d88](#toz-d88) | Tiny Oz 専用盤 | FS0 | 可 | 26 | 727 レコード |
| [tperl.d88](#tperl-d88) | Tiny Perl 専用盤 | FS2 | 可 | 15 | 582 レコード |
| [tpjs.d88](#tpjs-d88) | Tiny PocketJS 専用盤 | FS0 | 可 | 17 | 849 レコード |
| [tprolog.d88](#tprolog-d88) | Tiny Prolog 専用盤 | FS2 | 可 | 18 | 693 レコード |
| [tpython.d88](#tpython-d88) | Tiny Python 専用盤 | FS0 | 可 | 17 | 848 レコード |
| [trust.d88](#trust-d88) | Tiny Rust 専用盤 | FS0 | 可 | 28 | 651 レコード |
| [uni.d88](#uni-d88) | Tiny UNI# DISK 1/3 | FS2 | 可 | 37 | 40 レコード |
| [uni2.d88](#uni2-d88) | Tiny UNI# DISK 2/3 | FS2 | 可 | 47 | 7 レコード |
| [uni3.d88](#uni3-d88) | Tiny UNI# DISK 3/3 | FS2 | 可 | 71 | 2 レコード |
| [yahbi.d88](#yahbi-d88) | YAHBI 単体パッケージ盤 | FS0 | 可（YAHBI 直行） | 11 | 1000 レコード |

## calc.d88

CALC／CALCCFG と拡張モジュール、サンプルシートを収めた起動盤です。

- 形式：FS0／ファイル数：24／空き：665 レコード（170240 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.EXCALC` | 1534 | 0x0000 | CALC 拡張オーバーレイ（[個別文書](programs/excalc.md)） |
| `.EXCLAY` | 1315 | 0x0000 | CALC 列幅・書式レイアウト・モジュール |
| `.EXCSFX` | 1533 | 0x0000 | CALC 副作用系特殊形式モジュール |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `.TSCMOVL` | 20992 | 0x0000 | TSCM オーバーレイ原始手続き群 |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `CALC` | 12366 | 0x4000 | 表計算（[個別文書](programs/calc.md)） |
| `CALCCFG` | 11728 | 0x4000 | CALC 設定プログラム（[個別文書](programs/calccfg.md)） |
| `COBASE` | 20377 | 0x4000 | OUROBase 小さいデータベース C版（形式互換、2048バイト上限）（[個別文書](programs/cobase.md)） |
| `TSCM` | 15755 | 0x4000 | 単体版 Tiny Scheme（[個別文書](programs/tscm.md)） |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `OBASE.SCM` | 9233 | 0x0000 | OBASE 本体（Scheme スクリプト、TSCM 上で実行） |
| `OBBLOB.SCM` | 566 | 0x0000 | サンプル／付随ファイル |
| `OBBROW.SCM` | 546 | 0x0000 | サンプル／付随ファイル |
| `OBIMP.SCM` | 412 | 0x0000 | サンプル／付随ファイル |
| `OBMEMO.SCM` | 1396 | 0x0000 | サンプル／付随ファイル |
| `OBSQL.SCM` | 790 | 0x0000 | サンプル／付随ファイル |
| `SAMPLE.CSV` | 45 | 0x0000 | CALC サンプルシート のサンプル／付随ファイル |

### データ

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SAMPLE` | 79 | 0x0000 | CALC サンプルシート |

## casl.d88

TCASL（CASLⅡアセンブラ＋COMETⅡエミュレータ）と HELLO.CASL サンプルを収めた起動盤です。

- 形式：FS0／ファイル数：17／空き：859 レコード（219904 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `ECHO` | 247 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `FALSE` | 138 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `TCASL` | 33414 | 0x4000 | CASLⅡ＋COMETⅡエミュレータ（[個別文書](programs/tcasl.md)） |
| `TRUE` | 136 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |

### データ

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `HELLO.CASL` | 271 | 0x0000 | 収録ファイル |

## cc.d88

CPP／CC、CC オーバーレイ、ランタイムと基本ライブラリ、TLINK を収めた作業盤です。生成物は RAMDISK へ書く運用を想定しています。

- 形式：FS2／ファイル数：14／空き：13 レコード（3328 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/CC` | 107264 | 0x4000 | フル K&R C コンパイラ（専用盤 cc.d88）（[個別文書](programs/cc.md)） |
| `BIN/CPP` | 31309 | 0x4000 | C プリプロセッサ（CC の前段、専用盤 cc.d88）（[個別文書](programs/cpp.md)） |

### ライブラリ（/LIB）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `LIB/CCRT.OBJ` | 16941 | 0x0000 | CC ランタイム・オブジェクト |
| `LIB/CLIB.A` | 56842 | 0x0000 | CC 基本ライブラリ・アーカイブ |
| `LIB/MATHLIB.A` | 51037 | 0x0000 | CC 浮動小数点ライブラリ |

### 共有モジュール・データ（/SHARE）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SHARE/.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `LINK.LST` | 53 | 0x0000 | TLINK 用リンクリスト（サンプル） |

## cc2.d88

CLIB2.A／MATHLIB2.A／SCHEME.A、M4、SAR／TMAKE、サンプル等、cc.d88 に収まらない CC 周辺を収めた起動盤です。

- 形式：FS2／ファイル数：27／空き：5 レコード（1280 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/COPY` | 9795 | 0x4000 | ファイルコピー／ディスク丸ごとコピー（[個別文書](programs/copy.md)） |
| `BIN/DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `BIN/SAR` | 7528 | 0x4000 | オブジェクトアーカイブ（Small AR、TOSAR 1）（[個別文書](programs/sar.md)） |
| `BIN/TLINK` | 9908 | 0x4000 | 機上リンカー（TOSOBJ 1／TOSAR 1 アーカイブ）（[個別文書](programs/tlink.md)） |
| `BIN/TMAKE` | 14959 | 0x4000 | Tiny Make（依存関係による再ビルド）（[個別文書](programs/tmake.md)） |

### ライブラリ（/LIB）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `LIB/CLIB2.A` | 62598 | 0x0000 | CC ライブラリ第2アーカイブ（stdlib／malloc 等） |
| `LIB/MATH.H` | 2062 | 0x0000 | C ヘッダファイル |
| `LIB/MATHLIB2.A` | 63754 | 0x0000 | CC 数学関数ライブラリ |
| `LIB/REXEC.H` | 3829 | 0x0000 | C ヘッダファイル |
| `LIB/SCHEME.A` | 44336 | 0x0000 | CC から SCMCORE を呼ぶライブラリ |
| `LIB/SCHEME.H` | 2608 | 0x0000 | C ヘッダファイル |
| `LIB/SCMLIB.H` | 3384 | 0x0000 | C ヘッダファイル |
| `LIB/STDIO.H` | 6141 | 0x0000 | C ヘッダファイル |

### 共有モジュール・データ（/SHARE）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SHARE/.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `SHARE/.SCMCORE` | 12072 | 0x9000 | Scheme エンジン ABI（SCMCORE） |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SAMPLE/MATHSMP2.C` | 2267 | 0x0000 | サンプル／付随ファイル |

## cc3.d88

CLIB3.A／CLIB4.A、新規ヘッダ一式、自己検査サンプル、C版ツールを収めた起動盤です。

- 形式：FS2／ファイル数：37／空き：12 レコード（3072 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/CCAT` | 23880 | 0x4000 | C版ツール CCAT／CWC／CGREP（[個別文書](programs/c-tools.md)） |
| `BIN/CGREP` | 24584 | 0x4000 | C版ツール CCAT／CWC／CGREP（[個別文書](programs/c-tools.md)） |
| `BIN/COPY` | 9795 | 0x4000 | ファイルコピー／ディスク丸ごとコピー（[個別文書](programs/copy.md)） |
| `BIN/CWC` | 24376 | 0x4000 | C版ツール CCAT／CWC／CGREP（[個別文書](programs/c-tools.md)） |
| `BIN/DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `BIN/SAR` | 7528 | 0x4000 | オブジェクトアーカイブ（Small AR、TOSAR 1）（[個別文書](programs/sar.md)） |
| `BIN/TLINK` | 9908 | 0x4000 | 機上リンカー（TOSOBJ 1／TOSAR 1 アーカイブ）（[個別文書](programs/tlink.md)） |

### ライブラリ（/LIB）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `LIB/ASSERT.H` | 542 | 0x0000 | C ヘッダファイル |
| `LIB/CLIB3.A` | 55067 | 0x0000 | CC ライブラリ第3アーカイブ（stdio 第2半分等） |
| `LIB/CLIB4.A` | 62693 | 0x0000 | CC ライブラリ第4アーカイブ（scanf／低レベル I/O 等） |
| `LIB/CTYPE.H` | 676 | 0x0000 | C ヘッダファイル |
| `LIB/ERRNO.H` | 790 | 0x0000 | C ヘッダファイル |
| `LIB/FCNTL.H` | 891 | 0x0000 | C ヘッダファイル |
| `LIB/FEM.H` | 3591 | 0x0000 | C ヘッダファイル |
| `LIB/FLOAT.H` | 574 | 0x0000 | C ヘッダファイル |
| `LIB/LIMITS.H` | 512 | 0x0000 | C ヘッダファイル |
| `LIB/LOCALE.H` | 1049 | 0x0000 | C ヘッダファイル |
| `LIB/SETJMP.H` | 589 | 0x0000 | C ヘッダファイル |
| `LIB/SIGNAL.H` | 812 | 0x0000 | C ヘッダファイル |
| `LIB/STDARG.H` | 775 | 0x0000 | C ヘッダファイル |
| `LIB/STDDEF.H` | 297 | 0x0000 | C ヘッダファイル |
| `LIB/STDIO.H` | 6141 | 0x0000 | C ヘッダファイル |
| `LIB/STDLIB.H` | 5221 | 0x0000 | C ヘッダファイル |
| `LIB/STRING.H` | 1522 | 0x0000 | C ヘッダファイル |
| `LIB/TIME.H` | 1460 | 0x0000 | C ヘッダファイル |
| `LIB/UNISTD.H` | 2022 | 0x0000 | C ヘッダファイル |

### 共有モジュール・データ（/SHARE）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SHARE/.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |

## cdev.d88

LINT／PROF／SDBG とそのサンプルを収めた起動盤です。

- 形式：FS0／ファイル数：47／空き：15 レコード（3840 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `CAPDET` | 359 | 0x4000 | 能力サマリ／詳細表ドライバ（[個別文書](programs/capability.md)） |
| `CAPSUM` | 517 | 0x4000 | 能力サマリ／詳細表ドライバ（[個別文書](programs/capability.md)） |
| `CAT` | 1075 | 0x4000 | テキストファイル表示（[個別文書](programs/pager.md)） |
| `CFILER` | 28456 | 0x4000 | C 実装の簡易ファイルマネージャー（戻る exec 基盤 rexec）（[個別文書](programs/cfiler.md)） |
| `COPY` | 9795 | 0x4000 | ファイルコピー／ディスク丸ごとコピー（[個別文書](programs/copy.md)） |
| `DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `ECHO` | 247 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `FALSE` | 138 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `FMT` | 12097 | 0x4000 | ソースフォーマッタ（[個別文書](programs/fmt.md)） |
| `KPROF` | 11187 | 0x4000 | カーネルプロファイラ表示（KPROF構成の計測表）（[個別文書](programs/kprof.md)） |
| `LINT` | 20195 | 0x4000 | C ソース静的チェッカ（[個別文書](programs/lint.md)） |
| `M4` | 20464 | 0x4000 | マクロプロセッサ（NEWASM 前段）（[個別文書](programs/m4.md)） |
| `MON` | 7034 | 0x4000 | 単独機械語モニタ（標準シェル E／M の分離先、逆アセンブル付き）（[個別文書](programs/mon.md)） |
| `PROF` | 18052 | 0x4000 | プロファイラ（サンプル集計＋静的）（[個別文書](programs/prof.md)） |
| `SCED` | 9957 | 0x4000 | モーダル tiny-vim 風エディタ（[個別文書](programs/sced.md)） |
| `SDBG` | 18231 | 0x4000 | シンボリックデバッガ（[個別文書](programs/sdbg.md)） |
| `TMAKE` | 14959 | 0x4000 | Tiny Make（依存関係による再ビルド）（[個別文書](programs/tmake.md)） |
| `TRUE` | 136 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |

### ライブラリ（/LIB）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `CCRTM4.OBJ` | 13661 | 0x0000 | 収録ファイル |
| `M4.H` | 4514 | 0x0000 | C ヘッダファイル |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `FMTSMP.C` | 296 | 0x0000 | サンプル／付随ファイル |
| `LINTSMP.C` | 394 | 0x0000 | サンプル／付随ファイル |
| `M4.C` | 14095 | 0x0000 | マクロプロセッサ（NEWASM 前段）（[個別文書](programs/m4.md)） のサンプル／付随ファイル |
| `M4.LST` | 74 | 0x0000 | マクロプロセッサ（NEWASM 前段）（[個別文書](programs/m4.md)） のサンプル／付随ファイル |
| `M4B.C` | 9086 | 0x0000 | サンプル／付随ファイル |
| `M4C.C` | 5499 | 0x0000 | サンプル／付随ファイル |
| `M4D.C` | 6436 | 0x0000 | サンプル／付随ファイル |
| `M4E.C` | 2574 | 0x0000 | サンプル／付随ファイル |
| `M4F.C` | 6136 | 0x0000 | サンプル／付随ファイル |
| `M4G.C` | 1935 | 0x0000 | サンプル／付随ファイル |
| `M4H.C` | 2957 | 0x0000 | サンプル／付随ファイル |
| `PROF.MAP` | 70 | 0x0000 | プロファイラ（サンプル集計＋静的）（[個別文書](programs/prof.md)） のサンプル／付随ファイル |
| `PROF.SMP` | 30 | 0x0000 | プロファイラ（サンプル集計＋静的）（[個別文書](programs/prof.md)） のサンプル／付随ファイル |
| `SDBG.MAP` | 53 | 0x0000 | シンボリックデバッガ（[個別文書](programs/sdbg.md)） のサンプル／付随ファイル |

### データ

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `MACRO.M4` | 1093 | 0x0000 | M4 サンプルマクロ |

## ddmap.d88

DDMAP／PATHRUN／OVLMGR、ループデバイス一式と検証プログラムを収めた起動盤です。

- 形式：FS0／ファイル数：55／空き：35 レコード（8960 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFDDOVL` | 1866 | 0xC800 | CFIO の dd: ストリーム・オーバーレイ |
| `.CFHDOVL` | 776 | 0xC800 | CFIO の HD 系ストリーム・オーバーレイ |
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.CFLOOVL` | 584 | 0xC800 | CFIO の LO0: ループデバイス・オーバーレイ |
| `.CFPIOVL` | 996 | 0xC800 | CFIO の /DEV/PIPE 名前付きパイプ・オーバーレイ |
| `.CFPTOVL` | 602 | 0xC800 | CFIO の /DEV/PTY 擬似端末オーバーレイ |
| `.CFSEOVL` | 286 | 0xC800 | CFIO の /DEV/SE シリアル・オーバーレイ |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GFXDRV` | 3239 | 0x9000 | フォント・グラフィック・テキストディスプレイドライバと実証（[個別文書](programs/gfxdrv.md)） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.INIT` | 1514 | 0x4000 | 外部 init（起動スクリプト INITRC の実行と初期シェル選択） |
| `.SEROVL` | 184 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `DDOVL` | 1280 | 0x0000 | dd-mmap 用オーバーレイ |
| `INITRC` | 232 | 0x0000 | 起動スクリプト（常駐読み込み・初期シェル指定） |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `CCHELLO` | 8340 | 0x4000 | CC 生成 TOSR 像の DDMAP exec 実証サンプル |
| `CFIOTST` | 11790 | 0x4000 | CFIO の検証プログラム |
| `DD` | 3310 | 0x4000 | ブロックコピー（[個別文書](programs/dd.md)） |
| `DDHELLO` | 411 | 0xBC00 | dd-mmap 実行サンプル（TOSR） |
| `DDMAP` | 14318 | 0x4000 | デバイス直結 mmap（dd-mmap）（[個別文書](programs/ddmap.md)） |
| `DDTST` | 2030 | 0x4000 | dd-mmap の検証プログラム |
| `DEVCTRL` | 19596 | 0x4000 | 統一デバイス管理（/dev/<name> 入口）（[個別文書](programs/devctrl.md)） |
| `DTERM` | 11235 | 0x4000 | シリアル・ダム端末（CON⇔SE直結、Ctrl-]エスケープでローカルコマンド／SXFER実行） |
| `GFXCTL` | 15654 | 0x4000 | 収録ファイル |
| `GFXSET` | 931 | 0x4000 | フォント・グラフィック・テキストディスプレイドライバと実証（[個別文書](programs/gfxdrv.md)） |
| `GFXTST` | 1252 | 0x4000 | フォント・グラフィック・テキストディスプレイドライバと実証（[個別文書](programs/gfxdrv.md)） |
| `HDDRV` | 2583 | 0x4000 | SASI HDD ブロックドライバと実証（[個別文書](programs/hddrv.md)） |
| `HEAPDEMO` | 555 | 0x0700 | 収録ファイル |
| `LOTST` | 1849 | 0x4000 | ループデバイス LO0: の検証プログラム |
| `MT` | 2454 | 0x4000 | テープ操作（mt 相当）（[個別文書](programs/mt.md)） |
| `OVLDEMO` | 1536 | 0x4000 | OVLA オーバーレイ付き単一ファイルの実証（本体＋DDHELLO／OVLHELLO） |
| `OVLMGR` | 4166 | 0x4000 | OVLS オーバーレイ容器／OVLA 単一ファイルの差し替え・呼び出し（席は MM0: 高位ピン確保。本体実行は PATHRUN `-x` が本体のみ読込）（[個別文書](programs/ovlmgr.md)） |
| `PIPE` | 1284 | 0x4000 | 名前付きパイプ管理（/DEV/PIPE/<署名><順>）（[個別文書](programs/pipe.md)） |
| `PROCLOOP` | 640 | 0x4000 | PROCMGR プリエンプション用サンプル（yieldしないループ） |
| `PROCMGR` | 4627 | 0x4000 | プロセスイメージのファイル化と簡易マルチタスク受け皿（[個別文書](programs/procmgr.md)） |
| `PROCSAMP` | 662 | 0x4000 | PROCMGR 用サンプル・プロセスイメージ |
| `RRELDEMO` | 1267 | 0x4000 | RREL 形式の実証プログラム |
| `SXFER` | 19117 | 0x4000 | シリアル・ファイル転送（X/Y/ZMODEM・Kermit） |
| `TLINK` | 9908 | 0x4000 | 機上リンカー（TOSOBJ 1／TOSAR 1 アーカイブ）（[個別文書](programs/tlink.md)） |
| `USE` | 4819 | 0x4000 | ドライバの組み込み／切り離し（[個別文書](programs/use.md)） |
| `USELOOP` | 3181 | 0x4000 | ループデバイス LO0: の束縛（[個別文書](programs/useloop.md)） |

### ライブラリ（/LIB）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `CCHELL.OBJ` | 1567 | 0x0000 | CCHELLO のオブジェクト（TLINK -r 入力） |
| `CCRT.OBJ` | 16941 | 0x0000 | CC ランタイム・オブジェクト |
| `CLIB.A` | 56842 | 0x0000 | CC 基本ライブラリ・アーカイブ |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `CCHELLO.C` | 1288 | 0x0000 | CCHELLO の C ソース |
| `GFX.CFG` | 117 | 0x6000 | サンプル／付随ファイル |

### データ

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `FATOVL` | 8448 | 0x0000 | FAT 系オーバーレイ |

## disasm.d88

逆アセンブラ DISASM を収めた最小構成の起動盤です。

- 形式：FS0／ファイル数：5／空き：1118 レコード（286208 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `DISASM` | 7124 | 0x4000 | 逆アセンブラ（[個別文書](programs/disasm.md)） |

## edas.d88

行エディタ＋アセンブラ EDAS と逆アセンブル用 .EDIS を収めた起動盤です。

- 形式：FS0／ファイル数：6／空き：1085 レコード（277760 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EDIS` | 6341 | 0x9000 | EDAS 内蔵逆アセンブラ・モジュール |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `EDAS` | 9208 | 0x4000 | 行エディタ＋アセンブラ（[個別文書](programs/edas.md)） |

## ep56.d88

原作第56話の二層リモートデバッガ一式（RSTUB／RHIO／RHFMT／RHDEMO／RHDBG.TB）と TBI、HELP、KANJI、EP56TEST を収めた起動盤です。

- 形式：FS0／ファイル数：17／空き：991 レコード（253696 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.SCMCOLD` | 1584 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SCMCORE` | 12072 | 0x9000 | Scheme エンジン ABI（SCMCORE） |
| `.SCMCORE2` | 2004 | 0xC800 | SCMCORE 数値塔モジュール |
| `.SEROVL` | 184 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `EP56TEST` | 298 | 0x4000 | IOCS 診断テスト（[個別文書](programs/ep56test.md)） |
| `HELP` | 1017 | 0x4000 | 詳細ヘルプ（[個別文書](programs/help.md)） |
| `KANJI` | 975 | 0x4000 | 漢字表示（[個別文書](programs/kanji.md)） |
| `RHDEMO` | 97 | 0x8F00 | 二層リモートデバッガの自己書き換え検証デモ |
| `RHFMT` | 73 | 0x37B0 | 二層リモートデバッガの16進ダンプ整形ヘルパ |
| `RHIO` | 217 | 0xD000 | 二層リモートデバッガの機械語 I/O ヘルパ |
| `RSTUB` | 1992 | 0x4000 | 二層リモートデバッガのターゲット側最小スタブ |
| `TBI` | 10879 | 0x4000 | TinyBASIC インタープリタ |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `RHDBG.TB` | 6819 | 0x8000 | サンプル／付随ファイル |

## fd.d88

外来形式対応、テープ操作、常駐ドライバ群と実証プログラムを広く収めた FS2 起動盤です。

- 形式：FS2／ファイル数：78／空き：1 レコード（256 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CPMMOD` | 3822 | 0xD000 | CP/M 外来形式モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FATMOD` | 3951 | 0xD000 | DOS-FAT16 外来形式主モジュール |
| `.FATUTL` | 2606 | 0xD000 | DOS-FAT16 ユーティリティ・オーバーレイ |
| `.FS1MOD` | 2292 | 0xD000 | FS1 主モジュール |
| `.FS1UTL` | 3612 | 0xD000 | FS1 ユーティリティ・モジュール |
| `.FS1WRT` | 3458 | 0xD000 | FS1 書込みモジュール |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.INIT` | 1514 | 0x4000 | 外部 init（起動スクリプト INITRC の実行と初期シェル選択） |
| `.MNXCMT` | 3940 | 0xD000 | minix-fs 確定オーバーレイ |
| `.MNXDEL` | 2895 | 0xD000 | minix-fs 削除オーバーレイ |
| `.MNXFMT` | 2375 | 0xD000 | minix-fs 整形オーバーレイ |
| `.MNXMKL` | 3239 | 0xD000 | minix-fs 作成・リンクオーバーレイ |
| `.MNXMOD` | 3954 | 0xD000 | minix-fs 外来形式主モジュール |
| `.MNXRB` | 3327 | 0xD000 | minix-fs 改名・再構築オーバーレイ |
| `.MNXUTL` | 2903 | 0xD000 | minix-fs 列挙オーバーレイ |
| `.MNXWRT` | 2828 | 0xD000 | minix-fs 書込みオーバーレイ |
| `.SCHOVL` | 378 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SEROVL` | 184 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.SOSMOD` | 3961 | 0xD000 | S-OS／Hu-BASIC 外来形式主モジュール |
| `.SOSUTL` | 2454 | 0xD000 | S-OS／Hu-BASIC ユーティリティ・オーバーレイ |
| `.SYSOVL` | 1620 | 0xEFA0 | 核サービス用オーバーレイ（PCG ライタ等） |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `ETC/INITRC` | 232 | 0x0000 | 起動スクリプト（常駐読み込み・初期シェル指定） |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/CAL` | 1165 | 0x4000 | 日時・カレンダー（[個別文書](programs/datetime.md)） |
| `BIN/CPMTST` | 759 | 0x4000 | CP/M 外来形式の破壊的 FD 検証プログラム（スクラッチ像専用） |
| `BIN/DATE` | 794 | 0x4000 | 日時・カレンダー（[個別文書](programs/datetime.md)） |
| `BIN/DIFF` | 8033 | 0x4000 | 差分作成と適用（unified diff）（[個別文書](programs/diffpatch.md)） |
| `BIN/FATTST` | 1021 | 0x4000 | DOS-FAT16 外来形式の破壊的 FD 検証プログラム（スクラッチ像専用） |
| `BIN/FCOPY` | 12107 | 0x4000 | 外来形式⇔TOSD のファイル複写（[個別文書](programs/fcopy.md)） |
| `BIN/FDIR` | 10274 | 0x4000 | 外来形式ディスクの一覧（[個別文書](programs/fdir.md)） |
| `BIN/FNEW` | 9003 | 0x4000 | 外来ディスクの新規フォーマット（[個別文書](programs/fnew.md)） |
| `BIN/FS1T` | 7311 | 0x4000 | テープ・ブロックデバイス（FS2 をテープへ）（[個別文書](programs/fs1t.md)） |
| `BIN/FS2TST` | 3384 | 0x4000 | FS2 の検証プログラム（破壊的スイート含む） |
| `BIN/FSUTIL` | 6676 | 0x4000 | FS2 ディレクトリ／リンク操作（[個別文書](programs/fsutil.md)） |
| `BIN/GGTST` | 1879 | 0x4000 | ゲーム専用グラフィックドライバ（PCGテキスト面ダブルバッファ＋差分描画＋表示リスト）と実証（[個別文書](programs/ggdrv.md)） |
| `BIN/GWTST` | 1318 | 0x4000 | GRAM 窓ドライバと実証（[個別文書](programs/gwdrv.md)） |
| `BIN/HDDTST` | 1776 | 0x4000 | SASI HDD ブロックドライバと実証（[個別文書](programs/hddrv.md)） |
| `BIN/HDFTST` | 1584 | 0x4000 | 収録ファイル |
| `BIN/HOOKTST` | 2969 | 0x4000 | フック管理者（KEYIN／CONOUT チェーン＋GETLIN 単一所有）と実証（[個別文書](programs/hooksv.md)） |
| `BIN/JCONTST` | 927 | 0x4000 | 日本語コンソールドライバ（全角2セル表示＋SKK変換）と実証（[個別文書](programs/jcon.md)） |
| `BIN/KEYMON` | 2530 | 0x4000 | キー監視サンプル常駐モジュール（RMM 上） |
| `BIN/MKTAPE` | 3360 | 0x4000 | 起動可能テープの作成（[個別文書](programs/mktape.md)） |
| `BIN/MKTOSD` | 3542 | 0x4000 | 起動可能FDの作成（[個別文書](programs/mktosd.md)） |
| `BIN/MMLDRV` | 4598 | 0x4000 | MML音楽ドライバ（PSG 3チャンネル、CTC割込み／ポーリング）と実証（[個別文書](programs/mmldrv.md)） |
| `BIN/MMLTST` | 1996 | 0x4000 | MML音楽ドライバ（PSG 3チャンネル、CTC割込み／ポーリング）と実証（[個別文書](programs/mmldrv.md)） |
| `BIN/MNXTST` | 3113 | 0x4000 | minix-fs 外来形式の破壊的 FD 検証プログラム（スクラッチ像専用） |
| `BIN/MT` | 2454 | 0x4000 | テープ操作（mt 相当）（[個別文書](programs/mt.md)） |
| `BIN/NEWFILE` | 3152 | 0x4000 | サイズ0ファイルの作成（[個別文書](programs/newfile.md)） |
| `BIN/PATCH` | 7560 | 0x4000 | 差分作成と適用（unified diff）（[個別文書](programs/diffpatch.md)） |
| `BIN/REBUILD` | 3006 | 0x4000 | 空き目次の再構築（[個別文書](programs/rebuild.md)） |
| `BIN/RGEDIT` | 17932 | 0x4000 | RGCS エディタ群（マップ／シナリオ／ミュージック／マップチップ／効果音、原作第25話）（[個別文書](programs/rgedit.md)） |
| `BIN/RMM` | 3016 | 0x4000 | 常駐モジュール基盤と BLINK／KEYMON（[個別文書](programs/rmm.md)） |
| `BIN/SAR` | 7528 | 0x4000 | オブジェクトアーカイブ（Small AR、TOSAR 1）（[個別文書](programs/sar.md)） |
| `BIN/SEDRV` | 2697 | 0x4000 | 効果音ドライバ（MMLとは別系統、後勝ち上書き、BGM共存仲裁）と実証（[個別文書](programs/sedrv.md)） |
| `BIN/SETST` | 2040 | 0x4000 | 効果音ドライバ（MMLとは別系統、後勝ち上書き、BGM共存仲裁）と実証（[個別文書](programs/sedrv.md)） |
| `BIN/SOSMTST` | 885 | 0x4000 | S-OS 外来形式の破壊的 FD 検証プログラム（スクラッチ像専用） |
| `BIN/TAR` | 14225 | 0x4000 | ustar アーカイバ（LZRC 圧縮対応）（[個別文書](programs/tar.md)） |
| `BIN/TIME` | 680 | 0x4000 | 日時・カレンダー（[個別文書](programs/datetime.md)） |
| `BIN/TISH` | 6562 | 0x4000 | 小さいシェル（[個別文書](programs/tshell.md)） |
| `BIN/TLINK` | 9908 | 0x4000 | 機上リンカー（TOSOBJ 1／TOSAR 1 アーカイブ）（[個別文書](programs/tlink.md)） |
| `BIN/TOUCH` | 3793 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `BIN/TSHELL` | 6562 | 0x4000 | TISH（小さいシェル）の旧ファイル名 |
| `BIN/TVI` | 6881 | 0x4000 | 小さい vi 風スクリーンエディタ（[個別文書](programs/tvi.md)） |
| `BIN/VSHOOT` | 10565 | 0x4000 | 縦スクロールシューティング（原作第21話、GGDRV＋SEDRV消費者、2本目の展示ゲーム）（[個別文書](programs/vshoot.md)） |

### 共有モジュール・データ（/SHARE）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SHARE/.CFAUOVL` | 262 | 0xC800 | CFIO の /DEV/AUX 音声ストリーム・オーバーレイ |
| `SHARE/.CFLOOVL` | 584 | 0xC800 | CFIO の LO0: ループデバイス・オーバーレイ |
| `SHARE/.CFPIOVL` | 996 | 0xC800 | CFIO の /DEV/PIPE 名前付きパイプ・オーバーレイ |
| `SHARE/.CFSEOVL` | 286 | 0xC800 | CFIO の /DEV/SE シリアル・オーバーレイ |
| `SHARE/.CFT1OVL` | 1158 | 0xC800 | CFIO のテープ系ストリーム・オーバーレイ |

### データ

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `VSDATA` | 1648 | 0x0000 | VSHOOT ツール用サンプルデータ |

## font.d88

美咲フォント由来の漢字グリフ MISAKI8 と KANJI を収めた旧形式の盤です。build.sh の出力ではなく、由来は rom-provenance.md を参照してください。

- 形式：FS0／ファイル数：7／空き：921 レコード（235776 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `GTLEDIT` | 352 | 0xE180 | 行内編集エンジン（明示ロード用、ドット無し） |
| `MISAKI8` | 63184 | 0x0000 | 美咲フォント由来の漢字グリフ（ドット無し旧名） |
| `SHELL` | 4142 | 0x4000 | 標準シェル前面の旧形式イメージ（ドット無し旧名） |
| `TOSBODY` | 9969 | 0x2000 | TMSH 核の旧形式イメージ（ドット無し旧名） |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `GRAMOFF` | 147 | 0x4000 | グラフィック面の表示切替（[個別文書](programs/gramon.md)） |
| `GRAMON` | 147 | 0x4000 | グラフィック面の表示切替（[個別文書](programs/gramon.md)） |
| `KANJI` | 975 | 0x4000 | 漢字表示（[個別文書](programs/kanji.md)） |

## man.d88

MAN 本体、全トピック索引 MANINDEX と、個別文書から生成した man ページの一部を収めた起動盤です。

- 形式：FS2／ファイル数：56／空き：66 レコード（16896 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/MAN` | 2702 | 0x4000 | マニュアルページの表示（[個別文書](programs/man.md)） |

### 共有モジュール・データ（/SHARE）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SHARE/.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |

### man ページ・索引

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `MAN/CALC.1` | 41305 | 0x0000 | man ページ |
| `MAN/CAPSUM.1` | 2198 | 0x0000 | man ページ |
| `MAN/CCAT.1` | 4920 | 0x0000 | man ページ |
| `MAN/CFILER.1` | 7905 | 0x0000 | man ページ |
| `MAN/CFIOTST.1` | 4760 | 0x0000 | man ページ |
| `MAN/DATETIME.1` | 1985 | 0x0000 | man ページ |
| `MAN/DD.1` | 3241 | 0x0000 | man ページ |
| `MAN/DELDIR.1` | 1336 | 0x0000 | man ページ |
| `MAN/DISASM.1` | 5193 | 0x0000 | man ページ |
| `MAN/DTERM.1` | 3758 | 0x0000 | man ページ |
| `MAN/GGTST.1` | 5719 | 0x0000 | man ページ |
| `MAN/GRAMSV.1` | 2879 | 0x0000 | man ページ |
| `MAN/GREP.1` | 3726 | 0x0000 | man ページ |
| `MAN/GRMTST.1` | 2879 | 0x0000 | man ページ |
| `MAN/HDDRV.1` | 6576 | 0x0000 | man ページ |
| `MAN/HELP.1` | 2656 | 0x0000 | man ページ |
| `MAN/IME.1` | 4041 | 0x0000 | man ページ |
| `MAN/INDEX.1` | 9277 | 0x0000 | man ページ |
| `MAN/JCONTST.1` | 5071 | 0x0000 | man ページ |
| `MAN/MANINDEX` | 8035 | 0x0000 | man 全トピック索引 |
| `MAN/MATCH3.1` | 3587 | 0x0000 | man ページ |
| `MAN/MMLTST.1` | 5151 | 0x0000 | man ページ |
| `MAN/NEWASM.1` | 11550 | 0x0000 | man ページ |
| `MAN/NEWFILE.1` | 3259 | 0x0000 | man ページ |
| `MAN/OBASE.1` | 7078 | 0x0000 | man ページ |
| `MAN/OVLMGR.1` | 10597 | 0x0000 | man ページ |
| `MAN/PAGER.1` | 6417 | 0x0000 | man ページ |
| `MAN/PROF.1` | 2138 | 0x0000 | man ページ |
| `MAN/PRT.1` | 3039 | 0x0000 | man ページ |
| `MAN/REBUILD.1` | 4248 | 0x0000 | man ページ |
| `MAN/REN.1` | 4522 | 0x0000 | man ページ |
| `MAN/SHELL-A.1` | 1346 | 0x0000 | man ページ |
| `MAN/SHELL-B.1` | 1214 | 0x0000 | man ページ |
| `MAN/SHELL-T.1` | 1807 | 0x0000 | man ページ |
| `MAN/SHELL-U.1` | 1066 | 0x0000 | man ページ |
| `MAN/SOSFIL.1` | 6933 | 0x0000 | man ページ |
| `MAN/SOSWRAP.1` | 2580 | 0x0000 | man ページ |
| `MAN/STDIO.1` | 3763 | 0x0000 | man ページ |
| `MAN/SXFER.1` | 2392 | 0x0000 | man ページ |
| `MAN/TAIL.1` | 3151 | 0x0000 | man ページ |
| `MAN/TFORT.1` | 1118 | 0x0000 | man ページ |
| `MAN/TFORTH.1` | 610 | 0x0000 | man ページ |
| `MAN/TINY-SCH.1` | 9007 | 0x0000 | man ページ |
| `MAN/TISH.1` | 7926 | 0x0000 | man ページ |
| `MAN/TLUCID.1` | 768 | 0x0000 | man ページ |
| `MAN/TPJS.1` | 1459 | 0x0000 | man ページ |
| `MAN/TPROLOG.1` | 2030 | 0x0000 | man ページ |
| `MAN/TRUST.1` | 1223 | 0x0000 | man ページ |
| `MAN/WAVTAPE.1` | 6154 | 0x0000 | man ページ |
| `MAN/WICS-TOO.1` | 2298 | 0x0000 | man ページ |

## man2.d88

MAN 本体、全トピック索引 MANINDEX と、man ページの一部を収めた起動盤です。

- 形式：FS2／ファイル数：56／空き：66 レコード（16896 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/MAN` | 2702 | 0x4000 | マニュアルページの表示（[個別文書](programs/man.md)） |

### 共有モジュール・データ（/SHARE）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SHARE/.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |

### man ページ・索引

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `MAN/AWK.1` | 3196 | 0x0000 | man ページ |
| `MAN/CC.1` | 22698 | 0x0000 | man ページ |
| `MAN/CGREP.1` | 4920 | 0x0000 | man ページ |
| `MAN/COBASE.1` | 9550 | 0x0000 | man ページ |
| `MAN/COPY.1` | 11422 | 0x0000 | man ページ |
| `MAN/CPMWRAP.1` | 3133 | 0x0000 | man ページ |
| `MAN/CWD.1` | 1637 | 0x0000 | man ページ |
| `MAN/DEVCTRL.1` | 8788 | 0x0000 | man ページ |
| `MAN/DIR.1` | 9062 | 0x0000 | man ページ |
| `MAN/ECHO.1` | 3249 | 0x0000 | man ページ |
| `MAN/EXCALC.1` | 14985 | 0x0000 | man ページ |
| `MAN/FILER.1` | 6261 | 0x0000 | man ページ |
| `MAN/FS1T.1` | 3650 | 0x0000 | man ページ |
| `MAN/FSUTIL.1` | 5981 | 0x0000 | man ページ |
| `MAN/GFXDRV.1` | 6826 | 0x0000 | man ページ |
| `MAN/GRAMOFF.1` | 2139 | 0x0000 | man ページ |
| `MAN/HDDTST.1` | 6576 | 0x0000 | man ページ |
| `MAN/HOOKSV.1` | 3733 | 0x0000 | man ページ |
| `MAN/KPROF.1` | 1017 | 0x0000 | man ページ |
| `MAN/MANINDEX` | 8035 | 0x0000 | man 全トピック索引 |
| `MAN/MCED.1` | 7720 | 0x0000 | man ページ |
| `MAN/MKDIR.1` | 1586 | 0x0000 | man ページ |
| `MAN/MKTAPE.1` | 3612 | 0x0000 | man ページ |
| `MAN/MMLDRV.1` | 5151 | 0x0000 | man ページ |
| `MAN/MON.1` | 1992 | 0x0000 | man ページ |
| `MAN/PATCH.1` | 3917 | 0x0000 | man ページ |
| `MAN/PM.1` | 2701 | 0x0000 | man ページ |
| `MAN/RCS.1` | 4781 | 0x0000 | man ページ |
| `MAN/RESCTL.1` | 6276 | 0x0000 | man ページ |
| `MAN/RGEDIT.1` | 5191 | 0x0000 | man ページ |
| `MAN/RREL.1` | 4214 | 0x0000 | man ページ |
| `MAN/SDBG.1` | 3002 | 0x0000 | man ページ |
| `MAN/SED.1` | 3122 | 0x0000 | man ページ |
| `MAN/SEDRV.1` | 4954 | 0x0000 | man ページ |
| `MAN/SHELL-C.1` | 1105 | 0x0000 | man ページ |
| `MAN/SHELL-D.1` | 1281 | 0x0000 | man ページ |
| `MAN/SHELL-G.1` | 4535 | 0x0000 | man ページ |
| `MAN/SHELL-Q.1` | 792 | 0x0000 | man ページ |
| `MAN/SHELL-W.1` | 2303 | 0x0000 | man ページ |
| `MAN/TCLAS.1` | 1118 | 0x0000 | man ページ |
| `MAN/TGO.1` | 1045 | 0x0000 | man ページ |
| `MAN/TIME.1` | 1985 | 0x0000 | man ページ |
| `MAN/TLINK.1` | 13111 | 0x0000 | man ページ |
| `MAN/TOUCH.1` | 3249 | 0x0000 | man ページ |
| `MAN/TPYTHON.1` | 1487 | 0x0000 | man ページ |
| `MAN/TVI.1` | 3810 | 0x0000 | man ページ |
| `MAN/USE.1` | 7631 | 0x0000 | man ページ |
| `MAN/WICS.1` | 2766 | 0x0000 | man ページ |
| `MAN/WIDTH.1` | 2434 | 0x0000 | man ページ |
| `MAN/WWC.1` | 2298 | 0x0000 | man ページ |

## man3.d88

MAN 本体、全トピック索引 MANINDEX と、man ページの一部を収めた起動盤です。

- 形式：FS2／ファイル数：56／空き：66 レコード（16896 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/MAN` | 2702 | 0x4000 | マニュアルページの表示（[個別文書](programs/man.md)） |

### 共有モジュール・データ（/SHARE）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SHARE/.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |

### man ページ・索引

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `MAN/CAL.1` | 1985 | 0x0000 | man ページ |
| `MAN/CALCCFG.1` | 7941 | 0x0000 | man ページ |
| `MAN/CAPABILI.1` | 2198 | 0x0000 | man ページ |
| `MAN/DEL.1` | 5857 | 0x0000 | man ページ |
| `MAN/DIFF.1` | 3917 | 0x0000 | man ページ |
| `MAN/DIFFPATC.1` | 3917 | 0x0000 | man ページ |
| `MAN/EP56TEST.1` | 3406 | 0x0000 | man ページ |
| `MAN/FALSE.1` | 3249 | 0x0000 | man ページ |
| `MAN/FDDIAG.1` | 2439 | 0x0000 | man ページ |
| `MAN/FMT.1` | 3362 | 0x0000 | man ページ |
| `MAN/GRAMON.1` | 2139 | 0x0000 | man ページ |
| `MAN/GWDRV.1` | 2351 | 0x0000 | man ページ |
| `MAN/HEAD.1` | 3064 | 0x0000 | man ページ |
| `MAN/HOOKTST.1` | 3733 | 0x0000 | man ページ |
| `MAN/INIT.1` | 4540 | 0x0000 | man ページ |
| `MAN/JCON.1` | 5071 | 0x0000 | man ページ |
| `MAN/KSCED.1` | 10979 | 0x0000 | man ページ |
| `MAN/LESS.1` | 6417 | 0x0000 | man ページ |
| `MAN/M4.1` | 8392 | 0x0000 | man ページ |
| `MAN/MANINDEX` | 8035 | 0x0000 | man 全トピック索引 |
| `MAN/MT.1` | 3761 | 0x0000 | man ページ |
| `MAN/PAGEBIN.1` | 1917 | 0x0000 | man ページ |
| `MAN/PROCMGR.1` | 9050 | 0x0000 | man ページ |
| `MAN/RAYDEMO.1` | 5768 | 0x0000 | man ページ |
| `MAN/RDBG.1` | 6378 | 0x0000 | man ページ |
| `MAN/RGCS.1` | 2723 | 0x0000 | man ページ |
| `MAN/SAR.1` | 5207 | 0x0000 | man ページ |
| `MAN/SHELL-E.1` | 1447 | 0x0000 | man ページ |
| `MAN/SHELL-H.1` | 1278 | 0x0000 | man ページ |
| `MAN/SHELL-I.1` | 6663 | 0x0000 | man ページ |
| `MAN/SHELL-J.1` | 812 | 0x0000 | man ページ |
| `MAN/SHELL-L.1` | 3165 | 0x0000 | man ページ |
| `MAN/SHELL-N.1` | 4579 | 0x0000 | man ページ |
| `MAN/SHELL-S.1` | 1618 | 0x0000 | man ページ |
| `MAN/SHELL-X.1` | 3936 | 0x0000 | man ページ |
| `MAN/SMALLC.1` | 16624 | 0x0000 | man ページ |
| `MAN/TAR.1` | 6190 | 0x0000 | man ページ |
| `MAN/TASH.1` | 4974 | 0x0000 | man ページ |
| `MAN/TCASL.1` | 772 | 0x0000 | man ページ |
| `MAN/TCOBOL.1` | 1118 | 0x0000 | man ページ |
| `MAN/TINYBASI.1` | 12854 | 0x0000 | man ページ |
| `MAN/TLUA.1` | 2017 | 0x0000 | man ページ |
| `MAN/TOZ.1` | 1125 | 0x0000 | man ページ |
| `MAN/TRUE.1` | 3249 | 0x0000 | man ページ |
| `MAN/TSCM.1` | 21665 | 0x0000 | man ページ |
| `MAN/TSHELL.1` | 7926 | 0x0000 | man ページ |
| `MAN/TUPL.1` | 3026 | 0x0000 | man ページ |
| `MAN/VSHOOT.1` | 10109 | 0x0000 | man ページ |
| `MAN/WCAT.1` | 2298 | 0x0000 | man ページ |
| `MAN/YAHBC.1` | 1375 | 0x0000 | man ページ |

## man4.d88

MAN 本体、全トピック索引 MANINDEX と、man ページの一部を収めた起動盤です（2026-12-21 追加）。

- 形式：FS2／ファイル数：57／空き：65 レコード（16640 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/MAN` | 2702 | 0x4000 | マニュアルページの表示（[個別文書](programs/man.md)） |

### 共有モジュール・データ（/SHARE）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SHARE/.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |

### man ページ・索引

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `MAN/C-TOOLS.1` | 4920 | 0x0000 | man ページ |
| `MAN/CAPDET.1` | 2198 | 0x0000 | man ページ |
| `MAN/CAT.1` | 6417 | 0x0000 | man ページ |
| `MAN/CPP.1` | 7836 | 0x0000 | man ページ |
| `MAN/CWC.1` | 4920 | 0x0000 | man ページ |
| `MAN/DATE.1` | 1985 | 0x0000 | man ページ |
| `MAN/DDMAP.1` | 18384 | 0x0000 | man ページ |
| `MAN/DIAGNOST.1` | 20268 | 0x0000 | man ページ |
| `MAN/EDAS.1` | 8963 | 0x0000 | man ページ |
| `MAN/EDIS.1` | 2687 | 0x0000 | man ページ |
| `MAN/EMMDIAG.1` | 2721 | 0x0000 | man ページ |
| `MAN/ESCM-TSC.1` | 4135 | 0x0000 | man ページ |
| `MAN/FCOPY.1` | 6685 | 0x0000 | man ページ |
| `MAN/FDIR.1` | 3518 | 0x0000 | man ページ |
| `MAN/FNEW.1` | 3880 | 0x0000 | man ページ |
| `MAN/GGDRV.1` | 5719 | 0x0000 | man ページ |
| `MAN/GWTST.1` | 2351 | 0x0000 | man ページ |
| `MAN/KANJI.1` | 2945 | 0x0000 | man ページ |
| `MAN/LINT.1` | 3789 | 0x0000 | man ページ |
| `MAN/MAN.1` | 4342 | 0x0000 | man ページ |
| `MAN/MANINDEX` | 8035 | 0x0000 | man 全トピック索引 |
| `MAN/MDV.1` | 12433 | 0x0000 | man ページ |
| `MAN/MKTOSD.1` | 3269 | 0x0000 | man ページ |
| `MAN/MORE.1` | 6417 | 0x0000 | man ページ |
| `MAN/PIPE.1` | 2182 | 0x0000 | man ページ |
| `MAN/PWD.1` | 1177 | 0x0000 | man ページ |
| `MAN/RDGTST.1` | 1046 | 0x0000 | man ページ |
| `MAN/RMM.1` | 4859 | 0x0000 | man ページ |
| `MAN/SCALC.1` | 1916 | 0x0000 | man ページ |
| `MAN/SCED.1` | 7468 | 0x0000 | man ページ |
| `MAN/SETST.1` | 4954 | 0x0000 | man ページ |
| `MAN/SHELL-F.1` | 2606 | 0x0000 | man ページ |
| `MAN/SHELL-K.1` | 1481 | 0x0000 | man ページ |
| `MAN/SHELL-M.1` | 1077 | 0x0000 | man ページ |
| `MAN/SHELL-R.1` | 3754 | 0x0000 | man ページ |
| `MAN/SHELL-V.1` | 765 | 0x0000 | man ページ |
| `MAN/SORT.1` | 3203 | 0x0000 | man ページ |
| `MAN/SOSCRN.1` | 5735 | 0x0000 | man ページ |
| `MAN/TERL.1` | 1136 | 0x0000 | man ページ |
| `MAN/THSP.1` | 634 | 0x0000 | man ページ |
| `MAN/TIAD.1` | 6164 | 0x0000 | man ページ |
| `MAN/TJULIA.1` | 1575 | 0x0000 | man ページ |
| `MAN/TMAKE.1` | 10855 | 0x0000 | man ページ |
| `MAN/TPASCAL.1` | 1118 | 0x0000 | man ページ |
| `MAN/TPERL.1` | 1972 | 0x0000 | man ページ |
| `MAN/TSCMSH.1` | 8682 | 0x0000 | man ページ |
| `MAN/USELOOP.1` | 4045 | 0x0000 | man ページ |
| `MAN/WC.1` | 3493 | 0x0000 | man ページ |
| `MAN/WGREP.1` | 2298 | 0x0000 | man ページ |
| `MAN/WICSC.1` | 3175 | 0x0000 | man ページ |
| `MAN/YAHBI.1` | 9901 | 0x0000 | man ページ |

## mced.d88

モードレス Emacs 風エディタ MCED を収めた最小構成の起動盤です。

- 形式：FS0／ファイル数：5／空き：1106 レコード（283136 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `MCED` | 10238 | 0x4000 | モードレス Emacs 風エディタ（[個別文書](programs/mced.md)） |

## mdv.d88

MDV／SCED／KSCED、漢字表示・SKK 変換の付随ファイルとサンプル文書を収めた起動盤です。

- 形式：FS0／ファイル数：20／空き：525 レコード（134400 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.KJDICT` | 43149 | 0x0000 | SKK かな漢字変換辞書 |
| `.KJOVL` | 7399 | 0x8000 | KSCED 漢字表示・SKK 変換オーバーレイ |
| `.MDVOVL` | 2865 | 0x8000 | MDV 漢字描画オーバーレイ |
| `.MISAKI8` | 63184 | 0x0000 | 美咲フォント由来の漢字グリフ |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `MDV.CFG` | 6 | 0x0000 | MDV チェーン先エディタ設定 |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `KSCED` | 10239 | 0x4000 | 漢字表示対応 SCED（[個別文書](programs/ksced.md)） |
| `MDV` | 10230 | 0x4000 | Markdown ビューワー（[個別文書](programs/mdv.md)） |
| `RGCS` | 4845 | 0x4000 | PCG／外字エディタ（GAIJI8 作成・編集）（[個別文書](programs/rgcs.md)） |
| `SCED` | 9957 | 0x4000 | モーダル tiny-vim 風エディタ（[個別文書](programs/sced.md)） |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `GUIDE.MD` | 193 | 0x0000 | サンプル／付随ファイル |
| `INDEX.MD` | 411 | 0x0000 | サンプル／付随ファイル |
| `JIS.MD` | 77 | 0x0000 | サンプル／付随ファイル |
| `KANJI.MD` | 153 | 0x0000 | 漢字表示（[個別文書](programs/kanji.md)） のサンプル／付随ファイル |
| `REF.MD` | 123 | 0x0000 | サンプル／付随ファイル |

## pagebin.d88

PAGEBIN と 80KB 超のデモ容器 PGDEMO を収めた FS2 起動盤です。64KB 超容器はサイズ欄 16bit の FS1 ver.0 盤には置けません。

- 形式：FS2／ファイル数：23／空き：584 レコード（149504 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFDDOVL` | 1866 | 0xC800 | CFIO の dd: ストリーム・オーバーレイ |
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.INIT` | 1514 | 0x4000 | 外部 init（起動スクリプト INITRC の実行と初期シェル選択） |
| `.PMOVL` | 1229 | 0xF700 | システム用モジュール（ドット名） |
| `.SCHOVL` | 378 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SEROVL` | 184 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.SYSOVL` | 1620 | 0xEFA0 | 核サービス用オーバーレイ（PCG ライタ等） |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `INITRC` | 232 | 0x0000 | 起動スクリプト（常駐読み込み・初期シェル指定） |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `PAGEBIN` | 2320 | 0x4000 | ページングバイナリ実行（PGB1、2KBページ＋8KB窓＋協調ゲート、64KB超単一像）（[個別文書](programs/pagebin.md)） |

### 共有モジュール・データ（/SHARE）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SHARE/.CFDDOVL` | 1866 | 0xC800 | CFIO の dd: ストリーム・オーバーレイ |
| `SHARE/.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |

### データ

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `PGDEMO` | 82176 | 0x0000 | 収録ファイル |

## prt.d88

印刷プログラム PRT とサンプルを収めた起動盤です。

- 形式：FS0／ファイル数：7／空き：1134 レコード（290304 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `PRT` | 2281 | 0x4000 | 印刷（[個別文書](programs/prt.md)） |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `PRTSMP.BMP` | 365 | 0x0000 | サンプル／付随ファイル |
| `PRTSMP.TXT` | 112 | 0x0000 | サンプル／付随ファイル |

## rdbg.d88

単独デバッガ RDBG を収めた最小構成の起動盤です。

- 形式：FS0／ファイル数：5／空き：1106 レコード（283136 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `RDBG` | 10140 | 0x4000 | 単独デバッガ（[個別文書](programs/rdbg.md)） |

## root.d88

Minix root disk 的な1枚完結起動盤です。dd-mmap 環境、TISH 初期シェル、TSCM／SCED／TVI／RESCTL、ファイル操作とフィルター系を収めています。詳細は root-disk.md を参照してください。

- 形式：FS2／ファイル数：57／空き：40 レコード（10240 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `DDOVL` | 1280 | 0x0000 | dd-mmap 用オーバーレイ |
| `ETC/INITRC` | 280 | 0x0000 | 起動スクリプト（常駐読み込み・初期シェル指定） |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/BLINK` | 3054 | 0x4000 | カーソル点滅の常駐モジュール（RMM 上） |
| `BIN/CAL` | 1165 | 0x4000 | 日時・カレンダー（[個別文書](programs/datetime.md)） |
| `BIN/CAT` | 1075 | 0x4000 | テキストファイル表示（[個別文書](programs/pager.md)） |
| `BIN/COPY` | 9795 | 0x4000 | ファイルコピー／ディスク丸ごとコピー（[個別文書](programs/copy.md)） |
| `BIN/DATE` | 794 | 0x4000 | 日時・カレンダー（[個別文書](programs/datetime.md)） |
| `BIN/DD` | 3310 | 0x4000 | ブロックコピー（[個別文書](programs/dd.md)） |
| `BIN/DDMAP` | 14318 | 0x4000 | デバイス直結 mmap（dd-mmap）（[個別文書](programs/ddmap.md)） |
| `BIN/DEL` | 3898 | 0x4000 | ファイルの削除（[個別文書](programs/del.md)） |
| `BIN/DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `BIN/FALSE` | 138 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `BIN/FCOPY` | 12107 | 0x4000 | 外来形式⇔TOSD のファイル複写（[個別文書](programs/fcopy.md)） |
| `BIN/FDIR` | 10274 | 0x4000 | 外来形式ディスクの一覧（[個別文書](programs/fdir.md)） |
| `BIN/FSUTIL` | 6676 | 0x4000 | FS2 ディレクトリ／リンク操作（[個別文書](programs/fsutil.md)） |
| `BIN/GREP` | 2972 | 0x4000 | テキスト検索（[個別文書](programs/grep.md)） |
| `BIN/HEAD` | 2716 | 0x4000 | 先頭行・先頭バイトの表示（[個別文書](programs/head.md)） |
| `BIN/LESS` | 2257 | 0x4000 | テキストファイル表示（[個別文書](programs/pager.md)） |
| `BIN/MORE` | 1770 | 0x4000 | テキストファイル表示（[個別文書](programs/pager.md)） |
| `BIN/OVLMGR` | 4166 | 0x4000 | OVLS オーバーレイ容器／OVLA 単一ファイルの差し替え・呼び出し（席は MM0: 高位ピン確保。本体実行は PATHRUN `-x` が本体のみ読込）（[個別文書](programs/ovlmgr.md)） |
| `BIN/REN` | 11502 | 0x4000 | ファイル名変更（[個別文書](programs/ren.md)） |
| `BIN/RESCTL` | 4405 | 0x4000 | リソース管理（標準シェル i／n／z の外部コマンド版）（[個別文書](programs/resctl.md)） |
| `BIN/RMM` | 3016 | 0x4000 | 常駐モジュール基盤と BLINK／KEYMON（[個別文書](programs/rmm.md)） |
| `BIN/SCED` | 9957 | 0x4000 | モーダル tiny-vim 風エディタ（[個別文書](programs/sced.md)） |
| `BIN/SED` | 5370 | 0x4000 | ストリームエディタ（[個別文書](programs/sed.md)） |
| `BIN/SORT` | 3751 | 0x4000 | 行の並べ替え（[個別文書](programs/sort.md)） |
| `BIN/TAIL` | 2856 | 0x4000 | 末尾行・末尾バイトの表示（[個別文書](programs/tail.md)） |
| `BIN/TIME` | 680 | 0x4000 | 日時・カレンダー（[個別文書](programs/datetime.md)） |
| `BIN/TISH` | 6562 | 0x4000 | 小さいシェル（[個別文書](programs/tshell.md)） |
| `BIN/TOUCH` | 3793 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `BIN/TRUE` | 136 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `BIN/TSCM` | 15755 | 0x4000 | 単体版 Tiny Scheme（[個別文書](programs/tscm.md)） |
| `BIN/TSCMSH` | 15757 | 0x4000 | 拡張シェル（TSCMSH＋.SHBODY）（[個別文書](programs/tscmsh.md)） |
| `BIN/TVI` | 6881 | 0x4000 | 小さい vi 風スクリーンエディタ（[個別文書](programs/tvi.md)） |
| `BIN/USELOOP` | 3181 | 0x4000 | ループデバイス LO0: の束縛（[個別文書](programs/useloop.md)） |
| `BIN/WC` | 2260 | 0x4000 | 行数・文字数・バイト数カウント（[個別文書](programs/wc.md)） |
| `BIN/WIDTH` | 350 | 0x4000 | テキスト桁数の切替（40／80）（[個別文書](programs/width.md)） |

### 共有モジュール・データ（/SHARE）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SHARE/.CFDDOVL` | 1866 | 0xC800 | CFIO の dd: ストリーム・オーバーレイ |
| `SHARE/.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `SHARE/.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `SHARE/.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `SHARE/.FS1MOD` | 2292 | 0xD000 | FS1 主モジュール |
| `SHARE/.FS1WRT` | 3458 | 0xD000 | FS1 書込みモジュール |
| `SHARE/.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `SHARE/.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `SHARE/.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `SHARE/.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `SHARE/.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `SHARE/.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `SHARE/.INIT` | 1514 | 0x4000 | 外部 init（起動スクリプト INITRC の実行と初期シェル選択） |
| `SHARE/.SCMCORE` | 12072 | 0x9000 | Scheme エンジン ABI（SCMCORE） |
| `SHARE/.SHBODY` | 9757 | 0x0000 | TSCMSH シェル本体（Scheme スクリプト） |
| `SHARE/.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `SHARE/.SYSOVL` | 1620 | 0xEFA0 | 核サービス用オーバーレイ（PCG ライタ等） |
| `SHARE/.TSCMOVL` | 20992 | 0x0000 | TSCM オーバーレイ原始手続き群 |

## shell.d88

TMSH 標準シェルを中心に、TSCM／TSCMSH、フィルター系、外来形式モジュール等を収めた FS2 起動盤です。まず試す1枚として使えます。

- 形式：FS2／ファイル数：69／空き：0 レコード（0 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CPMMOD` | 3822 | 0xD000 | CP/M 外来形式モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FATMOD` | 3951 | 0xD000 | DOS-FAT16 外来形式主モジュール |
| `.FATUTL` | 2606 | 0xD000 | DOS-FAT16 ユーティリティ・オーバーレイ |
| `.FS1MOD` | 2292 | 0xD000 | FS1 主モジュール |
| `.FS1WRT` | 3458 | 0xD000 | FS1 書込みモジュール |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.INIT` | 1514 | 0x4000 | 外部 init（起動スクリプト INITRC の実行と初期シェル選択） |
| `.MNXCMT` | 3940 | 0xD000 | minix-fs 確定オーバーレイ |
| `.MNXDEL` | 2895 | 0xD000 | minix-fs 削除オーバーレイ |
| `.MNXFMT` | 2375 | 0xD000 | minix-fs 整形オーバーレイ |
| `.MNXMKL` | 3239 | 0xD000 | minix-fs 作成・リンクオーバーレイ |
| `.MNXMOD` | 3954 | 0xD000 | minix-fs 外来形式主モジュール |
| `.MNXRB` | 3327 | 0xD000 | minix-fs 改名・再構築オーバーレイ |
| `.MNXUTL` | 2903 | 0xD000 | minix-fs 列挙オーバーレイ |
| `.MNXWRT` | 2828 | 0xD000 | minix-fs 書込みオーバーレイ |
| `.PMOVL` | 1229 | 0xF700 | システム用モジュール（ドット名） |
| `.SCHOVL` | 378 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SEROVL` | 184 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SHBODY` | 9757 | 0x0000 | TSCMSH シェル本体（Scheme スクリプト） |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.SOSMOD` | 3961 | 0xD000 | S-OS／Hu-BASIC 外来形式主モジュール |
| `.SOSUTL` | 2454 | 0xD000 | S-OS／Hu-BASIC ユーティリティ・オーバーレイ |
| `.SYSOVL` | 1620 | 0xEFA0 | 核サービス用オーバーレイ（PCG ライタ等） |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `ETC/INITRC` | 232 | 0x0000 | 起動スクリプト（常駐読み込み・初期シェル指定） |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/AWK` | 12970 | 0x4000 | TinyAWK（小さい AWK）（[個別文書](programs/awk.md)） |
| `BIN/CAT` | 1075 | 0x4000 | テキストファイル表示（[個別文書](programs/pager.md)） |
| `BIN/CPMGST` | 1044 | 0x0100 | CPMWRAP 検証用 CP/M ゲスト |
| `BIN/CPMWRAP` | 10397 | 0x4000 | TapeOS用CP/Mラッパー（互換レイヤ＋ローダー）（[個別文書](programs/cpmwrap.md)） |
| `BIN/FSUTIL` | 6676 | 0x4000 | FS2 ディレクトリ／リンク操作（[個別文書](programs/fsutil.md)） |
| `BIN/GREP` | 2972 | 0x4000 | テキスト検索（[個別文書](programs/grep.md)） |
| `BIN/IME` | 4157 | 0x4000 | ローマ字→半角カタカナ入力（[個別文書](programs/ime.md)） |
| `BIN/LESS` | 2257 | 0x4000 | テキストファイル表示（[個別文書](programs/pager.md)） |
| `BIN/MKTAPE` | 3360 | 0x4000 | 起動可能テープの作成（[個別文書](programs/mktape.md)） |
| `BIN/MKTOSD` | 3542 | 0x4000 | 起動可能FDの作成（[個別文書](programs/mktosd.md)） |
| `BIN/MORE` | 1770 | 0x4000 | テキストファイル表示（[個別文書](programs/pager.md)） |
| `BIN/RESCTL` | 4405 | 0x4000 | リソース管理（標準シェル i／n／z の外部コマンド版）（[個別文書](programs/resctl.md)） |
| `BIN/RMM` | 3016 | 0x4000 | 常駐モジュール基盤と BLINK／KEYMON（[個別文書](programs/rmm.md)） |
| `BIN/SED` | 5370 | 0x4000 | ストリームエディタ（[個別文書](programs/sed.md)） |
| `BIN/SORT` | 3751 | 0x4000 | 行の並べ替え（[個別文書](programs/sort.md)） |
| `BIN/SOSCRN` | 2042 | 0x4000 | S-OS画面・キーコールのTOS実装（[個別文書](programs/soscrn.md)） |
| `BIN/SOSFIL` | 3428 | 0x4000 | S-OSファイルコールのTOS実装（[個別文書](programs/sosfil.md)） |
| `BIN/SOSWRAP` | 4378 | 0x4000 | TapeOS用S-OSラッパー（互換レイヤ＋ローダー）（[個別文書](programs/soswrap.md)） |
| `BIN/TAIL` | 2856 | 0x4000 | 末尾行・末尾バイトの表示（[個別文書](programs/tail.md)） |
| `BIN/TISH` | 6562 | 0x4000 | 小さいシェル（[個別文書](programs/tshell.md)） |
| `BIN/TSCM` | 15755 | 0x4000 | 単体版 Tiny Scheme（[個別文書](programs/tscm.md)） |
| `BIN/TSCMSH` | 15757 | 0x4000 | 拡張シェル（TSCMSH＋.SHBODY）（[個別文書](programs/tscmsh.md)） |
| `BIN/TVI` | 6881 | 0x4000 | 小さい vi 風スクリーンエディタ（[個別文書](programs/tvi.md)） |
| `BIN/WIDTH` | 350 | 0x4000 | テキスト桁数の切替（40／80）（[個別文書](programs/width.md)） |
| `GWDRV` | 5156 | 0x9000 | GRAM 窓ドライバ（プール席モジュール） |

### 共有モジュール・データ（/SHARE）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SHARE/.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `SHARE/.SCMCORE` | 12072 | 0x9000 | Scheme エンジン ABI（SCMCORE） |
| `SHARE/.SCMCORE2` | 2004 | 0xC800 | SCMCORE 数値塔モジュール |
| `SHARE/.TSCMOVL` | 20992 | 0x0000 | TSCM オーバーレイ原始手続き群 |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `FILER.SCM` | 7064 | 0x0000 | FILER 本体（Scheme スクリプト、TSCM 上で実行） |
| `OBASE.SCM` | 9233 | 0x0000 | OBASE 本体（Scheme スクリプト、TSCM 上で実行） |
| `OBBLOB.SCM` | 566 | 0x0000 | サンプル／付随ファイル |
| `OBBROW.SCM` | 546 | 0x0000 | サンプル／付随ファイル |
| `OBIMP.SCM` | 412 | 0x0000 | サンプル／付随ファイル |
| `OBMEMO.SCM` | 1396 | 0x0000 | サンプル／付随ファイル |
| `OBSQL.SCM` | 790 | 0x0000 | サンプル／付随ファイル |

## smallc.d88

SCC／SCI とサンプル、Scheme フロントエンド一式を収めた起動盤です。

- 形式：FS0／ファイル数：51／空き：273 レコード（69888 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SCCOBJ` | 1543 | 0xB2C0 | システム用モジュール（ドット名） |
| `.SCCOVL` | 5754 | 0xB2C0 | システム用モジュール（ドット名） |
| `.SCIOVL` | 1787 | 0xC800 | SCI 対話モード／Scheme フロントエンド用オーバーレイ |
| `.SCIOVL2` | 1790 | 0xC800 | SCI 対話モード／Scheme フロントエンド用オーバーレイ |
| `.SCIOVL3` | 1784 | 0xC800 | SCI 対話モード／Scheme フロントエンド用オーバーレイ |
| `.SCIOVL4` | 1692 | 0xC800 | SCI 対話モード／Scheme フロントエンド用オーバーレイ |
| `.SCIOVL5` | 758 | 0xD000 | SCI 対話モード／Scheme フロントエンド用オーバーレイ |
| `.SCIOVL6` | 5493 | 0xB280 | SCI 対話モード／Scheme フロントエンド用オーバーレイ |
| `.SCMCOLD` | 1584 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SCMCORE` | 12072 | 0x9000 | Scheme エンジン ABI（SCMCORE） |
| `.SCMCORE2` | 2004 | 0xC800 | SCMCORE 数値塔モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `HOOKSV` | 3962 | 0x4000 | フック管理者（KEYIN／CONOUT チェーン＋GETLIN 単一所有）と実証（[個別文書](programs/hooksv.md)） |
| `SCC` | 14372 | 0x4000 | SmallC コンパイラ |
| `SCI` | 14421 | 0x4000 | SmallC インタープリタ |
| `USE` | 4819 | 0x4000 | ドライバの組み込み／切り離し（[個別文書](programs/use.md)） |

### ライブラリ（/LIB）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SCCLIB.A` | 23722 | 0x0000 | オブジェクト・アーカイブ（ライブラリ） |
| `SCCRT.OBJ` | 16926 | 0x0000 | 収録ファイル |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `ALGO.C` | 10040 | 0x0000 | サンプル／付随ファイル |
| `ALGOSAM2.C` | 3135 | 0x0000 | サンプル／付随ファイル |
| `ALGOSAM3.C` | 3625 | 0x0000 | サンプル／付随ファイル |
| `ALGOSAMP.C` | 2864 | 0x0000 | サンプル／付随ファイル |
| `CALC.C` | 2900 | 0x8000 | 表計算（[個別文書](programs/calc.md)） のサンプル／付随ファイル |
| `FE0.SCM` | 1174 | 0x0000 | サンプル／付随ファイル |
| `FE1.SCM` | 6643 | 0x0000 | サンプル／付随ファイル |
| `FEA.SCM` | 127 | 0x0000 | サンプル／付随ファイル |
| `FEB.SCM` | 162 | 0x0000 | サンプル／付随ファイル |
| `FEDRV.SCM` | 1366 | 0x0000 | サンプル／付随ファイル |
| `FIB.C` | 654 | 0x8000 | フィボナッチ数列サンプル（YAHBI） のサンプル／付随ファイル |
| `FIO.C` | 2251 | 0x8000 | サンプル／付随ファイル |
| `GAME.C` | 865 | 0x8000 | サンプル／付随ファイル |
| `LIT.C` | 1468 | 0x8000 | サンプル／付随ファイル |
| `SAMPLE.C` | 5664 | 0x0000 | CALC サンプルシート のサンプル／付随ファイル |
| `SCAT.C` | 2108 | 0x0000 | サンプル／付随ファイル |
| `SCCSELF1.C` | 4312 | 0x0000 | サンプル／付随ファイル |
| `SCCSELF2.C` | 4690 | 0x0000 | サンプル／付随ファイル |
| `SCCSELF3.C` | 4561 | 0x0000 | サンプル／付随ファイル |
| `SCCSELF4.C` | 5107 | 0x0000 | サンプル／付随ファイル |
| `SCCSELF5.C` | 5163 | 0x0000 | サンプル／付随ファイル |
| `SCDRV.C` | 786 | 0x8000 | サンプル／付随ファイル |
| `SCM.C` | 3101 | 0x8000 | サンプル／付随ファイル |
| `SGREP.C` | 5013 | 0x0000 | サンプル／付随ファイル |
| `SIG.C` | 981 | 0x8000 | サンプル／付随ファイル |
| `STRUCT.C` | 1855 | 0x8000 | サンプル／付随ファイル |
| `SWC.C` | 4600 | 0x0000 | サンプル／付随ファイル |

## tash.d88

Tiny ash（POSIX sh サブセット）とオーバーレイ、HELLO.SH サンプルを収めた起動盤です。

- 形式：FS2／ファイル数：19／空き：669 レコード（171264 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `BIN/ECHO` | 247 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `BIN/FALSE` | 138 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `BIN/TASH` | 76032 | 0x4000 | Tiny ash（POSIX sh サブセット） |
| `BIN/TRUE` | 136 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `DDHELLO` | 411 | 0xBC00 | dd-mmap 実行サンプル（TOSR） |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `HELLO.SH` | 380 | 0x0000 | サンプル／付随ファイル |

## tclas.d88

TCOBOL／TFORT／TPASCAL と HELLO サンプルを収めた起動盤です。

- 形式：FS0／ファイル数：21／空き：631 レコード（161536 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `ECHO` | 247 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `FALSE` | 138 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `TCOBOL` | 29169 | 0x4000 | Tiny古典言語（[個別文書](programs/tclas.md)） |
| `TFORT` | 29995 | 0x4000 | Tiny古典言語（[個別文書](programs/tclas.md)） |
| `TPASCAL` | 31561 | 0x4000 | Tiny古典言語（[個別文書](programs/tclas.md)） |
| `TRUE` | 136 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `HELLO.COB` | 416 | 0x0000 | サンプル／付随ファイル |
| `HELLO.FOR` | 185 | 0x0000 | サンプル／付随ファイル |
| `HELLO.PAS` | 287 | 0x0000 | サンプル／付随ファイル |

## terl.d88

TERL（Tiny Erlang、プロセス／receive 中心）と HELLO.ERL サンプルを収めた起動盤です。

- 形式：FS0／ファイル数：24／空き：728 レコード（186368 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TE1.OVL` | 5481 | 0xC000 | 言語処理系のオーバーレイ |
| `.TE2.OVL` | 5232 | 0xC000 | 言語処理系のオーバーレイ |
| `.TE3.OVL` | 4483 | 0xC000 | 言語処理系のオーバーレイ |
| `.TE4.OVL` | 4358 | 0xC000 | 言語処理系のオーバーレイ |
| `.TE5.OVL` | 4863 | 0xC000 | 言語処理系のオーバーレイ |
| `.TE6.OVL` | 4869 | 0xC000 | 言語処理系のオーバーレイ |
| `.TE7.OVL` | 4495 | 0xC000 | 言語処理系のオーバーレイ |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `ECHO` | 247 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `FALSE` | 138 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `TERL` | 31624 | 0x4000 | Tiny Erlang（プロセス・パターンマッチ・receive）（[個別文書](programs/terl.md)） |
| `TRUE` | 136 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |

### データ

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `HELLO.ERL` | 938 | 0x0000 | 収録ファイル |

## tforth.d88

TFORTH と HELLO.FTH サンプルを収めた起動盤です。

- 形式：FS0／ファイル数：17／空き：841 レコード（215296 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `ECHO` | 247 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `FALSE` | 138 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `TFORTH` | 38281 | 0x4000 | Tiny Forth（スタック・コロン定義・制御構造）（[個別文書](programs/tforth.md)） |
| `TRUE` | 136 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |

### データ

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `HELLO.FTH` | 240 | 0x0000 | 収録ファイル |

## tgo.d88

TGO（Tiny Go、goroutine／channel 中心）と HELLO.GO サンプルを収めた起動盤です。

- 形式：FS0／ファイル数：28／空き：665 レコード（170240 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TG1.OVL` | 3537 | 0xC000 | 言語処理系のオーバーレイ |
| `.TG2.OVL` | 3813 | 0xC000 | 言語処理系のオーバーレイ |
| `.TG3.OVL` | 5418 | 0xC000 | 言語処理系のオーバーレイ |
| `.TG4.OVL` | 3521 | 0xC000 | 言語処理系のオーバーレイ |
| `.TG5.OVL` | 3087 | 0xC000 | 言語処理系のオーバーレイ |
| `.TG6.OVL` | 5812 | 0xC000 | 言語処理系のオーバーレイ |
| `.TG7.OVL` | 3550 | 0xC000 | 言語処理系のオーバーレイ |
| `.TG8.OVL` | 4727 | 0xC000 | 言語処理系のオーバーレイ |
| `.TG9.OVL` | 6010 | 0xC000 | 言語処理系のオーバーレイ |
| `.TGA.OVL` | 5607 | 0xC000 | 言語処理系のオーバーレイ |
| `.TGB.OVL` | 5455 | 0xC000 | 言語処理系のオーバーレイ |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `ECHO` | 247 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `FALSE` | 138 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `TGO` | 31486 | 0x4000 | Tiny Go（goroutine・channel・クロージャ）（[個別文書](programs/tgo.md)） |
| `TRUE` | 136 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |

### データ

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `HELLO.GO` | 409 | 0x0000 | 収録ファイル |

## thsp.d88

THSP と HELLO.HSP サンプルを収めた起動盤です。

- 形式：FS0／ファイル数：17／空き：839 レコード（214784 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `ECHO` | 247 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `FALSE` | 138 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `THSP` | 38863 | 0x4000 | Tiny HSP（repeat・goto/gosub・deffunc）（[個別文書](programs/thsp.md)） |
| `TRUE` | 136 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |

### データ

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `HELLO.HSP` | 231 | 0x0000 | 収録ファイル |

## tiad.d88

TIAD（パッド GUI 環境）と TUPL、サンプルアプリを収めた起動盤です。

- 形式：FS0／ファイル数：20／空き：735 レコード（188160 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `ECHO` | 247 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `FALSE` | 138 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `TIAD` | 38393 | 0x4000 | Tiny Intelligent Action Pad（テキストモードのパッドGUI）（[個別文書](programs/tiad.md)） |
| `TRUE` | 136 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `TUPL` | 21711 | 0x4000 | Tiny Update Propagation Language（スロット伝播、旧TIAD）（[個別文書](programs/tupl.md)） |

### データ

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SAMPLEPAD` | 168 | 0x0000 | TUPL サンプルパッド |
| `TIADAPP` | 1130 | 0x0000 | TIAD サンプルアプリ |

## tinybasic.d88

TBC／YAHBC／TBI とサンプル、.SCMCORE／.CFIO を収めた起動盤です。

- 形式：FS0／ファイル数：25／空き：782 レコード（200192 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SCMCOLD` | 1584 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SCMCORE` | 12072 | 0x9000 | Scheme エンジン ABI（SCMCORE） |
| `.SCMCORE2` | 2004 | 0xC800 | SCMCORE 数値塔モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TBIOVL` | 3316 | 0xC800 | TBI 対話基盤／Scheme フロントエンド用オーバーレイ |
| `.TBIOVL2` | 1086 | 0x7000 | TBI 対話基盤／Scheme フロントエンド用オーバーレイ |
| `.TBIOVL3` | 1692 | 0xC800 | TBI 対話基盤／Scheme フロントエンド用オーバーレイ |
| `.TBIOVL4` | 747 | 0xD800 | TBI 対話基盤／Scheme フロントエンド用オーバーレイ |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `TBC` | 10651 | 0x4000 | TinyBASIC コンパイラ |
| `TBI` | 10879 | 0x4000 | TinyBASIC インタープリタ |
| `YAHBC` | 10778 | 0x4000 | TinyBASIC コンパイラ（スクリプト形） |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `CALC.TB` | 2797 | 0x8000 | 表計算（[個別文書](programs/calc.md)） のサンプル／付随ファイル |
| `FE1.SCM` | 6643 | 0x0000 | サンプル／付随ファイル |
| `FEDRV.SCM` | 1366 | 0x0000 | サンプル／付随ファイル |
| `FIB.TB` | 809 | 0x8000 | フィボナッチ数列サンプル（YAHBI） のサンプル／付随ファイル |
| `FIO.TB` | 2711 | 0x8000 | サンプル／付随ファイル |
| `GAME.TB` | 1157 | 0x8000 | サンプル／付随ファイル |
| `SCDRV.TB` | 468 | 0x8000 | サンプル／付随ファイル |
| `SCM.TB` | 2095 | 0x8000 | サンプル／付随ファイル |

## tjulia.d88

TJULIA と HELLO.JL サンプルを収めた起動盤です。

- 形式：FS2／ファイル数：18／空き：486 レコード（124416 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `BIN/ECHO` | 247 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `BIN/FALSE` | 138 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `BIN/TJULIA` | 123136 | 0x4000 | Tiny Julia（多重ディスパッチ・構造体・内包表記）（[個別文書](programs/tjulia.md)） |
| `BIN/TRUE` | 136 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |

### データ

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `HELLO.JL` | 524 | 0x0000 | 収録ファイル |

## tlua.d88

TLUA と HELLO.LUA サンプルを収めた起動盤です。

- 形式：FS2／ファイル数：18／空き：704 レコード（180224 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `BIN/ECHO` | 247 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `BIN/FALSE` | 138 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `BIN/TLUA` | 67584 | 0x4000 | Tiny Lua（テーブル・第一級関数・多値返却）（[個別文書](programs/tlua.md)） |
| `BIN/TRUE` | 136 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |

### データ

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `HELLO.LUA` | 406 | 0x0000 | 収録ファイル |

## tlucid.d88

TLUCID（Tiny Lucid、時系列ストリーム／fby・asa・upon・wvr 中心）と HELLO.LUC サンプルを収めた起動盤です。

- 形式：FS0／ファイル数：17／空き：832 レコード（212992 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `ECHO` | 247 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `FALSE` | 138 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `TLUCID` | 40025 | 0x4000 | Tiny Lucid（時系列ストリーム・fby・asa／upon／wvr）（[個別文書](programs/tlucid.md)） |
| `TRUE` | 136 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |

### データ

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `HELLO.LUC` | 742 | 0x0000 | 収録ファイル |

## tools.d88

FS2 標準ディレクトリ配置のデータ盤です。単体では起動しません。起動盤で立ち上げてから FD0: へ交換し、PATH 経由で使います。詳細は tools-disk.md を参照してください。

- 形式：FS2／ファイル数：53／空き：3 レコード（768 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `ETC/INITRC` | 232 | 0x0000 | 起動スクリプト（常駐読み込み・初期シェル指定） |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/AWK` | 12970 | 0x4000 | TinyAWK（小さい AWK）（[個別文書](programs/awk.md)） |
| `BIN/CAT` | 1075 | 0x4000 | テキストファイル表示（[個別文書](programs/pager.md)） |
| `BIN/COPY` | 9795 | 0x4000 | ファイルコピー／ディスク丸ごとコピー（[個別文書](programs/copy.md)） |
| `BIN/DEL` | 3898 | 0x4000 | ファイルの削除（[個別文書](programs/del.md)） |
| `BIN/DIFF` | 8033 | 0x4000 | 差分作成と適用（unified diff）（[個別文書](programs/diffpatch.md)） |
| `BIN/DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `BIN/FSUTIL` | 6676 | 0x4000 | FS2 ディレクトリ／リンク操作（[個別文書](programs/fsutil.md)） |
| `BIN/GREP` | 2972 | 0x4000 | テキスト検索（[個別文書](programs/grep.md)） |
| `BIN/HEAD` | 2716 | 0x4000 | 先頭行・先頭バイトの表示（[個別文書](programs/head.md)） |
| `BIN/LESS` | 2257 | 0x4000 | テキストファイル表示（[個別文書](programs/pager.md)） |
| `BIN/MT` | 2454 | 0x4000 | テープ操作（mt 相当）（[個別文書](programs/mt.md)） |
| `BIN/PATCH` | 7560 | 0x4000 | 差分作成と適用（unified diff）（[個別文書](programs/diffpatch.md)） |
| `BIN/RCS` | 7347 | 0x4000 | 単一ファイルの版管理（ci/co/log）（[個別文書](programs/rcs.md)） |
| `BIN/REN` | 11502 | 0x4000 | ファイル名変更（[個別文書](programs/ren.md)） |
| `BIN/SAR` | 7528 | 0x4000 | オブジェクトアーカイブ（Small AR、TOSAR 1）（[個別文書](programs/sar.md)） |
| `BIN/SED` | 5370 | 0x4000 | ストリームエディタ（[個別文書](programs/sed.md)） |
| `BIN/SORT` | 3751 | 0x4000 | 行の並べ替え（[個別文書](programs/sort.md)） |
| `BIN/SOSGST` | 207 | 0x8000 | SOSWRAP 検証用 S-OS ゲスト |
| `BIN/SOSTST` | 36 | 0x8000 | SOSFIL 検証対象サンプル |
| `BIN/TAIL` | 2856 | 0x4000 | 末尾行・末尾バイトの表示（[個別文書](programs/tail.md)） |
| `BIN/TISH` | 6562 | 0x4000 | 小さいシェル（[個別文書](programs/tshell.md)） |
| `BIN/TLINK` | 9908 | 0x4000 | 機上リンカー（TOSOBJ 1／TOSAR 1 アーカイブ）（[個別文書](programs/tlink.md)） |
| `BIN/TOUCH` | 3793 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `BIN/TSCM` | 15755 | 0x4000 | 単体版 Tiny Scheme（[個別文書](programs/tscm.md)） |
| `BIN/USE` | 4819 | 0x4000 | ドライバの組み込み／切り離し（[個別文書](programs/use.md)） |
| `BIN/WC` | 2260 | 0x4000 | 行数・文字数・バイト数カウント（[個別文書](programs/wc.md)） |

### ライブラリ（/LIB）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `LIB/CLIB.A` | 56842 | 0x0000 | CC 基本ライブラリ・アーカイブ |
| `LIB/CTYPE.H` | 676 | 0x0000 | C ヘッダファイル |
| `LIB/ERRNO.H` | 790 | 0x0000 | C ヘッダファイル |
| `LIB/FCNTL.H` | 891 | 0x0000 | C ヘッダファイル |
| `LIB/MATH.H` | 2062 | 0x0000 | C ヘッダファイル |
| `LIB/SCHEME.H` | 2608 | 0x0000 | C ヘッダファイル |
| `LIB/SCMLIB.H` | 3384 | 0x0000 | C ヘッダファイル |
| `LIB/STDIO.H` | 6141 | 0x0000 | C ヘッダファイル |
| `LIB/STDLIB.H` | 5221 | 0x0000 | C ヘッダファイル |
| `LIB/STRING.H` | 1522 | 0x0000 | C ヘッダファイル |
| `LIB/UNISTD.H` | 2022 | 0x0000 | C ヘッダファイル |

### 共有モジュール・データ（/SHARE）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SHARE/.CFAUOVL` | 262 | 0xC800 | CFIO の /DEV/AUX 音声ストリーム・オーバーレイ |
| `SHARE/.CFDDOVL` | 1866 | 0xC800 | CFIO の dd: ストリーム・オーバーレイ |
| `SHARE/.CFHDOVL` | 776 | 0xC800 | CFIO の HD 系ストリーム・オーバーレイ |
| `SHARE/.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `SHARE/.CFLOOVL` | 584 | 0xC800 | CFIO の LO0: ループデバイス・オーバーレイ |
| `SHARE/.CFPIOVL` | 996 | 0xC800 | CFIO の /DEV/PIPE 名前付きパイプ・オーバーレイ |
| `SHARE/.CFT1OVL` | 1158 | 0xC800 | CFIO のテープ系ストリーム・オーバーレイ |
| `SHARE/.TSCMOVL` | 20992 | 0x0000 | TSCM オーバーレイ原始手続き群 |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `FILER.SCM` | 7064 | 0x0000 | FILER 本体（Scheme スクリプト、TSCM 上で実行） |

## tos.d88

root 盤の TOS 版です。INIT なし・常駐は明示ロードで、標準常駐 GTLEDIT／RMM／BLINK／MON と標準外部コマンド PWD／CWD／CD／DIR／COPY／DEL／REN／NEWFILE／MKDIR／DELDIR と FS1 モジュール .FS1MOD／.FS1UTL を収めた FS1（TOSD＋階層1段階）起動盤です。詳細は tos-disk.md を参照してください。

- 形式：FS1／ファイル数：38／空き：456 レコード（116736 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS1MOD` | 2292 | 0xD000 | FS1 主モジュール |
| `.FS1UTL` | 3612 | 0xD000 | FS1 ユーティリティ・モジュール |
| `.FS1WRT` | 3458 | 0xD000 | FS1 書込みモジュール |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SEROVL` | 184 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `GTLEDIT` | 352 | 0xE180 | 行内編集エンジン（明示ロード用、ドット無し） |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BLINK` | 3054 | 0x4000 | カーソル点滅の常駐モジュール（RMM 上） |
| `CD` | 6423 | 0x4000 | カレントディレクトリ変更（[個別文書](programs/cwd.md)） |
| `COPY` | 9795 | 0x4000 | ファイルコピー／ディスク丸ごとコピー（[個別文書](programs/copy.md)） |
| `CWD` | 6423 | 0x4000 | カレントディレクトリ変更（[個別文書](programs/cwd.md)） |
| `DEL` | 3898 | 0x4000 | ファイルの削除（[個別文書](programs/del.md)） |
| `DELDIR` | 6431 | 0x4000 | 空ディレクトリ削除（[個別文書](programs/deldir.md)） |
| `DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `FCOPY` | 12107 | 0x4000 | 外来形式⇔TOSD のファイル複写（[個別文書](programs/fcopy.md)） |
| `FDIR` | 10274 | 0x4000 | 外来形式ディスクの一覧（[個別文書](programs/fdir.md)） |
| `FNEW` | 9003 | 0x4000 | 外来ディスクの新規フォーマット（[個別文書](programs/fnew.md)） |
| `FSUTIL` | 6676 | 0x4000 | FS2 ディレクトリ／リンク操作（[個別文書](programs/fsutil.md)） |
| `GRAMSV` | 495 | 0x9000 | GRAM リソース管理層（プール席モジュール） |
| `GWDRV` | 5156 | 0x9000 | GRAM 窓ドライバ（プール席モジュール） |
| `MKDIR` | 6421 | 0x4000 | ディレクトリ作成（[個別文書](programs/mkdir.md)） |
| `MKTAPE` | 3360 | 0x4000 | 起動可能テープの作成（[個別文書](programs/mktape.md)） |
| `MKTOSD` | 3542 | 0x4000 | 起動可能FDの作成（[個別文書](programs/mktosd.md)） |
| `MON` | 7034 | 0x4000 | 単独機械語モニタ（標準シェル E／M の分離先、逆アセンブル付き）（[個別文書](programs/mon.md)） |
| `NEWFILE` | 3152 | 0x4000 | サイズ0ファイルの作成（[個別文書](programs/newfile.md)） |
| `PWD` | 6442 | 0x4000 | カレントディレクトリ表示（[個別文書](programs/pwd.md)） |
| `RDGTST` | 275 | 0x4000 | GRAM 合成 RAMDISK の実証（[個別文書](programs/rdgtst.md)） |
| `REBUILD` | 3006 | 0x4000 | 空き目次の再構築（[個別文書](programs/rebuild.md)） |
| `REN` | 11502 | 0x4000 | ファイル名変更（[個別文書](programs/ren.md)） |
| `RMM` | 3016 | 0x4000 | 常駐モジュール基盤と BLINK／KEYMON（[個別文書](programs/rmm.md)） |
| `TVI` | 6881 | 0x4000 | 小さい vi 風スクリーンエディタ（[個別文書](programs/tvi.md)） |
| `USE` | 4819 | 0x4000 | ドライバの組み込み／切り離し（[個別文書](programs/use.md)） |

## toz.d88

TOZ（Tiny Oz、データフロー変数／thread／ポート・ストリーム中心）と HELLO.OZ サンプルを収めた起動盤です。

- 形式：FS0／ファイル数：26／空き：727 レコード（186112 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TO1.OVL` | 4029 | 0xC000 | 言語処理系のオーバーレイ |
| `.TO2.OVL` | 3458 | 0xC000 | 言語処理系のオーバーレイ |
| `.TO3.OVL` | 4690 | 0xC000 | 言語処理系のオーバーレイ |
| `.TO4.OVL` | 3781 | 0xC000 | 言語処理系のオーバーレイ |
| `.TO5.OVL` | 3130 | 0xC000 | 言語処理系のオーバーレイ |
| `.TO6.OVL` | 3849 | 0xC000 | 言語処理系のオーバーレイ |
| `.TO7.OVL` | 2417 | 0xC000 | 言語処理系のオーバーレイ |
| `.TO8.OVL` | 3138 | 0xC000 | 言語処理系のオーバーレイ |
| `.TO9.OVL` | 4281 | 0xC000 | 言語処理系のオーバーレイ |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `ECHO` | 247 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `FALSE` | 138 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `TOZ` | 32569 | 0x4000 | Tiny Oz（データフロー変数・thread・ポート／ストリーム）（[個別文書](programs/toz.md)） |
| `TRUE` | 136 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |

### データ

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `HELLO.OZ` | 964 | 0x0000 | 収録ファイル |

## tperl.d88

TPERL とオーバーレイ一式、サンプルを収めた起動盤です。

- 形式：FS2／ファイル数：15／空き：582 レコード（148992 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/TPERL` | 107520 | 0x4000 | Tiny Perl（正規表現・モジュール機構付き）（[個別文書](programs/tperl.md)） |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `GREET.PM` | 116 | 0x0000 | サンプル／付随ファイル |
| `HELLO.PL` | 237 | 0x0000 | サンプル／付随ファイル |

## tpjs.d88

TPJS と HELLO.JS サンプルを収めた起動盤です。

- 形式：FS0／ファイル数：17／空き：849 レコード（217344 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `ECHO` | 247 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `FALSE` | 138 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `TPJS` | 36079 | 0x4000 | Tiny PocketJS（関数・配列・console.log）（[個別文書](programs/tpjs.md)） |
| `TRUE` | 136 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `HELLO.JS` | 294 | 0x0000 | サンプル／付随ファイル |

## tprolog.d88

TPROLOG と FAMILY.PRO サンプルを収めた起動盤です。

- 形式：FS2／ファイル数：18／空き：693 レコード（177408 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `BIN/ECHO` | 247 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `BIN/FALSE` | 138 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `BIN/TPROLOG` | 70400 | 0x4000 | Tiny Prolog（単一化・バックトラッキング・カット）（[個別文書](programs/tprolog.md)） |
| `BIN/TRUE` | 136 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `FAMILY.PRO` | 502 | 0x0000 | サンプル／付随ファイル |

## tpython.d88

TPYTHON と HELLO.PY サンプルを収めた起動盤です。

- 形式：FS0／ファイル数：17／空き：848 レコード（217088 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `ECHO` | 247 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `FALSE` | 138 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `TPYTHON` | 36538 | 0x4000 | Tiny Python（関数・リスト・インデントブロック）（[個別文書](programs/tpython.md)） |
| `TRUE` | 136 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `HELLO.PY` | 256 | 0x0000 | サンプル／付随ファイル |

## trust.d88

TRUST（Tiny Rust、所有権・借用／let mut／match／Option・Result 中心）と HELLO.RS サンプルを収めた起動盤です。

- 形式：FS0／ファイル数：28／空き：651 レコード（166656 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `.TR1.OVL` | 5922 | 0xC000 | 言語処理系のオーバーレイ |
| `.TR2.OVL` | 5322 | 0xC000 | 言語処理系のオーバーレイ |
| `.TR3.OVL` | 5672 | 0xC000 | 言語処理系のオーバーレイ |
| `.TR4.OVL` | 5094 | 0xC000 | 言語処理系のオーバーレイ |
| `.TR5.OVL` | 3805 | 0xC000 | 言語処理系のオーバーレイ |
| `.TR6.OVL` | 3510 | 0xC000 | 言語処理系のオーバーレイ |
| `.TR7.OVL` | 3927 | 0xC000 | 言語処理系のオーバーレイ |
| `.TR8.OVL` | 4266 | 0xC000 | 言語処理系のオーバーレイ |
| `.TR9.OVL` | 5088 | 0xC000 | 言語処理系のオーバーレイ |
| `.TRA.OVL` | 5117 | 0xC000 | 言語処理系のオーバーレイ |
| `.TRB.OVL` | 5233 | 0xC000 | 言語処理系のオーバーレイ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `DIR` | 7836 | 0x4000 | TOSD ディスクの一覧（[個別文書](programs/dir.md)） |
| `ECHO` | 247 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `FALSE` | 138 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `TRUE` | 136 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `TRUST` | 31486 | 0x4000 | Tiny Rust（所有権・借用・match・Option／Result）（[個別文書](programs/trust.md)） |

### データ

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `HELLO.RS` | 1590 | 0x0000 | 収録ファイル |

## uni.d88

全部入り3枚組の1枚目です。TSCMSH／TSCM／SCED、フィルター系、ファイル・メディア系、MDV、EDAS／NEWASM 等を収めています。詳細は uni-disk.md を参照してください。

- 形式：FS2／ファイル数：37／空き：40 レコード（10240 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.INIT` | 1514 | 0x4000 | 外部 init（起動スクリプト INITRC の実行と初期シェル選択） |
| `.SCHOVL` | 378 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SEROVL` | 184 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SHBODY` | 9757 | 0x0000 | TSCMSH シェル本体（Scheme スクリプト） |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.SYSOVL` | 1620 | 0xEFA0 | 核サービス用オーバーレイ（PCG ライタ等） |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `ETC/INITRC` | 232 | 0x0000 | 起動スクリプト（常駐読み込み・初期シェル指定） |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/AWK` | 12970 | 0x4000 | TinyAWK（小さい AWK）（[個別文書](programs/awk.md)） |
| `BIN/FCOPY` | 12107 | 0x4000 | 外来形式⇔TOSD のファイル複写（[個別文書](programs/fcopy.md)） |
| `BIN/FDIR` | 10274 | 0x4000 | 外来形式ディスクの一覧（[個別文書](programs/fdir.md)） |
| `BIN/GREP` | 2972 | 0x4000 | テキスト検索（[個別文書](programs/grep.md)） |
| `BIN/HEAD` | 2716 | 0x4000 | 先頭行・先頭バイトの表示（[個別文書](programs/head.md)） |
| `BIN/MDV` | 10230 | 0x4000 | Markdown ビューワー（[個別文書](programs/mdv.md)） |
| `BIN/MKTOSD` | 3542 | 0x4000 | 起動可能FDの作成（[個別文書](programs/mktosd.md)） |
| `BIN/NEWASM` | 11225 | 0x4000 | アセンブラ単体（[個別文書](programs/newasm.md)） |
| `BIN/REN` | 11502 | 0x4000 | ファイル名変更（[個別文書](programs/ren.md)） |
| `BIN/SCED` | 9957 | 0x4000 | モーダル tiny-vim 風エディタ（[個別文書](programs/sced.md)） |
| `BIN/SED` | 5370 | 0x4000 | ストリームエディタ（[個別文書](programs/sed.md)） |
| `BIN/SORT` | 3751 | 0x4000 | 行の並べ替え（[個別文書](programs/sort.md)） |
| `BIN/TAIL` | 2856 | 0x4000 | 末尾行・末尾バイトの表示（[個別文書](programs/tail.md)） |
| `BIN/TSCM` | 15755 | 0x4000 | 単体版 Tiny Scheme（[個別文書](programs/tscm.md)） |
| `BIN/TSCMSH` | 15757 | 0x4000 | 拡張シェル（TSCMSH＋.SHBODY）（[個別文書](programs/tscmsh.md)） |

### 共有モジュール・データ（/SHARE）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SHARE/.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `SHARE/.MDVOVL` | 2865 | 0x8000 | MDV 漢字描画オーバーレイ |
| `SHARE/.MISAKI8` | 63184 | 0x0000 | 美咲フォント由来の漢字グリフ |
| `SHARE/.SCMCORE` | 12072 | 0x9000 | Scheme エンジン ABI（SCMCORE） |
| `SHARE/.TSCMOVL` | 20992 | 0x0000 | TSCM オーバーレイ原始手続き群 |

## uni2.d88

全部入り3枚組の2枚目です。SCC／SCI、TBC／TBI、YAHBI、CALC、MCED、KSCED、ラッパー群、テープ音声等を収めています。

- 形式：FS2／ファイル数：47／空き：7 レコード（1792 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FS1MOD` | 2292 | 0xD000 | FS1 主モジュール |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.SCHOVL` | 378 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SEROVL` | 184 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.SYSOVL` | 1620 | 0xEFA0 | 核サービス用オーバーレイ（PCG ライタ等） |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/CALC` | 12366 | 0x4000 | 表計算（[個別文書](programs/calc.md)） |
| `BIN/KSCED` | 10239 | 0x4000 | 漢字表示対応 SCED（[個別文書](programs/ksced.md)） |
| `BIN/MCED` | 10238 | 0x4000 | モードレス Emacs 風エディタ（[個別文書](programs/mced.md)） |
| `BIN/MT` | 2454 | 0x4000 | テープ操作（mt 相当）（[個別文書](programs/mt.md)） |
| `BIN/PIPE` | 1284 | 0x4000 | 名前付きパイプ管理（/DEV/PIPE/<署名><順>）（[個別文書](programs/pipe.md)） |
| `BIN/SCC` | 14372 | 0x4000 | SmallC コンパイラ |
| `BIN/SCI` | 14421 | 0x4000 | SmallC インタープリタ |
| `BIN/TBC` | 10651 | 0x4000 | TinyBASIC コンパイラ |
| `BIN/TBI` | 10879 | 0x4000 | TinyBASIC インタープリタ |
| `BIN/TSCM` | 15755 | 0x4000 | 単体版 Tiny Scheme（[個別文書](programs/tscm.md)） |
| `BIN/WAVTAPE` | 5259 | 0x4000 | テープ音声と WAV の往復（/DEV/AUX）（[個別文書](programs/wavtape.md)） |
| `BIN/YAHBI` | 20144 | 0x4000 | Hu-BASIC 互換インタープリタ（[個別文書](programs/yahbi.md)） |

### 共有モジュール・データ（/SHARE）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SHARE/.CFAUOVL` | 262 | 0xC800 | CFIO の /DEV/AUX 音声ストリーム・オーバーレイ |
| `SHARE/.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `SHARE/.CFPIOVL` | 996 | 0xC800 | CFIO の /DEV/PIPE 名前付きパイプ・オーバーレイ |
| `SHARE/.CFPTOVL` | 602 | 0xC800 | CFIO の /DEV/PTY 擬似端末オーバーレイ |
| `SHARE/.CFSEOVL` | 286 | 0xC800 | CFIO の /DEV/SE シリアル・オーバーレイ |
| `SHARE/.EXCALC` | 1534 | 0x0000 | CALC 拡張オーバーレイ（[個別文書](programs/excalc.md)） |
| `SHARE/.EXCSFX` | 1533 | 0x0000 | CALC 副作用系特殊形式モジュール |
| `SHARE/.KJDICT` | 43149 | 0x0000 | SKK かな漢字変換辞書 |
| `SHARE/.KJOVL` | 7399 | 0x8000 | KSCED 漢字表示・SKK 変換オーバーレイ |
| `SHARE/.SCCOBJ` | 1543 | 0xB2C0 | システム用モジュール（ドット名） |
| `SHARE/.SCCOVL` | 5754 | 0xB2C0 | システム用モジュール（ドット名） |
| `SHARE/.SCIOVL` | 1787 | 0xC800 | SCI 対話モード／Scheme フロントエンド用オーバーレイ |
| `SHARE/.SCIOVL2` | 1790 | 0xC800 | SCI 対話モード／Scheme フロントエンド用オーバーレイ |
| `SHARE/.SCIOVL3` | 1784 | 0xC800 | SCI 対話モード／Scheme フロントエンド用オーバーレイ |
| `SHARE/.SCIOVL6` | 5493 | 0xB280 | SCI 対話モード／Scheme フロントエンド用オーバーレイ |
| `SHARE/.SCMCORE` | 12072 | 0x9000 | Scheme エンジン ABI（SCMCORE） |
| `SHARE/.TBIOVL` | 3316 | 0xC800 | TBI 対話基盤／Scheme フロントエンド用オーバーレイ |
| `SHARE/.TBIOVL2` | 1086 | 0x7000 | TBI 対話基盤／Scheme フロントエンド用オーバーレイ |
| `SHARE/.TSCMOVL` | 20992 | 0x0000 | TSCM オーバーレイ原始手続き群 |

### サンプル・文書・設定

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `FILER.SCM` | 7064 | 0x0000 | FILER 本体（Scheme スクリプト、TSCM 上で実行） |

## uni3.d88

全部入り3枚組の3枚目です。FS2 一式、TISH、開発・常駐ドライバ群、ゲーム等を収めています。

- 形式：FS2／ファイル数：71／空き：2 レコード（512 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.CPMMOD` | 3822 | 0xD000 | CP/M 外来形式モジュール |
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.EPOOL` | 3963 | 0xD000 | EMM プールドライバ（名前参照サービス含む） |
| `.FATMOD` | 3951 | 0xD000 | DOS-FAT16 外来形式主モジュール |
| `.FATUTL` | 2606 | 0xD000 | DOS-FAT16 ユーティリティ・オーバーレイ |
| `.FS1MOD` | 2292 | 0xD000 | FS1 主モジュール |
| `.FS1UTL` | 3612 | 0xD000 | FS1 ユーティリティ・モジュール |
| `.FS1WRT` | 3458 | 0xD000 | FS1 書込みモジュール |
| `.FS2MOD` | 2689 | 0xD000 | FS2 主モジュール |
| `.FS2UTL` | 3966 | 0xD000 | FS2 ユーティリティ・オーバーレイ |
| `.FS2WRT` | 3828 | 0xD000 | システム用モジュール（ドット名） |
| `.FSMVEN` | 1750 | 0xEFA0 | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.HISTMOD` | 678 | 0x9000 | コマンドライン履歴モジュール |
| `.MNXCMT` | 3940 | 0xD000 | minix-fs 確定オーバーレイ |
| `.MNXDEL` | 2895 | 0xD000 | minix-fs 削除オーバーレイ |
| `.MNXFMT` | 2375 | 0xD000 | minix-fs 整形オーバーレイ |
| `.MNXMKL` | 3239 | 0xD000 | minix-fs 作成・リンクオーバーレイ |
| `.MNXMOD` | 3954 | 0xD000 | minix-fs 外来形式主モジュール |
| `.MNXRB` | 3327 | 0xD000 | minix-fs 改名・再構築オーバーレイ |
| `.MNXUTL` | 2903 | 0xD000 | minix-fs 列挙オーバーレイ |
| `.MNXWRT` | 2828 | 0xD000 | minix-fs 書込みオーバーレイ |
| `.SCHOVL` | 378 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SEROVL` | 184 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SHELL` | 9394 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.SOSMOD` | 3961 | 0xD000 | S-OS／Hu-BASIC 外来形式主モジュール |
| `.SOSUTL` | 2454 | 0xD000 | S-OS／Hu-BASIC ユーティリティ・オーバーレイ |
| `.SYSOVL` | 1620 | 0xEFA0 | 核サービス用オーバーレイ（PCG ライタ等） |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |
| `PATHRUN` | 4093 | 0x4000 | PATH／LIBPATH 検索ローダー |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `BIN/BLINK` | 3054 | 0x4000 | カーソル点滅の常駐モジュール（RMM 上） |
| `BIN/CAL` | 1165 | 0x4000 | 日時・カレンダー（[個別文書](programs/datetime.md)） |
| `BIN/COBASE` | 20377 | 0x4000 | OUROBase 小さいデータベース C版（形式互換、2048バイト上限）（[個別文書](programs/cobase.md)） |
| `BIN/DATE` | 794 | 0x4000 | 日時・カレンダー（[個別文書](programs/datetime.md)） |
| `BIN/DIFF` | 8033 | 0x4000 | 差分作成と適用（unified diff）（[個別文書](programs/diffpatch.md)） |
| `BIN/DISASM` | 7124 | 0x4000 | 逆アセンブラ（[個別文書](programs/disasm.md)） |
| `BIN/EDAS` | 9208 | 0x4000 | 行エディタ＋アセンブラ（[個別文書](programs/edas.md)） |
| `BIN/FSUTIL` | 6676 | 0x4000 | FS2 ディレクトリ／リンク操作（[個別文書](programs/fsutil.md)） |
| `BIN/GRAMOFF` | 147 | 0x4000 | グラフィック面の表示切替（[個別文書](programs/gramon.md)） |
| `BIN/GRAMON` | 147 | 0x4000 | グラフィック面の表示切替（[個別文書](programs/gramon.md)） |
| `BIN/HDDRV` | 2583 | 0x4000 | SASI HDD ブロックドライバと実証（[個別文書](programs/hddrv.md)） |
| `BIN/HELP` | 1017 | 0x4000 | 詳細ヘルプ（[個別文書](programs/help.md)） |
| `BIN/HOOKSV` | 3962 | 0x4000 | フック管理者（KEYIN／CONOUT チェーン＋GETLIN 単一所有）と実証（[個別文書](programs/hooksv.md)） |
| `BIN/IME` | 4157 | 0x4000 | ローマ字→半角カタカナ入力（[個別文書](programs/ime.md)） |
| `BIN/JCON` | 9302 | 0x4000 | 日本語コンソールドライバ（全角2セル表示＋SKK変換）と実証（[個別文書](programs/jcon.md)） |
| `BIN/KANJI` | 975 | 0x4000 | 漢字表示（[個別文書](programs/kanji.md)） |
| `BIN/MKTAPE` | 3360 | 0x4000 | 起動可能テープの作成（[個別文書](programs/mktape.md)） |
| `BIN/MMLDRV` | 4598 | 0x4000 | MML音楽ドライバ（PSG 3チャンネル、CTC割込み／ポーリング）と実証（[個別文書](programs/mmldrv.md)） |
| `BIN/PATCH` | 7560 | 0x4000 | 差分作成と適用（unified diff）（[個別文書](programs/diffpatch.md)） |
| `BIN/PRT` | 2281 | 0x4000 | 印刷（[個別文書](programs/prt.md)） |
| `BIN/RAYDEMO` | 3707 | 0x4000 | bf16 レイトレーシング・デモと自己検証（原作第41話）（[個別文書](programs/raydemo.md)） |
| `BIN/RCS` | 7347 | 0x4000 | 単一ファイルの版管理（ci/co/log）（[個別文書](programs/rcs.md)） |
| `BIN/REBUILD` | 3006 | 0x4000 | 空き目次の再構築（[個別文書](programs/rebuild.md)） |
| `BIN/RESCTL` | 4405 | 0x4000 | リソース管理（標準シェル i／n／z の外部コマンド版）（[個別文書](programs/resctl.md)） |
| `BIN/RGCS` | 4845 | 0x4000 | PCG／外字エディタ（GAIJI8 作成・編集）（[個別文書](programs/rgcs.md)） |
| `BIN/RMM` | 3016 | 0x4000 | 常駐モジュール基盤と BLINK／KEYMON（[個別文書](programs/rmm.md)） |
| `BIN/SOSFIL` | 3428 | 0x4000 | S-OSファイルコールのTOS実装（[個別文書](programs/sosfil.md)） |
| `BIN/SOSWRAP` | 4378 | 0x4000 | TapeOS用S-OSラッパー（互換レイヤ＋ローダー）（[個別文書](programs/soswrap.md)） |
| `BIN/TIME` | 680 | 0x4000 | 日時・カレンダー（[個別文書](programs/datetime.md)） |
| `BIN/TISH` | 6562 | 0x4000 | 小さいシェル（[個別文書](programs/tshell.md)） |
| `BIN/TOUCH` | 3793 | 0x4000 | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） |
| `BIN/TVI` | 6881 | 0x4000 | 小さい vi 風スクリーンエディタ（[個別文書](programs/tvi.md)） |
| `BIN/WICS` | 8973 | 0x4000 | 整数インタープリタ互換サブセット（原作第14話）（[個別文書](programs/wics.md)） |
| `BIN/WICSC` | 9482 | 0x4000 | WICSコンパイラ互換サブセット（原作第14話）（[個別文書](programs/wicsc.md)） |
| `BIN/WIDTH` | 350 | 0x4000 | テキスト桁数の切替（40／80）（[個別文書](programs/width.md)） |
| `GRAMSV` | 495 | 0x9000 | GRAM リソース管理層（プール席モジュール） |
| `GWDRV` | 5156 | 0x9000 | GRAM 窓ドライバ（プール席モジュール） |

### 共有モジュール・データ（/SHARE）

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `SHARE/.CFIO` | 13312 | 0x9000 | 共通ファイル入出力モジュール |
| `SHARE/.EDIS` | 6341 | 0x9000 | EDAS 内蔵逆アセンブラ・モジュール |
| `SHARE/.SCMCORE` | 12072 | 0x9000 | Scheme エンジン ABI（SCMCORE） |
| `SHARE/.SCMCORE2` | 2004 | 0xC800 | SCMCORE 数値塔モジュール |

## yahbi.d88

起動すると標準シェルを経ずに Hu-BASIC 互換インタープリタ YAHBI のプロンプトへ入る単体パッケージです。

- 形式：FS0／ファイル数：11／空き：1000 レコード（256000 バイト）

### 起動・システム要素

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `.DBGOVL` | 1327 | 0xEFA0 | デバッグスタブ対話部オーバーレイ |
| `.GTLEDIT` | 352 | 0xE180 | 行内編集エンジン |
| `.SCMCOLD` | 1584 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SCMCORE` | 12072 | 0x9000 | Scheme エンジン ABI（SCMCORE） |
| `.SCMCORE2` | 2004 | 0xC800 | SCMCORE 数値塔モジュール |
| `.SEROVL` | 184 | 0xEFA0 | システム用モジュール（ドット名） |
| `.SHELL` | 9444 | 0x4000 | 標準シェル TMSH の CLI 前面 |
| `.TOSBODY` | 10384 | 0x2000 | TMSH 核（TapeOS Kernel）の TOSR イメージ |

### コマンド・プログラム

| パス | サイズ | ロード | 説明 |
|---|---:|---|---|
| `FIB` | 117 | 0x8000 | フィボナッチ数列サンプル（YAHBI） |
| `GUESS` | 372 | 0x8000 | 数当てゲーム・サンプル（YAHBI） |
| `YAHBI` | 20055 | 0x4000 | Hu-BASIC 互換インタープリタ（[個別文書](programs/yahbi.md)） |
