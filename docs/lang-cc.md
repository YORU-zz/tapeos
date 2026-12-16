# CC 言語仕様（フル K&R C）

CC（`images/cc.d88` 収録、[programs/cc.md](programs/cc.md)）
がコンパイルする C 言語の仕様です。SmallC（SCC／SCI、
[lang-smallc.md](lang-smallc.md)）とは別系統で、こちらは
ほぼフルセットの C を扱います。

## 位置づけ（原作再現と味付け）

- **原作再現**：原作で主人公が早い段階で導入する
  フルセットの K&R C コンパイラに対応します。ツール類の
  ソースを C で書き直していくための器であり、コンパイラ
  自身も自分のソースから再生成できること（自己再生成）を
  目標にしています。機上 CC がコンパイラの翻訳単位を
  コンパイルしてホスト生成オブジェクトとバイト一致する
  ところまで確認済みです。
- **再現側の味付け／都合**：言語の土台は K&R 第1版
  （『プログラミング言語C』初版）で、これに `enum` と
  `void` を加えています。ビットフィールドはシステム
  プログラミングに要るため初版から入れています。
  ANSI 形式の関数プロトタイプ宣言も受理します（同梱
  ヘッダが使います）。常駐＋オーバーレイ11本という
  パッケージング、GRAM を作業バッファに使う構成、
  最小ライブラリの範囲、`system`／`exec`／`signal` の
  意味論は TapeOS 側の設計です。原作に言語仕様の詳細な
  記述は無いため、細部は再現側の判断として切り分けて
  ください。

## 型

| 型 | サイズ |
|---|---|
| `char`／`unsigned char`／`signed char` | 1バイト |
| `short`／`int`／`unsigned short`／`unsigned int` | 2バイト |
| `long`／`unsigned long` | 4バイト |
| ポインタ | 2バイト |
| `void` | ― |
| `enum` | `int` 相当 |
| `float`／`double` | 型予約のみ（下記） |

- 構造体・共用体（入れ子・自己参照ポインタ可）、配列
  （多次元可）、関数ポインタ、`typedef`、ビット
  フィールドが使えます。
- `const`／`volatile`／`register`／`auto` は受理します
  （最適化の指示としては扱いません）。`static`／`extern`
  は通常の意味です。
- **浮動小数点は型予約のみです。** `float`／`double` の
  宣言は受理しますが、演算や変換を行うと
  `float not implemented (type reserved)` エラーに
  なります。`printf` にも浮動小数点変換はありません。
- 構造体そのものを引数で渡すことはできません
  （ポインタで渡してください）。

## 文と式

- `if`／`else`、`while`、`do`〜`while`、`for`、
  `switch`／`case`／`default`、`break`、`continue`、
  `return`、`goto` とラベルが使えます。
- 演算子は通常の C の範囲です（算術・ビット・シフト・
  比較・論理・代入演算子・前置／後置の `++`／`--`・
  三項演算子・カンマ演算子・キャスト・`sizeof`・
  アドレス／間接参照・添字・`.`／`->`）。
- 関数定義は K&R 形式と ANSI 形式の両方が書けます。
  可変長引数（`...`）の宣言も受理します（ライブラリの
  `printf` 系が使います）。
- コメントは `/* … */` です。
- 文字列リテラル・文字定数のエスケープは通常の範囲です
  （`\n`／`\r`／`\t`／`\\`／`\"`／`\'`／`\0` 等）。
  改行は自動変換しません。画面で改行したい場合は
  `"\r\n"` と書いてください（サンプルもそうしています）。

## プリプロセッサ

- `#include "…"`（入れ子は深さ4まで。ファイル名規則は
  [programs/cc.md](programs/cc.md) のとおり、カレント
  ドライブのルート直下の1〜10文字です）
- `#define`（オブジェクト形式と関数形式）、`#undef`
- `#ifdef`／`#ifndef`／`#if`／`#elif`／`#else`／`#endif`
- `#error`
- 定義済みマクロとして `__CC__` があります。

## 翻訳単位とリンク

