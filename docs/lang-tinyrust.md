# Tiny Rust（TRUST）言語仕様

Rust の互換サブセットです。目的は 8 ビット機上の
実用性そのものより、ROS 時代に必要になる Rust へ
利用者を先に慣らすことです。そのため Rust 風構文の
再現より、本物の Rust へ移った時に効く感覚――
所有権と借用、`let` と `let mut` の区別、`fn`、
`match`、Option / Result によるエラー処理、
`println!` 等のマクロ風表記――を優先しています。
整数は 16 ビットのみです。展示入りは未判断です。

## 使い方

- `r trust` → `g 4000 HELLO.RS`
- `g 4000 -c "fn main() { println!(\"hi\"); }"` 一行実行
  （`fn main` が無ければ文をそのまま実行）
- 引数なしはシェル（`rust>` プロンプト、定義と
  束縛は保持、裸の式は Debug 表示、`quit` で終了）
- `-V` バナーのみ、`-h` 使い方
- 追加引数は `std::env::args()` で読めます

引数形式ではプログラムの出力以外は表示しません
（82 規約）。スクリプト上限は 1,664 バイト、
読み込みはルート直下 10 文字名（旧 FS
サービス）です。常駐 32,270 バイト＋
オーバーレイ `.TR1.OVL`〜`.TRB.OVL`（席 0xC000）が
起動ドライブのルートに必要です。収録は専用盤
`images/trust.d88`（サンプル HELLO.RS 入り）です。
実機未検証（xmil 実走まで）。

## 核：所有権と借用

- `String`、`Vec<T>`、構造体、Option、Result は
  **move 型**です。代入、値渡し、return、構築子へ
  の受け渡しで所有権が移り、元の変数は使えなく
  なります（使うと `error[E0382]: use of moved
  value`。理由と `.clone()`／借用の対処も出ます）。
- 整数、`bool`、`&T` は **Copy 型**です。代入しても
  元は使えます。
- `let x = ...;` は不変です。再代入は
  `error[E0384]` で、`let mut` かシャドーイング
  （新しい `let`）を案内します。
- 借用は `&x`（共有）と `&mut x`（可変）です。
  規則は本物と同じ「共有は複数可、可変は 1 つだけ、
  両者は同時不可」です。借用中の move、借用中の
  変更、可変借用中の使用も、それぞれ Rust の
  エラーコード（E0499／E0502／E0505／E0506）と
  「なぜ怒られているか」の説明付きで止まります。
- `&mut` は `let mut` の変数からしか作れません
  （E0596）。関数引数の `&String`／`&mut String` は
  呼び出し側でも `&`／`&mut` が必要です（E0308）。
- 検査は**動的・字句的**です（実行時に、その借用が
  生きているスコープの間だけ数えます）。本物の
  コンパイル時検査や NLL（最後の使用で借用が終わる
  判定）とは違います。通らない本物のコードが通る
  場合と、その逆がありえます。感覚を掴むための
  近似として割り切っています。

```rust
fn shout(s: &String) -> usize { s.len() }
fn push_bang(s: &mut String) { s.push_str("!"); }
fn main() {
    let mut msg = String::from("borrow me");
    println!("len={}", shout(&msg));   // 借用
    push_bang(&mut msg);               // 可変借用
    let copy = msg.clone();            // 複製
    let moved = msg;                   // move
    println!("{}", copy);              // OK
    // println!("{}", msg);            // E0382
}
```

## 文法と機能

- `fn 名前(引数: 型) -> 型 { ... }`、再帰、
  ブロック末尾の式が戻り値、`return`
- `let`／`let mut`／シャドーイング／型注釈
  （`i32`、`usize`、`bool`、`String`、`Vec<T>`、
  `Option<T>`、`Result<T, E>`、`&T`、`&mut T`。
  注釈は `&`／`&mut` 以外は検査しません）
- `if` 式／`else if`、`match`（リテラル、範囲、
  `_`、束縛、`Some`／`None`／`Ok`／`Err`、
  ガード、網羅性チェック E0004）、`if let`、
  `while`、`while let`、`loop`＋`break 値`、
  `for x in 0..n`／`0..=n`／`&vec`／`vec`
- クロージャ `|x| x + 1`（捕捉は参照で、
  生きている束縛を指します）
