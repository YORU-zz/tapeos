# ABI 一覧と対称性（言語⇔機械語・言語⇔言語）

TapeOS の各言語・各層が「外とどう繋がるか」を1枚に
まとめた文書です。2026-12-19 の対称性チェック
（アセンブリから C ライブラリを呼ぶ方法、C から
呼ばれるアセンブリ関数、他言語も含む）で棚卸し
しました。正本の契約は
[interface-spec.md](interface-spec.md)、核サービスの
番号形式は [syscall.md](syscall.md) です。本書は
その案内と、空きセル（未対応）の明記が役割です。

## 対称性マトリクス（言語別）

凡例：○＝有り、△＝部分／条件付き、×＝明記された
無し、―＝無し（組込み一覧で確認）。列は
(1) 機械語ルーチン呼出・peek/poke、
(2) 機械語側→言語への登録・呼出（call-in）、
(3) Scheme ゲート呼出、(4) 外部プログラム実行。

| 言語 | (1) 機械語呼出 | (2) call-in | (3) Scheme | (4) 外部実行 |
|---|---|---|---|---|
| CC | ○ ポインタ・関数ポインタ、asm モジュールを NEWASM で TOSOBJ 化してリンク | △ リンク時 asm⇔C 相互呼出、signal/atexit/qsort コールバック、`scmbind`（下記） | ○ `scmeval`/`scmcall`＋統一 ABI `scmeval_sexpr`/`scmcall_argv` | △ `system`/`exec` は成功時戻らない |
| SmallC（SCC/SCI） | △ `peek`/`poke`。専用 CALL は無し。呼出規約は CC と統一（2026-12-24、int/char/ポインタ引数） | ○ `scmbind`、SCI は VECTAB 0xD600 経由で Scheme から呼出可 | ○ `scmeval`/`scmcall`＋統一 ABI `scmeval_sexpr`/`scmcall_argv`（CC と同名・同意味論） | ― |
| TinyBASIC | △ `peek`/`poke`。CALL は無し | △ 対話基盤を Scheme から VECTAB 経由で呼出可 | ○ `seval`/`scall`＋統一 ABI `sevalx`/`scallx`（文字列型が無いためバッファ形） | × 起動手段なしと明記 |
| YAHBI | ○ `PEEK`/`POKE`/`CALL` | ― | ○ `SEVAL`/`SCALL`＋統一 ABI `SEVAL$`/`SCALL$` | △ BASIC プログラムの LOAD/RUN のみ |
| WICS | ○ `PEEK`/`POKE`/`INP`/`OUT`/`USR`/`CALL`、`ASM` 埋込（コンパイラ専用） | ― | ― | ― |
| TSCM／SCMCORE | ○ `(call addr [val])`、`peek`/`poke`、TSCM は `seg-peek`/`seg-poke`/`syscall` | ○ TSCM `(primitive addr)` 登録（最大32個）、組込側はホストサービス登録（gate v4） | ○ 本体。ゲート v8、統一 ABI | ○ TSCM `(exec-program ...)` 戻る（要 EMM） |
| TinyPerl | ― | ― | ― | × `system`/`exec` は die と明記 |
| TinyPython | ― | ― | ― | ― |
| PocketJS | ― | ― | ― | ― |
| TinyProlog | ―（`call/1`〜`call/5` は述語呼出） | ― | ― | ―（`consult/1` は節読込のみ） |
| AWK | ― | ― | ― | ― |
| SED | ― | ― | ― | ― |
| TASH | ― | ― | ― | ○ 外部バイナリ実行して戻る（要 EMM＋PATHRUN）、`exec` |
| 古典 COBOL/FORTRAN/Pascal | ―（FORTRAN `CALL` は SUBROUTINE 呼出のみ） | ― | ― | ― |

空きセルの読み方：

- 言語棚系（Perl/Python/JS/Prolog/AWK/SED/古典）は
  機械語呼出・call-in・Scheme・外部実行の4列とも
  空きです。実装内部では `__cc_peek`/`__cc_poke`
  等を使っていますが、言語面には公開していません。
  公開する場合は本表の該当セルを埋める形で、
  規約（引数・戻り・エラー）を各言語仕様に書いて
  ください。
