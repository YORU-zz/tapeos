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
  ヘッダが使います）。常駐＋オーバーレイ13本と
  別コマンド CPP（プリプロセッサ）という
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
| `float`／`double` | 4バイト（IEEE 754単精度。下記） |

- 構造体・共用体（入れ子・自己参照ポインタ可）、配列
  （多次元可）、関数ポインタ、`typedef`、ビット
  フィールドが使えます。
- `const`／`volatile`／`register`／`auto` は受理します
  （最適化の指示としては扱いません）。`static`／`extern`
  は通常の意味です。
- **浮動小数点は IEEE 754 単精度（32ビット）です。**
  `float` と `double` はどちらも同じ単精度で、`long` と
  同じ4バイト・DE:HL 受け渡しです。リテラル
  （`1.5`／`.5`／`1.`／`1e3`／`1.5f`／`2.5L`）は
  コンパイラがビット列へ変換し、ライブラリの
  コンストラクタ `__fconst` 呼び出しに落とします。
  四則・比較・単項 `-`／`!`・`++`／`--`・複合代入・
  三項演算子・整数との相互変換（キャスト／代入／
  引数／戻り値）はすべてライブラリ呼び出し
  （`__fadd` 等、`MATHLIB.A`）に下ろします。丸めは
  最近接偶数、subnormal は flush せず、inf／nan は
  IEEE どおり伝播します（0除算は符号付き inf、
  0/0 は nan、nan との比較は `!=` 以外すべて偽）。
  float→整数変換はゼロ方向切り捨て＋飽和です
  （負数→unsigned は 0、nan→0）。`%`・シフト・
  ビット演算・`~`・ポインタとの演算／変換・
  `switch`・ビットフィールドはエラーです。
  大域初期化子は float／整数リテラル（符号・キャスト
  付き可）に対応し、非定数式は拒否します。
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

プリプロセッサは別コマンド [CPP](programs/cpp.md)
です（2026-12-17 に CC から分離）。CC の入力は CPP が
出した前処理済みテキストで、生の `.C` は拒否されます。
CPP が扱う範囲は次のとおりです。

- `#include "…"`／`#include <…>`（入れ子は深さ4まで。
  ファイル名規則は [programs/cpp.md](programs/cpp.md) の
  とおり、カレントドライブのルート直下の1〜10文字です。
  `-I` 接頭辞の探索も使えます）
- `#define`（オブジェクト形式と関数形式、引数最大4個、
  `#` 文字列化と `##` 連結）、`#undef`。コマンドラインの
  `-D`／`-U` も使えます
- `#ifdef`／`#ifndef`／`#if`／`#elif`／`#else`／`#endif`
  （`#if` 式では `defined(NAME)` も使えます）
