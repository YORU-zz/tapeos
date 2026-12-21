# THSP：Tiny HSP

HSP（Hot Soup Processor）の核をテキストコンソール向けに載せた
互換サブセットです。整数は16ビット、浮動小数点はありません。
言語仕様と対称性マトリクスは
[lang-tinyhsp.md](../lang-tinyhsp.md) を参照してください。

## 起動形式

- `r thsp` → `g 4000 SCRIPT.HSP [ARGS...]`
  （82引数規約：引数形式は対話入力なしで完走し、
  標準出力にはプログラムの出力だけが出ます）
- `g 4000 -c 'mes "hi"'` 一行実行
- `g 4000 -V` バナーのみ
- 引数なしで対話プロンプト（`end` で終了）
- スクリプト上限 1,280 バイト（`#include` 展開後）
- 収録は専用盤 `images/thsp.d88`（サンプル HELLO.HSP 入り）

終了コードは `end n` の n、エラー時は 1 です。
実機未検証（xmil 実走のみ）です。
