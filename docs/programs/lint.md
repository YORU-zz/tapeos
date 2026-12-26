# LINT：C ソース静的チェッカ

CC（K&R C）向けの lint です（2026-12-19）。
`-s` で SmallC（SCC／SCI）向け検査になります
（2026-12-22）。M4 に続く
言語系補助ツールで、PROF（[prof.md](prof.md)）／
SDBG（[sdbg.md](sdbg.md)）と対になっています。
収録は専用盤 `images/cdev.d88`（サンプル
`LINTSMP.C` 入り）です。ファイル入出力は `.CFIO`
経由です（起動ドライブのルートまたは `/SHARE`（旧 `/LIB` 配置も可） に
`.CFIO` が必要）。

本体は C 実装（`src/lint.c`＋`src/lint2.c`＋
共通 I/O シム `src/toolio.c`）で、ホスト CC で
コンパイルし TLINK でリンクします
（`tools/ccbuild.py`）。stdio ライブラリは
リンクせず、CFIO 入口を直接呼びます（M4 と
同じ方式。像は CFIO プール席 0x9000 の手前で
終わります）。走査はストリーミングなので、
ソースの大きさに上限はありません。

## 起動形式

```
r lint
g 4000 FILE.C [FILE2.C ...]
g 4000 -s FILE.C
g 4000 -
g 4000 -V
```

- 引数形式です（ロードマップ82の引数規約）。
  引数を付けると対話入力なしで完走します。
  通常実行ではバナーを表示しません。`-V` で
  バナーだけ表示します。
- 診断がそのままデータです。標準出力には
  `FILE:LINE: CODE メッセージ` の行だけが出ます。
  終了コードは、診断なし 0、診断あり 1、
  使い方エラー・読めないファイル 2 です。
- `-` はコンソール入力です。GETLIN の行入力
  （エコー・行編集あり）で、空行で終わります。
- 複数ファイルは横断チェックします。ある
  ファイルで定義され別のファイルで呼ばれる
  関数は「未使用」にも「未宣言」にもなりません。

## 検査項目

| コード | 内容 |
|---|---|
| E-COMMENT | 終わっていないコメント |
| E-STRING | 終わっていない文字列／文字リテラル |
| E-BRACKET | `()` `{}` `[]` の不釣合い・不一致 |
| E-DUPDEF | 関数の二重定義 |
| W-NESTCOM | コメントの中のコメント開始 |
| W-CONDASSIGN | if／while 条件式の中の代入（比較を伴う慣用形 `while ((c = f()) != EOF)` は除く） |
| W-UNSAFE | gets／strcpy／strcat／sprintf／vsprintf の呼び出し |
| W-NORETURN | 非 void 関数に return が無い（main は除く） |
| W-IMPLICIT | 戻り型なしの関数定義 |
| W-OLDSTYLE | K&R 形式の引数宣言 |
| W-UNDECL | 宣言も定義も無い関数の呼び出し（clib の既知関数は除く） |
| W-UNUSED | 定義されたが呼ばれない関数（main は除く） |
| W-LONGLINE | 127 文字を超える行（GETLIN の上限） |
| W-NONEWL | ファイル末尾に改行が無い |
| W-SMALLC | `-s` のみ：SmallC に無い構文（typedef／enum／float／double／long／short／signed／unsigned／goto／switch／case／default／static／extern／const／volatile／register／auto）、15文字超の識別子、17個目のマクロ（SCC 上限16） |

トークン単位の検査で、完全な構文解析はしません。
そのため、関数ポインタ経由の間接呼び出しは
W-UNDECL として報告されることがあります。
関数名は15文字で切り詰めて照合します。
プリプロセッサ行（`#` で始まる行）は読み飛ばす
ので、ヘッダ内の宣言は見えません。複数ファイル
指定で宣言のあるファイルを一緒に渡すと
横断チェックで解消します。

## SmallC オプション（`-s`）

`g 4000 -s FILE.C`（`--smallc` も可）で
SmallC（SCC／SCI、[../lang-smallc.md](../lang-smallc.md)）
向けに切り替わります。

- 暗黙の int（戻り型なし）と K&R 形式の引数
  宣言は SmallC では合法なので、W-IMPLICIT と
  W-OLDSTYLE は出しません。
- W-UNDECL の既知関数は SmallC の clib
  （printf／puts／getchar／gets／peek／poke／
  signal 等）に切り替わります。CC の clib に
  あっても SmallC に無い関数（strcpy 等）は
  未宣言として報告されます。
- W-SMALLC で、SmallC に無い構文・15文字超の
  識別子・17個目のマクロを報告します。
- 対象言語の対称性（LINT×FMT）は
  [fmt.md](fmt.md) のマトリクスにまとめています。
  アセンブリ・BASIC・Scheme 等は空きセルです。

## サンプル

`LINTSMP.C` は意図的に診断が出るサンプルです。

```
r lint
g 4000 LINTSMP.C
```

W-CONDASSIGN、W-UNSAFE（gets／strcpy）、
W-UNUSED、W-UNDECL が出て終了コード 1 になります。

実機未検証です（xmil 実走で確認）。

## ファイル指定（2026-12-25、棚卸し B14 で確認）

ファイル指定は CFIO 経由で共通ファイル指定規約に従います。
デバイス記述子と階層パス（成分16文字まで、全体63文字まで）を
受け付けます。FS1 ver.0／旧形式ボリュームではルート直下10文字名
までです。実機未検証です。
