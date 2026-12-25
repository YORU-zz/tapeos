# HELP：詳細ヘルプ

## 用途

標準シェルの全コマンドの詳細ヘルプ文を表示するだけのプログラムです。かつて標準シェル常駐の `H` コマンドがこの全文を持っていましたが、ロードマップ 26 で常駐ヘルプは 3 行に圧縮され、全文は HELP に移されました（標準シェル本体の空き確保のため）。表示後に標準シェルへ戻ります。

## 起動形式

標準シェルで次のように起動します。ロードアドレスは 0x4000 です。

```
r help
g 4000
```

引数なしで起動するとヘルプ全文が表示されます。引数にトピックを指定すると、そのトピックを定義する行だけが表示されます（ロードマップ174で追加）。

```
r help
g 4000 d
```

## 表示内容

```
H: HELP   D [A]: DUMP 128 BYTES
MON: MONITOR (E/M/U) DISK PROGRAM
G/J [A|NAME]: CALL (NO ARG = DEMO)
C S D L: COPY  B A L P..: FILL
M NAME: DELETE FROM MM0: INDEX
T [NAME]: LOAD FROM TAPE
S A L [NAME]: SAVE TO TAPE (NEW)
A A L [NAME]: APPEND TO TAPE
F: LIST FILES (SPACE/ENTER/q PAGE)
W NAME A L: SAVE TO DRIVE
R NAME: LOAD (PATH SEARCH FALLBACK)
U [D]: DRIVE SELECT (0=FD 1=RAMDISK)
I [N]: INIT RAMDISK (N BLOCKS, HEX)
Q: DATE AND TIME   V: VERSION
N: MEMORY POOL (AUTO-GROWS)
X: RESIDENT DEBUG STUB
L [EXPR]: EMBEDDED SCHEME (ESCM)
Z: EMM POOL LIST/ALLOC
PIN [NAME] / UNPIN NAME: MM0: LOCK
KANJI / HELP: DISK PROGRAMS (R + G 4000)
```

## 引数・オプション

`g 4000 <トピック>` でトピックを指定できます。消費するのは第 1 引数だけで、2 つ目以降は無視されます。

- トピックは、各行の「キーゾーン」（行頭から 24 バイト以内）にあるキー位置で定義されたものと照合されます。キー位置とは、行頭、3 つ以上の空白の直後（1 行目と 13 行目の詰め込みセグメント）、または ` / ` の直後（`KANJI / HELP` の行）です。
- 照合は大文字・小文字を区別しません（`d` でも `D` でも同じ行が出ます）。
- `[A]` や `[D]` のようなオペランドのプレースホルダはキー位置ではないので、トピックとしては一致しません。
- 一致する行がなければ `NO SUCH TOPIC: <入力したトピック>` と表示されます。
- 引数が空の場合は引数なしと同じく全文表示になります。

## 実行例

```
r help
g 4000
```

と打つだけで、上記のヘルプ全文が表示されます。

```
r help
g 4000 d
```

と打つと、`D` を定義する行だけが表示されます。

```
H: HELP   D [A]: DUMP 128 BYTES
```

## 注意・制限

- **X1 専用**です。`PRTMSG equ 0e409h` を直接参照しており、機種版がありません。MZ・PC-8801 ではこのままでは動きません（別途の版が必要ですが、ソースは存在しません）。
- 文面は固定文字列です。2026-12-25（棚卸しB42）に現行 TMSH のディスパッチと行単位で照合し、欠けていた `J`（G の別名）・`Z`（プール）・`PIN`／`UNPIN` を追加しました。`M`・`Z`・`PIN`／`UNPIN` は EMM プール構成（EMMPOOL）でのみ有効で、`N`・`X` は X1 標準ビルド（EXTIOCS／DBGSTUB）でのみ有効です。

## 機種差

機種版はありません。X1 のみです。

## 収録ディスク

- `ep56.d88`、`uni3.d88`（`/BIN/HELP`）

## 関連文書

- [標準シェルコマンド リファレンス](../shell-command-reference.md)（`H`：ヘルプ）
- [完全コマンドリファレンス](../command-reference.md)（作成予定）
