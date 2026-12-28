# SCC と CC の違い（SmallC とフル K&R C の比較）

TapeOS には C 系コンパイラが2系統あります。**SCC** は
SmallC のコンパイラ（対になるインタープリタが SCI）で、
**CC** はほぼフルセットの K&R C コンパイラです。
SCC は仕様追加を重ねて struct／union・typedef・マクロ・
`sizeof`・`signal` まで持つようになり、CC との境界が
見えにくくなっています。本書は両者を同じ物差しで並べ、
「どちらで書くか」を決めるための比較です。個別の仕様は
[SmallC 言語仕様](lang-smallc.md) と
[CC 言語仕様](lang-cc.md) が正本で、本書はその要約です。

## 一言で言うと

| | SCC（SmallC） | CC（フル K&R C） |
|---|---|---|
| 位置づけ | 小さく速く回す道具。対話（SCI）と一体 | ツール類を C で書き直すための本命の器 |
| 処理系の形 | コンパイラ SCC＋インタープリタ SCI（関数単位 JIT）。同じソースが両方で同じ結果 | コンパイラのみ。前処理は別コマンド CPP |
| 収録 | `smallc.d88` 1枚（SCC 本体 14,300B＋オーバーレイ） | `cc.d88`＋`cc2.d88`＋`cc3.d88`（常駐＋オーバーレイ13本、GRAM 作業バッファ） |
| 入力 | `.C` ソースを直接（プリプロセッサ内蔵） | CPP の前処理済みテキストのみ（生の `.C` は拒否） |
| 出力 | TOSR 直接（clib 埋め込み、再配置スタブ付き、0x8000 原点）または `.OBJ`（TOSOBJ、TLINK でリンク） | TOSOBJ 1個（`-S` でアセンブリテキストも）。TLINK で 0x4000 平坦像 |
| 生成物上限 | TOSR 12,992B まで | 像は 0x4000〜0xDFFF の範囲（分割コンパイル前提） |
| 最適化 | なし | `-O0`／`-O1`（既定）／`-Os`／`-O2` ピープホール |
| セルフビルド | SCCSELF（SmallC で書いた5段コンパイラ）。生成コードは現行呼び出し規約へ追随済み。自己固定点（下記） | 自分自身の翻訳単位を機上でコンパイルし、ホスト生成オブジェクトとバイト一致を確認済み |

## 言語仕様の対照

| 項目 | SCC | CC |
|---|---|---|
| 型 | `int`（16bit）／`char`（8bit 符号なし）／`void`／struct・union／typedef | 左に加え `long`（32bit）／`float`・`double`（IEEE 754 単精度）／`enum` |
| `unsigned`／`short`／`long` | 受理するが区別しない（全部16bit `int`） | 実際に区別する（`long` は32bit） |
| `const`／`volatile`／`register`／`auto` | 受理して強制しない | 同じ（最適化指示には使わない） |
| ポインタ | 1段のみ（`int **` 不可。`argv` は `int *` で受ける） | 多段可（`char **`、関数ポインタ、関数ポインタの配列・戻り値・引数） |
| 配列 | 1次元、サイズは定数 | 多次元可 |
| struct／union | ○（詰め込み配置、パディングなし。値引数・値戻り値・ビットフィールドは ×） | ○（ビットフィールド可。値引数は510バイトまで、値戻り値は静的バッファ経由） |
| 初期化子 | ×（代入文で入れる） | ○（大域初期化子、float リテラル含む） |
| 文 | if／while／do／for／break／continue／return | 左に加え `switch`／`case`／`goto`・ラベル |
| 関数定義 | ANSI 形式・K&R 形式・暗黙 int | 同じ＋可変長引数 `...` の宣言 |
| `static`／`extern` | ○（トップレベルのみ。ローカル static は ×） | ○（通常の意味） |
| コメント | `/* */` と `//` | `/* */`（`//` は CPP が除去） |
| 表の上限 | グローバル20／関数24／ローカル＋引数16／マクロ16（SCI 10）／識別子15文字 | シンボル320／型256／struct 40／マクロ96（CPP 側） |

