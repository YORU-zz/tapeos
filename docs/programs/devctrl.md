# DEVCTRL：統一デバイス管理

DEVCTRL は、デバイス操作の統一入口です（2026-12-24 ユーザー提案
「`DEVCTRL /dev/デバイス名 サブコマンド 引数...`、`/dev/mt0` は
MT を呼ぶだけかもしれない」）。原作に明示は無く、再現側の
味付けです（仕様 §3.7.7）。

DEVCTRL 自体は新しいデバイス層ではありません。テープ搬送は
[MT](mt.md)、ドライバ組み込みは [USE](use.md)、ループ束縛は
[USELOOP](useloop.md) へ、戻り実行ライブラリ（`src/rexec.h`、
[CFILER](cfiler.md) の前例）で委譲します。既存コマンドは
廃止せず、DEVCTRL と併存します。操作コマンドを持たない
デバイス（FD0、NULL 等）は `info`／`status` を自前で答え、
それ以外のサブコマンドは、実際に仕事をするコマンド
（DD／COPY／DDMAP 等）を案内して拒否します。

収録は ddmap.d88 です（MT／USE／USELOOP／PATHRUN／`.EPOOL` と
同席。委譲には EMM プールと PATHRUN が要ります）。第一候補
だった tools.d88 `/BIN` は空き 6 レコードで、DEVCTRL
（19,596 バイト）が入らず、既存物を外すほどの理由は無いため
見送りました。MT も同じ理由で ddmap.d88 へ追加収録しました
（従来の fd.d88／uni2.d88／tools.d88 `/BIN` 収録はそのまま）。

## 起動と引数

```
r devctrl
g 4000                          デバイス一覧
g 4000 list                     同上（-l も可）
g 4000 -V                       バナーのみ（--version も可）
g 4000 -h                       usage（--help も可）
g 4000 [-v] /dev/<name> <sub> [args...]
```

デバイス名は大小文字不問で、先頭の `/` と `DEV/` 接頭辞は
省略でき、末尾のコロンも許容します（`mt0`、`MT0:`、
`/dev/mt0` は同じです。`FD0:/DEV/MT0` 形も可）。ドライバ名は
`/dev/` 接頭辞付きでも裸でも構いません。サブコマンドを
省略すると `status`／`info` 相当になります。`-v` は子へ
引き継がれます。

操作系は成功時に無言です（委譲先 MT／USE／USELOOP の無言を
継承します。82 規約は 2026-12-24 是正でフィルター系のみが
対象ですが、操作系の無言は既存形に揃えました）。
`list`／`info`／`status` は表示自体が目的なので常に出力
します。終了コードは子の終了コードを伝播します（子不在は
127、PATHRUN 由来）。未知デバイス・未知サブコマンドは
エラー表示＋終了コード 1 です。EMM プール／PATHRUN が無い
環境では委譲そのものが拒否され、エラー＋1 になります
（`list`／`info` の自前表示はその環境でも動きます）。
委譲コマンドラインは引数バッファに収まる必要があります
（`rexec.h` の制限：`-x 名前 引数` で最大 8 トークン・
文字列 46 バイト。長いパスは拒否されることがあります）。

## デバイス別サブコマンド

- **MT0／FS1T／MT／MTB／MTC**（テープ）：全サブコマンドを MT へ委譲します。
  MTB はブロック面、MTC はキャラクター面、MT は MTB の別名です
  （CFIO 版15。開くストリームは MT0 と同じです）。
  `rew`（別名 `rewind`）／`ff`／`stop`／`eject`（別名
  `offline`）／`play`／`rec Y`／`status`／`list`／`check`／
  `eot`／`fsf [N]`／`wtest Y`。サブコマンド無しと `info` は
  `MT status` 相当です。`rec`／`wtest` の `Y` 必須などの
  安全作法は MT 側のままです。
- **AUX**（テープ音声）：`play`／`rec Y`／`stop` を MT へ
  委譲し、`info`／`status`／省略は自前表示です
  （8000Hz・1 ビット PCM、搬送は MT 担当、サンプルは
  `/DEV/AUX` の読み書き、WAV 変換は WAVTAPE）。
- **LO0**（ループデバイス）：`bind [-r] FILE`（`bind FILE -r`
  も可）→ `USELOOP [-r] LO0: FILE`、`unbind`／`detach` →
  `USELOOP -d LO0:`、`status`／`info`／省略 →
  `USELOOP LO0:`（状態表示）。
