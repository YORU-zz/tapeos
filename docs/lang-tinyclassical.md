# Tiny古典言語（TCOBOL / TFORT / TPASCAL）言語仕様

原作再現ではなく再現側の味付け（言語棚）。COBOL / FORTRAN /
Pascal の核を載せた互換サブセットで、整数と短い文字列のみ。
共有コア（`src/tclas.h`＋`src/tclas.c`〜`src/tclas6.c`）を
3つの入口（TCOBOL / TFORT / TPASCAL）が使う。収録は専用盤
`images/tclas.d88`（HELLO.COB / HELLO.FOR / HELLO.PAS 入り）。

共通：スクリプト上限 3,840 バイト、変数 48、名前 16 文字、
配列は整数 32 要素まで、文字列 39 文字まで。入力文
（ACCEPT / READ / READLN）は残りの引数を消費する（82引数
規約：引数形式は対話入力なしで完走）。実数リテラルは
整数部のみ（切り捨て）。組み込みは ABS / MOD / MIN / MAX /
SQR / LEN。

## Tiny COBOL（TCOBOL）

- 部：IDENTIFICATION / DATA / PROCEDURE DIVISION。
  WORKING-STORAGE の `01 名前 PIC 9(5) / X(10)
  [OCCURS n] [VALUE v]`。
- 文：MOVE（複数宛先可）、COMPUTE、ADD / SUBTRACT /
  MULTIPLY / DIVIDE（TO / FROM / BY / INTO と GIVING の
  両形）、DISPLAY、ACCEPT、IF / ELSE / END-IF、
  PERFORM 段落名、PERFORM n TIMES、PERFORM UNTIL、
  PERFORM VARYING … FROM … BY … UNTIL …（いずれも
  END-PERFORM）、GO TO、STOP RUN。ハイフン入り名前可。
- 未対応：ファイル入出力、COPY、EVALUATE、小数 PIC の
  桁合わせ、集団項目。

## Tiny FORTRAN（TFORT）

- 文：PROGRAM、INTEGER / REAL / CHARACTER 宣言、
  DIMENSION、代入（配列添字可）、PRINT *、WRITE(*,*)、
  READ(*,*) / READ *、DO ラベル、DO WHILE / END DO、
  IF / THEN / ELSE / ENDIF、単行 IF、GOTO、
  CALL / SUBROUTINE / RETURN、STOP / END、CONTINUE。
  コメントは `!`。関係演算子は `.EQ.` 等と記号の両形。
- 未対応：FORMAT、COMMON、計算 GOTO、関数定義の式内
  呼び出し（SUBROUTINE として CALL する形のみ）。

## Tiny Pascal（TPASCAL）

- 宣言：program、const、var（integer / string / boolean、
  array[lo..hi] of integer）、procedure / function
  （値引数。再帰可、呼び出し深さ上限8。2026-12-23
  B40：3言語フロントを全入口にリンクしていたため
  TPASCAL像が40KBに達しスタックが不足して深さ3で
  破綻していた。各入口は自言語フロントのみを
  リンクするよう分割し、再帰実走を確認）。
- 文：begin/end、if/then/else、while/do、repeat/until、
  for/to/downto/do、case/of（else 可）、write/writeln、
  read/readln、exit。演算子 div / mod / and / or / not。
  コメントは `{ }` と `(* *)`。
- 未対応：レコード、集合、ポインタ、ファイル、実数、
  var 引数（値引数のみ）、手続き内ローカル宣言
  （引数と関数名変数のみがフレーム変数）。
