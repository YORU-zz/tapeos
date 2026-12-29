# Tiny PocketJS 言語仕様

TPJS（Tiny PocketJS）は JavaScript の互換サブセットです。
原作再現ではなく再現側の味付け（言語棚）です。

## 値

- 整数（16ビット）／浮動小数点／文字列／配列／
  オブジェクト／真偽値／`undefined`／`null`
- 浮動小数点は小数第3位までの固定小数点です（2026-12-29
  B37）。`7 / 2` は `3.5`、`6 / 2` は `3` になります
  （従来の切り捨て除算から変わりました。破壊的変更）。
- オブジェクトはリテラル `{name: "asa", age: 30}`、
  `o.name` / `o["age"]` の参照と代入、`Object.keys(o)`、
  `JSON.stringify(o)`、`for (let k in o)` に対応します。
  同時に持てるオブジェクトは4個、各8プロパティまでです。
- クラスは `class Dog extends Animal { constructor(n)
  { this.name = n; } speak() { return this.name; } }`、
  `new Dog("pochi")`、`instanceof`（継承元も含む）に
  対応します。コンストラクタが無いクラスは継承元の
  ものを使います。クラスは2個、メソッドは合計8個までです。

## 文

- `let`／`const`／`var` 宣言（複数宣言可）、代入・複合代入
  （`+= -= *= /= %=`）、配列要素・オブジェクト
  プロパティへの代入、`class` 宣言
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
- `parseInt`／`parseFloat`／`String`／`Number`／
  `Boolean`／`isNaN`
- `Math.floor`／`ceil`／`round`／`abs`／`max`／`min`／`pow`
- 配列メソッド：`push`／`pop`／`join`／`indexOf`／
  `includes`／`slice`／`reverse`
- 文字列メソッド：`toUpperCase`／`toLowerCase`／`trim`／
  `charAt`／`substring`／`slice`／`indexOf`／`includes`／
  `split`

対になる相手の確認：`push` には `pop`、`toUpperCase` には
`toLowerCase`、`indexOf` には `includes`、`===` には `!==`
を用意しています。例外・アロー関数・テンプレート
リテラル・ファイル入出力は未対応として明記します。

## 上限

- スクリプト 1,280 バイト、変数28、関数8、配列8本×16要素、
  オブジェクト4個×8プロパティ、クラス2個、メソッド8個、
  名前12文字、再帰の深さ12、文字列プール768バイト
  （2026-12-29 B37 で像を席に収めるため縮小しました。
  破壊的変更）。
