# Tiny PocketJS 言語仕様

TPJS（Tiny PocketJS）は JavaScript の互換サブセットです。
原作再現ではなく再現側の味付け（言語棚）です。

## 値

- 整数（16ビット）／文字列／配列／真偽値／`undefined`／`null`
- 浮動小数点・オブジェクト・クラスは未対応です（空きセル）。
  `/` はゼロ方向への切り捨て除算です。

## 文

- `let`／`const`／`var` 宣言（複数宣言可）、代入・複合代入
  （`+= -= *= /= %=`）、配列要素への代入
- `if`／`else`、`while`、`for (init; cond; step)`、
  `for (const x of 配列／文字列)`
- `break`／`continue`、`function`／`return`・再帰
- `//` 行コメント、`/* */` ブロックコメント、`;` 区切り

## 式

- 算術 `+ - * / %`（文字列連結の `+` を含む）、比較
  `< <= > >=`、等価 `=== !== == !=`
- 論理 `&& || !`、三項演算子、前置・後置 `++`／`--`
- `typeof`、添字、`.length`

## 組み込み

- `console.log(...)`／`console.error(...)`
- `args`（スクリプト引数の配列）、`exit(n)`
- `parseInt`／`String`／`Number`／`Boolean`／`isNaN`
- `Math.floor`／`ceil`／`round`／`abs`／`max`／`min`／`pow`
- 配列メソッド：`push`／`pop`／`join`／`indexOf`／
  `includes`／`slice`／`reverse`
- 文字列メソッド：`toUpperCase`／`toLowerCase`／`trim`／
  `charAt`／`substring`／`slice`／`indexOf`／`includes`／
  `split`

対になる相手の確認：`push` には `pop`、`toUpperCase` には
`toLowerCase`、`indexOf` には `includes`、`===` には `!==`
を用意しています。オブジェクト・クラス・例外・
アロー関数・テンプレートリテラル・ファイル入出力は
未対応として明記します。

## 上限

- スクリプト 2,560 バイト、変数48、関数16、配列12本×32要素、
  名前15文字、再帰の深さ24、文字列プール768バイト。
