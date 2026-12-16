# TSCMSH：拡張シェル（TSCMSH＋SHBODY.SCM）

## 用途

Tiny Scheme の単体版 [TSCM](tscm.md) のコピーリネームビルド
（同一ソース `src/tscm.z80` を `SHVARIANT=1` でビルド）と、
Scheme で書かれたシェル本体 `SHBODY.SCM`
（ソース `src/shbody.scm`、約7.4KB）の組み合わせです。
システム機能（外部プログラム実行、エラー捕捉、終了コード、
自動読み込み）は TSCM 本体側に取り込まれており、素の TSCM
でも使えます。TSCMSH 側の差分は、自動読み込みファイルが
`AUTO.SCM`（任意）ではなく `SHBODY.SCM`（必須）であることと
バナーだけです。`images/shell.d88` に収録されています。

## 形式

```
r tscmsh
g 4000 [SCRIPT [ARGS...]]
```

- 起動シーケンス：`AUTO.SCM`（あれば Scheme として評価。
  `dialog-handler` の設定などに使えます）→ `AUTO.SH`
  （あればシェルスクリプトとして実行）→ 引数スクリプト、
  引数が無ければ対話ループ（プロンプトは環境変数 `PS1`、
  既定 `sh> `）。
- `SHBODY.SCM` が無いディスクでは `NO SHBODY.SCM` と表示して
  終了します。
- 引数スクリプトは対話入力なしで完走します（82規約）。
  スクリプト名は `$0`、後続引数は `$1`〜`$9` です。

## シェル言語

- 連続実行：`;`、`&&`、`||`（終了コードで判定）。
- 制御文：`if`／`then`／`else`／`fi`、`while`／`do`／`done`。
  条件はコマンドの終了コードです。比較・演算は組み込み
  `calc` が Scheme 式を評価します（例 `calc (+ 40 2)`、
  `if calc (< 1 2)`、`while calc (< $I 3)`）。
  `calc` の終了コードは、値が `#f` または数値0なら1、
  それ以外は0です。
- 組み込み：`echo`、`set VAR value`、`VAR=value`、`exit [n]`、
  `sh SCRIPT [ARGS...]`、`calc EXPR`、`read VAR`、`dialog TEXT`、
  `err`（エラーバッファ表示）、`cd PATH`（カレント
  ディレクトリ設定。引数なしでルート）、`pwd`（FSUTIL を
  実行して表示）。
- `PATH`／`LIBPATH` はシステム共有状態（interface-spec
  §3.7.4）で、`set`／代入／`$PATH` 展開がそのまま
  読み書きします。
- 環境変数：`$VAR`（トークン全体が `$...` の場合のみ展開。
  埋め込み展開と引用符は v1 では未対応）、`$?`（直前の
  終了コード）、`$0`〜`$9`。
- リダイレクト：組み込みコマンドへの `>`、`>>`、`<` は
  Scheme 層で処理します。外部コマンドのリダイレクトは
  stdio 基盤（ロードマップ103、`src/stdiolib.inc`）の
  受け口が用意できましたが TSCMSH 側の結線が未了のため、
  v1 では `redirect: stdio (103)` をエラーバッファに
  入れて終了コード1で明示的に失敗します。
- 外部コマンド：カレントドライブのネイティブ形式
  （FS1／TOSD）プログラムを実行し、終了コードを受け取ります。
  裸の名前は PATH→LIBPATH の順に検索し（§3.7.4）、
  ver.1 サブディレクトリのプログラムも実行できます。
  パス形式の名前は直接解決します。見つからない場合は
  エラーバッファに `NO EXEC NAME`、終了コード127です。外来形式ディスク上のプログラム実行は
  v1 対象外です。外部実行には EMM が必要です（TSCM の
  像＋アリーナ＋EPOOL 席（0x4000–0xDFFF）を EMM へ退避してから実行し、戻ります）。
- エラーバッファ：直近のエラーメッセージをメモリ上の変数と
  環境変数 `ERRMSG` に保持し、`err` で表示します
  （IOCS クリップボード基盤との共有は将来）。
- ダイアログ受け口：`dialog TEXT` は、`AUTO.SCM` 等で
  Scheme 変数 `dialog-handler` に関数が設定されていれば
  それを呼び、無ければ `[TEXT]` と表示してキー待ちします。

## 制限（v1、実測）

- アリーナ制約のため、`.SH` スクリプトの実用上限は
  おおよそ200バイト前後です（341バイトの全入りスクリプトは
  出力前に ERR 05＝ヒープ枯渇になりました。行単位で逐次
  実行し、`if`／`while` ブロックだけをバッファします）。
  長い処理は `sh` で分割してください。
- `for`、`test`／`[`、`help`、`env`、`unset`、`export`、
  `true`／`false`、`scm` 組み込みはありません
  （比較は `calc`、真偽は終了コードで表します）。
- 数値塔（SCMCORE第2版）：TSCMと共通でByte／Word／Long／Char／BigInt（約77桁まで）が使え、結果は最小型へ正規化されます。Single／BCD／Doubleは型予約のみでE_BIG、`#\c`はCharacter型です（破壊的変更）。`calc`でも同じです。cons容量は1,120セルです。
- TSCM の言語サブセットの注意：名前付き `let` と `letrec`
  は無く、`cond` は使えません（入れ子 `if` で書きます）。
  `let` の束縛値がクロージャ呼び出しの場合も壊れるため、
  即時 lambda 形式を使ってください。

## 関連文書

- [TSCM：単体版 Tiny Scheme](tscm.md)
- [Tiny Scheme 言語仕様](../lang-tiny-scheme.md)
