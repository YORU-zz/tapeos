# YAHBC：Yet Another BASIC Compiler

## 用途

TinyBASIC コンパイラです。YAHBI（Hu-BASIC 互換インタープリタ）の弟として、スクリプト／バッチ用途に寄せた前面を持ちます。言語仕様・生成物（TOSR、起点 0x8000）・エラー番号は [TBC](tinybasic.md) と同一で、共有コア `src/tbcore.inc` とドライバ `src/tbc.z80`（`YAHBC_BUILD`）を使います。原作第39話の2冊目「TinyBASIC コンパイラ本」との接続点です。

## 起動形式

`tinybasic.d88` に収録しています。標準シェルから `r yahbc` → `g 4000` で起動します。

- 引数なし：バナーと `SRC:`／`OUT:` プロンプトで対話コンパイルします（TBC と同じ）。
- `g 4000 FIB.TB FIB`：無人コンパイル。成功時は無言です（スクリプト向け。82規約のフィルター系原則に沿い、標準出力を汚しません）。失敗時は `ERR LINE n Ek` を表示し、状態ブロック（0xE640）にエラーコードと行番号を残します。
- `g 4000 -v FIB.TB FIB`：バナーと `OK <サイズ>` を表示します。
- `g 4000 -V`：`YAHBC 1.0` を表示して戻ります。
- 引数が1つだけの場合は `OUT:` を聞きます。

## TBC との関係

| 項目 | TBC | YAHBC |
|---|---|---|
| 言語・生成物 | TinyBASIC → TOSR | 同一 |
| 引数形の成功表示 | バナー＋OK | 無言（`-v` で表示） |
| バージョン表示 | なし | `-V` |
| 収録 | tinybasic.d88、uni2.d88 `BIN/TBC` | tinybasic.d88（uni2 は空き7レコードのため未収録） |

TBC は従来どおり残します。既存の手順・スクリプトはそのまま使えます。

## 注意・制限

- サイズは 10,665 バイトです。
- 実機未検証です（xmil 実走で確認）。
- 言語の制限は [TinyBASIC 言語仕様](../lang-tinybasic.md) と同じです。
