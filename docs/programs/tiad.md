# TIAD：Tiny Intelligent Action Pad

パッド（部品）を貼り合わせてアプリを作る小さい GUI 環境です。
田中譲氏の IntelligentPad の考え方をテキスト環境で再現したもので、
原作再現ではなく再現側の味付け（作者の趣味枠）です。2026-12-19 の
再設計で、旧 TIAD（スロット伝播言語）は
[TUPL](tupl.md)（Tiny Update Propagation Language）へ改名して
残し、新仕様を TIAD としました。

ソースは `src/tiad.h`＋`src/tiad.c`＋`src/tiad2.c`〜`src/tiad7.c`（CC で書かれた
C プログラム）、収録は専用盤 `images/tiad.d88`（TIAD＋TUPL＋
サンプルアプリ `TIADAPP`＋`SAMPLEPAD`）です。

## 描画モードと編集／実行モード

- 描画モードはテキスト／PCG／グラフィックの3つを想定し、現行は
  **テキストモードのみ実装**です（PCG／グラフィックは空きセル：
  まずテキストで部品とスロットの意味論を固めるため）。
- **実行モード**：表示中のパッドを Tab で選択し、Enter で決定
  します。数値入力・テキスト入力パッドは入力を受け付け、ボタンは
  アクション（コードパッド）を発火し、カウンターは進み、タイマーは
  開始／停止を切り替えます。`E` で編集モード、`T` でタイマーを
  1ティック進め、`W` で保存、`Q` で終了します。
- **編集モード**：Tab でパッドを選択し、`H`/`L`/`K`/`J` で移動、
  Shift 併用でサイズ変更、`A` でパッド追加（種別と名前を入力）、
  `D` で削除、`S` でスロット値変更（`slot=value`）、`V` で
  表示／非表示切替、`R` で実行モード、`W` で保存、`Q` で終了
  します。非表示パッドのスロットはコマンドライン操作（後述の
  引数形式）で変更できます。
- 実行モードで作られたアプリは、各パッドの状態（値・カウンター・
  タイマー・辞書・テキスト）を含めて保存できます。引数形式の
  変更コマンドはアプリファイルへ自動で書き戻します。

## パッドとスロット

全パッド共通スロット：`id`（リードオンリー）、`name`、`x`、`y`、
`w`、`h`、`visible`、`move-left`、`move-right`、`move-up`、
`move-down`（アクションスロット。値を歩数として設定すると移動）、
`parent`、`children[]`、`depth`（リードオンリー）、
`descendants`（リードオンリー）、`kind`。

全アプリに非表示の**ルートパッド**（種別 `root`、名前 `ROOT`、
`visible=0`）が1つだけあり、`parent` の例外はこのルートパッド
だけです。base を含む他の全パッドに `parent` が必須で、
`children[]` はその逆向き表示です。親なしのパッドはルート
パッドへ貼り合わされます。ルートパッドは削除・付け替え・
改名・表示・移動・サイズ変更ができず、実行／編集モードの
画面にも Tab 選択にも現れません（`list`／`show`／`get` では
見えます）。特別なベースパッドは無く、base はルートパッドの
普通の子です。`attach`／`set NAME.parent`／
`set NAME.children` は自己参照・循環・ルートパッドの付け替えを
拒否し、`children` の一括設定は全名前を検証してから動かします
（外れた子はルートパッドへ戻ります）。`detach` と
`set NAME.parent -`（空・`none` も可）は親なしにするのではなく
ルートパッドへ戻す操作です。親パッドを削除すると子はその親
（無ければルートパッド）へ付け替わります。子は祖先の表示状態と
x オフセットを継承しますが、非表示のルートパッドは透明で
配下を隠しません（非表示の基盤の上のパッドは実行モードで
表示・選択されません）。`ROOT` は予約名です。

