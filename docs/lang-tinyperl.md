# Tiny Perl 言語仕様（TPERL）

TPERL は Perl の互換サブセットです。型のないスカラー（文字列と
数値は自動変換）、配列、ハッシュ、参照、正規表現、モジュール
機構を核に、仕事で使う Perl の日常部分を一通り載せています。
ここに書かれていない機能は未対応か、制限付きです。

## 値と変数

- スカラーは文字列で、数値文脈では先頭の数値部分を解釈します。
  小数は小数第3位まで（milli 固定小数点）で、`7/2` は `3.5` です。
  範囲は整数部で約 ±2,147,483 です。
- 真偽：undef・`""`・`"0"` のみ偽です。
- `$x`／`@a`／`%h`、`$a[i]`／`$h{k}`（裸語キー可）、`$#a`、
  スライス `@a[i,j]`／`@h{k1,k2}`、匿名参照 `[1,2]`／`{a=>1}`、
  デリファレンス `$$r`／`@$r`／`%$r`／`$r->[i]`／`$r->{k}`、
  参照生成 `\@a`／`\%h`／`\$x` に対応します。
- `my`／`local` は動的スコープ（Perl の `local` 相当）です。
  レキシカルなクロージャはありません。`our` はパッケージ変数です。
- 特殊変数：`$_`、`@_`、`@ARGV`、`$0`、`$1`〜`$9`、`$&`、`$``、
  `$'`、`$.`、`$@`、`$$`、`%ENV`（PATH／LIBPATH のみ）、
  `@INC`／`%INC`。

## 式と文

- 演算子：四則・`%`・`**`・連結 `.`・反復 `x`・範囲 `..`・
  比較（数値／文字列）・`<=>`／`cmp`・論理 `&&`／`||`／`//`／
  `and`／`or`／`not`・ビット演算・シフト・三項 `?:`・
  代入と複合代入（`+=` `.=` `x=` `||=` 等）・前置／後置 `++`/`--`
  （文字列のマジカルインクリメント含む）・`=~`／`!~`・
  ファイルテスト `-e -f -r -s -z`（`-d` は常に偽）。
- 制御：`if/elsif/else/unless`、`while/until`（`while(<>)` は
  `$_` に代入）、C形式 `for(;;)`、`foreach my $x (LIST)`、
  文修飾子 `if/unless/while/until/for`、`last/next/redo`
  （ラベルは無視）、`return`、`die/warn/exit`、`eval {}`／
  `eval "code"`（`$@` にエラー）、`BEGIN`／`END` ブロック、
  `sub` 定義（ホイスティングあり）、`package`。
- リスト文脈／スカラー文脈、`wantarray`、リスト代入と
  配列／ハッシュ代入に対応します。

## 正規表現

自前エンジン（バイトコード＋バックトラッキング）です。

- `. ^ $ * + ? {n,m}`（非貪欲 `*?` 等含む）、文字クラス
  `[...]`／`[^...]`／`[:alpha:]` 等、`\d\D\w\W\s\S`、`\b\B`、
  選択 `|`、捕捉 `(...)`、非捕捉 `(?:...)`、名前付き
  `(?P<name>...)`、後方参照 `\1`〜`\9`、`\Q...\E`、
  インラインフラグ `(?i)`／`(?s)`／`(?i:...)`、先読み
  `(?=...)`／`(?!...)`。
- `m//`・`s///`（`g`／`i`／`e` フラグ）・`tr///`（`d`／`s`／`c`
  フラグ）・`qr//`・裸の `/re/`（`$_` 対象）。
  リスト文脈の `m//g` は捕捉（無ければ全体）のリストを返します。
- 制限：`{n,m}` でグループを複製すると捕捉番号がずれる場合が
  あります。ステップ上限 200,000 で暴走を止めます。
  `x` フラグ（空白無視）は未対応です。
  スカラー文脈の `m//g` は pos を進め、`while` で反復できます。

## 組み込み関数

print/say/printf/sprintf（`%d %i %u %x %X %o %b %c %s %f %e %g`、
幅・精度・左寄せ・ゼロ詰め）、open（2引数／3引数、`>>` は
読み戻して再書き込み）/close/eof/binmode/readline/getc/fileno、
`<>` ダイヤモンド（@ARGV 順、`-` は stdin）、
split（パターン／`" "` 空白／空パターン、limit、捕捉含み）/join/
reverse/sort（既定文字列順／`{ $a <=> $b }` ブロック）/
grep/map（ブロック／式／パターン形式）/
push/pop/shift/unshift（裸の shift/pop は `@_` 対象）/
keys/values/each/exists/delete/chomp/chop/
substr/index/rindex/length/uc/lc/ucfirst/lcfirst/int/abs/sqrt/
rand/srand/chr/ord/hex/oct/quotemeta/
scalar/defined/undef/ref/bless（クラス名は保持しません）/
wantarray/sleep（即時復帰）。

未対応：`system`／`exec`（呼び出し側を上書きするため die）、
`time`／`localtime`／`gmtime`（0 を返す）、バッククォート、
`splice`、`pack`／`unpack`、tie、オブジェクト指向の
メソッド呼び出し（`$obj->method`）。

## モジュール機構

- `use Foo;`／`use Foo qw(a b);`／`use Foo ();`／
  `require Foo;`／`require "file.pl";`／`do "file";`。
- 探索は `@INC` 順です。初期値は `.` の後に LIBPATH
  （既定 `FD0:/SHARE;FD0:/LIB;RD0:/SHARE;RD0:/LIB`）を `;` で割ったものです。
  `Foo::Bar` は `FOO/BAR.PM` と `Foo/Bar.pm` の両方を試します。
  パス形式（`/`／`:`／`.` を含む名前）は直接開き、失敗したら
  `@INC` の各ディレクトリの下も探します。
- `%INC` で二重読み込みを防ぎます（`do` は毎回実行）。
  モジュール末尾の真値（`1;`）が必須です。
- `package Foo;` で sub は `Foo::name` として登録され、
  呼び出しは現パッケージ→main→素名の順で探します。
  `@EXPORT` が既定インポート、`use lib "path"` で `@INC` に
  前置、`use constant NAME => value;` に対応します。
  `use strict/warnings/utf8/feature/Exporter/vars/base/parent`
  は無効化（no-op）です。モジュール内の `BEGIN` は読み込み時に、
  `END` は終了時に実行されます。
- モジュールソースはヒープに保持されます（sub 本体が指すため）。
  大きなモジュールを多数読むとヒープを圧迫します。

## 上限

スクリプト 1,024 バイト、シンボル 32、sub 16、スコープ深さ 24、
リスト要素 32、正規表現命令 96、ファイルハンドル 8
（CFIO 同時オープン1本）、名前は15文字まで（パッケージ修飾込み）。