- `#error`、`#line`
- コメント `/* … */`／`// …` の除去と、行末 `\` の
  行接続
- 定義済みマクロとして `__CC__` と `__CPP__`（どちらも
  値 `1`）があります。

## 翻訳単位とリンク

- CC は1回の起動で1つの前処理済みファイルをコンパイルし、
  TOSOBJ 1 オブジェクトを1つ出力します。分割コンパイルは
  翻訳単位ごとに CPP→CC を回し、TLINK でまとめる形です
  （TMAKE で依存関係を書けます）。
- `-S` 形式（`g 4000 -S SRC.I OUT.Z80`）では
  TOSOBJ の代わりに、ラベル・`EXT`／`PUB` 宣言付きの
  アセンブリテキストを出力します。形式は NEWASM の
  TOSOBJ 入力形式そのもので、手入れして NEWASM で
  TOSOBJ 化できます（[programs/cc.md](programs/cc.md)
  「`-S`：アセンブリ出力」参照）。生成コードは
  `.OBJ` 経路と同一です。
- 生成プログラムの入口は `main` です。`main(argc, argv)`
  の形では標準シェルの引数が渡ります（`argv` は `char **`）。
  `main` の戻り値が終了コードになります。ただし
  ファイルを開いたまま、あるいは `signal` ハンドラを
  登録したまま `main` から戻ると後始末が走らないため、
  その場合は `exit` を使ってください。
- 生成プログラムは 0x4000 ロードの平坦バイナリです。
  再配置はリンク時に解決されます。

## ライブラリ

ヘッダは `STDIO.H`／`STRING.H`／`STDLIB.H`／
`MATH.H`／`SCHEME.H`／`SCMLIB.H` の6本です。ランタイムは
`CCRT.OBJ`（明示リンク）、ライブラリは TOSAR 1
アーカイブで、TLINK が必要なメンバーだけを
引き込みます（programs/sar.md）。アーカイブは
64KB ファイル上限のため分野別に分かれています。

- `CLIB.A`（STDIO／PRINTF／STRING／STDLIB）：
  cc.d88 収録。
- `CLIB2.A`（MALLOC）：`malloc` 系。`CLIB.A` が
  64KB 上限まで残り約6.5KBしかなく、MALLOC.OBJ
  （約9.4KB）が入らないため分離しました。
  cc2.d88 収録です（CPP 収録のため cc.d88 から
  移りました）。`LINK.LST` は `RD0:CLIB2.A` を指すので、
  サンプルをリンクする前に RAMDISK へ複写してください
  （参照しないプログラムには引き込まれません）。
- `MATHLIB.A`（FCORE／FCORE2）：浮動小数点演算・
  変換と `printf` の `%f` 書式化（`__ftoa`）。
  float 演算を使うプログラムと、`printf` を使う
  プログラム（書式化が `__ftoa` を参照するため）は
  こちらもリンクします。cc.d88 収録で、`LINK.LST`
  に入っています。
- `MATHLIB2.A`（MATH／MATH2／MATH3）：`math.h` の
  数学関数。cc2.d88 収録（下記）。
- `SCHEME.A`（SCHEME／SCMLIB）：Scheme 呼び出しと scmlib。
  `printf` の `%f` 追加で `CLIB.A` から分離しました。
  scheme を使うリンクには `SCHEME.A` の追加が
  必要です。cc2.d88 収録。

浮動小数点対応で CC 一式が1枚に収まらなくなったため、
`MATHLIB2.A`／`SCHEME.A`／`MATHSAMP.C`／
`MATHSMP2.C`／`SCHEME.H`／`SCMLIB.H`／`SCMSAMP.C`／`SCMSAMP`／`.SCMCORE`／
C版ツール（CCAT／CWC／CGREP）は相方盤
`images/cc2.d88`（標準シェル起動可能、TLINK／SAR／
TMAKE／COPY／DIR 併録）に移しました。数学関数を
リンクする場合は cc2.d88 から `MATHLIB2.A` を
作業盤へ複写するか、cc2.d88 側でリンクして
ください。

### stdio

- `fopen`／`fclose`／`fflush`／`fgetc`／`fputc`／
  `fgets`／`fputs`／`feof`／`ferror`、
  `getchar`／`putchar`／
  `puts`、`printf`／`fprintf`／`sprintf`、`errno`。
- ファイル入出力は CFIO モジュール（0x9000 席）経由です。
  ライブラリが FD ルート、次いで RAMDISK ルートから
  CFIO を読み込みます（常駐 SCMCORE の上には読み込み
  ません）。
- **同時に開けるファイルは `FOPEN_MAX`（4）本までです**
  （CFIO 版3以降の並行オープン。旧版 CFIO では1本に
  縮退します）。上限を超えた `fopen` は `NULL` を返します
  （`errno` 6）。`stdin`／`stdout`／`stderr` は数えません。
  並行オープンの文脈作業領域（3スロット×2,756バイト＝
  約8.3KB）が stdio の中に静的に確保されるため、stdio を
  使うプログラムは、fopen 後も生きるコードと合わせて
  0x9000 席より手前に収める必要があります（超えると
  .CFIO のロードで像の尾が上書きされます）。
- モードは `"r"`／`"w"` のみです（`"rb"`／`"wb"` も同じ
  扱い）。追記・更新モードは拒否します。
- 書き込みは CFIO に溜めて（TOSD／FS1 媒体では 2,048
  バイト上限）`fclose` で確定するため、`fclose` が
  失敗することがあります。戻り値を必ず確認してください。
- `fflush` は閉じずに書き出します（CFIO 版5以降。旧版
  CFIO では `EOF` で失敗します）。TOSD／FS1 媒体では
  ステージ済みバイトをスナップショットとして確定し、
  後の書込みは追記されます。外来形式（FAT／Hu-BASIC／
  CP/M）はレコード指向のため、部分レコードの `fflush`
  は隙間挿入を避けて `EOF` で拒否します（空バッファは
  成功、CP/M でちょうど128バイトは書き出せます）。
  デバイスでは close 時と同じ動作です（生ボリュームは
  セクタ書き出し、MML は演奏してステージを空にします）。
  `fflush(NULL)` は開いている全書込みストリームが対象
  です。`stdout`／`stderr` は無バッファで常に成功、
  `fflush(stdin)` は読み残しの行バッファを破棄し、
  読取ファイルへの `fflush` は無害な成功です。失敗時は
  ストリームのエラー表示（`ferror`）と `errno` が立ちます。
- 名前は TOSD ルート名です（`FD0:`／`RD0:` 接頭辞と
  先頭 `/` は可、1〜10文字、大文字で保存。長い名前と
  サブディレクトリは切り詰めず拒否します）。
- `stdin` は GETLIN による行入力で、エコーと行編集が
  効きます。`_getch()` は生の KEYIN（1キー、エコー無し）
  の拡張です。`stdout`／`stderr` は CONOUT です。
- `printf` 系の変換は `%d %i %u %x %X %c %s %%`、フラグ
  `- 0 +` 空白 `#`、フィールド幅、精度（最小桁数／
  文字列の最大長）、`long` 用の `%l` 形式
  （`%ld`／`%lu`／`%lx`）、浮動小数点の
  `%f`／`%F`／`%e`／`%E`／`%g`／`%G` です
  （`double`＝単精度のため `%lf` の `l` は受理して
  無視します）。`%f` 系は二進値の正確な十進展開から
  丸めるため任意精度で正確です（精度は30まで、
  出力は39文字で切り詰め。inf／nan はゼロ埋め
  しません）。書式化本体 `__ftoa` は `MATHLIB.A` に
  あるため、`printf` を使うプログラムは
  `MATHLIB.A` もリンクします。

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
  します（0x9000–0xC9FF を破壊します）。常駐 CFIO の上に
  は読み込みません。見つからなければ各関数は 0／-1 を
  返し、`scmerr()` は 251 で、プログラムは止まりません。
  定義はプログラム実行中ずっと保持されます。統一 ABI 版
  はゲート版数7以上が必要で（現行コアは版数8。ただしcc.d88には数値塔モジュール`.SCMCORE2`を収録していません）、旧コア常駐時は -1／251 に
  縮退します（整数版は使えます）。サンプルは cc2.d88 の
  `SCMSAMP.C` です（.SCMCORE と `SCHEME.A` も
  同盤に収録しています）。
