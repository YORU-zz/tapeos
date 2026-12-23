# tostools（ホスト側 .d88 イメージ操作 CLI）

`tools/tostools` は、ホスト側（PC やスマホの Termux など）から
TapeOS の .d88 ディスクイメージを直接読み書きする一般ツールです。
mtools に倣ったサブコマンド方式で、ビルド専用の putfile /
putfiles と違い、既存イメージをその場で編集できます。

Python 3 があれば動きます（追加ライブラリ不要）。

## 使い方

```
tools/tostools dir    <image.d88> [PATH]
tools/tostools info   <image.d88>
tools/tostools get    <image.d88> <NAME|PATH> [outfile|-]
tools/tostools put    <image.d88> <file> [NAME|PATH] [--load 0x4000] [--replace]
tools/tostools del    <image.d88> <NAME|PATH>
tools/tostools mkdir  <image.d88> <NAME>          (FS1)
tools/tostools rmdir  <image.d88> <NAME>          (FS1)
tools/tostools create <image.d88> [--legacy|--fs0|--fs1|--fs2] [--2hd] [--label NAME] [--force]
tools/tostools convert <image.d88> --fs1|--fs0
```

- `dir`：目録一覧（名前・サイズ・ロードアドレス・開始レコード）と
  空き容量を表示します。FS1 では `DIR`、FS2 では PATH で任意の目次を
  一覧でき（`.`／`..` は非表示、ディレクトリは末尾 `/`）、
  省略時はルートです。
- `info`：形式（旧形式／FS0／FS1／FS2）・目録ブロック数・
  空きエクステントなどの詳細を表示します。
- `get`：ファイルを取り出します。出力先を省略すると NAME の
  ファイル名で書き出し、`-` で標準出力へ出します。
- `put`：ファイルを追加します。NAME は旧形式・FS0 で 1〜10 文字、
  FS1 では `NAME` または `DIR/FILE`（各成分 1〜10 文字）、
  FS2 では `/` 区切り PATH の各成分 1〜16 文字（いずれも大文字化して
  格納。FS1 で満杯のサブディレクトリに当たると 31 件・63 件へ
  段階成長）、省略時はファイル名を大文字化したもの。`--load` は
  記録するロードアドレス（既定 0x4000）、同名ファイルの置き換えには
  全形式で `--replace` が必須です。
- `del`：ファイルを削除します。
- `mkdir`／`rmdir`：FS1 ボリュームのサブディレクトリを作成／削除
  します（FS1 以外では明示エラー）。
- `create`：空のデータディスク（全フォーマット済みイメージ）を
  新規作成します。既定は平坦 FS0 形式（目録 8 ブロック・127 件・
  階層なし）、`--legacy` で旧形式（15 件）、`--fs1` で階層 FS1
  （TOSD＋1段階・127件）、`--fs2` で FS2（`--label NAME` で
  ボリュームラベル。旧称 `--ver1` も FS2 の別名として使えます）、
  `--2hd` で 2HD 形状（総レコード数 2464）。形式指定の併用は拒否
  します。既存イメージの編集は 2D／2HD どちらの形状でも可能です。
  起動可能ディスクではありません（起動用は実機側の MKTOSD、
  手順は [自分用のディスクイメージを作る](make-your-own-disk.md)
  を参照）。
- `convert`：FS0 イメージをその場で FS1 へ書き換えます
  （記述子＋スーパーブロック書換え。ロードアドレス 0xFFFF 使用時や
  記録41が非空白なら拒否）。`--fs0` はサブディレクトリの無い
  FS1 を FS0 へ戻します。

## 対応形式

- **旧形式**（目録 1 ブロック・最大 15 件）：追加は次空き
  ポインタへの追記。削除は目録エントリを消すだけで空間は
  回収されません（回収は実機側の REBUILD で）。
- **FS0 形式**（平坦。目録 8 ブロック・最大 127 件＋
  空きエクステント索引、階層なし）：追加は空きエクステントへの
  ファーストフィット、削除で空間が索引へ戻ります
  （隣接エクステントは自動で併合）。`create` の既定形式です。
- **FS1 形式**（TOSD＋階層1段階・127件、interface-spec
  §3.7.9）：FS0 のルート配置に1段階サブディレクトリ
  （15件から31／63件へ段階成長、総数127件上限）を加えた形式で、
  dir／info／get／put／del の `DIR/FILE` と mkdir／rmdir が
  動きます。
- **FS2 形式**（一般階層・名前 16 文字・日時・
  ハードリンク、interface-spec §3.7.2）：dir／info／get／
  put／del がパス指定で動きます。判定は書込み前に読取りのみで
  行い（記述子世代 3＋フラグ bit0/bit1＋`TOS1` スーパー
  ブロックの三点）、主張しながら壊れた像は像を変えずに
  拒否します。保存は一時ファイル＋置換の原子書込みで、
  失敗時は像不変です。put の上書きは `--replace` が必須で、
  ハードリンクの COW は保持されます。

FS2 操作と `create --fs2`（`--ver1`）は、実処理を隣接の
`tools/fs1v1` に委譲するため、tostools と同じディレクトリに
`fs1v1` が必要です。tostools 単体コピーでは旧形式・FS0・FS1 のみ
動き、FS2 操作は明確なエラーで像を変えずに終わります。

レコード 0〜31 の起動／システム領域には触れません。
TOSD 目録を持たないイメージへの書き込みは拒否します。

## 例：自分のプログラムを shell.d88 へ入れる

イメージはコピーしてから編集するのが安全です。

```
cp images/shell.d88 mydisk.d88;
tools/tostools put mydisk.d88 myprog.bin MYPROG --load 0x4000;
tools/tostools dir mydisk.d88;
```

あとは mydisk.d88 で起動して `r myprog` / `g 4000` です。
コマンドごとの必要ファイルは
[コマンド別 .d88 収録ガイド](disk-inclusion-guide.md) を参照
してください。

ホストで SmallC をコンパイルして作業盤へ入れる一巡は
[ホスト開発一巡](host-toolchain.md) を参照してください。
