# TPYTHON：Tiny Python

Python の核（インデントブロック、関数と再帰、リストと文字列、
`for`/`while`）を TapeOS 上に載せた小さい Python インタープリタ
です。CC（フル K&R C）で書き、ソースは `src/tpython.h`＋
`src/tpython.c`〜`src/tpython6.c` です。言語仕様と制限は
[lang-tinypython.md](../lang-tinypython.md) を参照してください。
原作再現ではなく再現側の味付けです（言語棚）。

## 起動

```
r tpython
g 4000 HELLO.PY [ARGS...]
g 4000 -c 'print("hi")'
g 4000 -V
```

- 引数規約（ロードマップ82）に従います。引数なしは使い方を表示して
  終了コード1、`-V`／`--version` はバナーのみです。
- スクリプト先頭のシェバング行（`#!...`）は読み飛ばします。
- 収録は専用盤 `images/tpython.d88`（TPYTHON＋HELLO.PY）です。
  スクリプト読み込みは旧FSサービス経由です（.CFIO不要）。
- スクリプト上限は 2,560 バイト、128 行です。スクリプトは
  ルートのファイルのみ（名前1〜10文字、`FD0:`／`RD0:` 接頭辞可、
  サブディレクトリ不可）です。

## フィルターとしての振る舞い

引数形式の実行では、スクリプト自身の `print` 出力以外は
何も表示しません（stdout はデータのみ）。エラーは
`TPYTHON: error line N: メッセージ` の形で表示し、
終了コードは 1（エラー）／スクリプトの `sys.exit` 値です。
