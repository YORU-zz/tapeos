# 第2分冊 共通IOCS利用方法と開発ツール群詳細 ― SmallCで書くまで

原作第39話の書籍2分冊のうち、2冊目に相当する
再現側の本です。ただし編成は原作と異なります。
原作では2冊目は TinyBASIC コンパイラ本であり
（言語仕様の癖が強く詳細解説が必要なため分離）、
本書は 2026-12-20 のユーザー指示により
「共通IOCS利用方法＋開発ツール群詳細」を主とし、
SmallC でシステムプログラミングする道筋までを
扱う再編です。原作の事実として TinyBASIC
コンパイラ本の存在は第1分冊の分離表に明記して
あります。再現側では YAHBC（TinyBASIC コンパイラ、
スクリプト形）がその接続点です（docs/programs/yahbc.md）。本書の編成を原作の構成と混同しないで
ください。

**実機での動作は未検証です。** 手順と作例は
エミュレータ xmil（X1 構成）で実走確認した
ものです。公式人柱（本書と第1分冊だけを頼りに
Z80 アセンブリと SmallC でシステムプログラミング
する読者）が詰まった箇所は、読者の誤りではなく
**文書欠陥**として扱います。

第1分冊は
[book-vol1-z80-assembler-intro.md](book-vol1-z80-assembler-intro.md)
です。用語は確定形で書きます。FS0＝TOSD 平坦127エントリ（15件は旧形式）、FS1＝TOSD＋階層1段階・127エントリ、
FS2＝一般階層・名前16文字（現行 FS2）、
FS3＝独自 FAT16（未実装）。TOS は FS0/FS1 まで、
ドライブ指定 `0`/`1` は TOS の凍結例外です。
DOS 共通規約（成分16・深さ4段・全体127・
大小区別・ワイルドカード最終成分のみ・区切り
`/` のみ）は [file-specification.md](file-specification.md)
が正本で、SG0: 等は台帳名規則を別に置きます。

## 第0章 TOS縮小動作ユースケース通し手順（再掲）

展示条件は X1+GRAM で TOS 縮小動作、X1turboZ で
フル確認です（[tos-exhibit-spec.md](tos-exhibit-spec.md)）。
一巡は次のとおりで、本書の作例はこの環境の
上で行います。詳細と空きセルは第1分冊第0章と
[tos-disk.md](tos-disk.md) を見てください。

```
>i g a0                GRAM合成RD0を確保（既定40KB、X1+GRAM縮小）
>r gtledit             常駐を明示ロード
>r copy
>g 4000 0 1 copy del newfile
>u 1                   カレントをRD0へ
（編集盤）  r copy → g 4000 0 1 edas
            編集
>r del
>g 4000 1 edas         40KBに収める段階削除
（言語盤）  r copy → g 4000 0 1 sci .sciovl6
（保存盤）  r copy → g 4000 0 1 fib.c
            SCI実行
>r del
>g 4000 1 sci .sciovl6
（言語盤）  r copy → g 4000 0 1 scc .sccovl
（保存盤）  SCCコンパイル→実行、成果物を保存盤へ複写
```

X1turboZ では `i 100`（EMM 64KB）です。
RD0 は最大64KBで全件同時収容はできません。
選択複写と段階削除が正規手順です。テープ単独
起動は TMSH まで到達しますが、GRAM 合成 RD0 は
FD 挿入後に確保します。実機未検証です。

## 第1章 共通IOCS利用方法

### 形と規約

IOCS は37エントリのジャンプテーブル（各3バイト、
計108バイト）です。配置は X1/PC-8801 が
0xE400、MZ-80B/MZ-80K が 0xC400 です。
席番号と呼出し規約は全機種共通、実体だけが
機種別です。原則 BC/DE/HL は保存され、
引数・戻り値はレジスタ経由です。例外は
PRTMSG（HL が終端子の次へ進む）、DELAY
（HL 破壊）、RINIT/MINIT（HL が戻り値）の3件です。
未実装エントリはキャリセットで戻るため、
未実装の可能性のある席はキャリで判定して
ください。アドレス即値を書かず、EQU 等で
名前を付けて呼ぶのが規約です。プログラムは
`RET` で標準シェルへ戻ります。引数は ARGADR
（席32）経由で取得してください。フィルター系や
スクリプト内で使う想定のコマンドでは、引数形式で
標準出力を汚さない形にしてください（82規約。
引数で対象を指定して対話に入る形は対象外です）。

