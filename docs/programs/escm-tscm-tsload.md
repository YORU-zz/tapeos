# ESCM＋TSCM と TSLOAD の機能差分一覧

Tiny Scheme には3つの利用形態があります。共通コア（`src/tscore.inc`）を共有しますが、起動経路・使える原始手続き・メモリ・アリーナ・GC が違います。本書はその差分の一覧です（2026-12-16 時点、SCMCORE 第2版・ゲート v8）。

- **ESCM**：標準シェル TMSH の `L` コマンド。組み込みコア `.SCMCORE`（＋数値塔 `.SCMCORE2`）を 0x9000 へ読み込んで使う常駐形態。詳細は [L：埋め込み Scheme（ESCM）](shell-l.md)。
- **TSCM**：ディスク上の外部コマンドとしての単体版。全部入り。詳細は [TSCM](tscm.md)。
- **TSLOAD**：テープ先頭ローダーに内蔵された単体版。第2段スクリプト（セレクタシェル）を評価する。詳細は [Tiny Scheme](tiny-scheme.md)。

言語仕様そのもの（特殊形式、共通の原始手続き）は [Tiny Scheme 言語仕様](../lang-tiny-scheme.md) を参照してください。

## 一覧

| 項目 | ESCM（`L`） | TSCM | TSLOAD |
|---|---|---|---|
| 起動 | TMSH の `l [式...]`。引数なしで REPL（`scm> `） | `r tscm` → `g 4000 [SCRIPT]`。引数なしで REPL（`tscm> `） | テープ IPL ブート。第2段スクリプトがセレクタシェル（`TS> `）を構成 |
| 前提 | 媒体探索順に `.SCMCORE`（＋`.SCMCORE2`・`.SCMNTA/B/C`・`.SCMCOLD`）。無ければ `NO SCMCORE` | ディスク（shell.d88 収録）。外来形式対応には EMM＋`.CFIO` | テープ（tsboot.cmt）。TOS カーネル不要、素の機械を占有 |
| 位置 | 0x9000–0xC7FF（＋`.SCMCORE2` 席 0xC800、`.SCMNT*`／`.SCMCOLD` 席 0xEFA0） | 0x4000–（常駐像＋`.TSCMOVL` 席 0xEFA0） | 0x2000–（ローダー像） |
| 定義の保持 | `L` 呼び出しを跨いで保持。`(reinit)` で破棄 | プロセス内のみ。終了で消える。`AUTO.SCM` 自動読み込みあり | ブート内のみ。再ブートでリセット。スクリプトは `script-save` でテープへ書き戻し可 |
| 原始手続き | 共通コアのみ（画面・キー・テープ系18個は外され、呼ぶと未束縛） | 共通コア84個＋単体版追加38個＝122個 | 共通コア＋テープ・スクリプト編集系（下記） |
| ファイル入出力 | なし | `load`／`file-read`／`file-write`（各384バイト上限）、ストリーム（記述子0〜3）、`dir-list`、外来形式（CP/M／FAT12／Hu-BASIC、CFIO 経由） | ディスクファイルなし。テープ内ファイルは `tape-scan`／`boot` で選択・起動 |
| スクリプト上限 | REPL 1行は画面幅40文字まで | 引数スクリプト／`AUTO.SCM` は最大16KB（EMM 分割評価）。`load` は384バイト | スクリプトブロック固定4KB（ヘッダ8バイト＋本文）。保存は後方ファイル合計12KBまでのテープ |
| 数値 | Byte／Word／Long／Single（FP5）／Char／BigInt（約77桁、遅延束縛） | Byte／Word／Long／Single（FP5）／Char／BigInt（約77桁） | TSCM と同じ |
| Single／BCD／Double | 型予約のみ、E_BIG | 型予約のみ、E_BIG | 型予約のみ、E_BIG |
| GC | 自動 GC 既定オン（ゲート v8）。弱い intern 表で無参照シンボルも回収 | 既定オフ。`(gc)`／`(gc-mode #t)` で有効化 | なし。バンプ確保のみ、使い切ると E_HEAP |
| アリーナ | cons 160／atom 160／string 160 | cons 1,000セルほか再配分 | cons 1,536セル／atom 512／文字列4KB |
| 機械語連携 | `peek`／`poke`／`call` | `peek`／`poke`／`call` に加え SEGADR、`primitive` 登録 ABI（最大32個） | `peek`／`poke`／`call`（IOCS テーブルも可） |
| 画面・キー | なし（ホスト側が担当） | 共通コアの入出力系 | `display`／`write`／`read-line`／`read-key`／`clear`。40桁固定 |
| システム機能 | `(reinit)` | `exec-program`、`env-get`／`env-set`、`chdir`、`guard`、協調型スケジューラ（`spawn`／`sem-*`）、`command-line`、`exit` | `exit-menu`（素メニューへ）。スクリプト検証失敗時は素メニューへフォールバック |
| 他言語からの呼び出し | TinyBASIC／SmallC／YAHBI／CC が同じ `.SCMCORE` を共有（ゲート経由） | なし（単体実行のみ） | なし |
| 副作用 | 0x9000–0xC7FF を上書き（メインメモリプール等と競合） | TMSH 前面と 0x9000–0xCFFF の常駐物を上書き。`.SCMCORE` と併用不可 | 機械全体を占有。TapeOS へは `boot` でテープ内プログラムを起動して移る |
| エラー表示 | `ERR xx`（16進） | `ERR xx`（16進）。スクリプトは打ち切り、REPL は継続 | エラーで素メニューへ戻る |

## TSLOAD だけの手続き

テープ・スクリプト系：`tape-scan`、`boot`、`load-string`、`script-text`、`script-len`、`script-save`、`script-save-current`、`exit-menu`。スクリプト編集系：`block-ref`、`block-set!`、`block-splice!`、`block-find`、`block-line-start`。これらは ESCM では外され、TSCM にはありません（TSCM はディスクファイル系が代わりです）。

## TSCM だけの手続き

ファイル系、SEGADR 系、`primitive`、GC 系、スケジューラ系、システム系の38個です。内訳は [TSCM](tscm.md) の「追加の原始手続き」を参照してください。ESCM／TSLOAD にはありません。

## 使い分け

- ちょっとした計算・定義を残しながらの対話：ESCM（`L`）。
- ファイル処理、外部プログラム実行、拡張シェル（TSCMSH）の土台：TSCM。
- ディスクなし・テープだけで Scheme 環境を起動：TSLOAD。
