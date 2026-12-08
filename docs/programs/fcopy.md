# FCOPY：外来形式⇔TOSD のファイル複写

## 用途

外来 FD（CP/M／FAT／Hu-BASIC）と TOSD ディスクのあいだでファイルを複写します。方向は 3 つあります。`F` は外来→TOSD、`T` は TOSD→外来、`D` は外来 FD 上のファイル削除（Hu-BASIC のみ）です。TOSD 同士のコピーはできません（TOSD 側はシェルの `R`／`W` を使います）。

## 起動形式

シェルで次のように起動します。ロードアドレスは 0x4000 です。

```
r fcopy
g 4000
```

コマンドライン引数はありません。すべての入力は起動後の対話で行います。

## 操作手順

### 共通：方向選択

```
FCOPY - FOREIGN <-> TOSD COPY
DIRECTION (F=FD->TOSD, T=TOSD->FD, D=DELETE ON FD)? F
```

`F`／`f`、`T`／`t`、`D`／`d` 以外を入力すると `ABORTED` と表示して終了します。

### 方向 F：外来 FD → TOSD

1. 外来ディスクを入れた状態で起動します。
2. `FOREIGN FILE? ` — 外来側のファイル名（最大 40 文字。パス付き可。CP/M では `[ユーザ番号:]名前.拡張子` 形式）。
3. `TOSD FILE? ` — コピー先の TOSD 名（最大 10 文字の TOSD 名規則）。
4. `LOAD ADDR (HEX, EMPTY=0)? ` — TOSD ファイルに記録するロードアドレス（16 進。空行は 0）。
5. `TOSD DRIVE (0=FD, 1=RAMDISK)? ` — コピー先ドライブ（空行は FD）。
6. 16KB ずつステージングして複写します。**TOSD 側が FD の場合、チャンクごとにディスク交換を求められます。**
   - `INSERT TOSD DISK, THEN ENTER`（外来→TOSD の書き込み前）
   - `INSERT FOREIGN DISK, THEN ENTER`（次のチャンク読み込み前）
   - いずれも Enter 待ちで、交換後に読み直し位置を復元して続行します。TOSD 側が RAMDISK なら交換は不要です。
7. 完了すると `COPIED <n> BYTES`（10 進バイト数）を表示して終了します。空ファイルでも TOSD エントリは作られます。

### 方向 T：TOSD → 外来 FD

1. `TOSD DRIVE (0=FD, 1=RAMDISK)? ` を**先に**聞かれます（F 方向と順序が違います）。
2. `TOSD FILE? ` — コピー元の TOSD 名。
3. `FOREIGN FILE? ` — コピー先の外来名（最大 40 文字）。
4. F 方向と同様に 16KB チャンクで複写し、TOSD 側が FD の場合は `INSERT FOREIGN DISK, THEN ENTER`／`INSERT TOSD DISK, THEN ENTER` の交換プロンプトが出ます。
5. CP/M への書き込みだけは、書き込み前に確認ゲートがあります（下記「注意・制限」を参照）。FAT・Hu-BASIC への書き込みに確認はありません。
6. 完了すると `COPIED <n> BYTES` を表示します。空ファイルでも外来側にファイルは作られます。

### 方向 D：外来 FD 上の削除

1. `FOREIGN FILE? ` — 削除する外来ファイル名。
2. Hu-BASIC ディスクの場合のみ削除し、`DELETED` を表示します。見つからなければ `NOT FOUND` です。
3. CP/M・FAT ディスクでは `DELETE IS HU-BASIC ONLY` と表示して拒否されます。TOSD ディスクではそもそも外来判定に進まず、`FD IS TOSD - NOT FOREIGN` と表示されます。

## 引数・オプション

- コマンドライン引数はありません。
- 対話で聞かれるもの：方向（`F`／`T`／`D`）、外来ファイル名（最大 40 文字、パス・ユーザ番号付き可）、TOSD ファイル名（最大 10 文字）、ロードアドレス（16 進、F 方向のみ）、TOSD ドライブ（`0`／`1`／空行）、CP/M 書き込み確認（`Y`／`y`、T 方向・CP/M 先のみ）、ディスク交換時の Enter。

## 実行例

```
DIRECTION (F=FD->TOSD, T=TOSD->FD, D=DELETE ON FD)? F
FOREIGN FILE? HELLO.BAS
TOSD FILE? HELLO
LOAD ADDR (HEX, EMPTY=0)? 4000
TOSD DRIVE (0=FD, 1=RAMDISK)? 1
COPIED 1234 BYTES
```

## 注意・制限

- **TOSD ファイルは最大 65535 バイト**です。それより大きい外来ファイルは `TOO BIG FOR TOSD (>65535)` と表示して拒否されます。
- 外来ディスクが TOSD だった場合は `FD IS TOSD - NOT FOREIGN`、形式が判定不能なら `FORMAT UNKNOWN - REFUSED` と表示して拒否されます。
- **CP/M への書き込みは確認ゲート付き**です。`CP/M FORMAT IS HEURISTIC. WRITE (Y/N)? ` と聞かれ、`Y`／`y` 以外は中止します（`ABORTED`）。CP/M 判定がヒューリスティックなためです。FAT・Hu-BASIC への書き込みに確認はありません（BPB・署名で確定的に判定できるため）。
- CP/M のバイト数規則：最終レコードは書き込み時に `0x1A` で 128 バイト境界まで埋められ、読み込み時には末尾の `0x1A` を除去します。
- Hu-BASIC への書き込み：種別は拡張子から決まります（`BAS`→Bas、`TXT`／`ASC`／`BAT`／`ASM`／`RND`→Asc、それ以外・拡張子なし→Bin）。ロード／実行アドレスは TOSD ファイルのロードアドレスがそのまま使われます。
- TOSD 側への書き込みはシェルの `W` と同じ規則です。サイズが合えば旧領域を再利用し、入らなければ解放して末尾に追加します。FS1 では空き目次の first-fit、旧形式では追記です。
- TOSD 側が FD の場合、1 ファイルのコピーに何度もディスク交換が必要になります（16KB チャンク単位）。RAMDISK を TOSD 側に使うと交換が不要です。
- 外来ファイル名が不正な場合は `BAD NAME`、見つからなければ `NOT FOUND`、ディスクエラーは `DISK ERROR` と表示されます。

## 機種差

4 機種版があります（X1 本体＋ MZ-80B／MZ-80K／PC-8801）。違いは IOCS テーブルのアドレスのみで、MZ 両機は 0xC400、X1・PC-8801 は 0xE400 です。挙動は共通です。

## 収録ディスク

- `fd.d88`（X1 版を収録）

## 関連文書

- [FDIR：外来形式ディスクの一覧](fdir.md)
- [FNEW：外来ディスクの新規フォーマット](fnew.md)
- [シェルコマンド リファレンス](../shell-command-reference.md)（`R`／`W`：ファイルの読み書き）
- [完全コマンドリファレンス](../command-reference.md)（作成予定）