- CC は1回の起動で1つのソースファイルをコンパイルし、
  TOSOBJ 1 オブジェクトを1つ出力します。分割コンパイルは
  翻訳単位ごとに CC を回し、TLINK でまとめる形です
  （TMAKE で依存関係を書けます）。
- 生成プログラムの入口は `main` です。`main(argc, argv)`
  の形では標準シェルの引数が渡ります（`argv` は `char **`）。
  `main` の戻り値が終了コードになります。ただし
  ファイルを開いたまま、あるいは `signal` ハンドラを
  登録したまま `main` から戻ると後始末が走らないため、
  その場合は `exit` を使ってください。
- 生成プログラムは 0x4000 ロードの平坦バイナリです。
  再配置はリンク時に解決されます。

## ライブラリ

ヘッダは `STDIO.H`／`STRING.H`／`STDLIB.H`／`SCHEME.H`
の4本です。ランタイムは `CCRT.OBJ`（明示リンク）、
ライブラリは TOSAR 1 アーカイブ `CLIB.A`（STDIO／
PRINTF／STRING／STDLIB／SCHEME メンバー）で、TLINK が
必要なメンバーだけを引き込みます（cc.d88 の
`LINK.LST`、programs/sar.md）。

### stdio

- `fopen`／`fclose`／`fgetc`／`fputc`／`fgets`／
  `fputs`／`feof`／`ferror`、`getchar`／`putchar`／
  `puts`、`printf`／`fprintf`／`sprintf`、`errno`。
- ファイル入出力は CFIO モジュール（0x9000 席）経由です。
  ライブラリが FD ルート、次いで RAMDISK ルートから
  CFIO を読み込みます（常駐 SCMCORE の上には読み込み
  ません）。
- **同時に開けるファイルは1本だけです**（.CFIO の単一
  オープン制約）。2本目の `fopen` は `NULL` を返します
  （`errno` 6）。`stdin`／`stdout`／`stderr` は数えません。
- モードは `"r"`／`"w"` のみです（`"rb"`／`"wb"` も同じ
  扱い）。追記・更新モードは拒否します。
- 書き込みは CFIO に溜めて（TOSD／FS1 媒体では 2,048
  バイト上限）`fclose` で確定するため、`fclose` が
  失敗することがあります。戻り値を必ず確認してください。
- 名前は TOSD ルート名です（`FD0:`／`RD0:` 接頭辞と
  先頭 `/` は可、1〜10文字、大文字で保存。長い名前と
  サブディレクトリは切り詰めず拒否します）。
- `stdin` は GETLIN による行入力で、エコーと行編集が
  効きます。`_getch()` は生の KEYIN（1キー、エコー無し）
  の拡張です。`stdout`／`stderr` は CONOUT です。
- `printf` 系の変換は `%d %i %u %x %X %c %s %%`、フラグ
  `- 0 +` 空白 `#`、フィールド幅、精度（最小桁数／
  文字列の最大長）、`long` 用の `%l` 形式
  （`%ld`／`%lu`／`%lx`）です。

### scheme（Tiny Scheme 呼び出し、roadmap 249）

- `scmeval(text)`／`scmcall(name, argc, ...)`／
  `scmerr()` は SmallC と同名・同意味論です（整数返し、
  引数は最大8個、エラー時は 0）。CC の可変長呼び出しは
  個数を運ばないため、`scmcall` は argc を明示します。
- 統一 ABI 版 `scmeval_sexpr(text, buf, cap)`／
  `scmcall_argv(name, argc, argv, buf, cap)` は、任意の
  Scheme データを write 形式 S 式文字列で `buf` へ複写し
  （NUL 終端）、長さを返します。`argv` の各文字列は
  1個のデータとして read されます（`42` は数値、
  `"\"hi\""` は文字列、`foo` はシンボル、`(1 2)` は
  リスト）。Scheme 側では `(get-argc)`／`(get-argv)` が
  使えます。`cap` に収まらなければ複写せず -1 を返し、
  `scmerr()` は 254 です。