- 統一 ABI（S 式文字列往復）の消費者は CC／
  SmallC（SCC・SCI）／TinyBASIC／YAHBI の4言語
  です（2026-12-26、棚卸し B21 で追随）。形は
  言語の型に合わせます：C 系は `scmeval_sexpr`／
  `scmcall_argv`、文字列型の無い TinyBASIC は
  バッファ形 `sevalx`／`scallx`、YAHBI は
  `SEVAL$`／`SCALL$`。WICS・Tiny 言語棚は
  Scheme 列自体が空きのままです（上記）。
- 戻る外部実行は TSCM／TASH のみです。CC の
  `system`/`exec` は呼び出し側を上書きするため
  戻りません（[lang-cc.md](lang-cc.md) 参照）。

## CC ⇔ アセンブリ（呼出規約）

CC の生成コードとライブラリ（`CLIB.A` 等、C
ソースのコンパイル物＋ランタイム `CCRT.OBJ`）の
規約です。SmallC 用 `clib.z80` は規約が逆
（引数をソース順 push、IY フレーム）なので
混同しないでください。

### 引数・スタック

- 引数は**右→左に push、caller clean**（呼出側が
  捨てる）。メモリ上は第1引数が最低アドレスです。
  評価も右→左なので、引数式の副作用の順序も
  右からです。
- スロット幅：`char`/`short`/`int`/ポインタ/`enum`
  は2バイト（`char` は符号拡張、`unsigned char`
  はゼロ拡張して int 化）、`long`/`unsigned long`/
  `float`/`double` は4バイト（`push de; push hl`、
  低位ワードが低アドレス、値は DE:HL で DE が
  高位）。構造体引数（2026-12-29、B35）は偶数へ
  切り上げたサイズ（510バイトまで）をスタックへ
  コピーし、先頭バイトが低アドレスです。構造体
  戻り値は関数ごとの静的バッファへのポインタを
  HL で返します（再帰・入れ子で上書き）。
- 可変長引数に個数レジスタ等は無く、通常の
  スロット列だけです。`va_list` は最後の名前付き
  引数の次スロットへのポインタです。asm で可変長
  関数を書く場合は、書式文字列か個数引数から
  自力で知る形になります。
- **プロトタイプ変換は行われません。** スロット幅
  は実引数の型で決まります。`f(long)` に対して
  `f(1)` と書くと2バイトしか積まれず、以降の
  引数が全部ずれます。`long`/`float` 引数には
  `1L`／`1.0` のように型の合った実引数を書いて
  ください。未宣言関数は int 戻りと仮定されます。

### フレーム・戻り値・保存レジスタ

- C 関数は IX フレームです：**IX+0＝保存 IX、
  IX+2＝戻りアドレス、IX+4＝第1引数**（wide
  引数は IX+4＝低位、IX+6＝高位、次の実引数は
  4バイト先）。ローカルは IX の下です。
- 戻り値：`int`/ポインタ/`enum` は HL、
  `long`/`float`/`double` は DE:HL（DE が高位）。
  `char` 戻りは HL 全体が符号拡張され、
  `unsigned char` は H=0 です。`void` の HL は
  不定です。
- 構造体戻りは使わないでください。隠し引数は
  無く、実物は「struct のアドレスを HL で返し、
  代入側がコピーする」形のため、局所 struct を
  返すと解放済みフレームへのポインタになります。
  出力引数（ポインタ）で渡す形にしてください。
- 被呼側の必須保存：**IX と SP の均衡**。破壊可：
  AF/BC/DE/HL（フラグ含む）。IY は CC 生成
  コードが使わず、ランタイムもカーネル呼出の
  前後で保存するため事実上保存されますが、asm
  被呼側も IY は保存してください。裏レジスタ
  （EXX／EX AF,AF'）と割込み状態（IFF）には
  契約がありません。触る場合は完全復元し、
  DI のまま戻らない・無条件 EI しない、を
  守ってください。
- ランタイムのヘルパには静的スクラッチがある
  ため、割込み／シグナルハンドラから C
  ライブラリを呼ぶのは危険です（再入不可）。
- 構造体配置は2バイト境界整列で、サイズも
  2の倍数に切り上げられます。asm から C の
  struct を触る場合はこの前提でオフセットを
  数えてください。

### C から呼ばれるアセンブリ関数

