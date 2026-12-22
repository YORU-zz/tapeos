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
tools/tostools create <image.d88> [--legacy|--ver1] [--2hd] [--label NAME] [--force]
```

- `dir`：目録一覧（名前・サイズ・ロードアドレス・開始レコード）と
  空き容量を表示します。FS2 では PATH で任意の目次を一覧でき
  （`.`／`..` は非表示、ディレクトリは末尾 `/`）、省略時は
  ルートです。
- `info`：形式（FS1／旧形式）・目録ブロック数・空きエクステント
  などの詳細を表示します。
- `get`：ファイルを取り出します。出力先を省略すると NAME の
  ファイル名で書き出し、`-` で標準出力へ出します。
- `put`：ファイルを追加します。NAME は旧形式・ver.0 で 1〜10 文字、
  FS2 では `/` 区切り PATH の各成分 1〜16 文字（大文字化して
  格納）、省略時はファイル名を大文字化したもの。`--load` は
  記録するロードアドレス（既定 0x4000）、`--replace` は同名
  ファイルの置き換えを許可します。
- `del`：ファイルを削除します。
- `create`：空のデータディスク（全フォーマット済みイメージ）を
  新規作成します。既定は FS1 ver.0 形式、`--legacy` で旧形式、
  `--ver1` で FS2（`--label NAME` でボリュームラベル、
  `--legacy` との併用は拒否）、`--2hd` で
  2HD 形状（総レコード数 2464）。既存イメージの編集は
  2D／2HD どちらの形状でも可能です。
  起動可能ディスクではありません（起動用は実機側の MKTOSD、
  手順は [自分用のディスクイメージを作る](make-your-own-disk.md)
  を参照）。

## 対応形式

- **FS1 形式**（現行の標準。目録 8 ブロック・最大 127 件＋
  空きエクステント索引）：追加は空きエクステントへの
  ファーストフィット、削除で空間が索引へ戻ります
  （隣接エクステントは自動で併合）。
- **旧形式**（目録 1 ブロック・最大 15 件）：追加は次空き
  ポインタへの追記。削除は目録エントリを消すだけで空間は
  回収されません（回収は実機側の REBUILD で）。
- **FS2 形式**（一般階層・名前 16 文字・日時・
  ハードリンク、interface-spec §3.7.2）：dir／info／get／
  put／del がパス指定で動きます。判定は書込み前に読取りのみで
  行い（記述子世代 3＋フラグ bit0/bit1＋`TOS1` スーパー
  ブロックの三点）、主張しながら壊れた像は像を変えずに
  拒否します。保存は一時ファイル＋置換の原子書込みで、
  失敗時は像不変です。put の上書きは `--replace` が必須で、
  ハードリンクの COW は保持されます。

FS2 操作と `create --ver1` は、実処理を隣接の
`tools/fs1v1` に委譲するため、tostools と同じディレクトリに
`fs1v1` が必要です。tostools 単体コピーでは旧形式・ver.0 のみ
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

FS1（TOSD＋階層1段階・127件）に対応します：dir [PATH]、info、get／put／del の `DIR/FILE`、mkdir／rmdir、create `--fs0|--fs1|--fs2`（`--ver1` は FS2 別名、既定 FS0）、convert `--fs1|--fs0`（FS0→FS1 は記述子＋スーパーブロック書換えで、ロードアドレス 0xFFFF 使用時や記録41が非空白なら拒否。FS1→FS0 はサブディレクトリ無しの場合のみ）。

ホストで SmallC をコンパイルして作業盤へ入れる一巡は
[ホスト開発一巡](host-toolchain.md) を参照してください。