正確な契約は [interface-spec.md](interface-spec.md)
§1、案内は [references/iocs.md](references/iocs.md)
です。本章は利用方法の要約であり、契約の
代わりにはしません。

### 席一覧（要約）

コンソール（0–9）:

| # | 名前 | 役割 |
|---|---|---|
| 0 | INKEY | キー取得（ノンブロッキング、無ければ0） |
| 1 | KEYIN | キー取得（押下まで待つ） |
| 2 | CONOUT | 1文字出力。0x7F以上とその他制御コードは無視 |
| 3 | PRTMSG | 0終端文字列の出力（HL は進む） |
| 4 | CRLF | 改行 |
| 5 | GETLIN | 行入力（エコー／編集付き）。コンソール入力は GETLIN 経由が原則 |
| 6 | CLRSCR | 画面クリア |
| 7 | LOCATE | カーソル位置（40×25） |
| 8 | HEXOUT | A を16進2桁出力 |
| 9 | HEX16 | HL を16進4桁出力 |

テープ（10–14）: TINF/TDAT（読込み）、
TWINF/TWDAT（書込み）、TCTRL（デッキ制御）。
X1 と MZ で実装、PC-8801 はスタブです。
TOS ではテープは追加保存とアーカイブ用で、
直接実行はしません。

ディスク・RAMDISK（15–16、24–26、31）:
DREAD/DWRITE（FD の256Bレコード読み書き）、
RREAD/RWRITE/RINIT（RAMDISK ブロック）、
MINFO（目録セクタ取得、読み取り専用）。
ファイル層は IOCS には無く、シェルサービスの
上にあります（次節）。

機種差のある席（17–19、21–23、27）: 同じ席でも
機種で意味が変わります。X1 では席17–19・27が
拡張IOCS（原作第31話の常駐イメージ管理
MINIT/MDIR/MSTORE/MFREE）です。他機種では
SEEK/MOTOR/PRTOUT 等の別名義かスタブになります。
互換性は席単位ではなく機種単位で見てください。

その他（20、28–35）: DELAY（20）、
SIN/SOUT/SPOLL（28–30、RS-232C、X1のみ）、
ARGADR（32、引数バッファ）、SHLSVC（33、
シェルサービス表の登録）、EPADR（34）、
NMADR（35）。席32–35は「表のアドレスを返す」
作法で、予約席は35で尽きています。以後の追加は
サービス表の入口追加です。

MZ-80B/80K では `RST 28H`＋C=機能番号（0–27）
のラッパーがあります。X1/PC-8801 にはありません。

### シェルサービスと RST 08H

核サービスはアドレス表への CALL でも、番号形式
`RST 08H`＋番号1バイトでも呼べます
（[syscall.md](syscall.md)）。番号 0x00–0x24 は
IOCS 席0–36そのまま、0x40–0x5F はシェル
サービス0–31、0x60–0x62 ディスプレイ、
0x70–0x71 グラフィック、0x80–0x82 PSG、
0x90–0x91 PCG、0xF0 SYSCAP、0xF1 SYSVER です。
未実装番号はキャリセットで戻ります。

ファイル層の主な入口:

| 番号 | サービス | 用途 |
|---|---|---|
| 0x41 | FS_LOAD | 名前指定ロード（記録アドレスへ） |
| 0x42 | FS_BEGIN | 層状態の確立（現ドライブ） |
| 0x44 | FS_WRITE | 割当て込み書込み（全体） |
| 0x47 | FS_FIND | 名前によるエントリ検索 |
| 0x51/0x52 | FS_ALLOC/FS_COMMIT | ストリーミング割当て・確定 |
| 0x53–0x5E | FS2 系 | FIND/ALLOC/COMMIT/DELETE/MKDIR/RMDIR/PATH/LINK/FORMAT/ENUM/RENAME/REBUILD |
| 0x5F | ENV | PATH/LIBPATH/cwd |

