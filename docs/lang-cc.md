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
- 構造体そのものを引数で渡せます（2026-12-29、B35）。
  偶数へ切り上げたサイズがスタックへコピーされ、
  510バイトまでです。構造体の戻り値も使えますが、
  関数ごとの静的バッファ経由のため、同じ関数の
  再帰・入れ子呼び出しで上書きされます。呼び出し側は
  次の呼び出し前にコピーしてください（代入・初期化・
  引数渡しはその場でコピーします）。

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
  とおり、共通ファイル指定規約（FS2 では階層・16文字
  成分、FS0 ではルート1〜10文字）です。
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
- アセンブリとの相互呼出（C から呼ばれる asm 関数、
  asm から C ライブラリを呼ぶ方法、引数スロット・
  戻り値・保存レジスタの規約）は
  [abi.md](abi.md)「CC ⇔ アセンブリ」にまとめました。
  特にプロトタイプ変換は行われないため、
  `long`/`float` 引数には型の合った実引数
  （`1L`／`1.0`）を書いてください。

## ライブラリ

ヘッダは `STDIO.H`／`STRING.H`／`STDLIB.H`／
`MATH.H`／`SCHEME.H`／`SCMLIB.H` に、2026-12-18 の
標準関数フルセット化で `CTYPE.H`／`UNISTD.H`／
`FCNTL.H`／`ERRNO.H`／`LIMITS.H`／`FLOAT.H`／
`STDDEF.H`／`STDARG.H`／`ASSERT.H`／`SIGNAL.H`／
`SETJMP.H`／`TIME.H`／`LOCALE.H` が加わりました
（新規分は cc3.d88 と tools.d88 の `/LIB` に収録）。
ランタイムは
`CCRT.OBJ`（明示リンク）、ライブラリは TOSAR 1
アーカイブで、TLINK が必要なメンバーだけを
引き込みます（programs/sar.md）。アーカイブは
64KB ファイル上限のため分野別に分かれています。

- `CLIB.A`（STDIO／STDIOF／PRINTF／STRING）：
  stdio の核（コンソール核 STDIO とファイル半分
  STDIOF。`fopen` を参照しないプログラムは
  STDIOF の CFIO 作業領域を引き込みません）。
  cc.d88 収録。
- `CLIB2.A`（STDLIB／MALLOC／CTYPE／STR2／
  REXEC／REXASM）：stdlib と ctype／string の
  第2半分と、戻る exec ライブラリ（下記
  `system2`／`exec2`／`rexec_run`、`REXEC.H`
  同梱、2026-12-22）。フルセット化で
  `STDLIB.OBJ` は `CLIB.A` からこちらへ移りました
  （`CLIB.A` の64KB上限までの残りが約4.8KBしかなく、
  stdio 核の成長分が入らなかったため）。cc2.d88 収録。
- `CLIB3.A`（UTIL／UTIL2／SCANF／STRTOD）と
  `CLIB4.A`（FEM／FEMASM／LOWIO／STDIOX／FPRINTF／
  STDIOY／TIME）：標準関数の残りの第2半分と FEM
  （下記。CLIB2.A の空きが約5KBしかなく、FEM
  メンバー約14.8KBが入らないため CLIB4.A 側。
  リンク順序で先に来るので `malloc` 参照は
  CLIB2.A で解決します）。オブジェクト
  テキストで約97KBあり、1アーカイブ（64KB上限）に
  収まらないため2本に分かれ、新規ヘッダと自己検査
  サンプルとともに cc3.d88 に収録します。
  **リンク順序は `CLIB4.A`、`CLIB3.A`、`CLIB2.A`、
  `CLIB.A` の順**です（第2半分のメンバーが互いと
  CLIB.A の stdio 核を参照し、TLINK は前の
  アーカイブを再走査しないため）。使うアーカイブ
  だけをこの順序で並べてください。
  `LINK.LST` は `RD0:CLIB2.A` を指すので、サンプルを
  リンクする前に RAMDISK へ複写してください
  （参照しないメンバーは引き込まれません）。
  stdio／string／printf だけのプログラムは従来どおり
  `CLIB.A` だけでリンクできます。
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
`MATHLIB2.A`／`SCHEME.A`／`MATHSAMP.C`／`SCHEME.H`／`SCMLIB.H`／`SCMSAMP.C`／`SCMSAMP`／`.SCMCORE`／
C版ツール（CCAT／CWC／CGREP）は相方盤
`images/cc2.d88`（標準シェル起動可能、TLINK／SAR／
TMAKE／COPY／DIR 併録）に移しました。数学関数を
リンクする場合は cc2.d88 から `MATHLIB2.A` を
作業盤へ複写するか、cc2.d88 側でリンクして
ください。

