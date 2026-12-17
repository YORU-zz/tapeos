# CC：フル K&R C コンパイラ

TapeOS 上で動く C コンパイラです。SmallC（SCC／SCI）と違い、
構造体・共用体・列挙型・ビットフィールド・`long`・関数
ポインタ・可変長引数まで扱う、ほぼフルセットの C を
コンパイルして TOSOBJ 1 オブジェクトを出力します。リンクは
TLINK が行います。言語仕様は [../lang-cc.md](../lang-cc.md)
を参照してください。

収録は専用盤 `images/cc.d88` と相方盤
`images/cc2.d88` です。CC 一式（常駐 32,734
バイト＋オーバーレイ15本 77,750 バイト、合計 100KB 超）が
UNI DISK 3枚目（`images/uni3.d88`）の空きに収まらないため、
標準シェル起動可能な専用イメージとして切り出しています。
cc.d88 には CC と `.CC1.OVL`〜`.CCF.OVL`、ランタイム
`CCRT.OBJ` とライブラリアーカイブ `CLIB.A`
（`STDIO.OBJ`／`PRINTF.OBJ`／`STRING.OBJ`／
`STDLIB.OBJ` のメンバー）と `CLIB2.A`
（`MALLOC.OBJ`。`malloc` 系。`CLIB.A` の64KB上限で分離）と `MATHLIB.A`
（`FCORE.OBJ`／`FCORE2.OBJ`。浮動小数点演算と
`printf %f` 書式化）とヘッダ
（`STDIO.H`／`STRING.H`／`STDLIB.H`）、
サンプル `SAMPLE.C`、TLINK、
.FSMVEN／.FS2MOD／FS2UTL（FS1 目録走査）、.EPOOL、
.CFIO、HOOKSV が入っています。SAR／TMAKE／`MATH.H` は
`-S` 用オーバーレイ（`.CCD.OVL`〜`.CCF.OVL`）の収録のため
cc.d88 から外し、cc2.d88 側に残してあります（2026-12-17）。
NEWASM は cc.d88 には入っていません（uni.d88 収録）。
`-S` 出力をアセンブルする場合は、`.Z80` を作業盤／
RAMDISK へ写して uni.d88 側で NEWASM を回すか、
NEWASM を作業盤へ複写してください。
そのまま作業盤として使えます。
浮動小数点対応で1枚に収まらなくなった分は
cc2.d88 にあります。`MATHLIB2.A`（`math.h` の
数学関数）、`SCHEME.A`（`printf %f` 追加で
`CLIB.A` から分離。scheme を使うリンクには追加が
必要です）、`MATH.H`、自己検査サンプル
`MATHSAMP.C`／`MATHSMP2.C`、`SCHEME.H`／`SCMLIB.H`／
`SCMSAMP.C`／`SCMSAMP` と SCMCORE（ゲートv8。数値塔モジュール`.SCMCORE2`は収録していません）、
C版ツール [CCAT／CWC／CGREP](c-tools.md)
（実行ファイルのみ）、TLINK／SAR／TMAKE／
COPY／DIR／ECHO／TRUE／FALSE です。数学関数や
scheme をリンクする場合は、cc2.d88 から
アーカイブを作業盤へ複写するか、cc2.d88 側で
リンクしてください。

## 起動形式

```
r cc
g 4000 SRC.C OUT.OBJ
g 4000 -S SRC.C OUT.Z80
g 4000 -V
```

- 引数形式です（ロードマップ82の引数規約）。対話入力は
  ありません。通常実行ではバナーを表示しません。
  `-V`／`--version`（第1引数）でバナーだけ表示します。
- 入力・出力ファイル名は、カレントドライブのルート直下の
  1〜10文字の名前です。`FD0:`／`RD0:` 接頭辞と先頭の `/`
  は付けられます。10文字を超える名前、サブディレクトリ、
  予約ドライブ（`FD1:`／`HD0:`）と `RD1:`（CC は未対応）は切り詰めずに
  拒否します。FS1 ver.1 媒体ではルート互換接口で読み書き
  します。
- `#include "…"` も同じ名前規則で、カレントドライブの
  ルートから読みます（入れ子は深さ4まで）。
- 終了コード：成功 0、コンパイルエラー・使い方・作業
  バッファ取得失敗（GRAM モードでの GRAM 競合など）は
  1 です。
- CC 本体と `.CC1.OVL`〜`.CCF.OVL` の15本は、起動時の
  カレントドライブのルートに揃っている必要があります。
  欠けていると `CC: NO .CCn.OVL` と表示して起動しません。

## `-S`：アセンブリ出力（.Z80）