FS_WRITE/FS_LOAD の引数は NAMEBUF（10文字・
空白詰め）と共有セル（転送元・長さ・セクタ数・
記録ロードアドレス）で渡します。共有セルの
アドレスは機種固有です（X1 の値は第1分冊
作例の EQU 参照）。呼出し直前に設定し、
呼出しを跨いで依存しないでください。
FS_WRITE の後は名前を置き直し、FS_BEGIN を
経てから FS_LOAD する順序が実走で確認できた
正しい形です。

## 第2章 開発ツール群詳細

作中ではツール群は TinyBASIC 製で癖が強いと
されます。再現側のツール群は実装言語が混在し、
癖は各個別文書に明記されています。ここでは
システムプログラミングに必要な分を詳細に、
他は入口だけを示します。

### EDAS / NEWASM（アセンブラ）

第1分冊第3章のとおりです。EDAS は行エディタ
合体（テキスト4KB、行72文字）、NEWASM は単体
（ストリーミング、ドライブ番号トークン、
RELOC/TOSR 出力、TOSOBJ 出力）。
NEWASM の TOSOBJ 出力は先頭に `TOSOBJ`、
`EXT`/`PUB` 宣言を置く形で、CC の `-S` 出力を
手入れして再アセンブルすることも、アセンブリ
モジュールを SAR アーカイブに収めて TLINK に
引き込ませることもできます。ORG は使えません。
シンボル照合は大小区別なし（最初に現れた綴りが
保持されます）、シンボル名は最大18文字です。
詳細は [programs/edas.md](programs/edas.md)、
[programs/newasm.md](programs/newasm.md) です。

### M4（マクロプロセッサ）

NEWASM にマクロ・条件アセンブルが無いため、
前段で展開します。GNU m4 のサブセットです。
収録は `cc2.d88`（`.CFIO` と TLINK 同盤）、
NEWASM 向けマクロ定義集 `MACRO.M4` 併録です。
NEWASM 本体は `uni.d88` 収録のため、作業盤か
RAMDISK へ複写して使ってください。

```
r m4
g 4000 SRC.M4
g 4000 -DDEBUG -o OUT.Z80 SRC.M4
```

引数形式で無人完走し、通常実行ではバナーを
出しません（`-V` でバナーのみ）。標準出力は
展開結果のデータだけです。ファイル名はルート名
のみ（階層パス不可、CFIO の既存制限）。
`-o` 出力は上限8,192バイト、FS1/TOSD 媒体では
実質2,048バイトまでです。大きな出力は
リダイレクトを使ってください。

**M4 自体は CC でビルドされています**
（C 実装6分割をホスト CC でコンパイルし TLINK で
リンク。stdio はリンクせず CFIO 入口を直接
呼びます）。つまり「CC で書いて TLINK で
リンクする」経路の実例が M4 です。ただし
それは DOS 側の経路であり、TOS のセルフビルド
（Z80 アセンブリ＋TinyBASIC＋SmallC を手作業で
ビルド）とは別物です。混同しないでください。
詳細は [programs/m4.md](programs/m4.md) です。

### TLINK / SAR（リンカー・アーカイバ）

TLINK は TOSOBJ 1 オブジェクトと TOSAR 1
アーカイブ（UNIX の `.a` 相当）を機上でリンクし、
平坦バイナリまたは `-r` で TOSR 再配置可能
イメージを書きます。配置・解決・再配置の意味論は
ホスト側 tlink と同一で、同じモジュール群なら
出力はバイト一致します。アーカイブからは
未定義シンボルを定義するメンバーだけが
引き込まれます。