### stdio

- 核（CLIB.A）：`fopen`／`fclose`／`fflush`／
  `fgetc`／`fputc`／`fgets`／`fputs`／`feof`／
  `ferror`、`getchar`／`putchar`／`puts`、
  `printf`／`fprintf`／`sprintf` と `vprintf` 系、
  `errno`。
- 第2半分（CLIB4.A LOWIO／CLIB3.A SCANF）：`gets`／
  `getc`／`putc`／`fread`／`fwrite`／`ungetc`／
  `clearerr`／`fseek`／`ftell`／`rewind`／
  `fgetpos`／`fsetpos`／`freopen`／`setbuf`／
  `setvbuf`／`perror`／`tmpnam`、`scanf`／
  `fscanf`／`sscanf` と `vscanf` 系、`fileno`／
  `fdopen`。`gets` は改行を除いて返します。stdin は
  GETLIN の行入力（最大127文字）なので書き込みは
  NUL 込み128バイト以内ですが、バッファ長を
  知り得ない点は標準どおりです。`fgets` を
  推奨します。`scanf` 系の変換は `%d %i %u %o %x
  %c %s %[...] %f %e %g %n %%`、フィールド幅、
  `*` 抑止、`l`（long）対応です（`%f` は float へ
  格納、`%lf` も同じ）。`setbuf`／`setvbuf` は
  受け付けて無視します（バッファリングは CFIO 側）。
  `remove`／`rename`／`tmpfile` は常に `ENOSYS` で
  失敗します（削除・改名は DEL／REN の FS2 経路で
  CFIO のサービスではなく、tmpfile は読み書き
  両用ストリームが要るため）。`tmpnam` は
  `TMPnnnnn` 形式の名前を生成します（存在確認は
  しません）。
- `fseek`／`lseek`：読み取りストリームは任意位置へ
  移動できます（前方へは読み飛ばし、後方へは
  `FILE` に保持した名前で開き直して読み飛ばし。
  `SEEK_END` は末尾まで走査し、末尾より先への
  移動は末尾で止まります）。書き込みストリームは
  現在位置へのシークだけ成功し、それ以外は
  `ESPIPE` で失敗します（CFIO のステージ書き込みは
  位置を戻せません）。コンソールはシーク不可です。
  `ungetc` の押し戻しは1文字までです。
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
- 名前は CFIO のファイル指定です（共通ファイル指定規約。
  `FD0:`／`RD0:`／`RD1:` 接頭辞、FS2 では階層パスと
  16文字成分、`/DEV/*` と dd-mmap セグメント記述子も可。
  全体63文字までで、超過は切り詰めず明示エラーです。
  大文字で保存します）。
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
- `scmbind(name, addr, sig)` は SmallC と同名・同意味論
  で、自前の機械語サービスを名前＋シグネチャで
  SCMCORE へ登録し、Scheme からその名前で呼べるように
  します（ゲート版数4、2026-12-20 に対称化で追加）。
  サービス側 ABI（DE＝argv、C＝引数個数、HL 戻り、
  キャリー＋A＝エラー）と `sig` の詰め方は
  [abi.md](abi.md)「Scheme ゲート」参照。通常の C
  関数はこの ABI に合わないため、サービスは
  アセンブリで書いてください。