- scmlib（`SCMLIB.H`、SCHEME.A の SCMLIB メンバー）は
  SCMCORE 第2版のデータ型とリストを C 側から安全に
  操作するためのハンドル接口です。`scm_val` は不透明な
  ハンドル（0 は無効）で、値自体は Scheme の大域環境
  （GC ルート）に保持されるため、生きたハンドルは
  回収を跨いで生存します。`scm_release` でルートを
  外し、ハンドルを再利用可能にします（同時生存は
  最大64個）。構築子は `scm_from_int`／`scm_from_long`／
  `scm_from_string`／`scm_from_symbol`／`scm_from_char`／
  `scm_from_byte`／`scm_from_word`／`scm_from_ulong`／
  `scm_from_bigint`（十進文字列）／`scm_read`（S 式）、
  判定・変換は `scm_type`（SCM_T_*）／`scm_to_int`／
  `scm_to_long`／`scm_to_string`／`scm_to_sexpr`／
  `scm_equal`、リストは `scm_cons`／`scm_car`／`scm_cdr`／
  `scm_length`／`scm_list_ref`／`scm_append`／
  `scm_reverse`／`scm_list_from_ints`／
  `scm_list_to_ints`／`scm_string_to_list`／
  `scm_list_to_string` です。Byte／Word／Long／BigInt／
  Char の構築は数値塔変換（`->byte` 等）経由のため、
  組込みコアでは `.SCMCORE2` の登録が前提で、無い
  環境では E_BIG（8）で正直に失敗します。Single／
  BCD／Double は型予約のみで構築子はありません
  （BCD の実装は別層です）。リンク順序は `SCHEME.A` を
  `CLIB.A` より前に置いてください（SCMLIB が CLIB の
  文字列メンバーを必要とし、TLINK は前のアーカイブを
  再走査しません）。