```
r tlink
g 4000 [-v] [-r] [-d0|-d1] OUT BASE IN1 [IN2 ...]
g 4000 [-v] [-r] [-d0|-d1] OUT BASE @LIST
```

直接形式の入力は最大6件、`@LIST` は最大12件
（1行1モジュール名）。`-d0`/`-d1` は対象
ドライブで、入力と出力はすべて同じドライブです。
対話形式はありません。詳細は
[programs/tlink.md](programs/tlink.md) です。

### CC（フル K&R C）とそのライブラリ

CC は DOS 側の C コンパイラです。生成コードと
ライブラリ（`CLIB.A`/`CLIB2.A`/`CLIB3.A`/
`CLIB4.A`/`MATHLIB.A` 等の TOSOBJ アーカイブ、
ランタイム `CCRT.OBJ`）の呼出規約は、引数を
右→左に push、caller clean、IX フレーム
（IX+4＝第1引数）、戻り値は HL（long/float は
DE:HL）です。リンクは TLINK で `CCRT.OBJ` を
先頭に、自モジュール、ライブラリは
`CLIB4.A`→`CLIB3.A`→`CLIB2.A`→`CLIB.A` の順
（printf 使用時は `MATHLIB.A` も必須）、
BASE 4000 です。アセンブリモジュールは NEWASM で
TOSOBJ 化して同じリンクに乗せられます。
詳細は [lang-cc.md](lang-cc.md)、
[abi.md](abi.md)、[programs/cc.md](programs/cc.md)
です。

### その他のツール

MON（モニタ）、DISASM（逆アセンブル）、
FILER/CFILER（ファイル管理）、標準外部コマンド
（COPY/DEL/REN/NEWFILE/MKDIR/DELDIR/DIR/PWD/CWD、
DIR と COPY には階層対応 `-r`）、F 系ツール
（外来形式の閲覧・複写・初期化）、MKTAPE/MKTOSD
（起動媒体作成）、HELP/MAN（文書）。
収録盤は [disk-overview.md](disk-overview.md)、
逆引きは [disk-reverse-index.md](disk-reverse-index.md)、
個別文書は [programs/index.md](programs/index.md)
です。フィルター系コマンドは引数形式で無言、
標準出力はデータのみが原則です。

## 第3章 SmallCで書く（SCC/SCI）

SmallC は C のサブセットです。SCC がコンパイラ
（TOSR 実行ファイルを書く）、SCI がインタープリタ
（関数単位の遅延 JIT）で、同じソースは同じ結果を
返します。収録は `smallc.d88` です。

```
r scc
g 4000
SRC: book2.c
OUT: book2
OK 1714
r book2
g 8000
```

（数値は作例の実測です。）SCC/SCI とも
コンパイラオーバーレイ（SCC は `.SCCOVL`
0xB2C0 配置、SCI は `.SCIOVL6` 0xB280 配置。SCC の `.OBJ` 出力には `.SCCOBJ` も必要です）がカレント
ドライブに必要です。無い場合はエラー7です。
ソース・オーバーレイ・出力はカレントドライブに
追随するため、RD0 へ複写してカレントを RD0 へ
移せば言語盤を抜いたまま編集・実行ループが
回ります。本体とオーバーレイは同じ世代の組で
使ってください。

言語の要点（詳細は [lang-smallc.md](lang-smallc.md)）:

- 型は `int`（16ビット符号付き）、`char`
  （8ビット符号なし）、`void`、`struct`/`union` と
  `typedef` の別名。`unsigned`/`signed`/`short`/
  `long`/`const` 等の修飾子は一括受理します
  （符号性は区別せず、`short`/`long` は16ビット
  `int`、`const` 等は強制しません）。
  ポインタは1段だけ、配列は1次元・サイズ定数。
- 初期化子は書けません。代入文で入れてください。
- `switch`/`goto`/`enum`/
  `float`/`double` はありません
  （意図的空きセル。`enum` は `#define` で代替）。