- SCMCORE は CFIO と 0x9000 席を共有するため、ファイル
  入出力とは相互排他です。初回呼び出し時に FD ルート、
  次いで RAMDISK ルートから SCMCORE を読み込んで初期化
  します（0x9000–0xC9FF を破壊します）。常駐 CFIO の上に
  は読み込みません。見つからなければ各関数は 0／-1 を
  返し、`scmerr()` は 251 で、プログラムは止まりません。
  定義はプログラム実行中ずっと保持されます。統一 ABI 版
  はゲート版数7以上が必要で（現行コアは版数9。ただしcc.d88には数値塔`.SCMCORE2`／`.SCMNTA/B/C`を収録していません）、旧コア常駐時は -1／251 に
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
  組込みコアでは `.SCMCORE2`＋`.SCMNTA/B/C` の登録が
  前提で、無い環境では E_BIG（8）で正直に失敗します
  （登録は標準シェル`L`が行い、CCライブラリは現状
  登録しません）。SingleはFP5格納で演算できますが
  scmlib構築子は未提供です（Schemeテキストで構築）。
  BCD（見送り確定）／Doubleは型予約のみで構築子は
  ありません。リンク順序は `SCHEME.A` を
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
  math.c 関数、`MATH OK` 表示）と、`src/` の
  `mathsample2.c`（三角・exp／log／pow／atof、
  `MATH2 OK` 表示。2026-12-29 に cc2.d88 の容量
  不足で盤から外れました）です。1本にまとめるとプログラム席
  （0x4000〜0xDFFF）を超えるため2本に分かれて
  います。リンクには `CLIB.A`／`MATHLIB.A`／
  `MATHLIB2.A` が要ります。

### string

核（CLIB.A）は `strlen`／`strcpy`／`strncpy`／
`strcat`／`strcmp`／`strncmp`／`memcpy`／
`memset`／`memcmp`、第2半分（CLIB2.A STR2）は
`strchr`／`strrchr`／`index`／`rindex`／`strstr`／
`strncat`／`strspn`／`strcspn`／`strpbrk`／
`strtok`／`memmove`／`memchr`／`strdup`／
`strerror`／`strcoll`／`strxfrm`／`strcasecmp`／
`strncasecmp` です。`strcoll` は `strcmp`、
`strxfrm` は素の複写です（ロケールは `"C"` のみ）。
`size_t` は `int` です。

### ctype（`CTYPE.H`、CLIB2.A）

`isalnum`／`isalpha`／`iscntrl`／`isdigit`／
`isgraph`／`islower`／`isprint`／`ispunct`／
`isspace`／`isupper`／`isxdigit`／`tolower`／
`toupper` の一式です。ASCII のみで、0x80 以上の
バイト（SJIS の片割れ）は何にも分類されず、
`toupper`／`tolower` は素通しします。`EOF` を
渡しても安全です。

### 低レベル I/O（`UNISTD.H`／`FCNTL.H`、CLIB4.A）

`open`／`creat`／`close`／`read`／`write`／
`lseek`／`isatty`／`access`／`unlink` です。
記述子 0／1／2 は stdin／stdout／stderr、ファイルは
`3 + stdio スロット番号` で、`fileno`／`fdopen` で
同じストリームの両表現を行き来できます。片方を
閉じれば両方閉じます。同時オープンは両接口合計で
`FOPEN_MAX`（4）本までです。同名の二重オープンは
独立した2ストリームになります（書き手と読み手では、
読み手は直近の `fflush`／`fclose` のスナップショットを
見ます）。`open` のフラグ下位2ビットは K&R の
アクセスモード（0 読み、1 書き、2 読み書き）で、
読み書き（`O_RDWR`）と追記（`O_APPEND`）は
一方向ストリームのため拒否します。書き込みオープンは
常に作成／切り詰めで、`O_CREAT`／`O_TRUNC` は
受け付けて無視、`O_CREAT|O_EXCL` は存在確認で
`EEXIST` を返します。`read`／`write` は CFIO 経由の
1バイトずつの転送です（ブロック経路はありません）。
`access` の `W_OK` は切り詰めなしに確認できないため
`ENOSYS`、`dup`／`dup2`／`pipe` も常に `ENOSYS` です
（スロット表と別の記述子表もパイプデバイスも
無いため）。

