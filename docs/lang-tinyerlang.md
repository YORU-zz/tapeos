# Tiny Erlang（TERL）言語仕様

Erlang の互換サブセットです。並行系代表として、
プロセス（`spawn`／`!`／`receive`）を核に、
パターンマッチする関数節、ガード、リスト／
タプル／アトム、`fun` クロージャを載せています。
整数は 16 ビットのみ、文字列は Erlang と同じく
整数のリストです。展示入りは未判断です。

## 使い方

- `r terl` → `g 4000 HELLO.ERL`
  （`main/0`、`main/1`（引数リスト付き）または
  `start/0` を実行）
- `g 4000 -eval "io:format(\"hi~n\")."`
- 引数なしはシェル（式を `.` で終える、
  束縛は保持、`q().` で終了、`f().` で束縛消去）
- `-V` バナーのみ、`-h` 使い方

引数形式ではプログラムの出力以外は表示しません
（82 規約）。スクリプト上限は 1,536 バイト、
読み込みはルート直下 10 文字名（旧 FS
サービス）です。常駐 31,620 バイト＋
オーバーレイ `.TE1.OVL`〜`.TE7.OVL`（席 0xC000）
が起動ドライブのルートに必要です。収録は専用盤
`images/terl.d88`（サンプル HELLO.ERL 入り）です。
実機未検証（xmil 実走まで）。

## 対称性・網羅性マトリクス

| 領域 | 載せたもの | 空きセル（理由） |
|---|---|---|
| プロセス | `spawn/1,3`、`spawn_link/1,3`、`link/1`、`unlink/1`、`self/0`、`Pid ! Msg`、`receive`（選択的受信）、`receive ... after`、`exit/1,2`、`is_alive/1` | `register/2`・名前送信、`monitor`、`process_flag(trap_exit)`、分散（`node`・`rpc`）は未実装 |
| 関数 | 複数節＋パターンマッチ＋ガード、再帰、`fun` クロージャ（複数節・ガード付き）、`fun name/arity`・`fun mod:name/arity`、`apply/2` | 名前付き fun（`fun F(X) -> ... end`）は未実装 |
| 制御 | `case`、`if`、`andalso`／`orelse`、`=` マッチ | `try/catch`、`begin/end`、リスト内包表記は未実装 |
| データ | 整数、アトム、リスト `[H\|T]`、タプル、文字列、pid、fun、`true`／`false` | 浮動小数点（`/` は整数除算）、マップ `#{}`、バイナリ `<<>>`、レコードは未実装 |
| 演算子 | `+ - * div rem`、`== /= =:= =/=`、`< =< > >=`（項順序）、`++ --`、`band bor bxor bsl bsr bnot`、`and or xor not` | 厳密な数値型区別なし（整数のみ） |
| BIF | `length hd tl element tuple_size abs min max`、`is_integer/is_atom/is_list/is_tuple/is_pid/is_boolean/is_function`、`atom_to_list list_to_atom integer_to_list list_to_integer` | `is_float/is_map/is_binary` 等は型自体が無い |
| モジュール | `io:format/1,2`（`~p ~w ~s ~B ~c ~a ~n ~~`）、`io:put_chars/1`、`io:nl/0`、`io:get_line/0,1`、`lists:map/filter/foreach/foldl/foldr/reverse/sum/seq/member/append/sort/nth/last/flatten`、`string:uppercase/lowercase/length`、`erlang:` 前置 | `file:`、`timer:`、`gen_server` 等 OTP は未実装 |

## 実行モデルと上限

- 協調スケジューリング（プリエンプションなし）。
  同時プロセス最大 4、メールボックス 16 通／
  プロセス。`receive` でだけブロックします。
- 全プロセスが `receive` 待ちでタイムアウトも
  無い場合は deadlock エラーです。主プロセス
  （`main`）が終わると VM は終了します
  （残ったプロセスは打ち切り）。
- リンク先が `normal` 以外で死ぬと、リンクした
  プロセスも同じ理由で死にます（trap_exit
  未実装）。生成プロセスのクラッシュは VM を
  止めず、リンク経由でのみ伝播します。
- 値ヒープ 600 セル／環境 300 セルで、
  マーク＆スイープ GC が回収します。AST 上限
  450 ノード、フレーム 32／プロセス。
  `after` の単位はミリ秒指定ですが、実時間では
  なくスケジューラのスライス換算です。
- パターンの繰り返し変数は等値検査します。
  本体中の `=` は後続の式へ束縛を伝播します
  （シェルでは再束縛で上書き。Erlang 本来は
  再束縛不可ですが、シェル互換を優先）。