```asm
        TOSOBJ
        EXT printf
        PUB myfunc
myfunc: push ix
        ld ix,0
        add ix,sp       ; 第1引数=(ix+4), 第2引数=(ix+6)
        ; ... 結果を HL（long/float は DE:HL）へ
        ld sp,ix
        pop ix
        ret             ; 引数は捨てない（caller clean）
```

C 側は通常のプロトタイプ宣言
（`int myfunc(int, long);`）で呼べます。

### アセンブリから C ライブラリを呼ぶ

```asm
        ld hl,arg2
        push hl         ; 右から積む
        ld hl,fmt
        push hl
        call printf
        pop bc
        pop bc          ; caller clean
```

`long`/`float` 値は DE:HL の形で
`push de; push hl` します。自分の IX/IY は
C 側が保存しますが、AF/BC/DE/HL は壊れる前提で
書いてください。

### シンボル・リンク手順

- シンボル名は無接頭辞・そのまま
  （`main`/`printf`/`__enter`）。`static` は
  外部参照不可です。非 static 名は18文字で
  切断されます。NEWASM は大文字小文字を区別
  しないため、`foo` と `Foo` は衝突します。
- asm モジュールは先頭に `TOSOBJ`、`EXT`/`PUB`
  宣言、`ORG` 不可で NEWASM により `.OBJ` 化
  します（[programs/newasm.md](programs/newasm.md)）。
  自己参照は TOSOBJ 再配置に任せ、絶対アドレス
  直書きをしないでください。
- リンクは TLINK で `CCRT.OBJ` を先頭に、次に
  自モジュール、ライブラリは
  `CLIB4.A`→`CLIB3.A`→`CLIB2.A`→`CLIB.A` の順
  （`printf` 使用時は `MATHLIB.A` も必須）、
  BASE 4000 です。入口はランタイムが
  `main(argc, argv)` を呼ぶ形なので、asm のみ
  でも `main` を PUB すれば同じ手順に乗ります。

## Scheme ゲート（SCMCORE）

- 呼出側（C／SmallC／TinyBASIC／YAHBI）→Scheme：
  整数形 `scmeval`/`scmcall`（各言語の綴りは
  上表）と、統一 ABI（S 式文字列往復、消費者4言語
  の形は上表）。値変換・エラーコードは各言語仕様と
  `scheme.h` が正本です。
- Scheme→ホスト機械語：`scmbind(name, addr, sig)`
  で名前＋シグネチャ登録し、Scheme からその
  名前で呼べます（ゲート版数4）。SmallC に
  加え、2026-12-20 に対称化として CC 版を
  `SCHEME.A` に追加しました（`scheme.h` 宣言）。
  `sig` は引数個数（0〜4）を bit0-2、文字列
  引数マスクを bit4-7、戻り型（0 整数、1 文字列、
  2 void）を bit8-9 に詰めたものです。戻り値は
  スロット（0〜5）、`addr` 0 で登録解除（戻り
  0）、エラーや SCMCORE が無い場合は -1 です。
  サービス側 ABI は DE＝argv（int16 列、正順。
  文字列引数は NUL 終端コピーへのポインタ、
  最大31文字）、C＝引数個数、戻りは HL、エラーは
  キャリー＋A＝エラーコードです。サービスは
  ゲート私用スタックで走り、ゲートへ再入したり
  スタックを切り替えたりしてはいけません。
  通常の C 関数はこの ABI に合わないため、
  サービスはアセンブリで書いてください。
- TSCM 単体版は `(primitive addr)` で機械語を
  手続き登録できます（最大32個、HL＝引数
  リスト／HL＝戻り値、ABI ヘッダ公開。
  [programs/tscm.md](programs/tscm.md)）。

## その他の層

- 核サービス：IOCS 席／シェルサービスへの直
  `CALL` と、RST 08H 番号形式が共存します
  （[syscall.md](syscall.md)）。ディスパッチャは
  AF/BC/DE/HL を壊さず対象へ飛ぶため、対象側の
  規約は直呼びと同一です。
- オーバーレイ／DLL 的な席差し替え、TOSR／RREL
  実行形式、FSMOD 形式モジュールは
  interface-spec の各節が正本です。
- ゲストラッパー（S-OS／CP/M／Hu-BASIC）は
  セッション中 page 0 ベクタを所有し、終了時に
  RST 08H ベクタを復元します（interface-spec
  §12.4）。ゲストセッション中は TapeOS の
  システムコールは使えません。