### その他の標準ヘッダ

- `ERRNO.H`：`errno` と `EIO`／`ENOENT`／`EINVAL`／
  `ENOMEM`／`EMFILE`／`EBADF`／`ESPIPE`／`ERANGE`／
  `ENOSYS`／`EEXIST`（値は TapeOS ローカル）。
- `LIMITS.H`／`FLOAT.H`／`STDDEF.H`：型の限界と
  `offsetof`。`char` は符号付き、`int` は16ビット、
  `float`／`double` は単精度です。
- `STDARG.H`：`va_list`／`va_start`／`va_arg`／
  `va_end`。引数は16ビットスロット列で、`va_arg` は
  `int`・ポインタ・`long`・`float`／`double` 用です
  （`char`／`short` は `int` として渡ります）。
- `ASSERT.H`：`assert` マクロ（`NDEBUG` 対応）。
  CPP に `__FILE__`／`__LINE__` が無いため、失敗時は
  式だけを表示して `abort` します。
- `SIGNAL.H`：`signal`／`raise` と信号番号。
  非同期配送は `SIGINT`（キー入力時のみ）だけです。
  他の標準信号は登録と `raise` が効き、`SIG_IGN` は
  何もせず 0、既定は終了コード `128+sig` で終了
  します（2026-12-29、B35）。
- `SETJMP.H`：`setjmp`／`longjmp`（CCRT.OBJ 内蔵）。
  戻りアドレス・SP・IX・IY を保存します。
- `TIME.H`（CLIB4.A）：`time`／`clock`／`difftime`／
  `localtime`／`gmtime`／`mktime`／`asctime`／
  `ctime`／`strftime`（`%Y %y %m %d %e %H %M %S %j
  %p %a %A %b %B %F %T %%`）。時計源は IOCS RTGET
  （X1 サブ CPU カレンダー）で、タイムゾーンは
  無いため `localtime` と `gmtime` は同一変換です。
  RTC の無い機種では `time` は `(time_t)-1` を
  返します。`clock` は初回呼び出しからの RTC 秒×
  `CLOCKS_PER_SEC`（1秒分解能の壁時計）です。
- `LOCALE.H`（CLIB3.A）：`setlocale`／`localeconv`。
  ロケールは `"C"` のみです。

### 標準関数棚卸し（2026-12-18）

K&R 第1版付録＋当時の標準ライブラリ（ANSI C の
骨格）を基準にした棚卸しです。○＝実装、△＝制限付き
実装、×＝意図的な例外（理由は各節）。