- **FONT／TDISP／GFX**（フォント／テキストディスプレイ／
  グラフィックドライバ、B20）：`/dev/font` は
  `info`／`set ank|misaki|misaki16|gaiji[12|16]`（高さクラス付き。`misaki12`＝16×12）／`glyph KU TEN`／
  `gaiji get|set CODE [HEX16]`／`reset`、`/dev/tdisp` は
  `info`／`set COLS [ROWS]`（文字単位画面サイズ。ROWS は 25／16／12＝セル高8／12／16）、
  `/dev/gfx` は `info`／`install`／`stop`／`clear`／
  `show`／`hide` です。実体は `.GFXDRV` プール席
  モジュールで、`install` は GFXSET へ委譲し設定
  ファイル `GFX.CFG` の初期設定を適用します。
  未組み込み時はその旨と組み込み案内を表示します。
  詳細は [gfxdrv.md](gfxdrv.md)。
- **ドライバ名**（RMM／BLINK／KEYMON／HOOKSV／JCON／IME／
  HDDRV／MMLDRV／SEDRV／GTLEDIT／GFXSET）：`install [args...]`（別名
  `start`／`on`）→ `USE <DRIVER> [args...]`、`stop`（別名
  `off`）→ `USE -s <DRIVER>`、`detach`／`uninstall` →
  `USE -u <DRIVER>`、`status`／`info`／`list`／省略 →
  `USE -l`。USE には個別照会が無いため、`status` は
  登録全体の一覧表示になります（空きセル。下表）。
  依存の自動組み込みやサービス層の切り離し拒否、HDDRV の
  停止・切り離し拒否は USE 側の作法のままです。
- **FD0／RD0／RD1**：`info`／`status`／省略で静的説明と、
  MINFO（IOCS 31）で取れる総ブロック数・データ開始・
  記述子世代・フラグを表示します（読めない媒体ではその旨を
  表示します）。
- **PTY**（擬似端末、キャラクター）：`info`／`status`／省略で
  繋ぎ先とブロッキング状態を表示し、`bind con|jcon|se` で
  繋ぎ替え、`block`／`nonblock` で入力のブロッキングを
  切り替えます（ioctl／`O_NONBLOCK` 相当。状態セル 0E927h に
  残り、プログラムを跨いで効きます）。お行儀の良いプログラムは
  `/DEV/PTY` をコンソールとして使います。`cursor [x y]` は
  カーソル位置の取得（引数なしで `x y` を表示）／設定で、
  `/dev/con cursor [x y]` も同じです（IOCS 36 CURGET／7 LOCATE
  の ioctl 形。プログラム側は CFIO cf_ctl 21／22）。
- **SE**：`block`／`nonblock` で入力のブロッキングを切り替えます。
- **HD0／MM0／EM0／EM1／GR0／SG0／SYS／NULL／ZERO／CON／
  MML／SE**：`info`／`status`／省略で静的説明と代替手段を
  表示します（種別 BLOCK／CHAR 付き）。MINFO にはこれらのドライブ番号が無いため、
  容量等の動的表示はしません（HD0 の容量照会は CFIO
  cf_ctl 8、dd-mmap 系の台帳は DDMAP が担当です）。SE
  （シリアル、CFIO 版14）は送受信が `/DEV/SE` の読み書き
  そのもので、開始・停止の操作を持ちません。

## デバイス×操作マトリクス（対称性・網羅性）

○＝対応、委＝委譲先が対応、×＝空きセル（理由は右列）。

