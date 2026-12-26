# OBASE：OUROBase 小さいデータベース

単体版 Tiny Scheme（[TSCM](tscm.md)）の上で動く、極小のデータベースです（ロードマップ84）。dBASE 風のドットプロンプトと S 式の両方で操作できます。ソースは `src/obase.scm`（本体）と `src/obmemo.scm`／`src/obblob.scm`／`src/obimp.scm`／`src/obbrow.scm`／`src/obsql.scm`（機能別、後述）で、標準シェルディスク `images/shell.d88` と `images/calc.d88`（CALC と同居、`.browse` 用）に `OBASE.SCM`＋`OB*.SCM` として収録されています。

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
- **上限は384バイト**：テーブル入出力はストリーム（`stream-open`／`stream-readline`／`stream-writeline`）化され、旧 `file-read`／`file-write` の384バイト上限自体は無くなりましたが、TSCM の文字列アリーナ（768バイト）が実質の壁のため、ヘッダ＋全レコード384バイトを上限として維持しています（実測：上限いっぱいの375バイト・34行でCSV書き出し＋保存が確実に終わること、448バイトまで緩めると書き出し後の保存でアリーナが枯渇しデータが失われることを確認）。上限を超える挿入・更新は `ERR big` で拒否され、変更は反映されません。大きいテーブルには C 版 [COBASE](cobase.md) を使ってください（形式互換。COBASEで作った大きいテーブルは本版では開けません）。
- 変更はメモリ上で確定し、`.close`／`.quit`／`.open`／`.create` のタイミングでファイルへ書き戻します（フラッシュ）。`.create` は作成直後にヘッダだけのファイルを書きます。
- BLOB／MEMO 別ファイルは実装済みです（2026-12-26 B31、下記）。`.OB` 形式自体は不変です。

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
| `.import NAME` | `NAME.CSV` をテーブル `NAME` へ読み込み（即フラッシュ） |
| `.memo put ID text...`／`get ID`／`del ID`／`list` | MEMO 別ファイル `NAME.MEM`（下記） |
| `.blob put FILE`／`get FILE`／`info` | BLOB 別ファイル `NAME.BLB`（下記） |
| `.browse [NAME]` | CSV 書き出し後 CALC を起動して戻る（下記） |
| `.syntax dot\|sexp\|sql\|dbase` | 入力構文の切替（下記） |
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

ドットコマンドは「同名手続きを文字列引数で呼ぶ」形に統一されています。`(memo ...)`／`(blob ...)`／`(browse ...)`／`(import ...)`／`(syntax ...)` も同じ形です。

## 構文切替（SQL／dBASE）

`.syntax dot|sexp|sql|dbase`（`DECL SYNTAX = SQL` 形、`(syntax 'sql)` も可）で明示切替します（2026-12-26 B31）。切替自体はどのモードでも受け付けます。既定の `dot` はドットと S 式の両対応、`sexp` は S 式のみ、`sql`／`dbase` はその構文のみです。対応形は C版 [COBASE](cobase.md) と同じ最小部分集合です（SELECT／INSERT／UPDATE／DELETE／CREATE／USE／SHOW TABLES 等、dBASE は USE／LIST／APPEND／REPLACE／DELETE FOR／CREATE／DIR 等）。キーワードは大文字小文字を区別しません。

## MEMO／BLOB 別ファイル

テーブルを開いている状態で使います。`.OB` 形式は不変で、別ファイルは旧版から見えないだけです。

- `.memo put ID text...`／`get ID`／`del ID`／`list`：`NAME.MEM` に `ID text` の行形式で保存します（text は空白・カンマ可）。アリーナ制約のため全体256バイト上限です（C版は2048バイト）。無い ID の `get` は `ERR memo?` です。
- `.blob put FILE`／`get FILE`／`info`：`NAME.BLB` へ生バイト列を出し入れします（`copy-file` 経由、サイズ上限は媒体側）。`info` の戻り値は256バイト単位のセクタ数です（C版は正確なバイト数）。削除接口はありません（C版と対称）。

## 表計算連携の受け口

`.export NAME` はテーブルを `NAME.CSV`（パス指定可）（先頭行が列名、カンマ区切り）へ書き出します。`.import NAME` は逆向きの読み込みです。

`.browse [NAME]` は CSV を書き出して CALC を起動し（CALC が `.CSV` 引数を起動時取込）、CALC 終了後にここへ戻ります（BROWSE 相当、2026-12-26 B31）。NAME は6文字以内の裸の基本名のみです。CALC が同じ盤（または RAMDISK の PATH 上）に必要で、同居盤は `images/calc.d88` です。戻る exec は EMM が前提です。編集結果は CALC の `/` `E` で同じ CSV へ書き出し、`.import NAME` で取り込んでください。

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

- TSCM のアリーナ（cons 3668セル／atom 576／文字列768バイト）が小さいため、内部名は2文字、形式は小さく保っています（`.SHBODY`／`SCALC.SCM` と同じ規則）。B31 の機能（MEMO／BLOB／import／browse／SQL・dBASE）は本体に常駐させると cons が 3667/3668 まで埋まって実行できなかったため、初回使用時に `OB*.SCM`（1行1定義、ストリーム読み＋eval）から読み込む形にしました（本体読込み直後は cons 2778・atom 470・文字列537使用、2026-12-26 xmil 実測）。読み込んだ定義はそのまま残るので、全機能を使い切る長いセッションではやはり `ERR 5` になり得ます。
- `.tables`／`.blob info` は `dir-list` がルート目録全体の名前文字列を確保するため、ルートにファイルが多い盤では文字列アリーナ不足で `ERR ?` になり得ます（C版 COBASE は目録を直接走査するのでこの制限はありません）。
- 文字列・atom アリーナの消費はセッション中にほぼ回収されません。384バイト上限内でも、長いセッション（挿入・更新・削除・検索の繰り返し）では `ERR ?`／`ERR 5` で失敗し得ます。失敗してもファイルはフラッシュ時点の内容を保ちます。大きいテーブルや長いセッションには C 版 [COBASE](cobase.md) を使ってください。
- 対象はカレントドライブのみです。ドライブ切替は標準シェル側で行ってから起動してください。
- エラー表示は短縮形です（`ERR name?`＝名前不正、`ERR cols?`＝列不正、`ERR vals?`＝値不正、`ERR col?`＝列なし、`ERR args?`＝引数不正、`ERR no-tbl`＝テーブル未オープン／なし、`ERR big`＝384バイト超過、`ERR exists`＝既存、`ERR file?`＝ファイル形式不正、`ERR dir?`＝目録が読めない、`ERR memo?`＝MEMO の ID が無い、`ERR ?`＝不明なコマンド）。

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
