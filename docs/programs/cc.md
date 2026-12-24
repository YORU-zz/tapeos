# CC：フル K&R C コンパイラ

TapeOS 上で動く C コンパイラです。SmallC（SCC／SCI）と違い、
構造体・共用体・列挙型・ビットフィールド・`long`・関数
ポインタ・可変長引数まで扱う、ほぼフルセットの C を
コンパイルして TOSOBJ 1 オブジェクトを出力します。リンクは
TLINK が行います。言語仕様は [../lang-cc.md](../lang-cc.md)
を参照してください。

プリプロセッサは別コマンド [CPP](cpp.md) に分離されて
います（2026-12-17）。CC の入力は CPP が出した前処理済み
テキスト（慣習として `.I`）で、生の `.C` を渡すと
`CC: … has # directives; run CPP first` と表示して
拒否します。

収録は専用盤 `images/cc.d88` と相方盤
`images/cc2.d88` です。CPP＋CC 一式（CPP 31,206
バイト、CC 常駐 32,240 バイト＋オーバーレイ13本
72,787 バイト、合計 100KB 超）が
UNI# DISK 3枚目（`images/uni3.d88`）の空きに収まらないため、
標準シェル起動可能な専用イメージとして切り出しています。
cc.d88 には CPP、CC（2026-12-24 に OVLA 単一ファイルへ移行し、常駐部とオーバーレイ13本は `/BIN/CC` 1ファイルに内包。自己同定は ENV 起動パス、フォールバックは `/BIN/CC`→ルート固定名→旧形式の `.CC1.OVL`〜`.CCD.OVL` 別ファイルで旧盤互換）、ランタイム
`CCRT.OBJ` とライブラリアーカイブ `CLIB.A`
（`STDIO.OBJ`／`STDIOF.OBJ`／`PRINTF.OBJ`／
`STRING.OBJ`／`CCOSRT.OBJ` のメンバー）と `MATHLIB.A`
（`FCORE.OBJ`／`FCORE2.OBJ`。浮動小数点演算と
`printf %f` 書式化）とヘッダ
（`STDIO.H`。`STRING.H`／`STDLIB.H` は CCRT.OBJ の
RELB 化と TLINK の TOSR `-r` 化で cc.d88 が溢れたため
cc3.d88 へ移りました、2026-12-18）、
.FSMVEN／.FS2MOD（FS1 目録走査）、.EPOOL、
.CFIO が入っています。SAR／TMAKE／`MATH.H` は
`-S` 用オーバーレイの収録のため cc.d88 から外し、
cc2.d88 側に残してあります（2026-12-17）。CPP の
収録場所を確保するため、`CLIB2.A`（`STDLIB.OBJ`／`MALLOC.OBJ` と標準関数の
第2半分。`CLIB.A` の64KB上限で分離）と HOOKSV、
`.HISTMOD`、`.DBGOVL` も cc.d88 から cc2.d88 へ
移りました（同日）。
TLINK は CC／CPP の階層ファイル指定対応で cc.d88 が
溢れたため cc2.d88／cc3.d88 側へ移りました
（2026-12-22。リンク前に cc2.d88 から RAMDISK へ
複写してください）。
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
`SCMSAMP.C` と SCMCORE（ゲートv8。数値塔モジュール`.SCMCORE2`は収録していません）、
C版ツール [CCAT／CWC／CGREP](c-tools.md)
（実行ファイルのみ）、TLINK／SAR／TMAKE／
COPY／DIR／ECHO／TRUE／FALSE、HOOKSV、
`.HISTMOD`、`.DBGOVL` です。`SCMSAMP` の実行
ファイルは `CLIB2.A` の収録場所確保のため外して
あります（`SCMSAMP.C` から CPP→CC→TLINK で再生成
できます）。数学関数や scheme、`malloc` をリンク
する場合は、cc2.d88 からアーカイブを作業盤／
RAMDISK へ複写するか、cc2.d88 側でリンクして
ください。

