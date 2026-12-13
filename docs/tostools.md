# tostools（ホスト側 .d88 イメージ操作 CLI）

`tools/tostools.py` は、ホスト側（PC やスマホの Termux など）から
TapeOS の .d88 ディスクイメージを直接読み書きする一般ツールです。
mtools に倣ったサブコマンド方式で、ビルド専用の putfile.py /
putfiles.py と違い、既存イメージをその場で編集できます。

Python 3 があれば動きます（追加ライブラリ不要）。

## 使い方

```
python3 tools/tostools.py dir    <image.d88>
python3 tools/tostools.py info   <image.d88>
python3 tools/tostools.py get    <image.d88> <NAME> [outfile|-]
python3 tools/tostools.py put    <image.d88> <file> [NAME] [--load 0x4000] [--replace]
python3 tools/tostools.py del    <image.d88> <NAME>
python3 tools/tostools.py create <image.d88> [--legacy] [--force]
```

- `dir`：目録一覧（名前・サイズ・ロードアドレス・開始レコード）と
  空き容量を表示します。
- `info`：形式（FS1／旧形式）・目録ブロック数・空きエクステント
  などの詳細を表示します。
- `get`：ファイルを取り出します。出力先を省略すると NAME の
  ファイル名で書き出し、`-` で標準出力へ出します。
- `put`：ファイルを追加します。NAME は 1〜10 文字（大文字化して
  格納）、省略時はファイル名を大文字化したもの。`--load` は
  記録するロードアドレス（既定 0x4000）、`--replace` は同名
  ファイルの置き換えを許可します。
- `del`：ファイルを削除します。
- `create`：空のデータディスク（全フォーマット済みイメージ）を
  新規作成します。既定は FS1 形式、`--legacy` で旧形式。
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

レコード 0〜31 の起動／システム領域には触れません。
TOSD 目録を持たないイメージへの書き込みは拒否します。

## 例：自分のプログラムを shell.d88 へ入れる

イメージはコピーしてから編集するのが安全です。

```
cp images/shell.d88 mydisk.d88;
python3 tools/tostools.py put mydisk.d88 myprog.bin MYPROG --load 0x4000;
python3 tools/tostools.py dir mydisk.d88;
```

あとは mydisk.d88 で起動して `r myprog` / `g 4000` です。
コマンドごとの必要ファイルは
[コマンド別 .d88 収録ガイド](disk-inclusion-guide.md) を参照
してください。
