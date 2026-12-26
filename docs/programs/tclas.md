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

## ファイル指定（2026-12-25、棚卸し B14）

スクリプト／ファイル指定は共通ファイル指定規約に従います。
`FD0:`／`RD0:` 記述子と階層パス（成分16文字まで、全体127文字まで）
を受け付け、FS2 ボリュームではカレントディレクトリ相対で解決します。
FS1 ver.0／旧形式ボリュームではルート直下10文字名までです。
`RD1:`・`HD0:`・`LO0:`・`SG0:`・`/DEV/*` は明示拒否します
（セクタ層が FD/RD 対のため）。実機未検証です。
