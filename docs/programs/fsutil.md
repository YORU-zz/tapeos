# FSUTIL：FS1 ver.1 ディレクトリ／リンク操作

## 用途

FS1 ver.1（interface-spec §3.7.2）の、ver.0 に対応物のない
操作を担います。ディレクトリの作成・削除とハードリンクの
作成です。実体は FSMOD サービス（MKDIR／RMDIR／LINK）を
PATH サービスで解決した親／名前の組で呼ぶ薄い消費者です。

## 起動形式

ロードアドレスは 0x4000 です。`images/shell.d88` と
`images/fd.d88` に収録しています（UNI 2 枚組は容量不足で
未収録）。

```
r fsutil
g 4000 [-v] [0|1] mkdir PATH
g 4000 [-v] [0|1] rmdir PATH
g 4000 [-v] [0|1] link OLD NEW
```

- `0`／`1`：ドライブ指定（0=FD、1=RAMDISK。省略時は FD）。
  先頭の `0`／`1` は、後ろに 2 引数以上続くときだけ
  ドライブ指定になります。
- PATH は ver.1 パスです（`FD0:/BIN/FOO` 形式。裸の名前は
  ルート）。カレントディレクトリ状態はまだ無く、cd／pwd は
  PATH／LIBPATH 項目で扱います。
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

対象ボリュームが FS1 ver.1 でない場合は
`NOT AN FS1 VER.1 VOLUME` と表示して何も書き換えません。

## 関連文書

- [dir.md](dir.md)（DIR：一覧）
- [del.md](del.md)（DEL：削除。パス指定可）
- [ren.md](ren.md)（REN：改名・移動）
- [../interface-spec.md](../interface-spec.md) §3.7.2・§3.7.3
