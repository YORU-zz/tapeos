# TLUCID：Tiny Lucid

Lucid の互換サブセットです。すべての変数が
無限の時系列ストリームで、需要駆動
（demand-driven）評価により、`fby`、`first`、
`next`、`asa`、`upon`、`wvr`（whenever）を核に、
`where` 節、関数定義、`if-then-else-fi` を
載せています。整数は 16 ビットのみです。
詳細は [lang-tinylucid.md](../lang-tinylucid.md) を
参照してください。

## 使い方

- `r tlucid` → `g 4000 HELLO.LUC [整数...]`
  （追加引数は入力ストリーム `args`）
- `g 4000 -c "show 0 fby 1 fby 2, 5;"` 一行実行
- 引数なしはシェル（`quit;` で終了）
- `-V` バナーのみ、`-h` で使い方

引数形式ではプログラムの出力以外は表示しません。
スクリプト上限は 1,536 バイト、読み込みは
ルート直下 10 文字名（旧 FS サービス）です。

常駐 40,025 バイト単体（オーバーレイなし）です。
収録は専用盤 `images/tlucid.d88`
（サンプル HELLO.LUC 入り）です。実機未検証。