| 分野 | 関数 | 状態 |
|---|---|---|
| stdio 入力 | getchar/getc/fgetc、gets、fgets、scanf/fscanf/sscanf 系、ungetc、fread | ○（gets は上記制限） |
| stdio 出力 | putchar/putc/fputc、puts/fputs、printf/fprintf/sprintf/v* 系、fwrite、perror | ○ |
| stdio 制御 | fopen/fclose/fflush、feof/ferror/clearerr、fseek/ftell/rewind/fgetpos/fsetpos、freopen、setbuf/setvbuf | △（書き込みシーク・追記/更新モード不可） |
| stdio その他 | tmpnam、fileno/fdopen | ○ |
| stdio 例外 | remove/rename、tmpfile | ×（ENOSYS） |
| stdlib 変換 | atoi/atol/atof、strtol/strtoul/strtod、itoa/ltoa/utoa | ○（itoa 系は非標準だが対称性のため） |
| stdlib 記憶 | malloc/calloc/realloc/free | ○ |
| stdlib 制御 | exit/atexit/abort、system/exec、system2/exec2/rexec_run（戻る形、非標準）、getenv/putenv/setenv/unsetenv | △（system/exec は戻らない。戻る形は EMM＋.EPOOL＋PATHRUN 前提。環境は自前表） |
| stdlib 検索/整列 | qsort/bsearch | ○ |
| stdlib 整数 | abs/labs、div/ldiv、rand/srand | ○ |
| string | strcpy/strncpy/strcat/strncat/strcmp/strncmp/strchr/strrchr/strstr/strspn/strcspn/strpbrk/strtok/strlen/strerror/strcoll/strxfrm/strdup/strcasecmp 系、memcpy/memmove/memset/memcmp/memchr | ○ |
| ctype | is* 11種、toupper/tolower | ○（ASCII のみ） |
| math | fabs/floor/ceil/fmod/frexp/ldexp/modf/sqrt、sin/cos/tan/asin/acos/atan/atan2、sinh/cosh/tanh、exp/log/log10/pow（＋trunc/hypot） | ○ |
| 低レベル I/O | open/creat/close/read/write/lseek、isatty/access/unlink | △（O_RDWR/O_APPEND 不可） |
| 低レベル例外 | dup/dup2/pipe | ×（ENOSYS） |
| signal | signal/raise | △（非同期配送は SIGINT のみ。他信号は登録と raise、既定は 128+sig で終了） |
| setjmp | setjmp/longjmp | ○ |
| time | time/clock/difftime/localtime/gmtime/mktime/asctime/ctime/strftime | △（TZ 無し、clock は壁時計） |
| locale | setlocale/localeconv | △（"C" のみ） |
| assert/stdarg/stddef/limits/float/errno | 各ヘッダ | ○（assert は式のみ表示） |

自己検査サンプルは cc3.d88 の `CLIBTST.C`
（非ファイル系＋time/locale/perror）、
`CLIBTST2.C`／`CLIBTST4.C`（ファイル／
低レベル系。0x9000 の CFIO プール席より手前に
収めるため2本に分割）、`CLIBTST3.C`
（scanf／浮動小数点系）です。各々
`CLIBTSTn OK` と表示します。リンクは
`CCRT.OBJ`＋サンプル＋`CLIB4.A`＋`CLIB3.A`＋
`CLIB2.A`＋`CLIB.A`＋`MATHLIB.A` の順です。
メンバー粒度は細かく分けてあります
（`FPRINTF.OBJ`／`STDIOY.OBJ`／`STDIOX.OBJ`／
`LOWIO.OBJ`／`UTIL.OBJ`／`UTIL2.OBJ` 等）ので、
`fprintf(stderr, ...)` のエラー経路や `fgets`
フィルタが scanf 一式を引き込むことは
ありません。

### stdlib

- `atoi`／`atol`／`strtol`／`strtoul`／`strtod`／
  `itoa`／`ltoa`／`utoa`（基数2〜36、負号は10進のみ）、
  `abs`／`labs`、`div`／`ldiv`、`rand`／`srand`
  （`RAND_MAX` 32767）、`qsort`／`bsearch`、
  `getenv`／`putenv`／`setenv`／`unsetenv`
  （引き継ぐ環境は無く、自前の8エントリ表です。
  未設定は `NULL`）、`atexit`（最大8件、逆順実行）／
  `abort`（開いているファイルを閉じて終了コード
  134。atexit ハンドラは走りません）。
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
- `exit(code)`：atexit ハンドラを逆順に実行し、
  開いているファイルを閉じ、シグナルハンドラを
  解除し、終了コードを書いて標準シェルへ戻ります。
  閉じる際の書込確定が失敗し、コードが 0 の場合は
  1 へ昇格します（2026-12-29、B35。書込失敗を
  成功と区別するためです）。
  `main` から戻る場合は atexit も後始末も走りません
  （開いたままのファイルの書込は確定しません）。