- プリプロセッサは `#include`（入れ子2段）、
  オブジェクト形式・関数形式マクロ、
  `#ifdef`/`#ifndef`/`#else`/`#endif`、`#undef`。
  マクロ置換は30バイトまでです。
- `main(argc, argv)` で引数を受けられます
  （最大8個。`argv` は `int *`）。
- 組み込み関数（使うものだけリンクされます）:
  `printf`（`%d %u %c %s %%`、戻り値は常に0）、
  `puts`、`putchar`、`getchar`（EOF 無し）、
  `gets`（バッファ81バイト必要）、`input`、
  `locate`、`cls`、`inkey`、`stick`、`vsync`、
  `peek`/`poke`、`signal`/`raise`（SCC 版は SIGINT のみ。他信号は CC 版のみ。
  戻る前に `signal(SIGINT, SIG_DFL)` で解除）。
  SCC のみ `fsave`/`fload`（像全体の保存・
  ファイル全体の読込み）と `rd`/`wr`
  （ワード単位メモリ読み書き）があります。
- `printf` の書式中の `\n` は LF のみで、行頭へ
  戻りません。改行は `puts("")` 等で CR+LF を
  出してください。作例でもそうしています。
- 上限: 生成ファイル12,992バイト、グローバル
  20個、関数 SCC/SCI とも24個、識別子15文字。
  トップレベル関数・グローバルには
  `static`/`extern` が付けられます。分割
  コンパイルは SCC の `.OBJ` 出力＋ TLINK＋
  `SCCLIB.A` で行います（SCI は単一ソース常駐）。

ファイル入出力は `.CFIO` 経由です。ディスク上に
TOSD ファイル `.CFIO` が必要で、プログラム開始時に
0x9000 へ自動で読み込まれます（`smallc.d88` と
`shell.d88` に入っています）。同時に開ける
ファイルは1本だけです。

| 関数 | 規約 |
|---|---|
| `int fopen(char *name, char *mode)` | mode は `"r"`/`"w"`。成功で `FILE *`（不透明ポインタ）、失敗で0（`.CFIO` 無しも0） |
| `int fclose(int h)` | 成功0、失敗-1 |
| `int fgetc(int h)` | 1バイト、EOF・エラーで-1 |
| `int fputc(int c, int h)` | 書いたバイト、失敗で-1 |
| `int fflush(int h)` | 閉じずに書き出し。成功0、失敗-1（CFIO 版5以降が必要） |
| `char *fgets(char *buf, int n, int h)` | 最大 n-1 バイト、改行保持、EOF で NULL |
| `int fputs(char *s, int h)` | 成功0、失敗-1（ISO C の「非負」とは異なります） |
| `int fread(char *ptr, int size, int n, int fp)` | CC stdio 形。読み切れた項目数（SCC／SCI 共通） |
| `int fwrite(char *ptr, int size, int n, int fp)` | CC stdio 形。書き切れた項目数（SCC／SCI 共通） |

TOSD/FS1 への書き込みは RAM に溜めて
`fclose` で確定します。上限は2,048バイトで、
超えると `fputc` が -1 を返します。開いた時点では
既存ファイルは切り詰められません。形式は自動
判別し、CP/M ディスクへ書くときはコンソールで
確認します。Scheme 呼び出し（`.SCMCORE`）と
ファイル入出力は同じ 0x9000 席のため同時には
使えません（Scheme 側が優先され、`fopen` は
0 を返します）。

## 第4章 SmallCの壁（隠さない）

ここが本書で最も重要な節です。SmallC で書く
ときに当たる壁を、回避策と一緒に明記します。

### CC用ライブラリはまだそのまま使えません

呼出規約は 2026-12-24 に CC と統一しました
（第1引数が最下位アドレス、源順に昇順。
`int`/`char`/ポインタ引数のみ）。SCC の `.OBJ`
出力＋ TLINK で他モジュールとリンクする経路も
あります。`CLIB.A`/`CLIB2.A`/`MATHLIB.A`
等の CC 用 TOSOBJ アーカイブも、SCC 用 crt の
`SCCRT.OBJ` を入口にして使えます（2026-12-24
実証。同名関数はリンク順で CC 版が勝ちます。
[lang-smallc.md](lang-smallc.md)）。SCC 自体にはオブジェクト／
アーカイブ入力が無く、リンクは TLINK の仕事です。

