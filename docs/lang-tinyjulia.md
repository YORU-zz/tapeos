# Tiny Julia 言語仕様

TJULIA が解釈する Julia の部分集合です。原作再現ではなく
再現側の味付けです（言語棚）。Julia らしさの核である
多重ディスパッチを中心に据え、型注釈付きメソッドの
選択、構造体、1始まり配列、範囲、内包表記、文字列
補間、ブロードキャストを載せています。

## 値と型

- 整数 `Int`（16ビット、溢れは回ります）、`Bool`、
  `String`、`Symbol`（`:name`）、`Nothing`（`nothing`）、
  `Array`（1次元）、`Tuple`、`Dict`、`Range`、
  構造体インスタンス、関数値です。
- 浮動小数点はありません（空きセル）。`/` は切り捨て
  整数除算、浮動小数点リテラルは切り捨て、`pi` は3、
  `sqrt` は整数平方根です。言語棚の他言語と同方針です。
- `typeof(x)` は型名の Symbol、`isa(x, T)`、`x isa T`
  が使えます。上位型 `Integer`、`Number`、
  `AbstractString`、`AbstractArray`、`Any` も型注釈と
  `isa` で効きます。`Int64` は `Int` の別名です。
- コメントは `#` 行コメントと `#= ... =#`、先頭の
  シェバング行です。文の区切りは改行か `;` です。

## 関数と多重ディスパッチ

- `function f(x) ... end`、短縮形 `f(x) = expr`、
  無名関数 `x -> x + 1`、do ブロック
  `map(xs) do v ... end` が使えます。
- 引数に型注釈を付けたメソッドは、呼び出し時の実引数の
  型との一致度で選ばれます（具体型 > 上位型 > 型なし）。
  同点は後から定義した方が勝ちます。`methods(f)` で
  登録済みメソッドを表示できます。
- デフォルト引数、キーワード引数（`f(x; k=1)`、
  `f(x, k=1)`）、可変長引数 `f(xs...)`、`where` 節の
  受理（型変数は束縛しません）に対応します。
- クロージャは外側のローカル変数を最大3個捕捉し、
  書き戻します（カウンタ型クロージャが進みます）。
- 演算子を関数値として渡せます（`reduce(+, xs)`）。
  パイプ `x |> f`、ブロードキャスト `.+` などの
  ドット演算子と `f.(xs)` に対応します。

## 構造体

`struct Point; x; y; end` と `mutable struct` が
使えます。フィールドに型注釈を書けます（受理のみ）。
コンストラクタは位置引数で、`p.x` で読み、
mutable なら `p.x = v` で書けます。構造体型は
ディスパッチの型注釈に使えます。

## 制御

`if/elseif/else/end`、三項演算子 `c ? a : b`、
短絡 `&&`/`||`、`for i in 1:10 ... end`
（複数変数・タプル分解可）、`while`、`break`、
`continue`、`return`、`begin ... end`、
`let x = 1 ... end`、`try/catch/finally/end`、
`global`/`local`/`const` の受理に対応します。
比較の連鎖 `1 < x < 10`、`in`/`∈` 判定も使えます。

## 配列・辞書・範囲

- 配列リテラル `[1, 2, 3]`、添字は1始まり、
  `xs[end]`、`xs[1:2]` のスライス、`xs[:]`。
  範囲 `a:b`、`a:step:b` は値として持ち回れ、
  `collect` で配列化できます。
- 内包表記 `[i*i for i in 1:5]`（`if` 付き可）と
  ジェネレータ `sum(x for x in 1:10)` に対応します。
- `Dict("a" => 1)`、`d["a"]`、`d["b"] = 2`、
  `haskey`、`get`、`keys`、`values`、`pairs`。
  欠落キーの読みは KeyError、範囲外添字は
  BoundsError です。
- タプル `(1, 2)`、多重代入 `a, b = b, a`、
  複合代入 `+=` など、暗黙の乗算 `2x` に対応します。

## 文字列