- `fprintf` 系はファイルへの書込が失敗すると
  その時点で出力を止め、-1 を返します（2026-12-29、
  B35。以前は満杯でも書いた文字数を返していました）。
  `ferror` でも確認できます。
- `system(cmd)`／`exec(name, args)`：TOSD ルートの
  プログラムを読み込んで起動します。**成功すると
  戻りません。** TapeOS のプログラムは 0x4000 に
  読み込まれて呼び出し側を上書きし、子の終了コードは
  標準シェルへ直接渡ります。戻る形は下記の
  `system2`／`exec2` です。起動前に拒否した
  場合だけ `-1` を返します（不正な名前、見つからない、
  ロード範囲が 0x4000〜0xE000 の外か 0x9000 席と重なる、
  引数テキストが40文字超または8トークン超）。開いている
  ファイルは先に閉じ、0x9000 席は起動スタブが取るため
  .CFIO／.SCMCORE は追い出されます。
- `system2(cmd)`／`exec2(name, args)`／
  `rexec_run(key, name, args)`（2026-12-22、
  `REXEC.H`、CLIB2.A REXEC.OBJ／REXASM.OBJ）：
  **子を実行して戻ります。** 呼び出し側像
  （0x4000〜0xDFFF と 0xE000〜0xE0FF）を EMM
  プールの extent（12ページ、呼び出しごとに
  確保・解放）へ退避し、PATHRUN `-x` で子を
  実行して復元します。名前解決は PATHRUN 任せ
  （PATH／LIBPATH、`#!`、flat／TOSR／RREL）で、
  子の終了コードを返します。前提は EMM＋
  `.EPOOL`＋ルート直下の PATHRUN で、無ければ
  起動前に `-1` で拒否します（呼び出し側は
  無傷）。引数は ARGBUF 上限（8トークン、
  文字列合計46バイト）まで。PATHRUN が見つけ
  られない場合の 127 は子自身の 127 と区別
  できません。リダイレクト・捕捉はありません。
  所有者キーはプログラムごとに変えてください
  （`system2`／`exec2` は `REXE` 固定）。
  最初の利用者は [CFILER](programs/cfiler.md)
  です。
- `fem_alloc(size)`／`fem_read(h, off, buf, len)`／
  `fem_write(h, off, buf, len)`／`fem_free(h)`
  （2026-12-24、`FEM.H`、CLIB4.A FEM.OBJ／
  FEMASM.OBJ、cc3.d88 の `/LIB/FEM.H`）：**FEM
  （File Extended Memory）**、主メモリ外の大容量
  バイト領域です。確保した領域へは主メモリの
  窓（`buf`）経由で読み書きするので、32KB の
  テキストでも主メモリには窓だけ置けます。
  裏付けは EMM プール extent（所有者キー
  `FEM1`、interface-spec §2.4）が第一で、プール
  不在・容量不足時は `malloc` へ縮小します
  （同じプログラムがヒープ容量の範囲で動きます。
  どちらになったかは `fem_backend(h)` で
  分かります）。対称接口として `fem_size(h)`／
  `fem_error()`／`fem_available()`（プール有無）／
  `fem_capacity()`（プール空き概算バイト）／
  `fem_free_all()` があります。ハンドルは
  1〜8、サイズ・オフセットは `long`、上限は
  65,536バイト（プール転送記述子の16ビット
  オフセットのため）。領域末尾を跨ぐ転送は
  末尾で切り詰めて短い個数を返し、末尾以降の
  オフセットはエラーです。エラーコードは
  プール番号に準じ（1 EMMなし／2 引数不正／
  3 容量不足／4 表不足／6 該当なし／9 未対応）、
  ハンドル不正が12、縮小確保失敗が13です。
  **終了時に自動解放しません**。`fem_free` か
  `fem_free_all` で返してください（残すと
  extent と使用者スロットが再起動／回収まで
  残ります）。HD0: 裏付け・65,536バイト超・
  名前付き永続領域は空きセルです。
