# GREP：テキスト検索

パターンに一致する行を出力する小さい grep です（ロードマップ219）。
シェルディスク `images/shell.d88` に `GREP` 本体とサンプル
（`FRUIT.TXT` / `VEG.TXT`）が収録されています。
正規表現は TinyAWK（128）／SED（220）と共有の `src/regex.inc`
（リテラル・`.`・`*`・`^`・`$`・文字クラス、`+` `?` や
交替はありません）で、パターンは行のどこに一致してもよい
部分一致検索です（先頭の `^` で行頭固定、末尾の `$` で行末固定）。

## 形式

```
r grep
g 4000 [-nvc i] [-o OUTPUT] [--] PATTERN FILE...
g 4000 [-nvc i] PATTERN
g 4000
```

- 引数形式はコマンドライン引数規約（ロードマップ82）に適合し、
  対話入力なしで完走します。TapeOS にはパイプが無いため、
  ファイルは引数で直接指定します。ファイル指定が無ければ
  キーボードから行を読み、空行で終了します。
- オプションは組み合わせられます（`-nv` など）。
  - `-n`：行番号を付ける（`NUM:行`）
  - `-v`：一致しない行を出力する
  - `-c`：行の代わりに一致件数だけを出力する
  - `-i`：ASCII の大文字・小文字を区別しない
  - `-o OUTPUT`：画面の代わりにファイルへ書く
    （`-oOUTPUT` の形も可）
  - `--`：ここから先はオプションでない（`-` で始まる
    パターン用）。`-` だけのパターンもそのまま書けます
- 入力ファイルが複数あるときは、各行に `NAME:` の接頭辞が
  付きます（`-n` と併用で `NAME:NUM:`、`-c` では
  `NAME:件数`）。存在しないファイルは画面に
  `NO FILE: 名前` と表示して、残りのファイルはそのまま
  検索します。
- 引数なしでは `PATTERN?` / `FILE?` / `OUTPUT?` のプロンプトに
  なります。`PATTERN?` は先頭に `-n ` のようなフラグ列を
  付けてもよいです（`-o` は使えません）。`FILE?` が空なら
  キーボード入力、`OUTPUT?` が空なら画面へ出します。
  `PATTERN?` が空ならそのまま戻ります。
- シェルの引数は空白区切りのため、パターンは空白を含まない
  1トークンに限ります（シェルの入力行は40文字までです）。

## 実行例

同梱の `FRUIT.TXT` / `VEG.TXT` に対して検索します。

```
>r grep
>g 4000 pie FRUIT.TXT
GREP - TEXT SEARCH (ROADMAP 219)
apple pie
cherry pie
fig pie
>
```

行番号と複数ファイルの接頭辞です。

```
>g 4000 -n pie FRUIT.TXT VEG.TXT
GREP - TEXT SEARCH (ROADMAP 219)
FRUIT.TXT:1:apple pie
FRUIT.TXT:3:cherry pie
FRUIT.TXT:5:fig pie
VEG.TXT:2:onion pie
VEG.TXT:4:pumpkin pie
```

件数だけなら `-c` です。

```
>g 4000 -c pie FRUIT.TXT VEG.TXT
GREP - TEXT SEARCH (ROADMAP 219)
FRUIT.TXT:3
VEG.TXT:2
```

## 入出力と制限

- ファイル入出力は CFIO 経由です。GREP はディスク上の `CFIO` を
  自分で読み込み、無ければ `NO CFIO` と表示して戻ります。
  TOSD／FS1・CP/M・FAT12・Hu-BASIC の各形式が読め、出力も
  同じ層へ書けます。
- 入力ファイルは1つずつ上限 5KB で、先に RAM へ読み切ってから
  検索します。`-o` の出力は上限 4KB の RAM バッファに溜めて
  最後に書き出すため、超えると `GREP ERR: OUTPUT TOO LARGE`
  で中止し、ファイルは書きません（画面出力にはこの制限は
  ありません）。
- 行は最大255文字です（超えた分は読み飛ばします）。
- X1 のみです（CFIO が X1 専用のため。MZ／PC-8801 版は CFIO 変種待ち）。