| デバイス | info/status | 開始系 | 停止系 | 解除系 | その他 | 空きセルの理由 |
|---|---|---|---|---|---|---|
| MT0／FS1T | 委 MT status | 委 play/rec | 委 stop/eject | ― | 委 rew/ff/list/check/eot/fsf/wtest | 解除に相当する概念が無い（eject が最寄り） |
| AUX | ○ 自前 | 委 play/rec | 委 stop | ― | × | サンプル入出力は `/DEV/AUX` 読み書きと WAVTAPE の領分 |
| LO0 | 委 USELOOP 状態 | 委 bind | × | 委 unbind | × | 束縛に停止状態が無い（解除のみ）。LO1 は束縛レコードが 1 本だけのため無い |
| ドライバ名 | 委 USE -l（全体） | 委 install | 委 stop | 委 detach | × | 個別照会は USE に無く全体一覧で代替。HDDRV の stop/detach は USE が拒否（作法が無い） |
| FD0／RD0／RD1 | ○ 自前＋MINFO | × | × | × | × | 着脱・停止の概念が無い。データ移動は DD／COPY、初期化はシェル `i`／FSUTIL 等 |
| HD0 | ○ 自前（静的） | × | × | × | × | 組み込みは `/dev/hddrv install` 側。容量照会（cf_ctl 8）の取り込みは未実施 |
| MM0／EM0／EM1／GR0／SG0／SYS | ○ 自前（静的） | × | × | × | × | 台帳操作は DDMAP の領分（init/dir/alloc 等）。DEVCTRL へ写すと二重管理になる |
| NULL／ZERO／CON | ○ 自前（静的） | × | × | × | × | 常時存在する擬似デバイスで開始・停止が無い。CON の停止は画面・キーを殺すため作らない |
| MML | ○ 自前（静的） | × | × | × | × | 組み込みは `/dev/mmldrv install` 側。演奏は `/DEV/MML` 書き込み |
| GRAM／EMM（`/DEV/GRAM`・`/DEV/EMM`） | × | × | × | × | × | デバイス名自体が未実装（§3.7.7 未実装事項）。名前解決が着地したら行を足す |
| 名前付きパイプ（`/DEV/PIPE/<署名><順>`） | 委 PIPE info | 委 PIPE create | × | 委 PIPE remove | 委 PIPE list | 停止に相当する概念が無い（端の開閉は CFIO 側） |
| SE（`/DEV/SE`） | ○ 自前（静的） | × | × | × | ○ block/nonblock | 送受信は `/DEV/SE` 読み書き（cf_ctl 15 記述子・16 poll・19 切替え）。開始・停止の概念が無い |
| PTY（`/DEV/PTY`） | ○ 自前（繋ぎ先・状態） | ○ bind con/jcon/se | × | × | ○ block/nonblock | 停止はコンソールを殺すため作らない。繋ぎ先の開始は各デバイス側 |
| MTB／MTC／MT | 委 MT status | 委 play/rec | 委 stop/eject | ― | 委 MT 全般 | MT0 と同じストリーム。面の違いは種別（MTB/MT=BLOCK、MTC=CHAR） |
| FONT | 委 GFXCTL 現在フォント・セル寸法 | 委 GFXCTL set／reset | × | × | 委 GFXCTL glyph／gaiji get・set | 停止はコンソール文字を殺すため作らない（切り離しは /dev/gfx stop） |
| TDISP | 委 GFXCTL 桁×行・セル寸法 | 委 GFXCTL set COLS [ROWS]（行25／16／12） | × | × | × | 同上 |
| GFX | 委 GFXCTL 面寸法 | 委 GFXCTL install | 委 GFXCTL stop | 委 同左 | 委 GFXCTL clear／show／hide | 描画プリミティブは SYS_GRF_DRAW の領分。DEVCTRL 本体が 0x9000 席を覆うため全て委譲 |

セルフビルドキットについては、平坦 C ツール群に
`DEVCTRL.LST` のような個別キットの慣習が無い（CFILER も
キット無し）ため、空きセルとして記録します。ソースは
`src/devctrl.c` 1 ファイルで、CC＋TLINK の通常手順で
再構築できます。

## 実装メモ

平坦 C プログラム（`src/devctrl.c`、ロード 0x4000、
19,596 バイト）。`tools/ccbuild.py` の平坦 C ツールとして
登録し、crt は CFILER と同じ `ccrt_cc`、サイズ上限は
CFILER 形（0x8000 未満。0xD000 のドライバ席とスタックを
侵さない）です。出力は CFILER と同じく `__cc_conout` 直接で、
stdio はリンクしません。委譲の子（MT 2,454 バイト／
USE 4,889 バイト／USELOOP 3,352 バイト）は戻り実行の
子上限 20,479 バイトに収まります。DEVCTRL 自身はその上限を
超えるため、DEVCTRL から DEVCTRL を呼ぶ入れ子はできません
（必要もありません）。

委譲で PATHRUN が書き換える LASTPROG 記録（0E4C9h、仕様
§2.2 の連続 `G 4000` 再ロード用）は、DEVCTRL の入口で退避し
出口で復元します。これが無いと、委譲の次の `G 4000` が
子（MT 等）を再実行してしまいます（xmil 実測 2026-12-25）。

検証は xmil までで、実機未検証です。
