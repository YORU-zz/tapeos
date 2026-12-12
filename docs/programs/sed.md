# SED：ストリームエディタ

行単位のテキスト変換を行う小さい sed です（ロードマップ220）。
シェルディスク `images/shell.d88` に `SED` 本体とサンプル
（`FRUIT.TXT` / `FIX.SED`）が収録されています。
言語仕様そのものは [sed 言語仕様](../lang-sed.md) を参照してください。
本書は起動方法と入出力の作法を説明します。

## 形式

```
r sed
g 4000 [-n] SCRIPT INPUT [OUTPUT]
g 4000 [-n] s/old/new/ INPUT [OUTPUT]
g 4000
```

- 引数形式はコマンドライン引数規約（ロードマップ82）に適合し、
  対話入力なしで完走します。第3引数が出力ファイルです
  （省略時は画面）。`-n` は自動表示を止めます。
- 第1引数（`-n` の次）が `/` か `;` を含む、数字か `$` で始まる、
  または1文字のコマンド（`d` `p` `q` `=`）、`s#old#new#` のような
  区切り文字つき `s`／`y` ならスクリプト本文として
  扱います。シェルの引数は空白区切りのため、空白を含まない
  1トークンに限ります（シェルの入力行は40文字までなので、長い
  スクリプトはファイルに書いてください）。
- 引数なしでは `SCRIPT?` / `INPUT?` / `OUTPUT?` のプロンプトに
  なります。`SCRIPT?` は先頭に `-n ` を付けてもよいです。
  `INPUT?` が空ならキーボードから行を読み、空行で終了します。
  `OUTPUT?` が空なら画面へ出します。`SCRIPT?` が空ならそのまま
  戻ります。

## 実行例

同梱の `FRUIT.TXT` に対して置換します。

```
>r sed
>g 4000 s/pie/tart/ FRUIT.TXT
SED - STREAM EDITOR (ROADMAP 220)
apple tart
banana split
cherry tart
date
fig tart
grape
>
```

`-n` とパターンアドレスで抽出もできます。

```
>g 4000 -n /pie/p FRUIT.TXT
SED - STREAM EDITOR (ROADMAP 220)
apple pie
cherry pie
fig pie
```

スクリプトファイル `FIX.SED` の中身は次のとおりです。
範囲つき置換、範囲削除、`$!`（最終行以外）の組み合わせです。

```
2,5s/i/I/g
/^f/,$d
$!s/$/./
```

```
>g 4000 FIX.SED FRUIT.TXT
SED - STREAM EDITOR (ROADMAP 220)
apple pie.
banana splIt.
cherry pIe.
date.
```

## 入出力と制限

- ファイル入出力は CFIO 経由です。SED はディスク上の `CFIO` を
  自分で読み込み、無ければ `NO CFIO` と表示して戻ります。
  TOSD／FS1・CP/M・FAT12・Hu-BASIC の各形式が読め、出力も
  同じ層へ書けます。
- スクリプトは上限 4KB、入力は上限 5KB で、先に RAM へ読み切って
  から出力を開きます。キーボード入力とファイル出力の同時使用は
  できません。
- 行は最大255文字です。コマンドは最大32個までです。
- X1 のみです（CFIO が X1 専用のため。MZ／PC-8801 版は CFIO 変種待ち）。
