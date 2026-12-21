# DELDIR：空ディレクトリ削除

## 用途

空のディレクトリを削除します。TOS 標準セットの
標準外部コマンドで、実体は [FSUTIL](fsutil.md)
本体に `deldir` サブコマンドを焼き込んだ標準名
コマンドです（2026-12-21）。FSUTIL の `rmdir`／
`deldir` と同じ動作をします。対になる作成は
[MKDIR](mkdir.md)、ファイルの削除は
[DEL](del.md) です。

## 起動形式

ロードアドレスは 0x4000 です。`images/tos.d88` と
テープ `images/tos.cmt` に収録しています。

```
r deldir
g 4000 [-v] [0|1|2] PATH
```

- PATH は必須です。引数なし・PATH なしでは
  使い方を表示して失敗します（対話形式は
  ありません）。
- `0`／`1`／`2` はドライブ指定で、PATH が続く
  ときだけドライブとして扱います。
- 成功時は無言です（`-v` でバナーと `DONE`、
  `-V` はバナーのみ）。エラーは常時表示します。
- 空でないディレクトリとファイルは拒否します
  （中身を先に [DEL](del.md) 等で消してください）。
  無い名前は `NOT FOUND` です。

## 形式ごとの動作

- FS2 ボリューム：階層パスで削除できます。
- 平坦な FS0／FS1（ver.0）ボリューム：1段階階層の
  FS1 が未実装のため、`NOT AN FS2 VOLUME` と
  明示拒否し、何も書き換えません。

## 関連文書

- [mkdir.md](mkdir.md)（MKDIR：ディレクトリ作成）
- [del.md](del.md)（DEL：ファイル削除）
- [fsutil.md](fsutil.md)（FSUTIL 本体）
- [../tos-disk.md](../tos-disk.md)（TOS 標準セット盤）