## 起動形式

```
r cpp
g 4000 SRC.C SRC.I
r cc
g 4000 SRC.I OUT.OBJ
g 4000 -S SRC.I OUT.Z80
g 4000 [-O0|-O1|-Os|-O2] SRC.I OUT.OBJ
g 4000 -V
```

- 引数形式です（ロードマップ82の引数規約）。対話入力は
  ありません。通常実行ではバナーを表示しません。
  `-V`／`--version`（第1引数）でバナーだけ表示します。
- 入力・出力ファイル名は共通ファイル指定規約
  （[../file-specification.md](../file-specification.md)）に
  従います（2026-12-22）。FS2 媒体では `FD0:/BIN/FOO.C` の
  ような階層パスと16文字までの成分名が使え、全体127文字
  までです。接頭辞なしはカレントドライブのカレント
  ディレクトリ相対です。ver.0／旧形式媒体ではルート直下
  1〜10文字までで、階層指定は明示拒否します。`RD1:`、
  `/DEV/*`、`SG0:` 等のセグメント記述子とワイルドカードは
  切り詰めずに拒否します（空きセル。stdio 経由は CFIO で
  到達できます）。区切りは `/` のみです。
- 入力は前処理済みテキストです。`#` 指示行を含む
  入力は `run CPP first` と表示して拒否します。
  コメントやマクロ使用が残った入力も字句解析で
  エラーになります。`#include` の解決は
  [CPP](cpp.md) 側の仕事です（同じ名前規則）。
- 終了コード：成功 0、コンパイルエラー・使い方・作業
  バッファ取得失敗（GRAM モードでの GRAM 競合など）は
  1 です。
- CC 本体と `.CC1.OVL`〜`.CCD.OVL` の13本は、起動時の
  カレントドライブのルートに揃っている必要があります。
  欠けていると `CC: NO .CCn.OVL` と表示して起動しません。

## `-S`：アセンブリ出力（.Z80）

`g 4000 -S SRC.I OUT.Z80` で、TOSOBJ の代わりに
手入れ可能なアセンブリテキストを出力します
（2026-12-17 追加）。形式は NEWASM の TOSOBJ 入力形式
そのもので、先頭に `TOSOBJ` 擬似命令、続いて参照する
外部シンボルの `EXT` 宣言、公開シンボルの `PUB` 宣言、
ラベル付きの命令列・`DB`／`DW` データ・`DS` の BSS が
並びます。生成コードとピープホール最適化は `.OBJ`
経路と同一で、出力は生成済みコードをラベル・再配置
情報で注釈しながら逆アセンブルしたものです。

