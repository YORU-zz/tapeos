# FNEW：外来ディスクの新規フォーマット

## 用途

空（ブランク）または形式不明の FD を、CP/M（X1-2D）または FAT12 として新規フォーマットします。**TOSD ファイルを作るプログラムではありません。**TOSD ディスクの初期化はシェルの `I` コマンドの仕事で、FNEW では扱いません。

形式層は「推定だけの形式には書き込まない」方針のため、FNEW は利用者の明示的な決定としてフォーマットを行います。

## 起動形式

シェルで次のように起動します。ロードアドレスは 0x4000 です。

```
r fnew
g 4000
```

コマンドライン引数はありません。すべての入力は起動後の対話で行います。ドライブ選択はありません（FD 固定です）。

## 操作手順

```
FNEW - FORMAT A FOREIGN DISK
FORMAT (C=CP/M, F=FAT12)? F
ERASES THE DISK. SURE (Y/N)? Y
FORMATTED: FAT12
DETECTED NOW: FAT
```

1. バナーを表示し、挿入中の FD の形式を判定します。
2. TOSD ディスク（旧形式・FS1 とも）なら `TOSD DISK - REFUSED` と表示して終了します。Hu-BASIC ディスクも `HU-BASIC DISK - REFUSED` と表示して終了します（署名で確定的に識別できるデータディスクのため）。
3. それ以外（ブランク／不明／CP/M／FAT）なら `FORMAT (C=CP/M, F=FAT12)? ` と聞きます。`C`／`c`／`F`／`f` 以外は `ABORTED` と表示して終了します。
4. `ERASES THE DISK. SURE (Y/N)? ` — `Y`／`y` のみ実行します。それ以外は `ABORTED` です。
5. フォーマットを実行し、`FORMATTED: CP/M (X1-2D)` または `FORMATTED: FAT12` を表示します。
6. 証拠として再度形式判定を行い、`DETECTED NOW: FAT`／`DETECTED NOW: CP/M`／（それ以外なら）`DETECTED NOW: OTHER` を表示して終了します。

## フォーマット内容

- **CP/M（X1-2D）**：レコード 0〜63 をゼロで埋め、ディレクトリ（レコード 64〜71）の各エントリ先頭に空きマーク `0xE5` を書きます。
- **FAT12**：TOSFAT ブートセクタ（OEM 名 `TOSFAT  `、セクタ 256 バイト、クラスタ 2 セクタ、FAT 2 個、ルートエントリ 112 件、総セクタ 1280、メディア 0xFF、FAT 当たり 4 セクタ、トラック当たり 16 セクタ、ヘッド 2、ボリューム ID `1S_T`、ラベル `TOS FAT12  `、種別 `FAT12   `、署名 0x55AA）を書き、FAT を 2 個分、ルートディレクトリ（レコード 9〜22）をゼロクリアして先頭スロットにボリュームラベルエントリを置きます。

## 引数・オプション

- コマンドライン引数はありません。
- 対話で聞かれるもの：形式選択（`C`／`F`）、確認（`Y`／`y`）。

## 実行例

```
FNEW - FORMAT A FOREIGN DISK
FORMAT (C=CP/M, F=FAT12)? C
ERASES THE DISK. SURE (Y/N)? Y
FORMATTED: CP/M (X1-2D)
DETECTED NOW: CP/M
```

## 注意・制限

- ディスク全体を消去します。確認は一度だけ（`Y`／`y`）です。
- TOSD・Hu-BASIC ディスクは拒否されます（誤消去防止）。TOSD の初期化はシェルの `I`、Hu-BASIC ディスクの作成は FNEW ではできません。
- すでに CP/M／FAT のディスクに対しても、形式選択すれば再フォーマットできます（判定で弾かれません）。

## 機種差

4 機種版があります（X1 本体＋ MZ-80B／MZ-80K／PC-8801）。違いは IOCS テーブルのアドレスのみで、MZ 両機は 0xC400、X1・PC-8801 は 0xE400 です。挙動は共通です。

## 収録ディスク

- `fd.d88`（X1 版を収録）

## 関連文書

- [FDIR：外来形式ディスクの一覧](fdir.md)
- [FCOPY：外来形式⇔TOSD のファイル複写](fcopy.md)
- [シェルコマンド リファレンス](../shell-command-reference.md)（`I`：RAMDISK の初期化）
- [完全コマンドリファレンス](../command-reference.md)（作成予定）
