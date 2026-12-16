# MKTAPE：起動可能テープの作成

## 用途

いま起動している TapeOS から、起動可能なカセットテープを
作ります。実機で実テープをやり取りするためのプログラムで、
[MKTOSD](mktosd.md)（起動可能 FD の作成）のテープ版です。
ホスト側ツール（`tools/mkcmt`）で作る方法は
[自分用のディスクイメージを作る](../make-your-own-disk.md) を
参照してください。

テープに書かれるプログラムは次の順です。

- `TAPEOS` ― 標準シェル本体（核）。X1 ではロード／実行アドレス
  0x1C00 で、同梱の `images/tapeos.cmt` と同じ形です。
  源ディスクの `.TOSBODY` ファイルから作られます
- `.SHELL` ― シェル前面（必須）
- あれば複写：`.EPOOL`（EMM プール、X1 のみ）、`.GTLEDIT`
  （行編集エンジン、X1 のみ）、`MKTAPE` 自身
  （新しいテープでも次が作れます）

起動時にシェル前面を読むのは従来どおり FD の `.SHELL`
ファイルからです。テープ上の `.SHELL` は、交換相手への
受け渡しと、標準シェルの `t shell` での読込のための同梱です。
これは同梱 `tapeos.cmt` と同じ形です。

## 起動形式

起動ディスクを挿入した状態で、標準シェルから起動します。
ロードアドレスは 0x4000 です。

```
r mktape
g 4000
```

上書き確認を引数で先に与えることもできます。

```
r mktape
g 4000 Y
```

テープ挿入の ENTER は常に対話です（引数では省略できません）。

## 操作手順

```
MKTAPE - MAKE BOOTABLE TAPEOS TAPE
TAPEOS 23AE
SHELL 0EEA
EPOOL 0EB1
GTLEDIT 0160
MKTAPE 0C60
INSERT TAPE, PRESS ENTER
TAPE IS OVERWRITTEN. SURE (Y/N)? Y
WRITING...
TAPEOS 23AE
SHELL 0EEA
EPOOL 0EB1
GTLEDIT 0160
MKTAPE 0C60
VERIFYING...
TAPEOS 23AE
SHELL 0EEA
EPOOL 0EB1
GTLEDIT 0160
MKTAPE 0C60
DONE - TAPE IS BOOTABLE
```

（数値はプログラムサイズの16進表示です。）

1. 源ディスクから起動プログラム一式を読み込みます。
   `.TOSBODY`／`.SHELL` が無い場合は、書き込む前に中止します。
2. `INSERT TAPE, PRESS ENTER` — 対象テープをセットして
   先頭に巻き戻し、ENTER を押します。
3. `TAPE IS OVERWRITTEN. SURE (Y/N)?` — **テープの内容は
   先頭から上書きされます。** `Y`／`y` のみ実行し、
   それ以外は `ABORTED` で終了します。
4. プログラム列を書き、巻き戻して全プログラムを読み戻し、
   名前・サイズ・ロードアドレスとデータの照合を行います。
5. `DONE` が出たら完成です。IPL のメニューで CMT ブートを
   選ぶと、このテープから起動します（前面 `.SHELL` は FD から
   読まれます）。

## 注意・制限

- テープは先頭から上書きされます。確認は一度だけです。
- 書込み速度は実行中の標準シェルのテープ速度に従います。
  IPL の CMT ブートが読めるのは標準速度だけなので、
  MKTAPE は標準速度のTMSHから実行してください
  （4800bps 版TMSHから書いたテープは IPL で起動できません）。
- 照合で失敗した場合は `VERIFY FAILED` と表示します。
  そのテープでは起動しないでください。MKTAPE を
  最初から実行し直してください。
- 任意プログラム（`.EPOOL`／`.GTLEDIT`／`MKTAPE`）が
  源ディスクに無い、または RAM 退避域に入らない場合は
  `SKIPPED` と表示して省略します。

## 機種差

X1 版・MZ-80B 版・MZ-80K 版があります。

- MZ-80B：核は常駐像（0x0000–0x1FFF）から書き、`.SHELL` と
  あれば `MKTAPE` を FD から複写します。この機種の起動は
  MZT ダイレクトロードのため、テープは交換・変換
  （MZT 化して直ロード）のための形です。
- MZ-80K：標準シェル単一像（0x1000–0x2FFF）と `MKTAPE` 自身を
  メモリから書きます。
- MZ 両機では照合前の巻き戻しが手動です
  （`REWIND TAPE, ENTER=VERIFY N=SKIP` と表示されます。
  `N` で照合を省略できます）。
- PC-8801 にはテープ IOCS が無いため MKTAPE はありません
  （媒体作成は [MKTOSD](mktosd.md)）。

## 収録ディスク

- `shell.d88`、`fd.d88`（X1 版を収録）

## 表示の無言化

引数形式ではバナー・進捗・`DONE` を表示しません。`-v`（または `--verbose`）を付けると従来どおり表示します。テープ挿入の指示・上書き確認・警告・エラーは常時表示します。先頭の `-V`／`--version` はバナーのみ表示して終了します。引数なしの対話形式は従来どおりです。

## 関連文書

- [MKTOSD：起動可能FDの作成](mktosd.md)
- [自分用のディスクイメージを作る](../make-your-own-disk.md)
  （ホスト側で作る方法）
- [起動と IPL-ROM の動き](../boot-and-ipl.md)
- [完全コマンドリファレンス](../command-reference.md)
