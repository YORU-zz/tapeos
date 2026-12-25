# OBASE：OUROBase 小さいデータベース

単体版 Tiny Scheme（[TSCM](tscm.md)）の上で動く、極小のデータベースです（ロードマップ84）。dBASE 風のドットプロンプトと S 式の両方で操作できます。ソースは `src/obase.scm`、標準シェルディスク `images/shell.d88` に `OBASE.SCM` として収録されています。

## 起動

```
r tscm
g 4000 OBASE.SCM
```

プロンプトは `obase>` です。`.quit` で標準シェルへ戻ります。

## テーブル形式（形式層）

- 1テーブル＝1ファイル `NAME.OB`。`NAME` はパス指定可で、最終成分は1〜12文字です（`NAME.OB`／書き出し先 `NAME.CSV` が成分16文字上限に収まるため。2026-12-25 B14）。
- 行指向テキスト：先頭行に列名、以降1行1レコード、フィールドは空白区切り、行末は LF。
- 値は数値か短い文字列。空白とカンマは含められません。等値比較はテキストとして行います（`120` と `"120"` は同じ）。
- **上限は384バイト**：テーブル入出力はストリーム（`stream-open`／`stream-readline`／`stream-writeline`）化され、旧 `file-read`／`file-write` の384バイト上限自体は無くなりましたが、TSCM の文字列アリーナ（928バイト、スクリプト読込み後の空き約457バイト）が実質の壁のため、ヘッダ＋全レコード384バイトを上限として維持しています（実測：上限いっぱいの375バイト・34行でCSV書き出し＋保存が確実に終わること、448バイトまで緩めると書き出し後の保存でアリーナが枯渇しデータが失われることを確認）。上限を超える挿入・更新は `ERR big` で拒否され、変更は反映されません。大きいテーブルには C 版 [COBASE](cobase.md) を使ってください（形式互換。COBASEで作った大きいテーブルは本版では開けません）。
- 変更はメモリ上で確定し、`.close`／`.quit`／`.open`／`.create` のタイミングでファイルへ書き戻します（フラッシュ）。`.create` は作成直後にヘッダだけのファイルを書きます。
- BLOB／MEMO 相当の別ファイルは将来課題です。本版では受け口（形式の予約）のみで、実装はありません。

## ドットコマンド（言語層）

| コマンド | 動作 |
|---|---|
| `.create NAME col1 col2 ...` | テーブル作成（既存なら `ERR exists`）して開く |
| `.open NAME` | テーブルを開く（開いていたテーブルは先にフラッシュ） |
| `.close` | フラッシュして閉じる |
| `.insert v1 v2 ...` | 1レコード挿入（列数と一致必須）。戻り値 `1` |
| `.select` | 全件表示 |
| `.select col val` | 等値検索 |
| `.update col val wcol wval` | `wcol=wval` の行の `col` を `val` に更新。戻り値は件数 |
| `.delete col val` | 等値の行を削除。戻り値は件数 |
| `.tables` | 目録（`dir-list`）から `*.OB` のテーブル一覧 |
| `.export NAME` | `NAME.CSV` へ CSV 書き出し（下記） |
| `.help` | 簡易ヘルプ |
| `.quit` | フラッシュして終了 |

列名は大文字・小文字を区別します。列名の重複は検査しません（先に見つかった列が使われます）。

## S 式

入力行が `(` で始まれば S 式として評価します。同名の手続きが定義されています。

```scheme
(create 'FRUIT 'name 'price)
(insert 'APPLE 120)
(insert "ORANGE" 80)
(select)
(select 'name 'APPLE)
(update 'price 150 'name 'APPLE)
(delete 'name 'GRAPE)
(open "FRUIT")   ; open/export は文字列引数
(export "FRUIT")
(tables) (close) (help) (quit)
```

値はシンボル・文字列・数値のいずれでも渡せます（内部ではテキスト化されます）。任意の Scheme 式も評価できます（例：`(+ 1 2)`）。

ドットコマンドは「同名手続きを文字列引数で呼ぶ」形に統一されています。SQL／dBASE の明示切替（`DECL SYNTAX = SQL` 相当）は将来課題で、本版はドットと S 式の両対応で代替しています。

## 表計算連携の受け口

`.export NAME` はテーブルを `NAME.CSV`（パス指定可）（先頭行が列名、カンマ区切り）へ書き出します。CALC の CSV 読み込み（.EXCALC、`/` `I`）が読める形に近づけた受け口です。表計算を編集 UI として呼ぶ実結合（BROWSE 相当）は消費者側の別項目で、本版には含まれません。

## 実行例

```
obase> .create FRUIT name price
ok
obase> .insert APPLE 120
1
obase> (insert 'ORANGE 80)
1
obase> .select
name price
APPLE 120
ORANGE 80
2 rows
obase> .update price 150 name APPLE
1
obase> .export FRUIT
FRUIT.CSV
ok
obase> .quit
BYE
```

## 注意・制限

- TSCM のアリーナ（cons 3067セル／atom 550／文字列928バイト、スクリプト読込み時点で cons 2339・文字列471使用）が小さいため、内部名は2文字、形式は小さく保っています（`.SHBODY`／`SCALC.SCM` と同じ規則）。
- 文字列・atom アリーナの消費はセッション中にほぼ回収されません。384バイト上限内でも、長いセッション（挿入・更新・削除・検索の繰り返し）では `ERR ?`／`ERR 5` で失敗し得ます。失敗してもファイルはフラッシュ時点の内容を保ちます。大きいテーブルや長いセッションには C 版 [COBASE](cobase.md) を使ってください。
- 対象はカレントドライブのみです。ドライブ切替は標準シェル側で行ってから起動してください。
- エラー表示は短縮形です（`ERR name?`＝名前不正、`ERR cols?`＝列不正、`ERR vals?`＝値不正、`ERR col?`＝列なし、`ERR args?`＝引数不正、`ERR no tbl`＝テーブル未オープン／なし、`ERR big`＝384バイト超過、`ERR exists`＝既存、`ERR file?`＝ファイル形式不正、`ERR dir?`＝目録が読めない、`ERR ?`＝不明なコマンド）。

## 表のファイル指定（2026-12-25、棚卸し B14）

表名はファイル指定規約のパスで指定できます（例 `FD0:/SUB/TBL`）。
最終成分が表の基本名（1〜12文字、ドットなし）で、`.OB`／`.CSV`
を付けても成分16文字上限に収まります。全体は59文字までです。
実機未検証です。

## 関連文書

- [TSCM：単体版 Tiny Scheme](tscm.md)
- [SCALC：Scheme 製表計算デモ](scalc.md)
- [FILER：簡易ファイルマネージャー](filer.md)
- [CALC：表計算](calc.md)
- [COBASE：OBASE の C 版](cobase.md)
