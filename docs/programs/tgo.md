# TGO：Tiny Go

Go の互換サブセットです。goroutine と channel を
核に、関数・クロージャ・スライス・文字列・
`fmt.Println` 等を載せています。整数は 16 ビット
のみです。詳細は
[lang-tinygo.md](../lang-tinygo.md) を参照して
ください。

## 使い方

- `r tgo` → `g 4000 HELLO.GO`
- `g 4000 -c "package main; func main() { println(1) }"`
- `g 4000 -V` でバナーのみ、`-h` で使い方。

引数形式ではプログラムの出力以外は表示しません。
スクリプト上限は 2,048 バイト、読み込みは
ルート直下 10 文字名（旧 FS サービス）です。

常駐 32,523 バイト＋オーバーレイ
`.TG1.OVL`〜`.TG9.OVL`／`.TGA.OVL`／`.TGB.OVL`
（席 0xC000）が起動ドライブのルートに必要です。
収録は専用盤 `images/tgo.d88`
（サンプル HELLO.GO 入り）です。