| 種別 | 固有スロット | 動作 |
|---|---|---|
| root | （固有スロットなし） | 非表示のルートパッド。全アプリに1つだけ自動で用意され、親なしはこのパッドだけ。追加・削除はできません |
| base | title, updates（読取専用）, value（読取専用、updates と同値） | 貼り合わせの基盤かつ更新伝播の分配用パッド。配下の calc 再計算がこのパッドを通って分配され、`updates` がその回数を数えます。base の入れ子も可 |
| label | text | `{NAME}`／`{NAME.slot}` 参照を描画 |
| numin | value, min, max | 数値入力。範囲へクランプ |
| textin | text, max-lines, lines[], ime-on | テキスト入力。lines は `|` 区切り |
| button | text, action, pressed | Enter／press で action のコードパッドを発火 |
| calc | expr, value（読取専用） | 式を評価。参照先が変わると伝播して再計算 |
| dict | 任意のキー | キー＝スロットとして読み書き |
| timer | interval, count, running, action | tick で進み、interval 到達で action 発火 |
| counter | value, step, min, max | inc／dec／reset、Enter で進む |
| code | source, runs | 文を実行（後述） |

対称性の空きセル：PCG／グラフィック描画、ime-on の実 IME 連携
（スロットは保持のみ）、タイマーの実時間駆動（現行は tick 明示）、
浮動小数点、表計算・MDB 接続。理由はテキストモード第一版の
範囲として明記します。パッド複製は `dup` コマンドで対応済みです。

式は整数、パッド参照、`+ - * / %`、括弧、単項マイナスです。
コードパッドの source は `;` 区切りの文で、
`set NAME.slot = 式`、`inc NAME`、`dec NAME`、`reset NAME`、
`print テンプレート` が使えます。任意コマンド実行は像の席上限
（40,960B）で rexec が入らず空きセルです（TUPL 側は対応済み）。

## アプリファイル形式

1行1指示のテキスト形式です。`;` 行はコメントです。

```
mode text
pad root ROOT 0 0 40 25 0
pad base MAIN 0 0 40 25 1
pad numin PRICE 1 3 12 1 1
pad calc TOTAL 1 5 12 1 1
set PRICE.value 250
set TOTAL.expr PRICE + PRICE * 10 / 100
child ROOT MAIN
child MAIN PRICE
child MAIN TOTAL
```

`parent PRICE MAIN` の形（子が先）も読めます。保存形は
`pad root ROOT ...` 行＋`child` 行で、ルート行の無い旧ファイルも
読込時にルートパッドが用意され、親なしパッド（旧形式の最初の
base を含む）はルートパッドへ貼り合わされてそのまま使えます。
逆に新形式ファイルは旧 TIAD では読めません（種別 `root` が
未知のため）。循環する貼り合わせを含むファイルは読込エラー
です。base の `updates` は状態として保存されます（読込時の
再計算は数えません）。

上限はパッド24件（ルートパッドを含む）、辞書項目32件、
名前12文字、テキスト64文字、
アプリファイル3KBです。アプリファイルは旧FSサービス経由のため
ルートのみ、名前は1〜10文字です（TPYTHON と同じ形）。

## 起動

```
TIAD -V
TIAD new APP.TAD
TIAD APP.TAD list
TIAD APP.TAD show PRICE
TIAD APP.TAD get TOTAL.value
TIAD APP.TAD set PRICE.value 300
TIAD APP.TAD add button BUY 1 11 12 1
TIAD APP.TAD del BUY
TIAD APP.TAD move PRICE 1 0
TIAD APP.TAD move-left PRICE
TIAD APP.TAD resize PRICE 16 1
TIAD APP.TAD attach MAIN PRICE
TIAD APP.TAD detach PRICE
TIAD APP.TAD visible PRICE 0
TIAD APP.TAD press BUY
TIAD APP.TAD dup PRICE PRICE2
TIAD APP.TAD tick 5
TIAD APP.TAD inc COUNT
TIAD APP.TAD save COPY.TAD
TIAD APP.TAD run
TIAD APP.TAD edit
```

引数規約（ロードマップ82）に従い、引数形式は対話入力なしで
完走します。対話は `run`／`edit` を明示した時だけです。
`list` の各行には `parent=` と `children=`（直接の子の数）も出ます。変更コマンドは対象パッドと伝播した calc パッドを印字し、
アプリファイルへ保存します。

## 制限

- テキストモードのみです（PCG／グラフィック未実装）。
- 値は整数のみです。実機未検証です（xmil 実走で確認）。
