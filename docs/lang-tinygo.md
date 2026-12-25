# Tiny Go 言語仕様

TGO は Go の互換サブセットです。並行系代表として、
goroutine と channel を核に置いています。整数は
16 ビットのみで、浮動小数点はありません。
スクリプト上限は 2,048 バイトです。

## 実装済み

- `package main`、`import`（単一・ブロック）。
- `func` 定義、再帰、関数リテラルとクロージャ
  （外側 local を最大 4 個まで参照共有で捕捉）。
- `var`／`const`（ブロック形式、`iota` の進行）、
  `:=`、多重代入と交換、複合代入、`++`／`--`。
- `if`（初期化文付き）／`else`、`for`（3 部形式・
  条件形式・無限・`range`）、`switch`（式形式・
  条件形式、`default`）、`break`／`continue`、
  `return`。
- 値：`int`（16 ビット）／`string`／`bool`／
  スライス／channel／関数／`nil`。
- スライスリテラル `[]int{...}`、`make([]int, n)`、
  `append`、`len`／`cap`、添字、部分スライス
  `s[lo:hi]`（複写）、`copy`、`sort.Ints`。
- 文字列連結 `+`、比較、添字（バイト）、
  部分文字列、`len`。
- goroutine：`go f(...)`、`go func(){...}()`、
  関数変数の `go` 起動。協調スケジューリング
  （決定的ラウンドロビン、プリエンプションなし）。
  同時 goroutine は main を含め最大 4。
- channel：`make(chan T)`／`make(chan T, n)`
  （バッファ最大 8）、送信 `ch <- v`、受信
  `<-ch`、`v, ok := <-ch`、`close(ch)`、
  `for v := range ch`。バッファなしは
  ランデブー（送受信が揃うまで両者停止）。
  全 goroutine 停止は deadlock エラーです。
  main の return でプログラムは終了します
  （残った goroutine は実行されません）。
- `select`（受信・送信・`default`）。
  ポーリング実装で、試行のたびに channel 式と
  送信値を再評価します。
- `defer`（名前付き関数・関数リテラル・
  `fmt.Println`／`fmt.Print`／`close`、
  1 フレーム最大 2 件、LIFO）。
- 組み込み：`print`／`println`、`panic`、
  `len`／`cap`／`append`／`close`／`copy`。
- パッケージ：`fmt.Print`／`Println`／`Printf`
  （`%d %s %v %t %q %c %%`）／`Sprintf`、
  `strings.Contains`／`HasPrefix`／`HasSuffix`／
  `ToUpper`／`ToLower`／`Repeat`／`Index`／
  `Join`／`Split`／`TrimSpace`／`ReplaceAll`、
  `strconv.Itoa`／`Atoi`（エラー戻り値は省略）、
  `math.Sqrt`／`Abs`／`Max`／`Min`／`Pow`
  （整数）、`sort.Ints`、`runtime.Gosched`、
  `time.Sleep`（協調 yield として）、`os.Exit`。
- 演算子：`+ - * / %`（0 除算は panic）、
  比較、`&&`／`||`（短絡）、`!`、ビット
  `& | ^ << >> &^`、単項 `-`／`^`、受信 `<-`。
- コメント `//`／`/* */`、文字列エスケープ、
  生文字列、文字リテラル。

起動形態は `TGO FILE.GO`、`TGO -c SRC`、
`TGO -V`（バナーのみ）、`TGO -h` です。
引数形式ではプログラムの出力以外は表示しません
（82 引数規約）。対話形式はありません
（Go はコンパイル言語のため、意図的な空きセル）。

容量：スクリプト 2,048 バイト、バイトコード
1,024 命令、関数 32、グローバル 32、
local 28／フレーム、呼び出し深さ 12、
goroutine 4、channel 8（バッファ 8）、
スライス 16（要素 32）、文字列プール 768 バイト。
超過は明示エラーになります。GC はありません
（スライス・channel・クロージャは上限まで
確保し続けます）。

## 対称性・網羅性マトリクスと空きセル

| 領域 | 実装 | 空きセルと理由 |
|---|---|---|
| 並行 | goroutine、channel（バッファ有無）、close、range 受信、select、Gosched | プリエンプションなし（協調のみ）。sync パッケージ、context なし（席容量） |
| 型 | int/string/bool/スライス/channel/関数 | 浮動小数点、struct、map、interface、ポインタ演算、ジェネリクスなし（席容量と型検査器の不在。型は実行時タグのみで静的検査なし） |
| 関数 | 再帰、クロージャ捕捉、defer | 多値返却、可変長引数の受け側、メソッド（レシーバは読み飛ばし、通常関数として呼べます）、named return なし |
| 制御 | if/for/switch/select/break/continue | goto、ラベル、fallthrough なし |
| 文字列 | 連結、比較、添字、部分文字列、strings 一部 | rune 単位の range はバイト単位。fmt の幅指定は読み飛ばしのみ |
| 入出力 | fmt 出力、os.Exit | ファイル入出力、os.Args、標準入力なし（旧 FS サービスの接口設計が要るため後続） |
| その他 | const/iota、panic | recover、型アサーション、型スイッチなし。append の `...` 展開は要素追加として扱います |

未定義のグローバル読みは `nil` になります
（静的検査がないための寛容さで、代入先の
未定義はエラーです）。部分スライスは複写で、
元のスライスとは共有しません。