`g 4000 -S SRC.C OUT.Z80` で、TOSOBJ の代わりに
手入れ可能なアセンブリテキストを出力します
（2026-12-17 追加）。形式は NEWASM の TOSOBJ 入力形式
そのもので、先頭に `TOSOBJ` 擬似命令、続いて参照する
外部シンボルの `EXT` 宣言、公開シンボルの `PUB` 宣言、
ラベル付きの命令列・`DB`／`DW` データ・`DS` の BSS が
並びます。生成コードとピープホール最適化は `.OBJ`
経路と同一で、出力は生成済みコードをラベル・再配置
情報で注釈しながら逆アセンブルしたものです。

```
r cc
g 4000 -S HELLO.C HELLO.Z80
（HELLO.Z80 をエディタで手入れ）
r newasm
g 4000 HELLO.Z80 HELLO.OBJ
r tlink
g 4000 HELLO 4000 @LINK.LST
```

NEWASM が出す TOSOBJ は `.OBJ` 経路のものと等価です
（配置・再配置は TLINK 側で同一に解決されます）。
逆に、アセンブラで書いたモジュールも NEWASM の
`TOSOBJ`／`EXT`／`PUB` で TOSOBJ 化でき、SAR で
ライブラリアーカイブに収録できます
（[newasm.md](newasm.md) 参照）。

制限：NEWASM のシンボル照合は大文字小文字を区別
しないため（EDAS 方言）、大文字小文字だけが違う
シンボル（例：`foo` と `Foo`）が同じ翻訳単位にあると
`-S` 経路では衝突します。`.OBJ` 経路は影響を受け
ません。静的シンボルは `S<プール位置>_<名前>` 形式の
ラベルになり、内部ラベルは `L<番号>` です。

サンプルのコンパイル→リンク→実行は次のとおりです。

```
r cc
g 4000 SAMPLE.C SAMPLE.OBJ
r tlink
g 4000 SAMPLE 4000 @LINK.LST
r sample
g 4000
```

`LINK.LST` は `CCRT.OBJ`／`SAMPLE.OBJ`／`CLIB.A`／
`CLIB2.A`／`MATHLIB.A` の一覧です（`printf` の `%f` 書式化が
`MATHLIB.A` の `__ftoa` を参照するため）。
TLINK はアーカイブから必要なメンバーだけを
引き込みます（[sar.md](sar.md)）。`math.h` の
数学関数を使う場合は cc2.d88 の `MATHLIB2.A` を、
scheme を使う場合は `SCHEME.A` をリストへ
追加してください（scmlib を使う場合は `CLIB.A` より
前に置くこと。SCMLIB メンバーが CLIB の文字列
メンバーを必要とし、TLINK は前のアーカイブを
再走査しません）。直接形式は標準シェルの
64バイト引数バッファに収まらないため `@LIST` 形式を
使います。生成プログラムは 0x4000
ロードで、`main(argc, argv)` に標準シェルの引数が渡ります。
サンプルは再帰・構造体・ビットフィールド・共用体・列挙型・
`long`・文字列・ファイル書き込みと読み戻しを自己検証し、
最後に `CC SAMPLE OK` と表示します。

## 構成（常駐＋オーバーレイ＋EMM／GRAM）

- 常駐イメージ `CC` は 0x4000〜0xBFDD（32,734バイト、
  上限 32,768バイト）です。ランタイム、プラットフォーム層
  の常駐部、使用頻度の高い翻訳単位、オーバーレイ管理者と
  100本のスタブが入っています。ファイルの開閉など冷たい
  プラットフォームコードはオーバーレイ側の翻訳単位
  （`src/toscold.c`）にあります。
- 残りの翻訳単位は15本のオーバーレイ
  （`.CC1.OVL`〜`.CCF.OVL`、合計 77,750バイト）に分かれ、
  `-S` の逆アセンブラは `.CCD.OVL`〜`.CCF.OVL` の
  3本（翻訳単位 cc35〜cc37）に入っています。
  席 0xC000〜0xD7FF（容量 6,144バイト）へ読み替えて
  実行します。スタックは 0xD800〜0xDFFF です。
- EMM がある環境では、起動時に全オーバーレイを EMM
  プールへ先読みして切り替えを高速化します（cc.d88 の
  EPOOL がこれを支えます）。EMM が無い場合は FD／
  RAMDISK からのセクタ読み込みに落ちますが、切り替えが
  多いため実用上かなり遅くなります。
