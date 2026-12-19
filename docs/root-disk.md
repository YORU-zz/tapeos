# ルート盤 root.d88（Minix root disk 的カスタムイメージ）

`images/root.d88` は、2026-12-19 のユーザー依頼による
1枚完結の起動盤です。Minix の root disk に近い構成で、
UNI# DISK 1枚目のイメージ――起動したらシェルで
コマンドライン操作ができ、スクリプトを書いて実行できる
――を1枚に収めたものです。展示セットへ入れるかは
未定で、まずはユーザー用カスタムイメージです。

## 起動時の姿

起動すると init が `INITRC`（`src/INITRC.ROOT`）を読み、
次の順で立ち上がります。

```
POOL
RMM
BLINK
SHELL=TISH
```

- メインメモリプールを初期化し、常駐モジュール基盤
  RMM とカーソル点滅 BLINK を自動で有効にします。
- 初期シェルは TISH（小さいシェル。ash 互換 TASH は
  サイズのため不採用）で、プロンプト `ts> ` が出ます。
- TISH を終了すると init が受けて標準シェル TMSH が
  起動します（init の通常の復帰経路）。

## 収録物

| 分類 | ファイル |
|---|---|
| 起動系 | .TOSBODY、.SHELL、.INIT＋INITRC、.EPOOL、.HISTMOD（履歴）、.GTLEDIT（行編集）、.DBGOVL、.SYSOVL（PCG／表示切替）、.FSMVEN／.FS2MOD／.FS2UTL（FS1 ver.1 消費者基盤） |
| dd-mmap 環境 | DDMAP＋DDHELLO、PATHRUN、OVLMGR＋DDOVL、.CFIO＋.CFDDOVL、USELOOP、DD |
| シェル・常駐 | TISH、RMM、BLINK、WIDTH、DATE、TIME、CAL、HELP |
| Scheme | TSCM、TSCMSH＋.SHBODY＋.TSCMOVL、.SCMCORE、FILER.SCM |
| エディタ | SCED |
| ファイル操作系 | DIR、COPY、REN、DEL、FDIR、FCOPY、FNEW、FSUTIL、REBUILD、TOUCH、NEWFILE |
| フィルター系 | CAT、GREP、WC、HEAD、TAIL、SORT、SED、AWK、MORE、LESS、ECHO、TRUE、FALSE |
| サンプル・文書 | HELLO.TSH（シェバング例）、INDEX.MD、GUIDE.MD |

2D ディスク（320KB）1枚に収まり、空きは77レコード
（19,712バイト、実測）で、スクリプトや作業ファイルの
ための余地も残ります。

## 配置について（標準配置との関係）

起動盤は FS1 ver.0 のままです（interface-spec §3.7.2：
ブート可能 ver.1 システムディスクは bootstub 対応を
前提とする別段階）。そのため本盤の「標準ファイル配置」は
システム盤の平置きルートであり、`/BIN`・`/LIB`・`/ETC`
の階層配置はデータ盤 `images/tools.d88`
（[tools-disk.md](tools-disk.md)）が担います。本盤から
tools.d88 へ差し替えれば、既定
`PATH=FD0:/BIN;RD0:/BIN` で階層側のコマンドも引けます。

## RAMDISK へ移してディスク交換する運用

Minix root disk と同じく、本盤を RAMDISK へコピーして
から FD を作業盤へ交換できます（マウント概念は
ありません）。

1. 本盤で起動し、TISH から `FCOPY`（または COPY）で
   FD の中身を RAMDISK へ複写します。手順の詳細は
   [programs/copy.md](programs/copy.md) を参照。
2. `drv 1` でカレントドライブを RAMDISK へ移します。
   コマンドは RAMDISK のルートから解決されます。
3. FD を作業盤へ交換します。保存先は FD、システムは
   RAMDISK、という分担になります。

カレントを RAMDISK へ移してから交換するのが要点です
（FD カレントのまま交換すると cwd のブロック番号が
旧盤を指し続けます）。

## 制限・空きセル

- FS1 ver.1 階層での起動は未対応（上記。bootstub 対応が
  前提の別段階）。ver.1 盤の読み書き自体は
  .FSMVEN／.FS2MOD／.FS2UTL 収録により可能です。
- JCON／IME（日本語コンソール・入力）は容量と起動時
  常駐の重さのため未収録です。日本語編集は UNI# DISK
  2枚目の KSCED 等を使ってください。
- 言語棚（CC／Tiny Perl／Tiny Python 等）は未収録です。
  本盤はシェル＋Scheme＋フィルターの日常盤に絞りました。
- 実機未検証です（エミュレータ xmil で確認）。
