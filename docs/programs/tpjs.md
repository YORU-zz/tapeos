# TPJS：Tiny PocketJS

JavaScript の核（関数と再帰、配列と文字列、`for`/`while`、
`console.log`）を TapeOS 上に載せた小さい JavaScript
インタープリタです。CC（フル K&R C）で書き、ソースは
`src/tpjs.h`＋`src/tpjs.c`〜`src/tpjs6.c` です。言語仕様と
制限は [lang-tinypocketjs.md](../lang-tinypocketjs.md) を
参照してください。原作再現ではなく再現側の味付けです
（言語棚）。

## 起動

```
r tpjs
g 4000 HELLO.JS [ARGS...]
g 4000 -c console.log("hi")
g 4000 -V
```

- 引数規約（ロードマップ82）に従います。引数なしは使い方を
  表示して終了コード1、`-V`／`--version` はバナーのみです。
- スクリプト先頭のシェバング行（`#!...`）は読み飛ばします。
- 収録は専用盤 `images/tpjs.d88`（TPJS＋HELLO.JS）です。
  スクリプト読み込みは旧FSサービス経由です（.CFIO不要）。
- スクリプト上限は 2,560 バイトです。スクリプトはルートの
  ファイルのみ（名前1〜10文字、`FD0:`／`RD0:` 接頭辞可、
  サブディレクトリ不可）です。

## フィルターとしての振る舞い

引数形式の実行では、スクリプト自身の `console.log` 出力
以外は何も表示しません（stdout はデータのみ）。エラーは
`TPJS: error: メッセージ` の形で表示し、終了コードは
1（エラー）／スクリプトの `exit(n)` 値です。