- コンパイラの作業バッファ（前処理結果・コード・データ・
  再配置・ラベル・文字列プール）は、EMM にオーバーレイ
  全体と合わせて確保できる場合は同じ EMM 割当て内に
  置きます（EMM モード、合計 89,088バイト）。この場合
  GRAM には触れず GRAMST トークンも取らないため、GRAM
  を他者（JCON や GRAM RAMDISK）が所有していても起動
  できます。ただし JCON／HOOKSV／IME／RMM の常駐体は
  0x9000 席（メインメモリプール）で CC 常駐像
  （0x4000〜0xBFDD）と重なります。以前は JCON 導入中に
  `r cc` すると常駐体が上書きされ、プロンプトに戻り
  ませんでした（実測）。現在は標準シェルの `r` が
  ロード前に席の生存を見て、
  `HOOK LIVE IN POOL: OFF/STOP FIRST` と表示して
  明示拒否します（共存ではなく拒否による解消です）。
  CC を使う前に JCON／IME を OFF し、HOOKSV を STOP
  してください（例：`r jcon` → `g 4000 OFF` →
  `r hooksv` → `g 4000 STOP` → `r cc`）。CC 終了後は
  `n i` でプールを初期化し直してから HOOKSV／JCON を
  再導入してください。
  バッファ上限も EMM モードでは引き上がります（下表）。
- EMM が無い、またはオーバーレイ分しか確保できない
  場合は従来の GRAM モードに落ちます。作業バッファ
  （合計48KB）は GRAM に置き、所有は GRAMST トークン
  `C` で管理します。JCON や GRAM RAMDISK が GRAM を
  所有している間は CC は起動できず、`CC: NO GRAM` と
  表示して終了します。

作業バッファの上限はモードで変わります。

| 領域 | GRAM モード | EMM モード |
|---|---|---|
| 前処理結果 | 20,480 | 31,744 |
| コード | 12,288 | 24,576 |
| データ | 3,072 | 8,192 |
| 再配置 | 768件 | 1,536件 |
| ラベル | 512件 | 1,024件 |
| 文字列プール | 4,096 | 8,192 |

表の上限（シンボル320、型256、構造体40、フィールド160、
マクロ96）はモードによらず共通です。
- 席 0xC000〜 は 0xD000 のドライバ常駐域と重なります。
  EPOOL は先読みの間だけ使い、FS サービスは必要に応じて
  モジュールを読み直す前提で動きます。

## ライブラリ

生成プログラム用の最小ライブラリを同梱します。
ランタイム `CCRT.OBJ` は明示リンク、残りは TOSAR 1
アーカイブ（`CLIB.A`／`CLIB2.A`／`MATHLIB.A` は cc.d88、
`MATHLIB2.A`／`SCHEME.A` は cc2.d88）で、TLINK が
必要なメンバーだけを引き込みます（[sar.md](sar.md)）。
詳細は
[../lang-cc.md](../lang-cc.md) の「ライブラリ」を参照して
ください。要点だけ挙げます。

- `stdio`：CFIO（0x9000 席）経由のファイル入出力。
  CFIO 版3以降では `FOPEN_MAX`（4）本まで同時に開け
  ます（旧版 CFIO では1本に縮退）。モードは
  `"r"`／`"w"` のみです。書き込みは
  CFIO に溜めて `fclose` で確定するため、`fclose` が
  失敗することがあります。`stdin` は GETLIN による行入力
  （エコー・編集あり）、`_getch()` は生の KEYIN です。
  `printf` 系は `%d %i %u %x %X %c %s %%`、フラグ・幅・
  精度・`%l` 形式と、浮動小数点の
  `%f`／`%e`／`%g`（大文字形含む）に対応します。
  書式化は `MATHLIB.A` の `__ftoa` が担うため、
  `printf` を使うプログラムは `MATHLIB.A` も
  リンクします。
- `string`：`strlen`／`strcpy`／`strncpy`／`strcat`／
  `strcmp`／`strncmp`／`memcpy`／`memset`／`memcmp`。
- `stdlib`：`atoi`／`abs`／`malloc`／`calloc`／
  `realloc`／`free`（`CLIB2.A`）／`exit`／`system`／
  `exec`／`signal`。ヒープはプログラム像の後ろ
  （リンカ定義の `__end`）から 0x9000 まで、像が
  プール席を占める場合は 0xC600 までです。`system`／`exec` は成功すると戻りません
  （子プログラムが呼び出し側を上書きし、終了コードは
  標準シェルへ直接渡ります）。`signal` は SIGINT のみで、
  HOOKSV が常駐している場合だけ使えます。
- 浮動小数点：`float`／`double` はどちらも
  IEEE 754 単精度で、演算・変換は `MATHLIB.A` の
  ライブラリ呼び出しに下ろします。`math.h` の
  数学関数（三角・exp／log／pow・`atof` 等）は
  cc2.d88 の `MATHLIB2.A` です。自己検査は
  `MATHSAMP.C`（`MATH OK`）と `MATHSMP2.C`
  （`MATH2 OK`）で、詳細は
  [../lang-cc.md](../lang-cc.md) の「math」を
  参照してください。

