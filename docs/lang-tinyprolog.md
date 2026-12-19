# Tiny Prolog 言語仕様

TPROLOG が解釈する Prolog の部分集合です。原作再現ではなく
再現側の味付けです（言語棚）。

## 項

- アトム（`tom`、`'Hello World'`、`[]`、`!`）、整数（16ビット、
  `0x` 16進、`0'a` 文字コード）、変数（大文字・`_` 始まり、
  `_` は無名変数）、複合項（`parent(tom,bob)`）、リスト
  （`[1,2|T]`）。
- 二重引用符 `"hi"` は文字コードのリスト `[104,105]` です
  （古典的な扱い。文字列型はありません）。
- 単一化は occurs check 付きです（`X = f(X)` は失敗します。
  標準 Prolog の既定とは異なる点です）。
- コメントは `%` 行コメントと `/* ... */`、先頭のシェバング行です。
- 演算子は標準の優先順位表の部分集合です（`:-` `?-` `;` `->`
  `*->` `,` `\+` `=` `\=` `==` `\==` `@<` `@>` `@=<` `@>=`
  `is` `=:=` `=\=` `<` `>` `=<` `>=` `=..` `:` `+` `-` `/\`
  `\/` `*` `//` `/` `mod` `rem` `div` `<<` `>>` `**` `^`、
  前置 `-` `+` `\`）。`op/3` は受け付けて無視します（演算子の
  追加はできません）。

## 制御

`,`（連言）、`;`（選言）、`->`／`*->`（if-then、`;` と組で
if-then-else）、`!`（カット）、`\+`／`not`（失敗による否定）、
`once/1`、`call/1`〜`call/5`（部分適用 `>(2)` 形も可）、
`true`、`fail`／`false`、`repeat`、`forall/2`、
`findall/3`、`bagof/3`、`setof/3`（`^` 存在量化と
グループ化は未対応で、bagof は findall と同じ集め方で
解なしのとき失敗、setof は整列・重複除去します）。

## 算術

`is/2`、`=:=`、`=\=`、`<`、`>`、`=<`、`>=`。式は
`+ - * // / mod rem div << >> /\ \/ xor ** abs min max gcd`
と単項 `- + \` です。整数のみで、溢れは16ビットで回ります。
`/` は整数除算です。`between/3`、`succ/2`、`plus/3` もあります。

## 組み込み述語

- 型・項：`var/1`、`nonvar/1`、`atom/1`、`integer/1`、
  `number/1`、`compound/1`、`atomic/1`、`callable/1`、
  `ground/1`、`is_list/1`、`acyclic_term/1`、`functor/3`、
  `arg/3`、`copy_term/2`、`term_variables/2`、`=../2`、
  `compare/3`、`@</2` など標準順序。
- リスト（プレリュード節）：`append/3`、`member/2`、`select/3`、
  `reverse/2`、`permutation/2`、`last/2`、`nth0/3`、`nth1/3`、
  `sum_list/2`、`max_list/2`、`min_list/2`、`list_to_set/2`、
  `include/3`、`exclude/3`、`foldl/4`、`numlist/3`。
  組み込みで `length/2`（生成も可）、`sort/2`、`msort/2`、
  `maplist/2`、`maplist/3`。
- アトム：`atom_length/2`、`atom_chars/2`、`atom_codes/2`、
  `number_chars/2`、`number_codes/2`、`char_code/2`、
  `atom_concat/3`（分割生成も可）、`sub_atom/5`（生成も可）、
  `upcase_atom/2`、`downcase_atom/2`。
- データベース：`asserta/1`、`assertz/1`、`assert/1`、
  `retract/1`、`retractall/1`、`abolish/1`、`dynamic/1`、
  `clause/2`、`listing/0`、`listing/1`、
  `current_predicate/1`、`consult/1`（1段のみ）。
- 入出力：`write/1`、`writeq/1`、`writeln/1`、`print/1`、
  `display/1`、`write_canonical/1`、`nl/0`、`put_char/1`、
  `put_code/1`、`get_char/1`、`get_code/1`、`read/1`、
  `flush_output/0`。ストリーム引数付きの形はありません。
- その他：`halt/0`、`halt/1`、`argv/1`（スクリプト／`-c` の
  後ろの引数リスト）、`random/1`、`random_between/3`
  （決定的な線形合同法）、`set_prolog_flag/2`・`use_module/1`・
  `module/1` は受け付けて無視します。

未知の述語を呼ぶとエラーになります（`dynamic/1` 宣言済みか、
一度でも節があった述語は静かに失敗します）。

## 制限

- スクリプト 2,048 バイト、節 128 件（プレリュード込み）、
  アトム 160 件、項ヒープ 1,792 ノード（節領域896＋
  探索領域896）、変数 384 件、再帰の深さ 300。
- 浮動小数点、モジュール、DCG（`-->`）、タブリング、制約
  （CLP）、属性付き変数、例外（`catch/throw`）、
  ストリーム入出力、演算子定義は未対応です。
- 実機未検証です（xmil 実走とホスト実走で確認）。
