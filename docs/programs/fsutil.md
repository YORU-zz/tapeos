# FSUTIL：FS1 ver.1 ディレクトリ／リンク／PATH 操作

## 用途

FS1 ver.1（interface-spec §3.7.2）の、ver.0 に対応物のない
操作を担います。ディレクトリの作成・削除とハードリンクの
作成に加え、カレントディレクトリと PATH／LIBPATH
（interface-spec §3.7.4）の表示・設定と検索を行います。
実体は FSMOD サービス（MKDIR／RMDIR／LINK）を PATH
サービスで解決した親／名前の組で呼ぶ薄い消費者です。

## 起動形式

ロードアドレスは 0x4000 です。`images/shell.d88`、`images/fd.d88`、`images/uni3.d88` に
収録しています。

```
r fsutil
g 4000 [-v] [0|1] mkdir PATH
g 4000 [-v] [0|1] rmdir PATH
g 4000 [-v] [0|1] link OLD NEW
g 4000 [-v] [0|1] cd PATH
g 4000 [-v] [0|1] pwd
g 4000 [-v] path [VALUE]
g 4000 [-v] libpath [VALUE]
g 4000 [-v] [0|1] which NAME
g 4000 [-v] [0|1] lwhich NAME
```

- `0`／`1`：ドライブ指定（0=FD、1=RAMDISK。省略時はカレントドライブ）。
  先頭の `0`／`1` は、後ろに 2 引数以上続くときだけ
  ドライブ指定になります。
- PATH は ver.1 パスです（`FD0:/BIN/FOO` 形式。裸の名前は
  そのドライブのカレントディレクトリ相対です）。
- 引数形式では成功時に何も表示しません（`-v`／`--verbose` で
  バナーと `DONE` を表示）。エラーは常時表示します。
  `-V`／`--version` はバナーだけを表示して終了します。
- 引数なしでは対話形式です（ドライブ、コマンド、パス、
  link の場合は新パスを聞きます）。

## 操作

- `mkdir PATH`：ディレクトリを作ります。既存なら
  `ALREADY EXISTS` で失敗します。親目次は存在している
  必要があります。
- `rmdir PATH`：空のディレクトリを削除します。ファイルや
  空でないディレクトリは拒否します。
- `link OLD NEW`：ファイル OLD へのハードリンク NEW を
  作ります。ディレクトリへのリンクはできません。削除・
  上書き時の領域解放は走査で最後の参照を数える方式です
  （上書きは COW）。
- `cd PATH`：そのドライブのカレントディレクトリを設定
  します（状態はシステム共有で、シェル前面に依らず効き
  ます）。`cd /` でルート、`cd ..` で親へ戻ります。
- `pwd`：カレントディレクトリを `FD0:/BIN` 形式で表示
  します（親チェーンから再構成します）。
- `path [VALUE]`／`libpath [VALUE]`：PATH／LIBPATH を
  表示、または設定します（`;` 区切りのディレクトリパス列、
  最大127文字。既定は `FD0:/BIN;RD0:/BIN` と
  `FD0:/LIB;RD0:/LIB`）。ただし引数形式では引数バッファ
  ARGBUF（64バイト）が先に効くため、実際に渡せる VALUE は
  約40文字までです。上限近くまで設定する場合は TISH の
  `PATH=...` 代入か TSCM の `(env-set ...)` を使います。
- `which NAME`／`lwhich NAME`：裸の名前を PATH／LIBPATH
  検索規則（cwd → 各エントリ順）で探し、見つかった候補
  パスを表示します。

対象ボリュームが FS1 ver.1 でない場合は
`NOT AN FS1 VER.1 VOLUME` と表示して何も書き換えません。

## 関連文書

- [dir.md](dir.md)（DIR：一覧）
- [del.md](del.md)（DEL：削除。パス指定可）
- [ren.md](ren.md)（REN：改名・移動）
- [../interface-spec.md](../interface-spec.md) §3.7.2・§3.7.3・§3.7.4
