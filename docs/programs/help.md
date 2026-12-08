# HELP：詳細ヘルプ

## 用途

シェルの全コマンドの詳細ヘルプ文を表示するだけのプログラムです。かつてシェル常駐の `H` コマンドがこの全文を持っていましたが、ロードマップ 26 で常駐ヘルプは 3 行に圧縮され、全文は HELP に移されました（シェル本体の空き確保のため）。表示後にシェルへ戻ります。

## 起動形式

シェルで次のように起動します。ロードアドレスは 0x4000 です。

```
r help
g 4000
```

コマンドライン引数はありません。起動するだけでヘルプが表示されます。

## 表示内容

```
H: HELP   D [A]: DUMP 128 BYTES
E A: EXAMINE/MODIFY BYTES
M A B..: WRITE BYTES
G [A]: CALL (NO ARG = DEMO NOTE)
T [NAME]: LOAD FROM TAPE
S A L [NAME]: SAVE TO TAPE (NEW)
A A L [NAME]: APPEND TO TAPE
F: LIST FILES (CURRENT DRIVE)
W NAME A L: SAVE TO DRIVE
R NAME: LOAD FROM DRIVE
U [D]: DRIVE SELECT (0=FD 1=RAMDISK)
I [N]: INIT RAMDISK (N BLOCKS, HEX)
C: DATE AND TIME   V: VERSION
N: MEMORY (EP.31)
X: RESIDENT DEBUG STUB
KANJI / HELP: DISK PROGRAMS (R + G 4000)
```

## 引数・オプション

ありません。

## 実行例

```
r help
g 4000
```

と打つだけで、上記のヘルプ全文が表示されます。

## 注意・制限

- **X1 専用**です。`PRTMSG equ 0e409h` を直接参照しており、機種版がありません。MZ・PC-8801 ではこのままでは動きません（別途の版が必要ですが、ソースは存在しません）。
- 文面は固定文字列です。HELP の文面と現行シェルの各コマンドとの行単位の照合は行われていないため、一部に食い違いがある可能性があります。

## 機種差

機種版はありません。X1 のみです。

## 収録ディスク

- `ep56.d88`

## 関連文書

- [シェルコマンド リファレンス](../shell-command-reference.md)（`H`：ヘルプ）
- [完全コマンドリファレンス](../command-reference.md)（作成予定）