## プリプロセッサの対照

| 項目 | SCC（内蔵） | CC（別コマンド CPP） |
|---|---|---|
| `#include` | `"…"` のみ、入れ子2段 | `"…"`／`<…>`、入れ子4段、`-I` 探索 |
| `#define` | オブジェクト形式＋関数形式（最大8引数、本体30Bまで） | オブジェクト形式＋関数形式（最大4引数、`#` 文字列化・`##` 連結可） |
| 条件 | `#ifdef`／`#ifndef`／`#else`／`#endif`（入れ子8段） | 左に加え `#if`／`#elif`（`defined()` 可） |
| その他 | `#undef` | `#undef`／`#error`／`#line`／`-D`・`-U` |
| 定義済みマクロ | `NULL` `EOF` `SIGINT` 等、`__TAPEOS__` `__SCC__`／`__SCI__` | `__CC__` `__CPP__` |

## ライブラリの対照

| 分野 | SCC（埋め込み clib／`SCCLIB.A`） | CC（`CLIB*.A` 群＋ヘッダ） |
|---|---|---|
| 形 | 使う関数だけが像に埋め込まれる（TOSR）。OBJ 経路では `SCCLIB.A` から引き込み | `CCRT.OBJ` 明示リンク＋アーカイブ引き込み（リンク順 `CLIB4.A`→`CLIB3.A`→`CLIB2.A`→`CLIB.A`、printf は `MATHLIB.A` も） |
| stdio | `printf`（`%d %u %c %s %%`、戻り値常に0）／`puts`／`putchar`／`getchar`（EOF なし）／`gets`／`fgets`／`fputs` | フルセット（`fprintf`／`sprintf`／`scanf` 系／`fseek` 系／`%f` 書式化まで） |
| ファイル | `.CFIO` 経由 `fopen` 系、同時オープン1本、TOSD／FS1 書込み2,048B 上限 | `.CFIO` 経由、同時オープン4本（`FOPEN_MAX`）。上限は同じ2,048B |
| 文字列・ctype | **無い**（容量のため空きセル。ソース内で小さく書く） | `string.h`／`ctype.h` 一式 |
| stdlib | 無い（`input()` 等の SmallC 流儀の組込み） | `malloc` 系／`atoi`・`itoa` 系／`qsort`／`exit`・`atexit`／`system`・`exec`（戻る形 `system2` も） |
| math | 無い | `math.h` 一式（`MATHLIB2.A`） |
| signal | `signal`／`raise`、SIGINT のみ（HOOKSV 必須。他信号は本体容量上限のため -1） | 非同期配送は SIGINT のみ。他信号は登録と raise、既定 raise は 128+sig で終了 |
| setjmp／time／locale／errno | 無い | ○（time は RTC 前提、locale は `"C"` のみ） |
| 低レベル I/O | 無い | `open`／`read`／`write`／`lseek` 等（`dup`／`pipe` は ENOSYS） |
| TapeOS 固有 | `peek`／`poke`／`rd`／`wr`／`fsave`／`fload`／`locate`／`cls`／`inkey`／`stick`／`vsync`、Scheme 呼び出し（整数のみ） | Scheme 呼び出し（整数＋統一 ABI＋scmlib ハンドル接口）、FEM |
| FEM（大容量領域） | OBJ 経路のみ（`SCCLIB.A` の `FEM.OBJ`、ハンドル1〜4、上限65,535B） | ○（ハンドル1〜8、`long` サイズ、上限65,536B） |

## 呼び出し規約と相互運用

2026-12-24 に SCC の呼び出し規約は CC と統一されました。
引数スロットは第1引数が最下位アドレスで源順に並び、
戻り値は HL、呼出側がスロットを片付けます。一致するのは
`int`／`char`／ポインタ引数のみで、CC の `long`／
`float`／構造体値・一般の可変長は SCC からは扱えません
（`printf` の `%f` は表示側だけ動きますが、SCC から
float 値を渡す手段はありません）。

