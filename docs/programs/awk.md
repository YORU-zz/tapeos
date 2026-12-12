# AWK：TinyAWK（小さい AWK）

CSV／テキスト処理のための小さい AWK インタープリタです（ロードマップ128）。
シェルディスク `images/shell.d88` に `AWK` 本体とサンプル
（`SUM.AWK` / `RE.AWK` / `DATA.CSV`）が収録されています。
言語仕様そのものは [TinyAWK 言語仕様](../lang-tinyawk.md) を参照してください。
本書は起動方法と入出力の作法を説明します。

## 形式

```
r awk
g 4000 SCRIPT INPUT [OUTPUT]
g 4000 {print$1} INPUT [OUTPUT]
g 4000
```

- 引数形式はコマンドライン引数規約（ロードマップ82）に適合し、
  対話入力なしで完走します。第3引数が出力ファイルです
  （省略時は画面）。
- 第1引数が `{` または `/` で始まる場合はプログラム本文として扱います。
  シェルの引数は空白区切りのため、空白を含まない1トークンに限ります
  （例：`g 4000 {print$1} DATA.CSV`）。
- 引数なしでは `SCRIPT?` / `INPUT?` / `OUTPUT?` のプロンプトになります。
  `INPUT?` が空ならキーボードからレコードを読み、空行で終了します。
  `OUTPUT?` が空なら画面へ出します。`SCRIPT?` が空ならそのまま戻ります。

## 実行例

同梱の `DATA.CSV`（CALC の CSV 書き出し形式、クォート付きフィールド入り）を
`SUM.AWK` で集計します。

```
>r awk
>g 4000 SUM.AWK DATA.CSV
TinyAWK - SMALL AWK (ROADMAP 128)
start
banana, big 250
cherry 300
total 650 count 3 avg 216
>
```

`SUM.AWK` の中身は次のとおりです。`FS=","` で CSV を割り、
クォート囲みフィールドも解釈します。

```
BEGIN { FS=","; print "start" }
NR > 1 { s += $2; n++; if ($2 >= 200) print $1, $2 }
END { print "total", s, "count", n, "avg", s / n }
```

## 入出力と制限

- ファイル入出力は共通モジュール `CFIO`（ロードマップ118）経由です。
  AWK はディスク上の `CFIO` ファイルを自分で読み込みます
  （常駐コピーがあれば再利用）。`CFIO` が無いディスクでは
  `NO CFIO` と表示して戻ります。
- TOSD／FS1・CP/M・FAT12・Hu-BASIC の各形式ディスクが読め、
  出力も同じ層へ書けます（CP/M 書き込みは CFIO の確認ゲート付き。
  TOSD／FS1 への書き込みは 2048 バイトまで）。
- スクリプトは最大 4KB、入力は最大 5KB（先に RAM へ読み切ります）。
  キーボード入力とファイル出力の同時使用はできません。
- X1 のみです（CFIO が X1 専用のため）。
- 数値は符号付き16ビット整数のみです。小数はありません。
