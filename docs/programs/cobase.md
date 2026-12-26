# COBASE：OUROBase 小さいデータベース（C版）

[OBASE](obase.md)（TSCM Scheme版）のC版です。CC（フル K&R C）で書き、ソースは `src/cobase.c`＋`src/cobase2.c`＋`src/cobase3.c`＋`src/cobase4.c` です。Scheme版はそのまま残り、こちらはC版として併置します（[CCAT／CWC／CGREP](c-tools.md)と同じ形です）。

Scheme版はTSCMのアリーナが壁で、テーブル上限は実質384バイトです。COBASEはその壁を外し、**2048バイト**までのテーブルを扱えます。テーブル形式はScheme版と完全互換で、Scheme版で作った `.OB` をCOBASEで読め、COBASEで書いた `.OB` をScheme版で読めます（上限内）。

## 起動

```
COBASE
COBASE NAME
COBASE -V
```

引数なしで対話に入ります。引数にテーブル名を1つ渡すと、それを開いてから対話に入ります（開けなければエラーを表示して、テーブル未オープンのまま対話に入ります）。`-V`／`--version` はバナー表示のみで終了します（コマンドライン引数規約、ロードマップ82）。

収録は `images/uni3.d88` の `/BIN/COBASE` と、`images/calc.d88`（CALC と同居、`.browse` 用）です。プロンプトはScheme版と同じ `obase>` です。`.quit` で標準シェルへ戻ります。行入力は GETLIN 経由なので GTLEDIT の行内編集が効きます（1行127文字まで）。

## テーブル形式（形式層）

Scheme版と同一です。

- 1テーブル＝1ファイル `NAME.OB`。`NAME` はパス指定可で、最終成分は1〜12文字、ドットは含められません（`NAME.OB`／書き出し先 `NAME.CSV` が成分16文字上限に収まるため。2026-12-25 B14）。
- 行指向テキスト：先頭行に列名、以降1行1レコード、フィールドは空白1文字区切り、行末は LF。
- 値は数値か短い文字列。空白とカンマは含められません。等値比較はテキストとして行います。
- **上限は2048バイト**：ヘッダ＋全レコード（LF含む）で2048バイト以内です。根拠は CFIO のステージング上限です。TOSD／FS1 への書き込みは CFIO が RAM に溜めて `fclose` で確定し、その上限が2048バイトです（`src/cfio.z80` の `STAGE_MAX`。2049バイト目は拒否されます）。上限内なら確実に保存できます。上限を超える挿入・更新は `ERR big` で拒否され、変更は反映されません。2048バイトを超える `.OB` は `.open`／`.export` でも `ERR big` です。
- 列数は最大16列です。行数に独立の上限はなく、2048バイトの範囲で収まるだけ入ります（1列1文字なら約1000行）。
- 変更はメモリ上で確定し、`.close`／`.quit`／`.open`／`.create` のタイミングでファイルへ書き戻します（フラッシュ。Scheme版と同じ時点です。`.update` は超過時の復元のため先にフラッシュします）。`.create` は作成直後にヘッダだけのファイルを書きます。`.export` は開いているテーブルについてはメモリの内容を書き出し、`.OB` 自体はフラッシュしません（Scheme版と同じ）。
- 読み込み時の検査：空ファイル、列数と合わない行、カンマを含む値、制御文字（タブ含む）は `ERR file?` です。行末 CRLF と最終行の LF 欠けは受け付け、次回フラッシュで LF に正規化されます。`.open` でファイルが無ければ開いていたテーブルは残りますが、形式不正・上限超過の場合は閉じた状態になります（開いていたテーブルはフラッシュ済みなので、`.open` し直せば戻ります）。

## ドットコマンド（言語層）

Scheme版と同名・同意味で、戻り値表示も同じです。

