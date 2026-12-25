# TRUST：Tiny Rust

Rust の互換サブセットです。ROS 時代に必要になる
Rust へ先に慣れるための布石で、所有権と借用、
`let` と `let mut` の区別、`fn`、`match`、
Option / Result、`println!` 等のマクロ風表記を
核に載せています。借用違反等のエラーは Rust の
エラーコードと「なぜ怒られているか」の説明付き
です。整数は 16 ビットのみです。
詳細は [lang-tinyrust.md](../lang-tinyrust.md) を
参照してください。

## 使い方

- `r trust` → `g 4000 HELLO.RS`
- `g 4000 -c "fn main() { println!(\"hi\"); }"`
  一行実行
- 引数なしはシェル（`quit` で終了）
- `-V` バナーのみ、`-h` で使い方

引数形式ではプログラムの出力以外は表示しません。
スクリプト上限は 1,664 バイト、読み込みは
ルート直下 10 文字名（旧 FS サービス）です。

常駐 32,270 バイト＋オーバーレイ
`.TR1.OVL`〜`.TRB.OVL`（席 0xC000）が起動
ドライブのルートに必要です。収録は専用盤
`images/trust.d88`（サンプル HELLO.RS 入り）です。
実機未検証。