補間 `"$x"` と `"$(expr)"`、連結 `*`、繰り返し `^`、
添字 `s[1]`（文字コードではなく1文字の文字列）、
スライスに対応します。文字列リテラルは31文字までです。

## 組み込み関数

- 入出力・型：`print`、`println`、`display`、`show`、
  `repr`、`string`、`typeof`、`isa`、`convert`、
  `parse`、`tryparse`、`error`、`throw`、`assert`、
  `exit`、`sleep`、`time`、`readline`、`include`、
  `eval`、`methods`、`fieldnames`、`propertynames`、
  `getfield`、`setfield!`、`nameof`。
- コレクション：`length`、`isempty`、`push!`、`pop!`、
  `pushfirst!`、`popfirst!`、`append!`、`prepend!`、
  `insert!`、`deleteat!`、`delete!`、`sort`、`sort!`、
  `reverse`、`reverse!`、`unique`、`map`、`map!`、
  `filter`、`filter!`、`reduce`、`foldl`、`foreach`、
  `collect`、`zeros`、`ones`、`fill`、`range`、
  `enumerate`、`zip`、`keys`、`values`、`pairs`、
  `haskey`、`get`、`get!`、`merge`、`sum`、`prod`、
  `maximum`、`minimum`、`argmax`、`argmin`、
  `findmax`、`findmin`、`findfirst`、`findall`、
  `count`、`all`、`any`、`first`、`last`、
  `firstindex`、`lastindex`、`eachindex`、`size`、
  `ndims`、`eltype`、`vec`、`reshape`、`transpose`、
  `adjoint`、`union`、`intersect`、`setdiff`、
  `issorted`、`identity`、`broadcast`。
- 数学：`abs`、`abs2`、`min`、`max`、`clamp`、`div`、
  `fld`、`cld`、`mod`、`rem`、`gcd`、`gcdx`、`lcm`、
  `floor`、`ceil`、`round`、`trunc`、`sqrt`、`isqrt`、
  `sign`、`iseven`、`isodd`、`iszero`、`isone`、
  `ispow2`、`isprime`、`factorial`、`binomial`、
  `hypot`、`rand`、`nextpow`、`prevpow`、`primes`、
  `digits`、`count_ones`、`leading_zeros`、
  `trailing_zeros`、`bitstring`、`invmod`、`powermod`、
  `xor`。
- 文字列：`uppercase`、`lowercase`、`titlecase`、
  `strip`、`lstrip`、`rstrip`、`chomp`、`chop`、
  `split`、`join`、`replace`、`repeat`、`startswith`、
  `endswith`、`contains`、`lpad`、`rpad`、`length`、
  `ncodeunits`、`codeunit`。

マクロは `@show`、`@assert`、`@time`、`@info`、
`@warn`、`@error`、`@inbounds`、`@views`、`@simd`
の受理形です。`module`/`import`/`using`/`export` は
受理して読み飛ばし、`quote ... end` は文字列化します。

## 上限と空きセル

スクリプト上限2,048バイト（`include` 先は1,024バイト）、
ルートのファイルのみ1〜10文字名（`FD0:`/`RD0:` 可）。
名前96、変数96、メソッド36、引数5、配列32個×要素10、
構造体16型×フィールド6、文字列プール1,024バイト、
文字列リテラル31文字です。

空きセル：浮動小数点、多次元配列（`reshape`/`transpose`
は1次元のまま）、型変数の束縛（`where` は受理のみ）、
マクロ定義、モジュール名前空間、例外型の区別
（`catch e` にはメッセージ文字列が入ります）、
`Char` 型（文字は1文字文字列）です。

実装は AST を持たず、関数・ループ本体のソース位置へ
戻って再パース／再実行する直接評価型です。常駐部と
オーバーレイ（`.TJ*.OVL`）に分かれており、EMM の無い
構成ではオーバーレイ読み込みが頻発して遅くなります。
再帰の深さはスタックに制限され、呼び出し深さ4を
超えると StackOverflowError になります
（`fib(3)` 程度が実用目安です）。
