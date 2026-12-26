# ルート盤 root.d88（Minix root disk 的カスタムイメージ）

`images/root.d88` は、2026-12-19 のユーザー依頼による
1枚完結の起動盤です。Minix の root disk に近い構成で、
UNI# DISK 1枚目のイメージ――起動したらシェルで
コマンドライン操作ができ、スクリプトを書いて実行できる
――を1枚に収めたものです。展示セットへ入れるかは
未定で、まずはユーザー用カスタムイメージです。

## 起動時の姿

起動すると init が `/ETC/INITRC`（`src/INITRC.ROOT`）を読み、
次の順で立ち上がります。

```
POOL
DDMAP init
RMM
BLINK
SHELL=TISH
```

- メインメモリプールを初期化し、dd-mmap 台帳
  （MM0:／EM0:／GR0:）を初期化してから、常駐
  モジュール基盤 RMM とカーソル点滅 BLINK を
  自動で有効にします（2026-12-20、ユーザー指示で
  INITRC 初期化を追加）。本盤は dd-mmap 環境
  なので、起動直後の最初のプロンプトから
  `dir SG0:` で台帳一覧が出ます。常駐より先に
  台帳を作るため RMM／BLINK は台帳エントリ
  （低位ゾーン、ピン留め）として導入され、
  正常時は `RMM READY AT 1800`、
  `BLINK ON (ID 01)` と表示されます。
- `DDMAP init` の副作用も起動時に確定します。
  GRAM はストアモード（GR0:、表示系は取得前に
  自動退避）、EMM があれば EM0: 用に確保され、
  台帳内の既存ファイルは消えます（起動直後なので
  消えるものはありません。INITRC の各行は起動時に
  1回だけ実行され、TISH 終了後の TMSH 復帰で
  再実行されることはありません）。EMM／GRAM が
  無い構成ではそのセグメントだけ欠けた形で
  初期化され、MM0:／SG0: はそのまま使えます。
- 初期シェルは TISH（小さいシェル。ash 互換 TASH は
  サイズのため不採用）で、プロンプト `ts> ` が出ます。
- TISH を終了すると init が受けて標準シェル TMSH が
  起動します（init の通常の復帰経路）。

## 収録物

| 分類 | ファイル |
|---|---|
| 起動系 | .TOSBODY、.SHELL、.INIT＋INITRC、.EPOOL、.HISTMOD（履歴）、.GTLEDIT（行編集）、.DBGOVL、.SYSOVL（PCG／表示切替）、.FSMVEN／.FS2MOD／.FS2UTL（FS2 消費者基盤） |
| dd-mmap 環境 | DDMAP、PATHRUN、OVLMGR＋DDOVL、.CFIO＋.CFDDOVL、USELOOP、DD、RESCTL（リソース管理、2026-12-20 追加） |
| シェル・常駐 | TISH、RMM、BLINK、WIDTH（DATE／TIME／CAL は SORT 外部マージ成長の容量確保で2026-12-26に外しました。fd.d88／uni3.d88 にあります） |
| Scheme | TSCM、TSCMSH＋.SHBODY＋.TSCMOVL、.SCMCORE |
| エディタ | SCED、TVI（vi 風、2026-12-20 追加）。行編集は起動系の .GTLEDIT（ルートのドット名モジュール） |
| ファイル操作系 | DIR、COPY、REN、DEL、FDIR、FCOPY、FNEW、FSUTIL、REBUILD、TOUCH、NEWFILE |
| フィルター系 | CAT、GREP、WC、HEAD、TAIL、SORT、SED、AWK、MORE、LESS、TRUE、FALSE |
| サンプル・文書 | なし（HELLO.TSH は 2026-12-23 に容量再配分で外し、src/ に残ります） |