| コマンド | 動作 |
|---|---|
| `.create NAME col1 col2 ...` | テーブル作成（既存なら `ERR exists`）して開く。戻り値 `ok` |
| `.open NAME` | テーブルを開く（開いていたテーブルは先にフラッシュ）。戻り値 `ok` |
| `.close` | フラッシュして閉じる。戻り値 `ok` |
| `.insert v1 v2 ...` | 1レコード挿入（列数と一致必須）。戻り値 `1` |
| `.select` | 全件表示（ヘッダ＋行＋`N rows`） |
| `.select col val` | 等値検索 |
| `.update col val wcol wval` | `wcol=wval` の行の `col` を `val` に更新。戻り値は件数 |
| `.delete col val` | 等値の行を削除。戻り値は件数 |
| `.tables` | カレントドライブのルート目録から `*.OB` のテーブル一覧（FS2／flat 両対応、無ければ `(none)`） |
| `.export NAME` | `NAME.CSV` へ CSV 書き出し（下記）。戻り値 `ok` |
| `.import NAME` | `NAME.CSV` をテーブル `NAME` へ読み込み（`.export` の逆、即フラッシュ）。戻り値 `ok` |
| `.memo put ID text...`／`get ID`／`del ID`／`list` | MEMO 別ファイル `NAME.MEM`（下記） |
| `.blob put FILE`／`get FILE`／`info` | BLOB 別ファイル `NAME.BLB`（下記）。戻り値はバイト数 |
| `.browse [NAME]` | CSV 書き出し後 CALC を起動（下記、片道チェーン） |
| `.syntax dot\|sexp\|sql\|dbase` | 入力構文の切替（下記） |
| `.help` | 簡易ヘルプ |
| `.quit` | フラッシュして終了（`BYE` 表示） |

列名は大文字・小文字を区別します。列名の重複は検査しません（先に見つかった列が使われます）。

## Scheme版との違い

- **S式接口があります**（2026-12-26 B31）。`(insert 'APPLE 120)` のような同名手続き形をドットコマンドへ写像します。値のシンボル・文字列・数値はテキスト化され、入れ子の式は評価されません（任意の Scheme 式が要る場合は Scheme版 OBASE）。
- **`.tables` は実装済み**（2026-12-26 B31）。C stdio に目録接口が無いため、ルート目録を直接走査します（FS2 は TDIR チェーン、flat／FS1 ver.0 は目録ブロック。TASH の glob と同じ形）。対象はカレントドライブのルートのみで、サブディレクトリ内のテーブルは一覧に出ません（Scheme版も同じ）。
- 上限が384バイトから2048バイトに上がっています。それ以外のコマンド意味・戻り値・エラー表示はScheme版に合わせています（引数の個数が合わない固定引数コマンドは `ERR ?`、`.select` の列名・引数不正は `ERR usage`、など）。
- `.export` で開いていないテーブルを書き出す場合は、開いているテーブルをフラッシュしてから対象を読み込み、書き出し後に開いていたテーブルを読み直します（同時オープンは1本だけです）。

## 表計算連携（BROWSE 相当）

`.export NAME` はテーブルを `NAME.CSV`（先頭行が列名、カンマ区切り）へ書き出します。テーブルが2048バイト以内なら CSV も同バイト数（空白→カンマ変換のみ）なので、CFIO のステージング上限に収まります。`.import NAME` は逆向きで、`NAME.CSV` をテーブル `NAME` として読み込み、検証して `NAME.OB` へ即フラッシュします。

`.browse [NAME]` は CSV を書き出してから PATHRUN 経由で CALC を起動し、その CSV を起動時取込させます（CALC の引数に `.CSV` を渡す形。CALC 側の受け口は [calc.md](calc.md)）。NAME は6文字以内の裸の基本名のみです（`NAME.CSV` が CALC の10文字名欄に収まるため）。**COBASE の `.browse` は片道チェーン**で、CALC 終了後は標準シェルへ戻ります（像が CFIO プール席 0x9000 の下に収まる必要があり、戻る exec のスナップショット機構が入りません。Scheme版 OBASE の `.browse` は戻ります）。CALC で編集したら `/` `E` で同じ CSV へ書き出し、COBASE を再起動して `.import NAME` で取り込んでください。CALC と PATHRUN が同じ盤（または RAMDISK の PATH 上）に必要です。同居盤は `images/calc.d88` です。

## MEMO／BLOB 別ファイル

テーブルを開いている状態で使います。`.OB` 形式自体は不変で、別ファイルは旧版から見えないだけです（形式互換は壊れません）。

- `.memo put ID text...`／`.memo get ID`／`.memo del ID`／`.memo list`：`NAME.MEM` に `ID text` の行形式で保存します（text は空白・カンマ可、全体2048バイト上限）。`del` の戻り値は件数、無い ID の `get` は `ERR memo?` です。
- `.blob put FILE`／`.blob get FILE`／`.blob info`：`NAME.BLB` へ生バイト列を出し入れします（2048バイト上限、CFIO ステージング上限と同じ）。戻り値はバイト数です。削除接口はありません（CFIO 直接入口に unlink が無いため。Scheme版も対称に無し）。

