# TCOBOL / TFORT / TPASCAL：Tiny古典言語

COBOL / FORTRAN / Pascal の互換サブセット・インタープリタ
（言語棚の味付け）。共有コアを3入口が使う。

```
r tcobol
g 4000 HELLO.COB
r tfort
g 4000 HELLO.FOR
r tpascal
g 4000 HELLO.PAS
```

- `TCOBOL FILE.COB [ARGS...]` / `TFORT FILE.FOR [ARGS...]` /
  `TPASCAL FILE.PAS [ARGS...]`：スクリプト実行。入力文は
  残りの引数を消費する。
- `-c CODE`：一行実行。`-V` / `--version`：バナーのみ。
- 引数なしは使い方＋終了コード1。標準出力はプログラム自身の
  出力のみ（フィルター原則）。エラーは
  `TCOBOL: error line N: メッセージ` 形式＋終了コード1。
- スクリプトはルートのファイルのみ（名前1〜10文字、
  FD0:/RD0:接頭辞可）。上限3,840バイト。
- 収録は専用盤 `images/tclas.d88`。言語仕様は
  `docs/lang-tinyclassical.md`。