### math（`MATH.H`、`MATHLIB2.A`）

- `fabs`／`floor`／`ceil`／`trunc`／`fmod`／
  `sqrt`／`hypot`／`frexp`／`ldexp`／`modf`、
  `sin`／`cos`／`tan`／`asin`／`acos`／`atan`／
  `atan2`、`exp`／`log`／`log10`／`pow`／
  `sinh`／`cosh`／`tanh`、`atof` です。
  `HUGE_VAL` と `M_PI` 等の定数も定義します。
- 三角関数は pi/2 の3分割 Cody–Waite による
  範囲縮小で、|x| が 10000 程度まで位相誤差は
  約1e-8 です。それを超えると精度は緩やかに
  劣化します。`fmod` は正確、`pow` の小さい
  整数指数は正確な二進累乗です。
- 定義域エラーは nan、極は符号付き inf を返し、
  `errno` は設定しません。簡略化として `atan2` は
  符号付きゼロを無視し、`pow(-0, 奇数)` の符号は
  保持しません。
- 自己検査サンプルは cc2.d88 の `MATHSAMP.C`
  （リテラル・四則・比較・変換・`printf %f`・
  math.c 関数、`MATH OK` 表示）と `MATHSMP2.C`
  （三角・exp／log／pow／atof、`MATH2 OK` 表示）
  です。1本にまとめるとプログラム席
  （0x4000〜0xDFFF）を超えるため2本に分かれて
  います。リンクには `CLIB.A`／`MATHLIB.A`／
  `MATHLIB2.A` が要ります。

### string

`strlen`／`strcpy`／`strncpy`／`strcat`／`strcmp`／
`strncmp`／`memcpy`／`memset`／`memcmp` です。
`size_t` は `int` です。

### stdlib

- `atoi`／`abs`。
- `malloc(n)`／`calloc(count, size)`／
  `realloc(p, n)`／`free(p)`：ヒープはプログラム像の
  後ろの空きメインメモリです。像末尾（リンカが定義する
  `__end`。ホスト `tlink.py` と機上 TLINK の両方が
  供給します。C からは `extern char __end[];` と
  配列宣言で参照してください）から、像が 0x9000 プール席より手前で
  終わる場合は 0x9000 まで（CFIO／SCMCORE／HOOKSV の
  プール常駐体を壊しません）、像が既にプール席を
  占めている場合は 0xC600（TISH 常駐席の手前）までが
  ヒープになります。ただし像がプール席へ食い込んで
  いる場合、後から CFIO／SCMCORE 等のプールモジュールを
  読み込むと像の尾部（malloc のコードや確保済み
  ブロックを含む）が上書きされます。これは従来からの
  プール席の制限で、`printf` の `%f` 書式化
  （MATHLIB.A）でも同じです。プール席を使わないと分かっている
  プログラムは、最初の確保前に `__malloc_limit` に
  上限アドレスを設定してヒープを広げられます
  （以後の変更は無視されます）。EMM／GRAM 裏付けは
  しません（ポインタで直接触れる線形メモリだけが
  対象です）。確保は first-fit のフリーリストで、
  分割と両隣の結合を行います。失敗時は `NULL` を返し、
  `errno` は設定しません。`realloc` はブロックを
  移動することがあり、失敗時は旧ブロックを壊しません。
  `realloc(p, 0)` は解放して `NULL` を返します。
  `free(NULL)` は何もしません。ヒープ外・二重解放の
  ポインタは無視します。通常の 0x4000 プログラム像が
  前提で、オーバーレイ常駐像（CC 本体等）では
  使えません。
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

- `float`／`double` はどちらも単精度です（倍精度は
  ありません）。非リテラルの定数式による大域
  float 初期化（`float x = 1.5 + 2.5;`）は拒否します。
  32ビットを超える整数リテラルからの float 初期化は
  `long` と同様に wrap します。
- ファイルは同時に `FOPEN_MAX`（4）本まで（.CFIO 版3以降。旧版では1本）。
- `system`／`exec` は成功時に戻らない。
- `signal` は SIGINT のみ、キー入力時のみ、HOOKSV 必須。
- 構造体引数は不可。
- コンパイラ側の表の上限（シンボル320、型256、構造体40、
  フィールド160）に達するとエラーになります。マクロの
  上限（96個）は CPP 側の制限です。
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
