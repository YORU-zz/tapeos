# TFORTH：Tiny Forth

Forth の核を載せた小さい Forth システムです（CC 製、
`src/tforth.h`＋`src/tforth.c`〜`src/tforth7.c`）。
仕様は [lang-tinyforth.md](../lang-tinyforth.md) 参照。
原作再現ではなく味付けです（言語棚）。

## 起動

```
r tforth
g 4000 HELLO.FTH [ARGS...]
g 4000 -c '1 2 + .'
g 4000 -V
g 4000
```

引数形式（ファイル／`-c`）は対話入力なしで完走し、
`-V` はバナーのみ、引数なしで対話プロンプト `ok `
（`BYE` で終了）です。収録は専用盤 `images/tforth.d88`
（HELLO.FTH 入り）、スクリプト上限2,048バイト、
ルートのファイルのみ（`FD0:`／`RD0:` 可）です。
引数形式ではプログラムの出力以外は表示しません。
エラーは `TFORTH: error: メッセージ`、終了コード0／1。