- `signal(sig, handler)`／`raise(sig)`（2026-12-29、
  B35 で全信号へ拡張）：`SIGINT` は HOOKSV の KEYIN
  チェーン段として登録され、キー入力時に ESC／
  Ctrl-C を見たらハンドラを呼びます。ハンドラから
  戻るとそのキーは通常どおり配送され、`SIG_IGN` は
  そのキーを消費します。HOOKSV が常駐していない場合の
  `signal(SIGINT, ...)` は `SIG_ERR` です。解除は
  `signal(SIGINT, SIG_DFL)` か `exit` で行ってください
  （登録したまま `main` から戻ると、KEYIN が消えた
  プログラム像を指し続けます）。
  `SIGILL`／`SIGABRT`／`SIGFPE`／`SIGSEGV`／`SIGTERM`
  には非同期の発生源がありませんが、登録と `raise` は
  効きます。ハンドラがあれば `raise` で呼び、`SIG_IGN`
  なら何もせず 0 を返し、既定（`SIG_DFL`）なら
  終了コード `128+sig` で終了します（`SIGABRT` は
  134。以前は `SIGABRT` 以外の既定 `raise` が -1 を
  返していました）。未知の信号番号は `SIG_ERR`／-1
  です。非同期配送は SIGINT のキー経路だけです
  （BREAK はポーリング用フラグのため）。

## 制限のまとめ

- 関数ポインタの配列（`void (*fns[8])(void);`）、
  関数ポインタを返す関数（`signal` 形）、関数ポインタ
  引数を持つ ANSI 形式の関数定義（`qsort` 形）は
  使えます（2026-12-23 修正。以前は前者でコンパイラが
  停止し、後者では先行する引数が静かに壊れていました）。
- 局所配列は127バイトを超えても使えます（2026-12-19
  修正）。フレームオフセットが符号付きバイトの範囲を
  超える局所変数・配列要素は、IX相対ヘルパではなく
  アドレス形成経路でアクセスします。局所配列への
  ポインタ演算（`b + i`／`i + b`）と、256を跨ぐ
  後置増減添字（`buf[len++]`）も同日に修正済みです。
  回帰確認は cc3.d88 収録の `CCTST.C` です。

- `float`／`double` はどちらも単精度です（真の
  倍精度はありません。8バイト値は DE:HL の4バイト
  受け渡し規約に乗らず、隠しポインタ化は引数
  オフセット・`va_list`・オーバーレイスタブ・SCC
  統一規約まで波及するため、空きセルとして理由を
  明記して残します）。非リテラルの定数式による大域
  float 初期化（`float x = 1.5 + 2.5;`）は拒否します。
  32ビットを超える整数リテラルからの float 初期化は
  `long` と同様に wrap します。
- ファイルは同時に `FOPEN_MAX`（4）本まで（.CFIO 版3以降。旧版では1本）。
- `system`／`exec` は成功時に戻らない（戻る形は
  `system2`／`exec2`／`rexec_run`、EMM 前提）。
- `signal` の非同期配送は SIGINT のみ（キー入力時、
  HOOKSV 必須）。他信号は登録と `raise` のみで、
  既定 `raise` は `128+sig` で終了します。
- 構造体引数は510バイトまで。構造体戻り値は
  関数ごとの静的バッファ経由（再帰・入れ子で
  上書き）。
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
- [lang-scc-cc-comparison.md](lang-scc-cc-comparison.md)（SCC と CC の違い）
