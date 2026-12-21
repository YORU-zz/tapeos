# Tiny HSP 言語仕様

HSP（Hot Soup Processor）3系の核のうち、テキストコンソールで
意味を持つ部分の互換サブセットです。再現側の味付けであり、
原作の機構ではありません。整数は16ビットで、浮動小数点は
ありません（`1.5` は 1 に切り捨て）。命令名・変数名・
ラベル名は大文字小文字を区別しません。

## 文と式

- 文は改行か `:` で区切ります。コメントは `;`、`//`、
  `/* ... */` です。
- 代入 `a=1`、`a="str"`、複合代入 `+= -= *= /= \=`、
  `a++` / `a--`。型のない変数で、代入で型が決まります。
- 配列は `dim a,10` / `dim a,3,2`、`sdim s,64,3`。
  参照は `a.0`、`a.i`、`a(0)`、`a(1,2)` の各形です。
  範囲外添字は端に丸めます。
- 式の演算子：`+ - * / \`（剰余）、`<< >>`、`& | ^`、
  比較 `= == != <> < > <= >=`、論理 `&& || !`。
  文字列は `+` で連結（数値は十進化）、比較は辞書式です。
- リテラル：十進、`0x1f`、`$1f`、`'a'`、文字列
  （`\n \t \r` エスケープ）。

## 制御

- `repeat [回数[,開始値]] ... loop`（`cnt` が反復変数、
  入れ子では内側が優先し、終了後に外側へ戻ります）、
  `break` / `continue`。
- `while 条件 ... wend`、`do ... until 条件`。
- `if 条件 { ... } else { ... }` と単文形
  `if 条件 : 文 : else : 文`。
- `switch 式 / case 値 / default / swbreak / swend`
  （フォールスルーあり）。
- `goto *label`、`gosub *label` / `return [値]`、
  `on 式 goto|gosub *a,*b,...`。
  `goto` はブロック（repeat/if等）を抜けて移動します。
- `end [コード]`、`stop`（コンソールでは `end` と同じ）。

## 定義命令・前処理

- `#deffunc 名 [型 引数,...]` 〜 `#global`、
  `#defcfunc`（式の中で呼べ、`return 値` が戻り値）。
  引数型は `int` / `str` / `var`（参照渡し）/ `local`。
  再帰可（深さ24まで）。`stat` / `refstr` に戻り値が
  入ります。
- `#define 名 値` / `#const`（定数式として展開）、
  `#enum 名 [=値]`、`#include "file"`（1段）。
- システム変数：`cnt`、`stat`、`refstr`、`strsize`、
  `dir_cmdline`（スクリプト引数の連結）。

## 命令・関数

- 出力入力：`mes` / `print` / `logmes` / `dialog`、
  `input 変数`、`cls`、`pos x,y`（空白と改行で近似）、
  `wait`（10ms単位）/ `await`（ms）、`assert`。
- ノート：`notesel` / `noteadd` / `notedel` /
  `noteget`、`notemax` / `noteinfo`。
  ノート文字列は文字列変数の上限（39バイト）に収まります。
- ファイル：`exist "file"`（`stat`/`strsize` にサイズ）、
  `bload "file",変数`。書き込み系（`bsave`）はありません。
- 関数：`rnd`、`abs`、`limit`、`strlen`、`strmid`、
  `instr`、`int`、`str`、`peek` / `wpeek`、
  `length` / `length2`、`gettime`（時計サービスが無いため
  常に 0）。命令：`poke` / `wpoke`、`randomize`、
  `getkey` / `stick`（キー入力待ちで判定）。
- GUI・グラフィックス命令（`screen` / `buffer` / `gsel` /
  `boxf` / `line` / `pset` / `circle` / `color` / `font` /
  `title` / `redraw` / `button` / `chkbox` / `input`ボックス
  等）は引数を読み捨てる無操作として受け付けます。
  テキストコンソールには描画先が無いためです。

## 対称性・網羅性マトリクス

| 領域 | 対応 | 空きセルと理由 |
|---|---|---|
| 出力 mes / 入力 input | ○ | GUI入力ボックスは無操作受付 |
| repeat/while/do/if/switch | ○ | foreach は未対応（配列走査は repeat+cnt で代替） |
| goto/gosub/on | ○ | — |
| deffunc/defcfunc/var/local | ○ | #module の名前空間は未対応（#global のみ） |
| dim/sdim/2次元 | ○ | ddim（実数）は浮動小数点なしのため無し |
| 文字列関数 | ○ | strrep/getstr 等の細部は未対応 |
| ノート命令 | ○ | notesave/noteload は書き込み系なしのため無し |
| ファイル exist/bload | ○ | bsave は旧FSサービスに書き込みが無いため無し |
| peek/poke 対 | ○ | lpeek/lpoke は16ビットセルのため無し |
| GUI/描画 | 無操作受付 | テキストコンソールに描画先なし |
| 浮動小数点 | 無し | 他の Tiny 言語と同方針（整数のみ） |

上限：スクリプト 1,280 バイト、変数 32、ラベル 16、
定義命令 6（引数 4 まで）、文字列変数要素 39 バイト、
文字列プール 10 要素、整数プール 128 要素。
プログラム席（0x4000 起点、スタックは 0xE000 から
下向き）に収め、スタック余裕を確保するためバッファは
この形に絞ってあります。実機未検証です。