- `struct`＋フィールド、`impl` の固有メソッド
  （`&self`／`&mut self`／`self`）、構造体更新
  記法 `..base`、`enum`（データなしバリアント）
- タプル `(a, b)` と分解、配列リテラル `[1, 2]`
  と `[値; 個数]`
- 演算子は算術・比較・論理（短絡）・ビット・
  シフト、`String + &str`（左辺を消費）、
  複合代入 `+=` 等、`?` 演算子（Option／Result
  の伝播）
- マクロ: `println!`／`print!`／`eprintln!`
  （`{}`、`{:?}`、`{名前}` 捕捉、`{{`／`}}`）、
  `format!`、`vec!`、`assert!`、`assert_eq!`／
  `assert_ne!`、`panic!`、`dbg!`、`todo!`
- メソッド: `clone`、`len`、`is_empty`、`push`、
  `push_str`、`pop`、`clear`、`reverse`、`sort`、
  `contains`、`first`／`last`／`get`、`iter`＋
  `map`／`filter`／`collect`、`into_iter`、
  `chars`／`bytes`、`trim`、`to_uppercase`／
  `to_lowercase`、`to_string`、`unwrap`／`expect`／
  `unwrap_or`、`is_some`／`is_none`／`is_ok`／
  `is_err`、`abs`、`pow`、`min`／`max`／`clamp`
- コメントは `//` と `/* ... */`（入れ子可）。
  `use` 行と属性 `#[...]` は読み飛ばします。

## 対称性・網羅性マトリクス

| 領域 | 載せたもの | 空きセル（理由） |
|---|---|---|
| 所有権 | move 型（String／Vec／構造体／Option／Result）と Copy 型（整数／bool／&T）、`.clone()`、`drop()`、`std::mem::swap` | `Rc`／`Arc`／`Box` の実体（`Box::new` は中身そのまま）、Drop トレイトは未実装 |
| 借用 | `&`／`&mut`、共有 XOR 可変、借用中の move／変更／使用の禁止、再借用 `&mut *r`、要素借用 `&v[i]` | ライフタイム注釈は読み飛ばすのみ（検査なし）。参照を Vec／構造体へ格納不可。NLL なし（字句的） |
| 変数 | `let`／`let mut`／シャドーイング／未初期化束縛と後代入／`const` | `static mut` の unsafe 要求なし（受理のみ） |
| 関数 | `fn`、再帰、戻り値式、クロージャ（捕捉あり）、関数ポインタ | ジェネリクスは構文受理のみ（型検査なし）。トレイト境界・`impl Trait`・dyn は未実装 |
| 型 | 整数、bool、`&str` リテラル、String、Vec、タプル、構造体、enum（データなし）、Option、Result | 浮動小数点、char 型（文字リテラルは整数）、データ付き enum バリアント、HashMap 等のコレクションは未実装 |
| 制御 | `if` 式、`match`（網羅性含む）、`if let`／`while let`、`loop`／`while`／`for`、`?` | ラベル付き break、`async`／`.await` は未実装（エラーで案内） |
| マクロ | `println!` 系、`format!`、`vec!`、`assert!` 系、`panic!`、`dbg!` | `write!`／`writeln!`、宣言マクロ定義（`macro_rules!`）は未実装 |
| モジュール | 単一ファイル、`use` 読み飛ばし | `mod`／クレート分割／cargo は未実装（単一スクリプト前提） |
| 安全 | 通常コードのみ | `unsafe` は未実装（エラーで案内。生ポインタなし） |
| 入出力 | `println!` 系、`std::env::args()` | 標準入力、ファイル入出力は未実装 |

## 実行モデルと上限

- インタプリタです。所有権・借用検査は実行時に
  行います（上記の近似）。
- スクリプト上限 1,664 バイト、AST 上限 384
  ノード、名前 64 個、束縛 96、値プール 192、
  ヒープオブジェクト 48（Vec 要素は 16 まで）、
  文字列ヒープ 768 バイトです。
- 整数は 16 ビットで、溢れは回り込みます。
  0 除算、範囲外インデックス、`None` の
  `unwrap` は panic 表示で止まります。
- シェルでは定義と束縛が保持されます。AST と
  ヒープは行をまたいで消費されるため、長い対話
  では上限に達することがあります。
