# Tiny古典言語（TCOBOL / TFORT / TPASCAL）言語仕様

原作再現ではなく再現側の味付け（言語棚）。COBOL / FORTRAN /
Pascal の核を載せた互換サブセットで、整数と短い文字列のみ。
共有コア（`src/tclas.h`＋`src/tclas.c`〜`src/tclas6.c`）を
3つの入口（TCOBOL / TFORT / TPASCAL）が使う。収録は専用盤
`images/tclas.d88`（HELLO.COB / HELLO.FOR / HELLO.PAS 入り）。

共通：スクリプト上限 2,560 バイト、変数 44、名前 16 文字、
配列は整数 24 要素まで、文字列 31 文字まで（2026-12-29
B37 で各像を席に収めるため縮小しました。破壊的変更）。
入力文
（ACCEPT / READ / READLN）は残りの引数を消費する（82引数
規約：引数形式は対話入力なしで完走）。実数リテラルは
整数部のみ（切り捨て。Pascal の REAL 変数への代入と
書式付き出力だけが小数第3位まで扱います）。組み込みは
ABS / MOD / MIN / MAX / SQR / LEN。
ファイル入出力は共通の層です（2026-12-29 B37）。
同時に開けるファイルは1本、全体で 1,024 バイトまでを
バッファし、読みは行単位の順次読み、書きは閉じるときに
まとめて書き出します。ファイル指定は共通ファイル仕様
（`FD0:` / `RD0:` 接頭辞、FS2 階層パス）に従います。
この層を持つのは COBOL 像だけです。FORTRAN の unit
入出力と Pascal の TEXT ファイルは、像の席上限のため
空きセルです（受け皿は Tiny 言語群の OVLA 移行）。

## Tiny COBOL（TCOBOL）

- 部：IDENTIFICATION / DATA / PROCEDURE DIVISION。
  WORKING-STORAGE の `01 名前 PIC 9(5) / X(10)
  [OCCURS n] [VALUE v]`。
- 文：MOVE（複数宛先可、集団項目同士は項目単位で複写）、
  COMPUTE、ADD / SUBTRACT / MULTIPLY / DIVIDE（TO / FROM /
  BY / INTO と GIVING の両形）、DISPLAY、ACCEPT、
  IF / ELSE / END-IF、EVALUATE（WHEN 値・WHEN 値 THRU 値・
  WHEN OTHER、EVALUATE TRUE）、PERFORM 段落名、
  PERFORM n TIMES、PERFORM UNTIL、
  PERFORM VARYING … FROM … BY … UNTIL …（いずれも
  END-PERFORM）、GO TO、STOP RUN。ハイフン入り名前可。
- COPY：DATA 部・PROCEDURE 部のどちらでも
  `COPY "ファイル"`（裸の名前は `.CPY` を補います）で
  コピーブックを取り込めます。
- ファイル入出力：`SELECT 名 ASSIGN TO "ファイル"
  [FILE STATUS IS 変数]`、`FD 名` とその `01 レコード`、
  `OPEN INPUT / OUTPUT / EXTEND 名`、`READ 名 [INTO 変数]
  [AT END 文]`（AT END は次行でも可）、
  `WRITE / REWRITE レコード [FROM 変数]`、`CLOSE 名`。
  レコードは行単位です。FILE STATUS は `"00"`（正常）／
  `"10"`（終端）／`"35"`（開けない）が入ります。
- 未対応：小数 PIC の桁合わせ（式の層が整数のため。
  空きセル）、索引編成・相対編成ファイル、複数ファイルの
  同時オープン。

## Tiny FORTRAN（TFORT）

- 文：PROGRAM、INTEGER / REAL / CHARACTER 宣言、
  DIMENSION、代入（配列添字可）、PRINT *、WRITE(*,*)、
  READ(*,*) / READ *、DO ラベル、DO WHILE / END DO、
  IF / THEN / ELSE / ENDIF、単行 IF、GOTO、計算 GOTO
  `GOTO (10,20,30), 式`、CALL / SUBROUTINE / RETURN、
  STOP / END、CONTINUE。コメントは `!`。関係演算子は
  `.EQ.` 等と記号の両形。CALL の単純変数引数は
  参照渡しで、戻るときに書き戻されます。
- FORMAT：`100 FORMAT(I5,1X,A4,F6.2)` のような書式を
  `WRITE(*,100) …` / `PRINT 100, …` / `READ(*,100) …`
  で使えます。記述子は反復回数付き I / F / A / X、
  文字列リテラル、括弧グループ、`/` 改行です。F は
  整数値に小数部ゼロを付けます（式の層が整数のため）。
- COMMON：`COMMON /ブロック/ 変数,…`（無名ブロックも可）。
  主プログラムと副プログラムで名前が違っても、位置で
  対応付けられます。
- 関数：`INTEGER FUNCTION 名(引数)` を式の中で呼べます。
- 未対応：unit ファイル入出力（`OPEN` / `CLOSE` /
  `WRITE(n,…)` / `READ(n,…)`。席上限のため空きセル。
  受け皿は Tiny 言語群の OVLA 移行）、暗黙の型宣言、
  DATA 文、ENTRY。

## Tiny Pascal（TPASCAL）

- 宣言：program、const、type、var（integer / string /
  boolean / real / text、array[lo..hi] of 型）。
  procedure / function（値引数と var 引数。再帰可、
  呼び出し深さ上限8。2026-12-23 B40：3言語フロントを
  全入口にリンクしていたため TPASCAL像が40KBに達し
  スタックが不足して深さ3で破綻していた。各入口は
  自言語フロントのみをリンクするよう分割し、再帰実走を
  確認）。手続き内のローカル宣言（var / const / type）も
  使えます。
- レコード：`type Point = record x, y: integer;
  name: string end;` と宣言し、`p.x` で参照します。
  レコード同士の代入は項目単位の複写、`with p do 文` で
  項目名だけでも書けます。
- 集合：`set of integer`（要素 0〜14）。リテラル
  `[1, 3, 5..7]`、`in` 判定、`+` 和集合、`-` 差集合、
  `*` 積集合、writeln での `[1, 5]` 形式の表示。
- ポインタ：`^integer` 型、`new(p)` / `dispose(p)` /
  `nil`、`p^` の参照と代入（整数セルへのポインタ）。
- 実数：real 型は小数第3位までの固定小数点です。
  `r := 1.5 * 2 + 0.25;`、`writeln(r:6:2)` の書式付き
  出力に対応します。
- 文：begin/end、if/then/else、while/do、repeat/until、
  for/to/downto/do、case/of（else 可）、write/writeln
  （`:幅` / `:幅:小数桁` 書式付き）、read/readln、exit。
  演算子 div / mod / and / or / not / in。
  コメントは `{ }` と `(* *)`。
- 未対応：TEXT ファイル（`assign` / `reset` /
  `rewrite` / `append` / `close` / `eof`。席上限のため
  空きセル。受け皿は Tiny 言語群の OVLA 移行）、
  レコードへのポインタの項目参照（`p^.x`）、
  集合の包含比較（`<=` / `>=`）、variant レコード。
