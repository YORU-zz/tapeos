# MKTOSD：起動可能FDの作成

## 用途

いま挿入されている起動ディスク（源ディスク）から、別の FD を
起動可能な TapeOS ディスクにします。実機で実フロッピーを
やり取りするためのプログラムです。ホスト側ツール
（`tools/mkd88.py`＋`putfiles.py`）で作る方法は
[自分用のディスクイメージを作る](../make-your-own-disk.md) を
参照してください。

複写されるのは、システム領域（IPL ヘッダ＋2段階ブート
スタブ、レコード 0〜31）と、起動に要るファイルです。

- 必須：`TOSBODY`（シェル本体）、`SHELL`（シェル前面）
- あれば複写：`EPOOL`（EMM プール）、`GTLEDIT`（行編集
  エンジン）、`MKTOSD` 自身（新しいディスクでも次が作れます）

対象ディスクには、FS1 形式（現在の標準）の目録を新規に
初期化して上記ファイルだけを置きます。データ専用ディスクの
初期化はシェルの `I` コマンドの仕事です。

## 起動形式

起動ディスクを挿入した状態で、シェルから起動します。
ロードアドレスは 0x4000 です。

```
r mktosd
g 4000
```

消去確認を引数で先に与えることもできます。

```
r mktosd
g 4000 Y
```

ディスク交換の ENTER は常に対話です（引数では省略できません）。

## 操作手順

```
MKTOSD - MAKE BOOTABLE TAPEOS FD
BOOT SYSTEM AREA READ
TOSBODY 2834
SHELL 0EEA
EPOOL 0EB1
GTLEDIT 0160
MKTOSD 0CB2
INSERT TARGET DISK, PRESS ENTER
TARGET DISK IS ERASED. SURE (Y/N)? Y
WRITING...
VERIFYING...
DONE - TARGET DISK IS BOOTABLE
REINSERT SOURCE, OR BOOT THE NEW DISK
```

（数値はファイルサイズの16進表示です。）

1. 源ディスクのシステム領域と起動ファイルを読み込みます。
   源が2段階ブートディスクでない場合（ブートスタブが無い、
   `TOSBODY`／`SHELL` が無い）は、書き込む前に中止します。
2. `INSERT TARGET DISK, PRESS ENTER` — 対象ディスクに
   差し替えて ENTER を押します。
3. `TARGET DISK IS ERASED. SURE (Y/N)?` — **対象ディスクの
   中身はすべて消えます。** `Y`／`y` のみ実行し、それ以外は
   `ABORTED` で終了します（源ディスクを戻してください）。
4. システム領域と目録・起動ファイルを書き、全レコードを
   読み戻して照合します。
5. `DONE` が出たら完成です。源ディスクを戻すか、新しい
   ディスクで起動し直してください。

## 注意・制限

- 対象ディスクは全体が上書きされます。確認は一度だけです。
- システム領域はそのまま複写します。機種を跨いだ変換は
  しません（X1 で作れば X1 用、PC-8801 で作れば PC-8801 用）。
- 起動ファイルが大きくなって RAM 退避域（0x6000〜0xBFFF）に
  入らない場合、任意ファイル（EPOOL／GTLEDIT／MKTOSD）は
  `SKIPPED (NO ROOM)` と表示して省略します。必須ファイルが
  入らない場合は中止します。
- 書込み・照合で失敗した場合は対象ディスクが不完全である旨を
  表示します。そのディスクでは起動しないでください。

## 機種差

X1 版と PC-8801 版があります（FD 2段階ブートの2機種）。
MZ-80B／MZ-80K はテープ／ROM IPL 起動で FD システム領域から
起動しないため、MKTOSD はありません。

## 収録ディスク

- `shell.d88`、`fd.d88`（X1 版を収録）

## 関連文書

- [自分用のディスクイメージを作る](../make-your-own-disk.md)
  （ホスト側で作る方法）
- [起動と IPL-ROM の動き](../boot-and-ipl.md)
- [FNEW：外来ディスクの新規フォーマット](fnew.md)
- [完全コマンドリファレンス](../command-reference.md)