## 構文切替（SQL／dBASE）

`.syntax dot|sexp|sql|dbase`（`DECL SYNTAX = SQL` 形、`(syntax 'sql)` も可）で入力構文を明示切替します。切替自体はどのモードでも受け付けます。既定の `dot` はドットコマンドと S 式の両対応、`sexp` は S 式のみ、`sql`／`dbase` はその構文のみです。キーワードは大文字小文字を区別せず、値は区別します。

- SQL 最小部分集合：`SELECT * [FROM t] [WHERE c = v]`、`INSERT INTO t VALUES v...`／`INSERT VALUES v...`、`UPDATE [t] SET c = v WHERE w = x`、`DELETE [FROM t] WHERE c = v`、`CREATE TABLE t c...`、`USE t`、`SHOW TABLES`、`CLOSE`、`QUIT`、`HELP`、`EXPORT t`、`IMPORT t`、`BROWSE [t]`。末尾の `;` と値の区切りのカンマは可です。
- dBASE 最小部分集合：`USE t`、`LIST [FOR c = v]`（`DISPLAY` も可）、`APPEND v...`、`REPLACE c WITH v FOR w = x`、`DELETE FOR c = v`、`CREATE t c...`、`CLOSE`、`QUIT`、`HELP`、`DIR`、`EXPORT t`、`IMPORT t`、`BROWSE [t]`。

## 実行例

```
obase> .create FRUIT name price
ok
obase> .insert APPLE 120
1
obase> .insert ORANGE 80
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

## 実装メモ

C stdio ライブラリはリンクしていません。実測（2026-12-16）では CCRT（5,323バイト）＋COBASE 本体（約7,600バイト）＋stdio（10,025バイト、うち8,265バイトは同時オープン用ワークスペース）＋printf（1,867バイト、`stdio.h` のプロトタイプ経由で引き込まれます）で像が 0xA562 まで伸び、CFIO の席 0x9000 を越えてしまいます。printf を外しても 0x9E17 で収まりません。COBASE は同時に開くファイルが1本で足りるため、CCRT の CFIO／コンソール入口（`src/stdio.c` が宣言しているものと同じ）を直接呼び、`CCRT.OBJ` だけをリンクします。像は20,377バイト（2026-12-26 B31）で 0x8F99 に収まります（CFIO プール席 0x9000 まで103バイト）。ランタイムは専用の切り詰め版 ccrt_cobase（long／bitfield／GRAM／signal／SCMCORE 尾を切除）で、ソースは `src/cobase.c`＋`src/cobase2.c`（本体・表入出力）＋`src/cobase3.c`（目録・別ファイル・CALC 連携）＋`src/cobase4.c`（S式・SQL／dBASE）の4翻訳単位です（CC の再配置上限のため）。MEMO／BLOB の作業バッファは表バッファと共有し、操作前にフラッシュ・操作後に再読込します。

## 注意・制限

- 対象はカレントドライブのみです。ドライブ切替は標準シェル側で行ってから起動してください。
- フラッシュに失敗すると `ERR file?` です。`.close`／`.open`／`.create` は失敗時点で中断し、開いていたテーブルはメモリに残ります。`.quit` はフラッシュ失敗でも `BYE` を表示して終了します（Scheme版と同じ）。
- エラー表示は短縮形です（`ERR name?`＝名前不正、`ERR cols?`＝列不正、`ERR vals?`＝値不正、`ERR col?`＝列なし、`ERR args?`＝引数不正、`ERR usage`＝`.select` の使い方不正、`ERR no tbl`＝テーブル未オープン／なし、`ERR big`＝2048バイト超過、`ERR exists`＝既存、`ERR file?`＝ファイル形式不正・入出力失敗、`ERR dir?`＝目録が読めない、`ERR memo?`＝MEMO の ID が無い、`ERR ?`＝不明なコマンド・引数の個数不正）。

## 表のファイル指定（2026-12-25、棚卸し B14）

表名はファイル指定規約のパスで指定できます（例 `FD0:/SUB/TBL`）。
最終成分が表の基本名（1〜12文字、ドットなし）で、`.OB`／`.CSV`
を付けても成分16文字上限に収まります。全体は59文字までです。
実機未検証です。

## 関連文書

- [OBASE：OUROBase 小さいデータベース](obase.md)（Scheme版）
- [C版ツール（CCAT／CWC／CGREP）](c-tools.md)
- [cc.md](cc.md)（CC：フル K&R C コンパイラ）
- [CALC：表計算](calc.md)