組み込みに無い関数（例：`strlen`）は未定義
エラー E2 になります（2026-12-21 実測）。
CC のヘッダ（`stdio.h` 等）は `typedef` 等を
使うため取り込めません。必要な関数は自分で
書いて `#include` するか、ソースに直接書いて
ください。それが SmallC の正規の使い方です。

### 実際に使えるもの・使えないもの

| 観点 | 使える | 使えない／空きセル |
|---|---|---|
| ライブラリ | 組み込み clib（第3章）、自作 `#include` ソース | CC 用アーカイブ全般、CC ヘッダ |
| リンク | SCC が単独で TOSR を出す。TLINK 不要 | SCC 出力への後段リンク、分割コンパイル |
| アセンブリ連携 | `peek`/`poke`/`rd`/`wr`、IOCS 席への間接的アクセスは自前コードで | 専用 CALL 文なし。アセンブリモジュールのリンクなし |
| 外部実行 | ― | SmallC から他プログラムを起動して戻る手段なし |
| Scheme | `scmeval`/`scmcall`（整数のみ）、`scmbind` | 統一 ABI（S式文字列往復）消費者は未了。CFIO と排他 |
| ファイル | `.CFIO` 経由 fopen 系（1本、書込み2,048バイト上限） | 同時複数オープン、2,048バイト超の TOSD/FS1 書込み（`fsave` で全体保存は可） |
| 言語 | struct/union、関数形式マクロ、`#ifdef`、`sizeof`、`gets`、`signal` | typedef/enum/float/long/switch/goto、初期化子、ポインタのポインタ |
| 自己拡張 | SCCSELF1–5 ソース収録。足りない機能はソースを直して足す | SCCSELF は int のみの最小サブセット（fopen 系なし） |

SCCSELF は SmallC 自身で書かれたコンパイラの
ソース（5段構成、`smallc.d88` 収録）です。
SCC でコンパイルすれば SmallC サブセット用
コンパイラが得られ、自分自身も再生成できます。
「足りない機能はソースを直して自分で足して
ください」という形であり、壁の裏側にある
出口です。手順と制限は
[lang-smallc.md](lang-smallc.md) の SCCSELF 節と
[programs/smallc.md](programs/smallc.md) を
見てください。

### CCとの使い分け

- TOS のセルフビルド範囲（展示）で書くなら
  SmallC（と Z80 アセンブリ、TinyBASIC）です。
  手作業ビルドが前提です。
- DOS メインラインで大きなプログラムを書くなら
  CC＋TLINK＋ライブラリ群です。M4 がその実例です。
- 両者のソース・ライブラリ・規約は互換では
  ありません。移植は書き直しとして扱ってください。

## 第5章 作例 BOOK2（打てば通る）

`BOOK2.TXT` へ書き、読み戻して表示する
SmallC プログラムです。ファイル入出力まで
含みます。`.CFIO` のある盤（smallc.d88）で
実行してください。

```c
/* BOOK2.C - write BOOK2.TXT, read it back, print it.
   Needs .CFIO on the same disk (smallc.d88 has it). */
int main()
{
    int h;
    int c;
    int n;

    puts("BOOK2 SMALLC START");
    h = fopen("BOOK2.TXT", "w");
    if (h == 0) {
        puts("BOOK2 NG OPEN-W");
        return 1;
    }
    fputs("HELLO FROM BOOK2\r\n", h);
    if (fclose(h) != 0) {
        puts("BOOK2 NG CLOSE");
        return 1;
    }
    h = fopen("BOOK2.TXT", "r");
    if (h == 0) {
        puts("BOOK2 NG OPEN-R");
        return 1;
    }
    n = 0;
    c = fgetc(h);
    while (c >= 0) {
        putchar(c);
        n++;
        c = fgetc(h);
    }
    fclose(h);
    printf("BOOK2 OK %d BYTES", n);
    puts("");
    return 0;
}
```