- SCMCORE は CFIO と 0x9000 席を共有するため、ファイル
  入出力とは相互排他です。初回呼び出し時に FD ルート、
  次いで RAMDISK ルートから SCMCORE を読み込んで初期化
  します（0x9000–0xC7FF を破壊します）。常駐 CFIO の上に
  は読み込みません。見つからなければ各関数は 0／-1 を
  返し、`scmerr()` は 251 で、プログラムは止まりません。
  定義はプログラム実行中ずっと保持されます。統一 ABI 版
  はゲート版数7以上が必要で（現行コアは版数8。ただしcc.d88には数値塔モジュール`.SCMCORE2`を収録していません）、旧コア常駐時は -1／251 に
  縮退します（整数版は使えます）。サンプルは cc.d88 の
  `SCMSAMP.C` です（.SCMCORE も同盤に収録しています）。

### string

`strlen`／`strcpy`／`strncpy`／`strcat`／`strcmp`／
`strncmp`／`memcpy`／`memset`／`memcmp` です。
`size_t` は `int` です。

### stdlib

- `atoi`／`abs`。
- `exit(code)`：開いているファイルを閉じ、シグナル
  ハンドラを解除し、終了コードを書いて標準シェルへ戻ります。
- `system(cmd)`／`exec(name, args)`：TOSD ルートの
  プログラムを読み込んで起動します。**成功すると
  戻りません。** TapeOS のプログラムは 0x4000 に
  読み込まれて呼び出し側を上書きし、子の終了コードは
  標準シェルへ直接渡ります。戻る `system()` には呼び出し側の
  保存・復元設計が要るため未実装です。起動前に拒否した
  場合だけ `-1` を返します（不正な名前、見つからない、
  ロード範囲が 0x4000〜0xE000 の外か 0x9000 席と重なる、
  引数テキストが40文字超または8トークン超）。開いている
  ファイルは先に閉じ、0x9000 席は起動スタブが取るため
  .CFIO／.SCMCORE は追い出されます。
- `signal(sig, handler)`：**SIGINT のみ**です。HOOKSV の
  KEYIN チェーン段として登録され、キー入力時に ESC／
  Ctrl-C を見たらハンドラを呼びます。ハンドラから戻ると
  そのキーは通常どおり配送されます。`SIG_IGN` はその
  キーを消費します。非同期配送はありません（BREAK は
  ポーリング用フラグのため）。HOOKSV が常駐していない
  場合と SIGINT 以外は `SIG_ERR` です。解除は
  `signal(SIGINT, SIG_DFL)` か `exit` で行ってください。
  登録したまま `main` から戻ると、KEYIN が消えた
  プログラム像を指し続けます。

## 制限のまとめ

- 浮動小数点演算は未実装（型予約のみ）。
- ファイルは同時に `FOPEN_MAX`（4）本まで（.CFIO 版3以降。旧版では1本）。
- `system`／`exec` は成功時に戻らない。
- `signal` は SIGINT のみ、キー入力時のみ、HOOKSV 必須。
- 構造体引数は不可。
- コンパイラ側の表の上限（シンボル320、型256、構造体40、
  フィールド160、マクロ96）に達するとエラーになります。
  ラベル・再配置と作業バッファ（前処理結果・コード・
  データ・文字列プール）の上限は EMM モードで引き上がり
  ます（ラベル512→1,024件、再配置768→1,536件など。
  [programs/cc.md](programs/cc.md) の表参照）。大きな
  翻訳単位は分割してください。
- EMM モードでは GRAM 所有の競合では拒否されません
  （JCON 常駐体との席の重なりは別途残ります）。
  GRAM モードでは GRAM 所有の競合で起動できません
  （[programs/cc.md](programs/cc.md) 参照）。

## 関連文書

- [programs/cc.md](programs/cc.md)（CC の起動形式と構成）
- [programs/tlink.md](programs/tlink.md)（TLINK）
- [programs/tmake.md](programs/tmake.md)（TMAKE）
- [lang-smallc.md](lang-smallc.md)（SmallC 言語仕様）