## 自己再生成とビルド

CC のソースは `src/cc00.c`〜`src/cc34.c` と `src/cc.h`、
プラットフォーム層 `src/tosplat.c`＋`src/toscold.c`（機上）／
`src/hostplat.c`（ホスト）、オーバーレイ管理
`src/ccovl.c`、ランタイム `src/ccrt.z80`、ライブラリ
`src/stdio.c`／`src/printf.c`／`src/string.c`／
`src/stdlib.c`／`src/malloc.c`／`src/scheme.c`／`src/fcore.c`／
`src/fcore2.c`／`src/math.c`／`src/math2.c`／
`src/math3.c` とヘッダ5本です。

第一世代はホストでのクロスビルドです。`tools/ccbuild.py`
が gcc でホスト版 CC を作り、その CC で全翻訳単位を
コンパイルし、pasmo でランタイムとオーバーレイ管理者を
アセンブルし、`tools/tlink.py` でリンクします。
`./build.sh` の一部として実行され、常駐上限（32,768
バイト）とオーバーレイ席容量（6,144バイト）を検査して、
超えればビルドを失敗させます。ホスト側の前提は gcc
（`$GCC` で差し替え可）と pasmo（`$PASMO`）です。

第二世代以降は機上 CC 自身が正本です。機上 CC で
コンパイラの翻訳単位をコンパイルした結果が、ホスト生成
オブジェクトと（モジュール名の大文字小文字を除き）
バイト一致することを確認しています（自己再生成の
第一歩）。全翻訳単位の機上再生成と、その結果での
再リンクまでは未検証です。

## 制限

- GRAM モード（EMM 無し、または EMM にオーバーレイ分
  しか確保できない場合）では、GRAM 所有の競合により
  JCON 導入中・GRAM RAMDISK 使用中は起動できません。
  EMM モードでは GRAM 競合では拒否されませんが、JCON
  等の常駐体との席の重なりがあるため、導入中は
  `r cc` 自体が明示拒否されます（上記）。TMAKE の
  レシピから CC を実行する経路と RESCTL の `i g`、
  TSCMSH 起動、生成プログラムの CFIO ロードは
  このガードの対象外です（席容量等のため）。JCON
  導入中はそちらでも CC／プール像をロードしないで
  ください。
- ファイル入出力は CFIO 経由で、版3以降の CFIO では
  `FOPEN_MAX`（4）本まで同時に開けます（ライブラリが
  文脈作業領域を持つため、stdio をリンクしたプログラムは
  約8.3KB大きくなります）。旧版 CFIO では1本に縮退します。
- `system`／`exec` は成功時に戻りません。戻る `system()`
  は呼び出し側の保存・復元設計が要るため未実装です。
- `signal` は SIGINT のみ、キー入力時にだけ配送されます
  （非同期配送はありません）。HOOKSV が無ければ
  `SIG_ERR` です。
- `float`／`double` は単精度のみで、倍精度は
  ありません（[../lang-cc.md](../lang-cc.md) 参照）。
  数学関数と scheme のアーカイブは cc2.d88 側に
  あるため、リンク時に盤の複写か入れ替えが
  要ります。
- 出力オブジェクトは最大 65,535 バイトです。ディスク
  満杯などで書き込みが途中で終わっても、現状は成功と
  区別が付かない場合があります。
- サンプルの機上リンクは TLINK の実表予約で収まります
  （スパン21,092バイト。以前は局所表を256件分固定で
  予約していたため `IMAGE TOO BIG (SPAN + SYMBOLS)`
  になっていました）。
- 実機での動作、FD のみ（EMM 無し）でのフルコンパイル
  所要時間、深い再帰を含むソースでのスタック消費は
  未検証です。コンパイラ自身のソース（cc14.c）の
  コンパイルでは最小 SP が 0xD81E で、スタック下限
  0xD800 に対して余裕はわずかでした。

## 関連文書

- [../lang-cc.md](../lang-cc.md)（CC 言語仕様とライブラリ）
- [tlink.md](tlink.md)（TLINK：機上リンカー）
- [tmake.md](tmake.md)（TMAKE：依存関係による再ビルド）
- [smallc.md](smallc.md)（SmallC：SCC／SCI。CC とは別系統）
- [jcon.md](jcon.md)（JCON：日本語コンソール。CC は EMM モードで GRAM 競合なし、常駐席は競合）

## ファイル指定の制限（2026-12-17棚卸し）

CC本体は `FD0:`／`RD0:` 接頭辞と先頭 `/` を付けられますが、10文字超の名前とサブディレクトリ指定は未対応です。階層パス上のソースは、カレントディレクトリを移すか短いルート名で指定してください。
