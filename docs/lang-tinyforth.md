# Tiny Forth 言語仕様

TFORTH は ANS Forth の核を中心にした互換サブセットです。
セルは16ビット、真は -1、偽は 0 です。語名は大文字小文字を
区別しません（内部では大文字化）。データ空間アドレスは
データ空間内のバイトオフセットで、機械アドレスではありません
（機械メモリは `PEEK`／`POKE`／`PEEK16`／`POKE16`）。

## 対称性・網羅性マトリクス

| 領域 | 実装 | 空きセルと理由 |
|---|---|---|
| スタック | `DUP DROP SWAP OVER ROT -ROT NIP TUCK ?DUP DEPTH PICK ROLL 2DUP 2DROP 2SWAP 2OVER CLEAR` | なし |
| リターンスタック | `>R R> R@ 2>R 2R> 2R@ I J` | なし |
| 算術 | `+ - * / MOD /MOD */ */MOD NEGATE ABS MIN MAX 1+ 1- 2+ 2- 2* 2/ LSHIFT RSHIFT AND OR XOR INVERT S>D D+ D-` | 浮動小数点なし（整数のみ、言語棚の他言語と同方針。bf16 は別ライブラリ） |
| 比較 | `= <> < > <= >= 0= 0<> 0< 0> U< U> WITHIN TRUE FALSE` | なし |
| メモリ | `@ ! C@ C! +! HERE ALLOT , C, CELLS CELL+ CHAR+ CHARS MOVE FILL ERASE COUNT 2@ 2! ALIGN ALIGNED UNUSED ? DUMP` | なし |
| 定義 | `: ; RECURSE VARIABLE CONSTANT CREATE VALUE TO >BODY` | `DOES>`・`IMMEDIATE`・`POSTPONE` なし（定義語の拡張は空きセルとして明記） |
| 制御 | `IF ELSE THEN BEGIN UNTIL WHILE REPEAT AGAIN DO ?DO LOOP +LOOP LEAVE CASE OF ENDOF ENDCASE EXIT` | 制御語は定義内のみ（ANS どおりコンパイル専用） |
| 文字列・入出力 | `." S" TYPE EMIT CR SPACE SPACES . U. .R U.R .S KEY ACCEPT CHAR [CHAR]` | 書式付き出力なし |
| 辞書・実行 | `' ['] EXECUTE WORDS SEE EVALUATE LITERAL` | `FIND`・`>IN` 等のテキスト解釈内部語なし |
| 基数 | `BASE HEX DECIMAL`、`$FF`・`%101`・`#10`・`'A'` リテラル | なし |
| ファイル | `INCLUDE`（ファイル名）・`INCLUDED`（addr len） | ファイル語群（OPEN-FILE 等）なし。読み込みは旧FSルートのみ |
| その他 | `BYE ABORT QUIT ARGC ARG RANDOM SRAND MS PEEK POKE PEEK16 POKE16` | 例外処理（CATCH/THROW）なし |

## 制限

- データ／リターンスタック各128セル、辞書192語
  （組み込み125語を含む）、コンパイル済みコード2,048セル、
  データ空間4,096バイト、スクリプト2,048バイト、
  `INCLUDE` 1,024バイト、再帰深さ200。
- `LEAVE` はループ本体から直接使う形のみ
  （内側の定義を跨いだ脱出は不可）。
- `SEE` は解釈時のみ（定義内では使えません）。
- 文字列リテラルはデータ空間を消費します。
- エラー時は実行を止めます。対話形式ではスタックを空にして
  プロンプトへ戻ります。

## 例

```forth
: SQ DUP * ;
: FIB DUP 2 < IF DROP 1
  ELSE DUP 1- RECURSE SWAP 2 - RECURSE + THEN ;
5 SQ . CR
15 FIB . CR
```