2D ディスク（320KB）1枚に収まります。2026-12-20 に
TVI／RESCTL を追加した際、容量再配分で MDV 用サンプル
INDEX.MD／GUIDE.MD（本盤に MDV は無い）、デモ DDHELLO、
標準シェル全文 HELP を外しました（サンプル・デモは
src/ と ddmap／shell 盤、HELP は ep56／uni3 盤に残ります）。
2026-12-23 に DIR の `-v SG0:` プール節（+2レコード）のため ECHO（shell／uni／fd 盤に残ります）と HELLO.TSH を外しました。MORE は 2026-12-22 に容量都合で外れていましたが、2026-12-26 公式人柱対応（`dir -v sg0: | more` の消費者）で `/BIN/MORE` へ戻しました（戻し前53・戻し後45ブロック空きを DIR で実測）。シリアル／
BEEP 本体の .SEROVL は収録できていません。本盤から
起動した場合は SIN／SOUT／SPOLL／BEEP が定義済み
失敗（carry、無音）になります。.SEROVL のある盤
（shell／fd／UNI#／ep56／tos／yahbi）へ交換すれば
需要ロードで使えます。作業ファイルは
RAMDISK／作業盤側に置く運用が前提です。

## 配置について（標準配置との関係）

本盤は FS2 階層ボリュームです（2026-12-19、
interface-spec §3.7.2「ブート」・§3.7.6）。コマンドは
`/BIN`、ドット名オーバーレイ（`.CFIO`／`.TSCMOVL` 等）は
`/SHARE`、設定は `/ETC/INITRC`、文書は `/DOC`、サンプルは
`/SAMPLE` に置きます。ドット名モジュール
（`.SHELL`／`.INIT`／`.EPOOL`／`.FSMVEN`／
`.FS2MOD`／`.FS2WRT`／`.FS1MOD`／`.FS1WRT`／
`.FS2UTL`／`.GTLEDIT`／`.HISTMOD`／`.DBGOVL`／
`.SYSOVL`／`.SHBODY`）は 2026-12-26 にルートから
`/SHARE` へ移しました（DIR でルートが見づらいため。
ドット名探索はルート→`/SHARE`→`/LIB` の順で
見つけます）。ルートに残るのは `.TOSBODY`
（ブートスタブがルートを走査）／`PATHRUN`
（自己再読込み）／`DDOVL` のみです。FILER.SCM は
2026-12-25 に容量再配分で外しました
（shell／tools／uni2 盤に残ります）。既定
`PATH=FD0:/BIN;RD0:/BIN` でコマンドは裸の名前で引けます
（TISH 外部実行／PATHRUN `-x`）。データ盤
`images/tools.d88`（[tools-disk.md](tools-disk.md)）も
同じ標準配置です。

## RAMDISK へ移してディスク交換する運用

Minix root disk と同じく、本盤を RAMDISK へコピーして
から FD を作業盤へ交換できます（マウント概念は
ありません）。

1. 本盤で起動し、TISH から `FCOPY`（または COPY）で
   FD の中身を RAMDISK へ複写します。階層ごと移すなら、
   標準シェルの `I` で本盤以上の容量を確保してから
   ボリューム丸ごとコピー（`COPY FD0: RD0:`）します
   （宛先容量が源未満なら拒否されます）。
   `COPY -r 0 1 *` でも移せます。宛先 RAMDISK が
   未初期化なら初期化方法を表示して即終了し、
   標準シェルの `I` で初期化した空の RAMDISK
   （FS1 ver.0）なら COPY が FS2 に整形してから
   階層ごと複写します。
   手順の詳細は [programs/copy.md](programs/copy.md)
   を参照。
2. `drv 1` でカレントドライブを RAMDISK へ移します。
   コマンドは RAMDISK の `/BIN` から PATH で解決されます。
3. FD を作業盤へ交換します。保存先は FD、システムは
   RAMDISK、という分担になります。

カレントを RAMDISK へ移してから交換するのが要点です
（FD カレントのまま交換すると cwd のブロック番号が
旧盤を指し続けます）。

## 制限・空きセル

- CP/M ゲスト（TPA 0x0100）が低位 RAM を上書きすると
  ブートスタブ常駐リーダーが消え、EMM 無しでは
  モジュール再読込みが定義済み失敗になります
  （§3.7.2「ブート」）。
- JCON／IME（日本語コンソール・入力）は容量と起動時
  常駐の重さのため未収録です。日本語編集は UNI# DISK
  2枚目の KSCED 等を使ってください。
- 言語棚（CC／Tiny Perl／Tiny Python 等）は未収録です。
  本盤はシェル＋Scheme＋フィルターの日常盤に絞りました。
- 実機未検証です（エミュレータ xmil で確認）。