```
r cpp
g 4000 HELLO.C HELLO.I
r cc
g 4000 -S HELLO.I HELLO.Z80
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

## 最適化水準（`-O0`／`-O1`／`-Os`／`-O2`）

`-S` と `-O*` は順序自由に併用できます。未知の `-`
オプションは使い方表示で拒否します（2026-12-19〜20）。

| 水準 | 内容 | 位置付け |
|---|---|---|
| `-O0` | ピープホール無効 | デバッグ・基準測定 |
| `-O1`（既定） | 従来ピープホール（前方 `jp`→`jr` 化、次命令へのジャンプ削除、push/pop・`ex de,hl` 対の相殺） | 従来出力とバイト同一 |
| `-Os` | サイズ優先（下記） | 席に収める用途 |
| `-O2`／`-O` | 速度優先（下記） | サイズ増と引き換えに高速化 |

`-Os` は、サイズを縮める変換だけを集めた水準です。

- 拡張ピープホール：ジャンプスレッディング、
  `ret` へのジャンプの `ret`／`ret cc` 化、次命令への
  条件ジャンプ削除（全条件）、分岐反転
  （`jr cc,+2`／無条件ジャンプ／ラベル → `jr !cc`）、
  無条件ジャンプ／`ret` 後方の到達不能コード削除、
  inc/dec レジスタ対の相殺。
- フレーム無し関数のプロローグは `call __enter`＋
  `dw 0`（5バイト）から `call __enter0`（3バイト）へ
  書き換えます。
- ローカルアドレス生成（`push ix`／`pop hl`／
  `ld de,変位`／`add hl,de` の7バイト）は、変位が
  符号付きバイトに収まり絶対値4以上の場合、
  `call __ixaddr`＋変位バイト（4バイト）になります。
- `char`→`int` 符号拡張はインライン4バイトから
  `call __sexthl`（3バイト）になります。

`-O2`／`-O` は、IX 相対ヘルパー（ローカル読み込み・
引数 push・store・零テスト・`++`）と間接参照
（`*p` 読み込み）をインライン化し、拡張ピープホールも
有効にします。ヘルパー呼び出し（4バイト前後）が
5〜7バイトのインライン列になるため、コードは
大きくなります。

実測（CC／CPP／ライブラリ／TASH／TPROLOG 等86翻訳単位、
2026-12-20）：合計サイズは `-O0` 224,075バイト、
`-O1` 218,321バイト、`-Os` 216,930バイト
（`-O1` 比 −0.64%）、`-O2` 237,467バイト
（`-O1` 比 +8.8%）。速度は自作 Z80 エミュレータ実測で
`-O2` が `-O1` 比およそ2〜3割高速です（fib＋sieve＋
loop で約 −22%、網羅テストで約 −33%）。`-Os` の
ヘルパー3本（`__enter0`／`__ixaddr`／`__sexthl`、
合計34バイト）は `CLIB.A` のアーカイブメンバー
`CCOSRT.OBJ` にあり、参照する `-Os` オブジェクトを
リンクする時だけ引き込まれます。小さいプログラム
では、呼び出し箇所の削減分がこれを下回る場合が
あります。実機未検証です。なお初版の `__enter0` は保存した IX 値へ戻る誤りがあり、フレーム無し関数を呼ぶ `-Os` プログラムが暴走しました（THSP の対話 `mes` で発見、2026-12-21）。2026-12-22 に修正し、CCTST を `-Os` ビルドにして回帰検査に含めています。

なお CC 本体・CPP・`CLIB.A` メンバー自体は
`-Os` でビルドしています（2026-12-20、最適化の
成長で cc.d88 が溢れたため。約700バイト回収）。
機上で CC を再生成する場合は `-Os` を付けないと
既定の `-O1` 出力になり、cc.d88 には収まりません。

空きセル：`long` 形のインライン化（効果が薄い）、
定数 push のヘルパー化（再配置の挿入が要る）、
引数後始末 `pop bc` 列のヘルパー化（`DE` 保存と
両立しない）は行っていません。

サンプルのコンパイル→リンク→実行は次のとおりです。
サンプル `SAMPLE.C` は容量のため cc.d88 から
smallc.d88 へ移りました（2026-12-18）。
サンプルは `malloc` を使うため、先に cc2.d88 から
`CLIB2.A` を RAMDISK へ複写し、smallc.d88 から
`SAMPLE.C` も RAMDISK へ複写してください
（RAMDISK が未初期化なら先に `i` で初期化します）。
サンプルは `string.h`／`stdlib.h` も使うため、
cc3.d88 から `STRING.H`／`STDLIB.H` も RAMDISK へ
複写してください（2026-12-18 に cc.d88 から移動）。
その後 cc.d88 に入れ替えます。

cc.d88 の空きは数レコードしかないため、生成物は
RAMDISK へ書きます。

```
r cpp
g 4000 RD0:SAMPLE.C RD0:SAMPLE.I
r cc
g 4000 RD0:SAMPLE.I RD0:SAMPLE.OBJ
r tlink
g 4000 RD0:SAMPLE 4000 @LINK.LST
u 1
r sample
g 4000
u 0
```

`LINK.LST` は `CCRT.OBJ`／`RD0:SAMPLE.OBJ`／
`RD0:CLIB2.A`／`CLIB.A`／`MATHLIB.A` の一覧です
（`printf` の `%f` 書式化が `MATHLIB.A` の
`__ftoa` を参照するため）。**`CLIB2.A` は
`CLIB.A` より前**に置いてください（CLIB2.A の
メンバーが CLIB.A の stdio 核を参照し、TLINK は
前のアーカイブを再走査しません）。stdio／string／
printf だけのプログラムでは `RD0:CLIB2.A` の行を
外せば RAMDISK への複写は不要です。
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

dd-mmap 実行用の TOSR イメージにする場合は、リンク時に
TLINK へ `-r` を付けます（`g 4000 -r RD0:SAMPLE 4000
@LINK.LST`）。CCRT.OBJ は RELB レコード付きで再配置
可能になっており（2026-12-18）、生成像は DDMAP exec／
PATHRUN `-x -r 配置先` で任意ページ配置実行できます。
旧ローダーでも原点 0x4000 配置ならそのまま実行できます。
機上 TLINK の `-r` はスパン許容がビットマップ分狭く、
サンプル級（スパン21,092バイト）は `IMAGE TOO BIG` に
なります。その場合はホスト側 `tools/tlink.py --reloc`
でリンクしてください（[tlink.md](tlink.md) 参照）。
サンプルは再帰・構造体・ビットフィールド・共用体・列挙型・
`long`・文字列・ファイル書き込みと読み戻しを自己検証し、
最後に `CC SAMPLE OK` と表示します。

## 構成（常駐＋オーバーレイ＋EMM／GRAM）

- 常駐イメージ `CC` は 0x4000〜0xBDF0（32,240バイト、
  上限 32,768バイト）です。ランタイム、プラットフォーム層
  の常駐部、使用頻度の高い翻訳単位、オーバーレイ管理者と
  89本のスタブが入っています。ファイルの開閉など冷たい
  プラットフォームコードはオーバーレイ側の翻訳単位
  （`src/toscold.c`）にあります。CPP 分離前は常駐
  32,734バイトで上限まで34バイトしかありませんでした。
- 残りの翻訳単位は13本のオーバーレイ
  （`.CC1.OVL`〜`.CCD.OVL`、合計 72,787バイト）に分かれ、
  `-S` の逆アセンブラは `.CCB.OVL`〜`.CCD.OVL` の
  3本（翻訳単位 cc35〜cc37）に入っています。
  プリプロセッサの翻訳単位（旧 cc05〜cc08）は
  [CPP](cpp.md) へ移りました。
  席 0xC000〜0xD7FF（容量 6,144バイト）へ読み替えて
  実行します。クロスオーバーレイ呼び出しの深さ上限は
  128 です（TPROLOG のみ常駐容量の都合で 96、TJULIA は
  192）。スタックは低位空きゾーン 0x0700〜0x19FF の
  上端 0x1A00 から下向きに使います（4.8KB。dd-mmap
  台帳に同ゾーンを占める常駐エントリがある場合は
  従来の 0xDFFE へ縮退します）。構造体の多い翻訳単位
  （TPYTHON の `val_str` 等）は else-if 連鎖と入れ子の
  関数引数で再帰が深くなり、席上の 2KB スタックでは
  席へ食い込んで落ちるためです（2026-12-25 実測）。
  `-Os` は `-OS` でも受け付けます。
  席は dd-mmap 台帳では `.CCSEAT` 種別2予約席
  （24 ブロック）で、常駐ローダーが世代・参照
  規律を保持します。手動 `OVLMGR swap CCOVLS …
  .CCSEAT` は配置＋記録のみで、CC は需要時に
  再ロードします（モジュールヘッダ無し）。
  台帳なし環境は従来どおり動きます。TPERL／
  TASH／TPROLOG も同じ席と規律を共有します。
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
  （0x4000〜0xAB6C）と重なります。以前は JCON 導入中に
  `r cc` すると常駐体が上書きされ、プロンプトに戻り
  ませんでした（実測）。現在は標準シェルの `r` が
  ロード前に席の生存を見て、
  `HOOK LIVE IN POOL: OFF/STOP FIRST` と表示して
  明示拒否します（共存ではなく拒否による解消です）。
  CC を使う前に JCON／IME を OFF し、HOOKSV を STOP
  してください（例：`r jcon` → `g 4000 OFF` →
  `r hooksv` → `g 4000 STOP` → `r cc`）。CC 終了後は
  HOOKSV／JCON を再導入して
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

表の上限（シンボル320、型256、構造体40、フィールド160）
はモードによらず共通です。マクロの上限（96個）は
[CPP](cpp.md) 側の制限です。
- 席 0xC000〜 は 0xD000 のドライバ常駐域と重なります。
  EPOOL は先読みの間だけ使い、FS サービスは必要に応じて
  モジュールを読み直す前提で動きます。

## ライブラリ

生成プログラム用の標準ライブラリを同梱します
（2026-12-18 に K&R＋当時標準のフルセット化。
棚卸し表は lang-cc.md）。
ランタイム `CCRT.OBJ` は明示リンク、残りは TOSAR 1
アーカイブ（`CLIB.A`／`MATHLIB.A` は cc.d88、
`CLIB2.A`／`MATHLIB2.A`／`SCHEME.A` は cc2.d88、
`CLIB3.A`／`CLIB4.A` は cc3.d88）で、TLINK が
必要なメンバーだけを引き込みます（[sar.md](sar.md)）。
詳細は
[../lang-cc.md](../lang-cc.md) の「ライブラリ」を参照して
ください。要点だけ挙げます。

- `stdio`：CFIO（0x9000 席）経由のファイル入出力。
  CFIO 版3以降では `FOPEN_MAX`（4）本まで同時に開け
  ます（旧版 CFIO では1本に縮退）。モードは
  `"r"`／`"w"` のみです。書き込みは
  CFIO に溜めて `fclose` で確定するため、`fclose` が
  失敗することがあります。`fflush`（CFIO 版5以降）は
  閉じずに書き出します（TOSD／FS1 はスナップショット
  確定＋追記継続、外来形式の部分レコードは拒否、
  デバイスは close 時と同じ動作。詳細は lang-cc.md）。`stdin` は GETLIN による行入力
  （エコー・編集あり）、`_getch()` は生の KEYIN です。
  `printf` 系は `%d %i %u %x %X %c %s %%`、フラグ・幅・
  精度・`%l` 形式と、浮動小数点の
  `%f`／`%e`／`%g`（大文字形含む）に対応します。
  書式化は `MATHLIB.A` の `__ftoa` が担うため、
  `printf` を使うプログラムは `MATHLIB.A` も
  リンクします。
- `stdio` 第2半分（`CLIB4.A`／`CLIB3.A`、cc3.d88）：`gets`／`fread`／
  `fwrite`／`ungetc`／`fseek`／`ftell`／`freopen`／
  `perror`／`scanf` 系／`fileno`／`fdopen` と
  低レベル `open`／`close`／`read`／`write`／
  `lseek`（記述子と `FILE` は同じスロットの両表現）。
  `remove`／`rename`／`tmpfile`／`dup`／`pipe` は
  `ENOSYS` で失敗します。
- `string`：核は `strlen`／`strcpy`／`strncpy`／
  `strcat`／`strcmp`／`strncmp`／`memcpy`／
  `memset`／`memcmp`、第2半分（`CLIB2.A`）は
  `strchr`／`strstr`／`strtok`／`memmove`／
  `strdup`／`strerror` 等です。`ctype.h` 一式も
  `CLIB2.A` です。
- `stdlib`：`atoi`／`atol`／`strtol`／`itoa`／
  `abs`／`labs`／`div`／`rand`／`qsort`／
  `bsearch`／`getenv`／`atexit`／`abort`／
  `malloc`／`calloc`／`realloc`／`free`／`exit`／
  `system`／`exec`／`signal`（いずれも `CLIB2.A`）。
  `setjmp`／`longjmp` は `CCRT.OBJ` 内蔵、
  `time.h`／`locale.h`／`assert.h` 等のヘッダは
  cc3.d88 収録です。自己検査は `CLIBTST.C`／
  `CLIBTST2.C`／`CLIBTST3.C`／`CLIBTST4.C` と、
  コード生成回帰検査の `CCTST.C`（局所配列127
  バイト超、`b + i`、256跨ぎ後置増減添字。
  2026-12-19修正）です（いずれも cc3.d88）。リンク順序は
  `CLIB4.A`、`CLIB3.A`、`CLIB2.A`、`CLIB.A` です。ヒープはプログラム像の後ろ
  （リンカ定義の `__end`）から 0x9000 まで、像が
  プール席を占める場合は 0xC600 までです。`system`／`exec` は成功すると戻りません
  （子プログラムが呼び出し側を上書きし、終了コードは
  標準シェルへ直接渡ります）。`signal` は SIGINT のみで、
  HOOKSV が常駐している場合だけ使えます。
- FEM（`CLIB4.A` FEM.OBJ／FEMASM.OBJ、`FEM.H` は
  cc3.d88、2026-12-24）：主メモリ外の大容量
  バイト領域 `fem_alloc`／`fem_read`／
  `fem_write`／`fem_free`＋対称接口。裏付けは
  EMM プール extent、不在時は `malloc` へ縮小。
  詳細は [../lang-cc.md](../lang-cc.md)。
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

CC のソースは `src/cc00.c`〜`src/cc37.c`（旧
`cc05.c`〜`cc08.c` は CPP へ移設済み）と `src/cc.h`、
プラットフォーム層 `src/tosplat.c`＋`src/toscold.c`（機上）／
`src/hostplat.c`（ホスト）、オーバーレイ管理
`src/ccovl.c`、ランタイム `src/ccrt.z80`、FS2
階層ファイル指定の共通接口 `src/ccfs2.z80`（CC
常駐と CPP にリンク）、ライブラリ
`src/stdio.c`／`src/printf.c`／`src/string.c`／
`src/stdlib.c`／`src/malloc.c`／`src/ctype.c`／
`src/string2.c`／`src/util.c`／`src/scanf.c`／
`src/lowio.c`／`src/time.c`／`src/scheme.c`／
`src/fcore.c`／`src/fcore2.c`／`src/math.c`／
`src/math2.c`／`src/math3.c` とヘッダ一式です。

第一世代はホストでのクロスビルドです。`tools/ccbuild.py`
が gcc でホスト版 CPP とホスト版 CC を作り、ホスト版
CPP で全翻訳単位を前処理してからホスト版 CC で
コンパイルし、pasmo でランタイムとオーバーレイ管理者を
アセンブルし、`tools/tlink.py` でリンクします。
`./build.sh` の一部として実行され、常駐上限（32,768
バイト）とオーバーレイ席容量（6,144バイト）を検査して、
超えればビルドを失敗させます。ホスト側の前提は gcc
（`$GCC` で差し替え可）と pasmo（`$PASMO`）です。

第二世代以降は機上 CPP＋CC が正本です。2026-12-25 に
全37翻訳単位（常駐8本＋オーバーレイ13群29本、`-Os`）を
機上（xmil）CPP→CC し、OBJ がホスト生成とバイト完全
一致すること、再生成キット（`src/CC.LST`＝常駐、
`src/CC1.LST`〜`src/CCD.LST`＝オーバーレイ13本）で
機上 TLINK リンクした常駐像 32,240 バイトと
オーバーレイ13本が出荷像とバイト完全一致することを
確認しました。マネージャ／スタブ表／ABS モジュールの
OBJ はシンボル表からの導出とアセンブルに機上ツールが
無いため、生成済み OBJ をキットに同梱します。OVLA
単一ファイル化の機上実行（MKOVL）も空きセルです。
実証中に、式処理の深い `cc22.c` の機上コンパイルが
オーバーレイ呼出深さ上限128を超えて `OVL FAIL id=04`
で落ちる欠陥を見つけ、CC のマネージャだけ深さを192へ
広げました（常駐 +320バイトで 32,240バイト、上限まで
528バイト。テンプレート既定128は TASH／TPERL 用に
維持）。詳細は [../selfbuild-kits.md](../selfbuild-kits.md)。
実機未検証です（xmil のみ）。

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
  `SIG_ERR` です。HOOKSV は cc2.d88 収録です
  （CPP 収録のため cc.d88 から移りました）。
- `float`／`double` は単精度のみで、倍精度は
  ありません（[../lang-cc.md](../lang-cc.md) 参照）。
  `malloc`（`CLIB2.A`）と数学関数、scheme の
  アーカイブは cc2.d88 側にあるため、リンク時に
  盤の複写か入れ替えが要ります。
- 出力オブジェクトは最大 65,535 バイトです。ディスク
  満杯などで書き込みが途中で終わっても、現状は成功と
  区別が付かない場合があります。
- サンプルの機上リンクは TLINK の実表予約で収まります
  （スパン21,092バイト。以前は局所表を256件分固定で
  予約していたため `IMAGE TOO BIG`
  になっていました）。
- 大域初期化子の定数式は括弧付き被演算子も使えます
  （`int a = ((8) * (8));`。以前は演算子が続く括弧で
  ハングしました、2026-12-18修正）。ただし定数式の
  評価は16ビットで、`long` でも式の結果は16ビットに
  切り詰められます（`long c = 1000*1000;` は16960）。
  大きな値は `1000000L` のようにリテラルで書いて
  ください。`float` の大域初期化子はリテラル
  （括弧付き可）のみで、式は拒否されます。
- 実機での動作、FD のみ（EMM 無し）でのフルコンパイル
  所要時間、深い再帰を含むソースでのスタック消費は
  未検証です。コンパイラ自身のソース（cc14.c）の
  コンパイルでは最小 SP が 0xD81E で、スタック下限
  0xD800 に対して余裕はわずかでした。

## 関連文書

- [cpp.md](cpp.md)（CPP：C プリプロセッサ。CC の前段）
- [../lang-cc.md](../lang-cc.md)（CC 言語仕様とライブラリ）
- [tlink.md](tlink.md)（TLINK：機上リンカー）
- [tmake.md](tmake.md)（TMAKE：依存関係による再ビルド）
- [smallc.md](smallc.md)（SmallC：SCC／SCI。CC とは別系統）
- [jcon.md](jcon.md)（JCON：日本語コンソール。CC は EMM モードで GRAM 競合なし、常駐席は競合）

## ファイル指定（2026-12-22統一）

CC本体は共通ファイル指定規約に従います。FS2 媒体では階層パス・16文字成分・全体127文字まで指定でき、ver.0／旧形式媒体ではルート10文字までです。`RD1:`・`/DEV/*`・セグメント記述子・ワイルドカードは明示拒否します。全体の棚卸しは [../file-specification.md](../file-specification.md) のマトリクスを参照してください。

ファイルを開く前の媒体判定は、記述子（`TOSD`）読みを最大16回繰り返します。一時的な記述子読み失敗を空白媒体と誤認して書込み側の自動フォーマットへ進まないためで、最後まで読めなければファイルを開かずエラーにします（2026-12-24）。