そのため SCC の `.OBJ` モジュールから CC ライブラリが
使えます。入口は `SCCRT.OBJ` で、リンク順は
`SCCRT.OBJ モジュール.OBJ CLIB4.A CLIB3.A CLIB2.A CLIB.A MATHLIB.A SCCLIB.A`
（配置 0x4000 が標準）です。同名関数
（`printf`／`fopen`／`fread`／`signal` 等15件）は
この順序では CC 版が勝ちますが、`fopen` の戻り値と
`fread` の形は SCC 側も CC に合わせてあるため、
どちらが勝っても同じ意味で動きます。逆向き
（CC モジュールから SCC clib）は想定していません。
アセンブリとの相互呼出の規約は [abi.md](abi.md) を
参照してください。

## セルフビルドの対照

| | SCC | CC |
|---|---|---|
| 形 | SCCSELF1〜5（SmallC で書かれた5段コンパイラ、ソースは `smallc.d88` 収録） | CC 自身のソースを CPP→CC で機上コンパイル |
| 到達点 | 5段とも生成可。生成コードは現行 SCC／CC 呼び出し規約（引数1が最下位、単独引数もスタック、printf 個数レジスタなし）に追随済み（2026-12-25）。SCCSELF 生成の各段で自ソースを再生成すると前世代とバイト一致する自己固定点を確認済み。ただし SCC 本体とは生成方式（使用ライブラリだけを写す SCC に対し、固定970Bランタイム＋最小サブセット生成の SCCSELF）が違うため、SCC 生成物そのものとのバイト一致は成立しない（別コンパイラとして当然の差） | 翻訳単位ごとにホスト生成オブジェクトとバイト一致を確認済み |
| 対応範囲 | 最小サブセット（型は `int` のみ、struct／typedef／float なし） | フル言語（自分自身を書ける範囲） |
| 意味 | 「足りない機能はソースを直して自分で足す」教材・出発点 | ツール類を C で書き直していく器そのもの |

## 使い分け

- **SCC／SCI が向く場面**：小さな道具や実験を対話で
  試しながら作るとき。SCI の REPL で断片実行・関数
  差し替え・行編集ができ、同じソースがそのまま
  TOSR になります。1枚の盤で完結し、生成物も小さい
  ため、展示・教材・その場しのぎのユーティリティに
  向きます。
- **CC が向く場面**：`long`／`float`／多次元配列／
  関数ポインタ／`switch` が要るとき、標準ライブラリ
  一式（文字列・malloc・scanf・math）が要るとき、
  分割コンパイル＋TMAKE で大きなプログラムを育てる
  とき。TapeOS のツール類の C 化はこちらの受け持ちです。
- **混ぜる場面**：SCC で書いたモジュールに CC
  ライブラリの文字列・malloc・sprintf が要るときは、
  OBJ 出力＋`SCCRT.OBJ` 経由でリンクできます
  （上記「相互運用」）。ただし `long`／`float` を
  取る CC 関数は呼べません。

## 空きセル（意図的な非対称）

| 空きセル | 理由 |
|---|---|
| SCC の `enum`／`float`／`goto`／`switch` | 意図的空きセル。`#define` と if 連鎖で代替。SCI の関数単位 JIT との共通言語を保つため |
| SCC の文字列関数・ctype | SCC／SCI 本体が容量上限（表領域まで残り数バイト）のため追加不可。CC ライブラリ経由（SCCRT）では使える |
| SCC の同時オープン1本 | clib の作業領域1組分のみ。CC は4本 |
| SCCSELF 生成物と SCC 生成物のバイト一致 | 生成方式が違う別コンパイラのため成立しない。自己固定点（SCCSELF 生成段による自ソース再生成の一致）は確認済み（2026-12-25） |
| CC の対話モード（REPL） | 無い。対話は SCI の受け持ち |
| CC モジュールから SCC clib | 想定なし。同名衝突の解決は CC 版優先で固定 |

## 関連文書

- [SmallC 言語仕様（SCC／SCI）](lang-smallc.md)
- [CC 言語仕様（フル K&R C）](lang-cc.md)
- [ABI 一覧と対称性](abi.md)
- [セルフビルドキット](selfbuild-kits.md)