実行手順:

```
>r scc
>g 4000
SCC
SRC: book2.c
OUT: book2
OK 1714
>r book2
BOOK2 LOADED 8000
>g 8000
BOOK2 SMALLC START
HELLO FROM BOOK2
BOOK2 OK 18 BYTES
```

読み方:

- `fopen` の失敗は0、成功は `FILE *`（不透明
  ポインタ）です。NULL チェックのつもりで
  `if (!h)` と書いても同じですが、本書では
  明示的に `h == 0` と書きます。
- 書込みは `fclose` で確定します。閉じ忘れると
  ファイルは残りません。戻り値も確認してください。
- ファイル中の改行は `\r\n` です。`\n` だけでは
  表示時に行頭へ戻りません。
- `printf` の後に `puts("")` で改行しています
  （`printf` の `\n` は LF のみのため）。
- 同時に開けるのは1本だけなので、書いて閉じて
  から読み直しています。

xmil 実走確認済み（2026-12-22、X1 構成。
SCC OK 1714バイト、BOOK2 OK 18 BYTES 表示）。
**実機未検証です。**

## 次の教材：有名アルゴリズム（ALGO.C）

SmallC が書けるようになったら、次は
[algorithms.md](algorithms.md) の教育用
ライブラリ `ALGO.C` とサンプル3本
（`ALGOSAMP.C`〜`ALGOSAM3.C`、`smallc.d88`
収録）です。整列・探索・文字列・グラフ・
数値・圧縮／暗号（教材版）を、ライブラリ部と
サンプル部に分けて収録しています。`#include`
で取り込む形、SCI の16関数上限に合わせた
節選択、対象マトリクスと空きセルの理由は
同文書が正本です。圧縮／暗号の実用ツール群は
別項目であり、ここは教材です。**実機未検証**
（xmil 実走のみ）。

## 対称性マトリクス（空きセルの明記）

| 観点 | TOS（本書範囲） | DOS | 空きセル／理由 |
|---|---|---|---|
| シェル | TMSH | TISH（TMSH はモニターシェル） | TOS に TISH なし（凍結） |
| FS | FS0/FS1、FS2/FS3 は外来形式 | FS2 通常、FS3 へ | FS3 未実装 |
| デバイス | FD0/RD0/MM0/MT0、指定は `0`/`1` | 記述子形式、SG0: 等公開 | TOS の台帳直接操作は DDMAP 公表範囲のみ |
| IOCS | 席0–36、RST 08H 番号形式 | 同左 | 機種差席（17–19等）は機種単位で見る |
| アセンブラ | EDAS/NEWASM | 同左＋M4 前段 | マクロは M4 担当、条件アセンブルなし |
| リンク | 手作業（SCC 単独、EDAS 保存） | TLINK/SAR、CC ライブラリ | SCC へのアーカイブ入力なし（壁） |
| C | SmallC（組み込み clib のみ） | CC（フル K&R、ライブラリ群） | 規約逆・互換なし（壁） |
| ファイル | FS_WRITE/FS_LOAD、CFIO fopen 系 | FS2 系サービス、階層パス | アセンブリ用ストリーム接口、共有セル非依存接口は空き |
| テープ | 追加保存・アーカイブのみ | MT0: 規約対象 | TOS 直接実行なし（凍結） |
| 検証 | xmil 実走 | 同左 | 実機未検証 |

## 詰まったら

本書の手順どおりに打って通らなければ、それは
文書欠陥です。詰まった箇所（盤名、打った
コマンド、画面表示）を記録して報告してください。
既知の空きセル（上のマトリクスと第1分冊の
マトリクス）に当たった場合は、その旨を明記して
報告してください。空きセルを埋めるかどうかは
後続項目の判断であり、本書で勝手に確定しません。
