# TapeOS（Sharp X1 版）

> **暫定版 DOS（2026-12-11）** ― TapeOS の暫定版は、
> ディスク OS としての体裁が揃ったため、本版から
> 「暫定版 DOS」と位置づけます。内容は予告なく変更
> されることがあります。
>
> 本版でできること:
> - 本リポジトリの X1 版標準シェルと、FS1 ファイルシステム
>   （FD 127 エントリ、空き領域索引、従来形式との相互運用）。
>   プロジェクト内では MZ-80B／MZ-80K／PC-8801 版も
>   同じ仕様で動作します。
> - 外来形式ディスクの読み書き: **CP/M（X1-2D）／
>   FAT12／Hu-BASIC（S-OS のディスクを含む）** を
>   FDIR（判定と一覧）／FCOPY（TOSD との双方向コピー、
>   Hu-BASIC 上のファイル削除）／FNEW（ブランク
>   ディスクの初期化）で扱えます。判定は読み取り
>   専用です。書込み前に確認（ゲート）があるのは
>   CP/M への書込みだけで、FAT・Hu-BASIC への
>   書込みには確認がありません（下記の注意書きを
>   参照）。
> - TinyBASIC／SmallC／Tiny Scheme、エディタ
>   （SCED／MCED）、アセンブラ（EDAS／NEWASM）、
>   表計算（CALC）ほかのツール群。
> - Hu-BASIC 互換インタープリタ **YAHBI**（ヤービくん）:
>   起動ディスク1枚で BASIC の Ready プロンプトから
>   当時のプログラムが書けます（`images/yahbi.d88`）。
>
> 「暫定版」とする理由: リアルタイムカーネル（ROS
> 世代）は未着手であり、S-OS／CP/M のプログラム実行
> （互換レイヤ）も今後の課題です。検証はエミュレータ
> 上で行っており、実機 X1 での動作は未検証です。

本リポジトリは暫定版の配布場所で、再現プロジェクト完了後の
本公開の際には、正本リポジトリへ統合／移行される予定です。
移行先と方法は本公開の時点で告知します。
実機で試された方の動作報告を歓迎します（GitHub の Issue
テンプレート「実機動作報告」をご利用ください）。

> **⚠ 外来形式ディスクへの書込みについての注意**
>
> - 書込みを行う前に、対象ディスク（イメージ）の
>   **バックアップを必ず取ってください**。
> - 形式の判定には推測（ヒューリスティック）を含むものが
>   あり、誤った形式のまま書き込むとディスクの内容を壊す
>   恐れがあります。外来形式への書込みは**自己責任**で
>   お願いします。
> - **FCOPY の D（Hu-BASIC 上のファイル削除）には確認が
>   なく、削除したファイルは元に戻せません。**
> - 書込み前に確認（ゲート）があるのは **CP/M への書込み
>   だけ**です。FAT・Hu-BASIC への書込み、FCOPY の D、
>   REBUILD には確認がありません。

TapeOS は、カクヨム連載小説『還暦間際のオッサンが8Bit時代に戻って
不完全燃焼をやり直す話』（辺根除音 氏）に登場する架空の OS
「OUROBO/ROS」の前身として描かれた、テープ時代のシングルタスク OS です。
本リポジトリは、その TapeOS を実在のレトロ PC **Sharp X1** 向けに
再現したソースツリーです（OUROBO/ROS 再現プロジェクトの一成果物）。
なお、本プロジェクトは原作者の公認を受けたものではなく、
**非公式のファン制作**です。

TapeOS というもの自体――何を再現し、どういう考え方で作り、どこへ
向かっているか――については
[`docs/about-tapeos.md`](docs/about-tapeos.md) にまとめています。
まず全体像を掴みたい方はそちらからどうぞ。

とにかく試したい方は、まず `make images` でイメージを生成して
ください（生成物 `images/*` は git 管理外です。変更が無ければ
再ビルドは走りません。詳細は[ビルド](#ビルド)）。パッチ版 xmil コアと RetroArch で `build/shell.d88` を
起動する手順は[起動方法](#起動方法)にまとめています。
root／uni／uni2／uni3／shell／fd／man／man2／man3／man4／cc／cc2／cc3 は
FS2 階層ボリュームで、コマンドは `/BIN` にあります
（実行は TISH 外部実行／PATHRUN `-x` が正規経路。単機能専用盤は
平置きのままです。interface-spec §3.7.2・§3.7.6）。

文書の一覧は[ドキュメント目次](docs/INDEX.md)にまとめています。

## 対象機種

**対象は Sharp X1 のみです。**

プロジェクト内には MZ-80B／MZ-80K 版と PC-8801 版の TapeOS も存在
しますが、本公開の範囲には含めていません（他機種版は本公開または
後続のスナップショットで扱います）。

## 構成

TapeOS は「機械語モニタ＋α」（原作作中の自己評）――モニタシェルを
中心に、IOCS（入出力コールインタフェース）、FD／テープ／RAMDISK の
メディア層、TOSD ファイルシステムを持つ小さな OS です。

- **標準シェル TMSH**（TOSカーネルの一部として組み込まれた標準シェル。
  `src/tapeos.z80` → `src/shell.inc` ほか）：メモリ操作、
  ロード／実行、メディア操作などのコマンド群。拡張 IOCS による
  メモリ管理（EP.31 由来）や常駐デバッグスタブも含まれます。
- **IOCS**：アドレス固定のジャンプテーブル経由で呼ばれる入出力
  インタフェース。FD（TOSD 形式）、カセットテープ、EMM 上の
  RAMDISK を扱います。テーブルは全機種とも 36 エントリに
  拡張されています。X1 系には RS-232C ボード経由のシリアル
  入出力（SIN／SOUT／SPOLL）があり、BEEP、リアルタイム
  クロック取得（RTGET）、ブレーク検出（BREAK）の本体を持ち
  ます。標準シェルには日付時刻を表示する C コマンドがあります。
  席 31 は MINFO（デバイス記述子の照会：目録ヘッダの自己
  記述を実効値で返す読み取り専用コール）、席 32 は ARGADR
  （コマンドライン引数バッファのアドレス返却）、席 33 は
  SHLSVC（シェルサービス表の照会）、席 34 は X1 classic の
  EPADR（EMM プール）、席 35 は X1 classic の NMADR
  （名前参照サービス：プール領域を名前で解決する
  FIND／ENSURE／ALLOC／FREE／QUERY。interface-spec §2.8）
  です。目録ヘッダは初期化時にデータ開始位置・総ブロック数
  などを自己記述するようになっています（従来形式のディスク
  もそのまま読めます）。
- **テープの WAV 相互運用**：テープイメージの相互運用形式は
  WAV です。パッチ版 xmil コア（別リポジトリ）が clean な
  PCM WAV の再生／録音に対応し、ホスト側ツール
  `tools/wavclean` が汚れた WAV（DC オフセット・レベル
  変動・極性反転・ノイズ）の正規化と `.cmt`⇔WAV 変換を
  担います。素の X1 が標準 WAV テープから CMT ブートする
  実演が可能です。
- **同梱プログラム**（TOSD プログラムとして標準シェルから読み込み）：
  - EDAS ― エディタ／アセンブラ（`src/edas.z80`、統合版：RELOC 対応常駐＋`Z` コマンド）。`Z` コマンドで逆アセンブラを内蔵します。デコード部は単体版 DISASM と共有ソース（`src/disasm_core.inc`／`src/disasm_util.inc`）で、モジュール `.EDIS`（`src/edis.z80`、0x9000 配置）を `Z` が読み込んで実行し、結果をテキストバッファへ直接追加します。そのまま編集して `B` で再アセンブルできます。起動引数 `g 4000 SRC [OUT]`（読込＋アセンブル）と `g 4000 -z ...`（Z の即実行）にも対応します
  - NEWASM ― オンマシンアセンブラ（`src/newasm.z80`）。`TOSOBJ`／`EXT`／`PUB` で TOSOBJ 1 オブジェクト出力もでき、CC `-S` 出力の手入れ・再アセンブルとアセンブラ記述モジュールの SAR ライブラリ収録に対応します
  - SCED ― スクリーンエディタ（`src/sced.z80`）。テキストバッファ管理と表示層は MCED と共有のコア（`src/edcore.inc`）を使っており、モード付きのコマンドライン操作（`:e` / `:w` / `:q` など）が特徴です
  - KSCED ― 漢字表示対応 SCED（同じ `src/sced.z80` の `KJ_ED=1` ビルド、ロードマップ227）。SJIS 文書を漢字グリフで表示しペア単位で編集できます。NORMAL の `Z` で SKK ローマ字変換の出力先を全角ひらがな／全角カタカナへ切替でき（ロードマップ228）、INSERT で大文字から始める SKK 方式かな漢字変換（候補表示・送り仮名対応、ロードマップ229）で日本語文を入力できます。表示・入力・変換オーバーレイは `.KJOVL`（`src/kjovl.z80`）で、フォントは MDV と EMM プールの名前確保を共有し、辞書 `.KJDICT`（SKK-JISYO.S 由来の小辞書、GPL の別ライセンスデータ）は初回変換時に EMM プールへ遅延ロードして常駐します
  - MCED ― MicroEmacs 風エディタ（`src/mced.z80`）。モードレスな Emacs 系操作（C-k キル／C-y ヤンク、リージョン、検索、C-x プレフィクス）で、SCED とは別プログラム。テキストバッファ管理と表示層は SCED と共有のコア（`src/edcore.inc`）で、相違点は条件分岐で切り替えます。ファイル形式は SCED と互換
  - MDV ― Markdownビューワー（`src/mdv.z80`）。実用サブセット（ATX 見出し、リスト、引用、コードフェンス、水平線、強調・コード・リンクのインライン装飾）を属性色で描画します。リンクはファイル間ジャンプ、`#アンカー`、履歴で戻る、参照スタイルリンクに対応し、`e` キーでエディタに渡して編集・保存してから閲覧へ復帰できます（チェーン先は `MDV.CFG` で選択でき、同梱設定では KSCED）。漢字表示（ロードマップ203）はオーバーレイ `.MDVOVL`（`src/mdvovl.z80`）が担い、フォントは EMM プールの名前付き割当てに常駐します。サンプル文書は `src/INDEX.MD` / `src/GUIDE.MD` / `src/REF.MD` / `src/JIS.MD` / `src/KANJI.MD`
  - CALC ― 表計算（`src/calc.z80`）。VisiCalc 級の最小集合：数値／ラベル／式（A1 参照・四則・括弧・SUM/AVG/COUNT）、名前付きセル（`&名前 式` で定義、`&名前` と `(CELL 列 行)`／`(COL 参照)`／`(ROW 参照)` で参照）、S 式モードと S 式割付けボタン、十進 BCD 演算（有効数字 10 桁）、TOSD 保存／読込、CSV 入出力。サンプルは `src/SAMPLE`（シート）/ `src/SAMPLE.CSV`
  - CALCCFG ― CALC の設定プログラム（`src/calccfg.z80`）。キー読み替え・開始セル・見出し色・列幅・終了確認などを編集し、設定ファイル `.CALC.CFG` へ保存します。CALC が起動時に読みます
  - EXCALC ― CALC の拡張オーバーレイの標準モジュール（`src/excalc.z80`、契約は `src/calc_ex.inc`）。関数 MIN／MAX、CSV 入出力、ボタンの GRAPH／LOADCSV／LOADIF 形式を提供します。`/` `E`／`/` `I` の CSV では自動で読み込まれるため通常は意識する必要がありませんが、ボタンの形式は常駐か EMM 登録が必要です。モジュール無しでも CALC 本体は必須機能で完結して動きます（CSV は `NO EXCALC` で明示的に失敗します）
  - EXCSFX ― CALC の副作用系特殊形式モジュール（`src/exsfx.z80`）。ボタンの GOTO／SET／SETF／STORE／MERGE／INSROW／DELROW 形式を提供します。自動読込は無いので `/` `X` で一度読み込んで使います（EMM プール環境では登録後は自動で差し替えられます）
  - EXCLAY ― CALC のレイアウト設定モジュール（`src/exclay.z80`）。`/` `W`（列幅）と `/` `F`（セルの寄せ・前景色・反転）の設定 UI、貼り付けの参照ずらし変換、`/` `M` の設定プロンプト、入力中の Ctrl+Y セル指定を提供します。レイアウト描画は本体側なので、設定後はモジュール無しでも表示され続けます（変更時に自動読込されます。背景色は反転で付けます）
  - PRT ― プリンタドライバ（`src/prt.z80`、共有コア `src/prt_core.inc`）。TOSD ファイルを ESC/P 互換プリンタへ印刷します。テキストはそのまま（単独 LF は CR LF に展開）、先頭バイトがタグ `B` のファイルはタグ付きビットマップ（幅・高さ各 LE16＋行優先ビット列）としてビットイメージ印刷します。X1 では 8255 PPI（1A00h–1A03h、BUSY はポート B bit3、ストローブはポート C bit7 の BSR 制御）を直接駆動します。サンプルは `src/PRTSMP.TXT` / `src/PRTSMP.BMP`
  - TBC / YAHBC / TBI ― TinyBASIC コンパイラ（YAHBC は引数形で成功時無言のスクリプト向け前面、`docs/programs/yahbc.md`）／インタープリタ（`src/tbc.z80`、`src/tbi.z80`、共有コア `src/tbcore.inc`、X1 ライブラリ `src/tblib.z80`）。X-BASIC 風方言（関数定義の集合、int/char、再帰、配列、print/input/stick/vsync など）。TBC は TOSR 実行ファイルを出力し、TBI は関数単位の遅延 JIT で即実行する。ファイル入出力は共通モジュール CFIO（`src/cfio.z80`、TOSD ファイルとして 0x9000 へ自動ロード。SCMCORE と相互排他）経由で `fopen("名前", モード)`／`fclose`／`fgetc`／`fputc` が使え、TOSD／FS1・CP/M・FAT12・Hu-BASIC の各形式ディスクを読み書きできます（CP/M 書き込みはコンソール確認ゲート付き。サンプル `src/fio.tb`）。サンプルは `src/fib.tb` / `src/calc.tb` / `src/game.tb` など
  - SCC / SCI ― Small-C コンパイラ／インタープリタ（`src/scc.z80`、`src/sci.z80`、共有コア `src/sccore.inc`、X1 ライブラリ `src/clib.z80`）。Small-C サブセット（int/char、1段ポインタ、配列、再帰、構造化制御、#include/#define、printf/getchar など）。SCC は TOSR 実行ファイルを出力し、SCI は関数単位の遅延 JIT で即実行する（コンパイラと実行結果は完全一致）。TinyBASIC との双方向変換ツール `tools/bascvt` 付き（共通サブセット外は変換不可として報告される）。ファイル入出力は共通モジュール CFIO（`src/cfio.z80`、TOSD ファイルとして 0x9000 へ自動ロード。SCMCORE と相互排他）経由で `fopen`／`fclose`／`fgetc`／`fputc` が使え、TOSD／FS1・CP/M・FAT12・Hu-BASIC の各形式ディスクを読み書きできます（CP/M 書き込みはコンソール確認ゲート付き。サンプル `src/fio.c`）。SCI 対話モードの `/s` では Scheme 駆動フロントエンド（ロードマップ158、ドライバ `src/scdrvcore.inc` 等、サンプル `src/fe0.scm`）が使えます。サンプルは `src/fib.c` / `src/calc.c` / `src/game.c` など、変換 corpus は `src/cvsum.tb`＋`src/cvsum.c` ほかの対照ペア
  - DISASM ― Z80 逆アセンブラ（`src/disasm.z80`、デコード部は EDIS と共有の `src/disasm_core.inc`／`src/disasm_util.inc`）。TOSD ファイルまたはメモリ範囲を、NEWASM／EDAS で再アセンブル可能なソースへ変換します。全命令（CB／ED／DD／FD プレフィックス含む）に対応し、範囲内の制御フロー飛び先には自動でラベルを生成します。コード／データの区別は DATA 範囲の指定によります。再アセンブルでバイト一致しない非正規エンコーディングは DB として出力する方針で、出力は常に対象とバイト一致します
  - RDBG ― 単独デバッガ（`src/rdbg.z80`、ビルドは `tools/mkrdbg`）。TOSR 形式の自己再配置プログラムで、ディレクトリのロードアドレスを変えれば任意のページ境界アドレスで動作します。メモリ表示／変更、全レジスタ表示、RST 方式のワンショットブレークポイント（元バイトの退避・復元つき）、対象プログラムのロードと実行／継続、実行中の Ctrl+F2 キーによる捕獲停止を備えます。逆アセンブル表示（`U` コマンド）は DISASM／.EDIS と共有のデコード部を使います。モニタ埋め込みのデバッグスタブとはページ0ベクタの受け渡しで共存し、終了後はスタブもそのまま使えます
  - 二層リモートデバッガ（第56話）― ターゲット側の最小スタブ RSTUB（`src/rstub.z80`）と、ホスト側の TinyBASIC プログラム RHDBG（`src/rhdbg.tb`）を、RS-232C（i8251）越しのプロトコル RDXP/1 でつなぐ二層構成です。プロトコル仕様は `docs/remote-debug-protocol.md` にあります。バイナリ転送、実行、ブレークポイント停止、レジスタ／スタック表示、リンク越しのメモリ書き換え、再開ができます。フレーム処理は機械語ヘルパ RHIO（`src/rhio.z80`、0xD000 配置）が、16進ダンプの整形は RHFMT（`src/rhfmt.z80`、標準シェルのカーソル表示用予約領域に配置）が担い、RHDBG からは Scheme ゲートの `(call)` で呼びます。自己書き換えを行う検証用デモは `src/rhdemo.z80`、SmallC による代替実装の試作は `src/rhdbg.c` です。キット一式は `images/ep56.d88` に入っています
  - KANJI / HELP ― 標準シェルの K コマンド（漢字表示）と詳細ヘルプを、標準シェルの世代交代で TOSD プログラムへ移したものです（`src/kanji.z80` / `src/help.z80`）。標準シェル本体の H は簡約版になりました
  - Tiny Scheme 2段階ブートローダー ― テープ先頭ローダー（`src/tsload.z80`、最終ロード用チャンク `src/ldfin.z80`）が Tiny Scheme（Z80 アセンブラ製コア、原始手続き 67 個、うち `(random n)`、IOCS RTGET 受け口の `(date)`／`(time)`、機械語ブリッジ `(call addr [hl])` を含む）を内蔵し、直後の固定長スクリプトブロックを検証して評価する。第2段スクリプト（`src/stage2.scm`）が Scheme 自身によるセレクタ／シェルで、スクリプトの保存（テープ全体の再生成）でブート手順が自己進化する。検証用プローブは `src/probe-rand.scm`、テープ作成／解析は `tools/mktape` / `tools/lstape`
  - TSCM ― 単体版 Tiny Scheme（`src/tscm.z80`、コアは `src/tscore.inc` 共有、単体変種の生成は `tools/mktscm`）。`r tscm` / `g 4000 [SCRIPT]` でスクリプト実行または REPL。共通コア67個に加え、ファイル入出力（load／file-read／file-write／delete-file／stream-open・stream-readline・stream-writeline・stream-close（行単位処理）。外来形式ディスク CP/M／FAT12／Hu-BASIC は CFIO を EMM 経由でスワップして対応、ロードマップ116）、SEGADR アドレッシング（4MB空間、EMM 対応）、機械語手続き登録 ABI、明示／自動 GC、協調型スケジューラ、拡張シェル向けシステム機能（外部実行・エラー捕捉・終了コード）の38個を追加した全部入り版です（合計105個）。標準シェルディスク `images/shell.d88` に収録。詳細は `docs/programs/tscm.md`
  - TSCMSH ― 拡張シェル（TSCM のコピーリネームビルド＋Scheme 製シェル本体 `.SHBODY`、ソース `src/shbody.scm`）。`r tscmsh` / `g 4000 [SCRIPT]` で、起動シーケンス（AUTO.SCM→AUTO.SH→引数スクリプト／対話ループ）、`;`／`&&`／`||`、`if`／`while`、`calc` による演算・比較、環境変数、終了コード、エラーバッファ、組み込みリダイレクト、ダイアログ受け口を提供します。標準シェルディスク `images/shell.d88` に収録。詳細は `docs/programs/tscmsh.md`
  - SCALC ― Scheme 製表計算デモ（作中準拠、数式は RPN、ソース `src/scalc.scm`）。`r tscm` / `g 4000 SCALC.SCM` で起動し、Lotus 1-2-3 式「/」コマンド、参照の伝播、循環参照検出、コマンド履歴を提供します。標準シェルディスク `images/shell.d88` に収録。詳細は `docs/programs/scalc.md`
  - FILER ― 簡易ファイルマネージャー（ソース `src/filer.scm`）。`r tscm` / `g 4000 FILER.SCM` で起動し、目録を3列表示して、階層移動（Enter／BS）と fdclone 風の表示／編集／コピー／リネーム／削除／選択実行ができます。目録取得は TSCM の `(dir-list PATH)` 原始手続き。標準シェルディスク `images/shell.d88` に収録。詳細は `docs/programs/filer.md`
  - OBASE ― OUROBase 小さいデータベース（ソース `src/obase.scm`、ロードマップ84）。`r tscm` / `g 4000 OBASE.SCM` で起動し、dBASE 風ドットプロンプトと S 式の両方で作成・挿入・検索・更新・削除ができます。1テーブル＝1ファイル `NAME.OB`（行指向テキスト、384バイト上限の小テーブル専用）、`.export` で CALC 向け CSV 書き出しの受け口付き。標準シェルディスク `images/shell.d88` に収録。詳細は `docs/programs/obase.md`
  - AWK ― TinyAWK（`src/awk.z80`、正規表現エンジン `src/regex.inc` は SED と共有（SED／GREP とも共有））。CSV／テキスト処理の小さい AWK で、BEGIN／パターン／END、`$0`〜`$NF`、NF／NR／FS／OFS、print・代入・四則と比較・連結・if／while／for・next、正規表現の小さいサブセット（リテラル・`.`・`*`・`^`・`$`・文字クラス）を持ちます。数値は16ビット整数のみ。ファイル入出力は CFIO 経由（AWK が自分で読み込みます）で、`FS=","` の CSV 集計（クォート付きフィールド対応）が一級で動きます。`r awk` / `g 4000 SCRIPT INPUT [OUTPUT]`、インライン形式と対話形式もあります。標準シェルディスク `images/shell.d88` に収録（サンプル SUM.AWK／RE.AWK／DATA.CSV は `images/tools.d88` の /SAMPLE）。詳細は `docs/programs/awk.md`、言語仕様は `docs/lang-tinyawk.md`
  - SED ― 小さいストリームエディタ（`src/sed.z80`、正規表現は TinyAWK と共有の `src/regex.inc`）。アドレス指定（行番号／`$`／パターン、範囲、`!` 反転）と `s///`（`g`／`p` フラグ、`&`、任意の区切り文字）・`d`・`p`・`y///`・`q`・`=`、`-n` に対応します。ファイル入出力は CFIO 経由（SED が自分で読み込みます）。`r sed` / `g 4000 [-n] SCRIPT INPUT [OUTPUT]`、インライン形式（`g 4000 s/old/new/ INPUT`）と対話形式もあります。標準シェルディスク `images/shell.d88` に収録（サンプル FRUIT.TXT／FIX.SED は `images/tools.d88` の /SAMPLE）。詳細は `docs/programs/sed.md`、言語仕様は `docs/lang-sed.md`
  - GREP ― テキスト検索（`src/grep.z80`、正規表現は TinyAWK／SED と共有の `src/regex.inc`）。`r grep` / `g 4000 [-nvc i] [-o OUTPUT] PATTERN FILE...` で、行番号・反転・件数・大文字小文字無視、複数ファイル時のファイル名接頭辞に対応します。ファイル入出力は CFIO 経由（GREP が自分で読み込みます）。標準シェルディスク `images/shell.d88` に収録（サンプル FRUIT.TXT／VEG.TXT は `images/tools.d88` の /SAMPLE）。詳細は `docs/programs/grep.md`
  - WC ― 行数・文字数・バイト数カウント（`src/wc.z80`）。`r wc` / `g 4000 [-lwmc] [-o OUTPUT] FILE...` で、既定は行数・文字数・バイト数の3値、文字数は Shift_JIS の2バイト文字を1文字と数えます。複数ファイル時は合計行も出します。ファイル入出力は CFIO 経由（WC が自分で読み込みます）。標準シェルディスク `images/shell.d88` にサンプル（KANJI.TXT）とともに収録。詳細は `docs/programs/wc.md`
  - HEAD／TAIL／SORT ― 先頭／末尾の切り出しと行の並べ替え（共通本体 `src/filter.inc`、2026-12-19 追加）。`r head` / `g 4000 [-n NUM] [-c NUM] [-o OUTPUT] FILE...`（`-n -NUM` は末尾を除く形）、`r tail` / `g 4000 [-n NUM] [-c NUM] [-o OUTPUT] FILE...`（`-n +NUM` は NUM 行目から）、`r sort` / `g 4000 [-rnufbc] [-o OUTPUT] FILE...`。選択範囲はバイト単位でそのまま流し、見出し・末尾改行は足しません。ファイル入出力は CFIO 経由（自分で読み込みます）。標準シェルディスク `images/shell.d88`、UNI# 1枚目、tools.d88 の `/BIN` に収録。詳細は `docs/programs/head.md`、`docs/programs/tail.md`、`docs/programs/sort.md`
  - CAT／MORE／LESS ― テキストファイル表示（共通本体 `src/pager.inc`）。`r cat` / `g 4000 FILE...` でそのまま流し、MORE は23行ページング（SPACE／ENTER／q）、LESS は前後ページング（SPACE／b／j／k／g／G／q、検索なし、上限15,872バイト・1,024行）。表示規則は CRLF／LF／CR 統一、TAB 8桁展開、40桁折り返し、制御バイト `^X`、0x80以上は1文字 `?` 1つ（日本語は MDV／KSCED で）。ファイル入出力は CFIO 経由（自分で読み込みます）で外来形式も読めます。標準シェルディスク `images/shell.d88` にサンプル（PAGE.TXT）とともに収録、CAT／MORE／LESS は `images/uni.d88` にも収録。詳細は `docs/programs/pager.md`
  - MAN ― マニュアルページ表示（`src/man.z80`、2026-12-19 追加）。個別文書 `docs/programs/` 全件をビルド時に `tools/mkmanpages` で Shift_JIS ページ化し、専用 man 盤4枚組（`images/man.d88`／`man2.d88`／`man3.d88`／`man4.d88`、起動可能）に収録。`r man` / `g 4000 NAME...`（MORE キー）、`-k` 索引検索、`-f` whatis、`-w` 所在、`-l` 任意ファイル。日本語表示は JCON 環境で。詳細は `docs/programs/man.md`
  - TVI ― 小さい vi 風スクリーンエディタ（`src/tvi.z80`）。`r tvi` / `g 4000 [0|1] NAME`。EMM・付随ファイル不要の単一バッファ（12,288バイトまで、行長・行数上限なし）、ASCII 専用。NORMAL／INSERT／コマンド行、`dd yy p P u`、`/` 検索、`:w`／`:q`／`:wq` 等。ネイティブ形式（TOSD 旧形式／FS1／RAMDISK）のみ。`images/shell.d88`、`images/fd.d88`、`images/uni3.d88` に収録。詳細は `docs/programs/tvi.md`
  - DIR ― TOSD ディスクの一覧（`src/dir.z80`）。`r dir` / `g 4000 [-v] [0|1] [パターン]`。外来形式専用 FDIR のネイティブ側の対で、ドライブ指定・名前パターン（`*`／`?`）・空きブロック表示・リロケータブル可否マーク（TOSR／WRAP／RREL／----／????）付き。引数形式はバナー無言。`images/shell.d88`、`images/fd.d88`、`images/uni3.d88` に収録。詳細は `docs/programs/dir.md`
  - DATE／TIME／CAL ― 日時・カレンダー（共通本体 `src/datetime.inc`）。`r date` / `g 4000` で `2026-12-15 TUE 14:06:06`、`r time` / `g 4000` で時刻のみ、`r cal` / `g 4000 [MM [YYYY]|YYYY]` で月／年カレンダー（今日に `*`）。時計の源は IOCS RTGET 席（X1 のサブ CPU RTC）で、RTC の無い機種では `NO RTC`（終了コード1、CAL の年月明示は可）。バナーは `-v` のときだけ。`images/shell.d88`、`images/fd.d88`、`images/uni.d88` に収録。詳細は `docs/programs/datetime.md`
  - DIFF／PATCH ― unified diff の作成と適用（共通本体 `src/diffpatch.inc`）。`r diff` / `g 4000 [-u] [0|1] OLD NEW [-o OUT]` で差分を画面／ファイルへ、`r patch` / `g 4000 [0|1] FILE PATCHFILE [-o OUT]` で適用（既定は上書き）。GNU diff/patch と相互運用でき、文脈・削除行の全照合に失敗したら何も書きません（fuzz なし、複数ファイル分は拒否）。引数形式ではバナーを出さず、引数なしは対話形式。入力は各 8,192 バイト・512 行まで。`images/shell.d88`、`images/fd.d88` に収録（UNI# 2 枚組は容量不足で未収録）。詳細は `docs/programs/diffpatch.md`
  - RCS ― 単一ファイルの版管理（`src/rcs.z80`）。`r rcs` / `g 4000 ci FILE [-m MSG]` でアーカイブ `FILE,V` へ版を追加、`g 4000 co FILE [REV] [-o OUT]` で書き戻し、`g 4000 log FILE` で一覧。旧版を `-o` で取り出して DIFF に掛ける形で DIFF/PATCH と連携します。アーカイブはテキスト形式（TRCS1）のスナップショット保存で、全体検証後に書くため壊れたアーカイブは無傷で終わります。引数形式ではバナーを出さず、引数なしは対話形式。アーカイブは 65,535 バイトまで（ストリーミング転送、旧 8,192 バイト上限は撤廃）、FILE は8文字まで。`images/fd.d88`、`images/uni3.d88` に収録。詳細は `docs/programs/rcs.md`
  - TSHELL ― 小さいシェル（`src/tshell.z80`＋再配置スタブ `src/tshellboot.z80`）。`r tshell` / `g 4000 [SCRIPT|-V|-h]`。EMM・Scheme 不要の単純コマンドライン（外部実行と PATH／LIBPATH 検索、`cd`／`pwd`、`;`／`&&`／`||`、`echo`／`set`／`VAR=value`／`drv`／`exit`、環境変数4個、`$VAR`／`$?`）。本体は常駐席 0xD600–0xDF7F へ自己再配置。`images/shell.d88`、`images/fd.d88`、`images/uni3.d88` に収録。詳細は `docs/programs/tshell.md`
  - FSUTIL／PATHRUN ― FS1／FS2 のディレクトリ／リンク操作（`format fs1|fs2` 含む）と、カレントディレクトリ／PATH／LIBPATH の表示・設定・検索（`src/fsutil.z80`、`src/pathrun.z80`。interface-spec §3.7.4）。`r fsutil` / `g 4000 [-v] [0|1] mkdir|rmdir|cd|pwd|which ...`、`r pathrun` / `g 4000 [-v] NAME [DESTHEX]`（PATH→LIBPATH 順に探してロード。標準シェル `r` と TSHELL 外部実行のフォールバック）。`images/shell.d88`、`images/fd.d88`、`images/uni3.d88` に収録。詳細は `docs/programs/fsutil.md`
  - TAR ― ustar アーカイバ（ロードマップ85、`src/tar.z80`、LZRC コーデック `src/lzrc.inc`）。`r tar` / `g 4000 c[z] ARCHIVE FILE...`（作成、`FILE` に `*` で全ファイル）、`t[z]`（一覧）、`x[z]`（展開）、`-d1` で RAMDISK。形式は ustar 互換でホスト GNU tar と相互運用でき、TOSD ロードアドレスは uname 欄の `tosd:XXXX` で往復します。`z` は tar ストリーム全体を LZRC プロファイル0（ACoward 氏の圧縮形式、Unlicense、二次創作コラボ第3弾）で圧縮する形式で、参照実装 `lzrc c0`／`lzrc d` と互換、一覧・展開は自動判別します。FS1／旧形式の両方へ書け、付随ファイル不要です。標準シェルディスク `images/shell.d88` と `images/fd.d88` に収録（UNI# ディスクは容量不足で未収録）。詳細は `docs/programs/tar.md`
  - COPY ― ファイルコピー／ディスク丸ごとコピー（`src/copy.z80`）。`r copy` / `g 4000 元 先 ファイル名 ...`（ドライブは 0=FD、1=RAMDISK、`*` で全ファイル一括）、`g 4000 d [Y]` で FD 丸ごと複写（交換転送＋読み戻し照合、結果は元と同一で起動可能）。名前・サイズ・ロードアドレスを保存し、コピー先は FS1／旧形式の両対応。容量不足・目録満杯・空き目次破損はコピー先を壊さず失敗します。想定運用は起動ディスクを RAMDISK へ移し、FD を保存用に差し替えて結果を書き戻す形です。付随ファイル不要。標準シェルディスク `images/shell.d88`、`images/fd.d88`、`images/uni.d88` に収録。詳細は `docs/programs/copy.md`
  - REN ― ファイル名変更（`src/ren.z80`）。`r ren` / `g 4000 [0|1] 旧名 新名 [Y]`（ドライブは 0=FD、1=RAMDISK。引数なしは対話形式）。TOSD 旧形式／FS1／RAMDISK に加え、CP/M（ユーザー領域・属性ビット保持、書込み前確認）／FAT12（サブディレクトリ内改名可）／Hu-BASIC（型は不変）の外来形式ディスクも自動判定して改名します。ディレクトリ情報だけを書き換え、内容・日時・ロードアドレスは不変、同名宛先への上書きはしません。付随ファイル不要。`images/fd.d88` に収録（UNI# ディスクは容量不足で未収録）。詳細は `docs/programs/ren.md`
  - NEWFILE ― サイズ0ファイルの作成（ロードマップ134、`src/newfile.z80`）。`r newfile` / `g 4000 [0|1] 名前 ...`（ドライブは 0=FD、1=RAMDISK。引数なしは対話形式）。ディレクトリエントリを事前に予約する用途で、データ領域は確保しません（サイズ0・ロードアドレス 0x4000）。対応はネイティブ形式（TOSD 旧形式／FS1／RAMDISK）のみ、旧形式は移行せず旧目録のまま作成。同名ファイルは上書きせず、目録満杯（旧形式15件／FS1 127件）でも綺麗に失敗します。付随ファイル不要。`images/fd.d88` に収録（UNI# ディスクは容量不足で未収録）。詳細は `docs/programs/newfile.md`
  - TLINK ― 機上リンカー（ロードマップ189、`src/tlink.z80`）。TOSOBJ 1 テキストオブジェクトをホスト側 tlink と同じ意味論で機上でリンクします。`r tlink` / `g 4000 [-v] [-d0|-d1] OUT BASE IN1 [IN2 ...]`（入力最大6モジュール）、`@LIST` のリストファイル形式で最大12モジュール。REL は BASE から逐次配置、絶対モジュールは自アドレス、PUB／ABS 解決、EXT 未定義はエラーで出力ファイルを書き換えません。引数なしは使い方表示、成功時無言（`-v` で要約）。付随ファイル不要。`images/shell.d88`、`images/fd.d88`、`images/uni3.d88`、`images/cc2.d88` に収録。TOSAR 1 アーカイブ入力にも対応し、未定義シンボルを定義するメンバーだけを引き込みます。詳細は `docs/programs/tlink.md`
  - SAR ― Small AR（`src/sar.z80`）。TOSOBJ 1 オブジェクトをまとめる TOSAR 1 アーカイブ（`.a` 相当）の作成・一覧・取り出し・削除。`r sar` / `g 4000 [-v] [-d0|-d1] r|t|x|d ARCHIVE.A [MEM...]`。CC ライブラリはこの形式の `CLIB.A` です。引数なしは使い方表示、成功時無言（`t` の一覧を除く）。`images/fd.d88`、`images/uni3.d88`、`images/cc.d88` に収録（shell.d88 は満杯のため未収録）。詳細は `docs/programs/sar.md`
  - TMAKE ― Tiny Make（`src/tmake.z80`＋実行相 `src/tmakeexec.z80`＋共通 `src/tmake-common.inc`）。`r tmake` / `g 4000 [-n] [-B] [-k] [-f MAKEFILE] [-C DIR] [VAR=value ...] [TARGET ...]`。Makefile の変数・パターン／サフィックス／組み込みルール・include・条件分岐を読み、依存関係を深さ優先で処理し、古くなったターゲットのレシピだけ実行します（時刻は FS1 ver.1 の mtime、ver.0／時刻不明では安全側に再ビルド）。依存は LIBPATH→PATH、レシピのプログラムは cwd→PATH→LIBPATH→ルートの順で探します。NEWASM／TLINK／CPP／CC と組み合わせる機上セルフビルド用。判定相は 0x4000、実行相は常駐席 0xC600–0xCF7F へ複写（TISH 席と共有）。`images/cc2.d88`（`/BIN`）、`images/cdev.d88` に収録。詳細は `docs/programs/tmake.md`
  - RMM／BLINK／KEYMON ― キーボードポーリングで駆動される常駐モジュール基盤（ロードマップ104、`src/rmm.z80`／`src/blink.z80`／`src/keymon.z80`、消費者ライブラリ `src/rmmlib.inc`）。プールは ENSURE 需要で自動伸長するので、`r rmm` / `g 4000` でディスパッチャを常駐させてから各モジュールを登録します。BLINK は行入力カーソルの点滅（ロードマップ173の核内暫定単位から移行）、KEYMON はポーリング／押下カウントと Ctrl+T の印トグルを持つサンプルです。RMM 未常駐・停止中は従来挙動と同一です。`images/fd.d88`／`images/uni3.d88` に収録（BLINK は前面成長の容量確保で shell.d88 から移転）。詳細は `docs/programs/rmm.md`
  - HOOKSV／HOOKTST ― IOCS KEYIN／CONOUT 変換チェーンと GETLIN 単一所有のフック管理者（仕様 §2.15、`src/hooksv.z80`、消費者ライブラリ `src/hooklib.inc`）。モジュール側常駐で核は不変。登録・解除は順序自由で、旧方式の解除順序違反による黙った孤児化を防ぎます。`r hooksv` / `g 4000` で導入し、`g 4000 LIST`／`g 4000 STOP` で照会・停止。IME（優先度100）／stdio（優先度200）／JCON（優先度50）は登録者として移行済み。uni3.d88 に収録。詳細は `docs/programs/hooksv.md`
  - JCON／JCONTST ― 日本語コンソールドライバ（仕様 §2.16、`src/jcon.z80`）。HOOKSV の登録者として SJIS ペアを全角2セルで表示し（.MISAKI8 横倍角、漢字 ROM は当面不使用）、GETLIN 行入力で SKK 方式のかな漢字変換ができます。IME は吸収せずチェーンの下流として利用します。フォント／辞書は共有 EMM 割当て MDVFONT／.KJDICT の再利用のみ。HOOKSV 導入後 `r jcon` / `g 4000` で導入、`g 4000 QUERY`／`g 4000 OFF` で照会・解除。uni3.d88 に収録。詳細は `docs/programs/jcon.md`
  - HDDRV／HDDTST ― SASI HDD ブロックドライバ（仕様 §2.17、`src/hddrv.z80`、消費者ライブラリ `src/hddlib.inc`）。原作第128話 X1turbo SASI-IF の延長で、I/O ページ 0x0E のホストアダプタ（xmil コア側デバイス、イメージは `XMIL_HDD_IMAGE`）へ 256 バイトブロック読み書きと容量照会を提供します。モジュール側常駐で核は不変。`r hddrv` / `g 4000` で導入・プローブ。FS2 は `tools/hddimg format` でイメージへ整形でき、2026-12-23 からファイル層の消費者（ドライブ3＝`HD0:`、DIR/COPY/DEL/REN/FSUTIL/TOUCH/DIFF 等、SASI 本体埋込みでイメージ接続のみ。PATH 検索・直接実行は空きセル）が使えます。配布像 `images/tapeos-hd.img`（4MB、中核コマンド群入り）も同梱します。HDDRV は uni3.d88、HDDTST/HDFTST は fd.d88 に収録。詳細は `docs/programs/hddrv.md`
  - MT play／rec＋WAVTAPE ― テープ音声デバイス /DEV/AUX（仕様 §3.7.7／§4.8、CFIO 版10）。音楽テープを MT play して /DEV/AUX を読むと 8000Hz・8ビット・モノラルの矩形波 PCM（X1 のテープ入力は 1 ビットデジタル信号のため音色は残らない）が得られ、WAVTAPE が WAV ファイルとの往復（rec 1〜8秒／play Y）を担います。対称側として AUX へ書きながら MT rec すればテープへ録音できます。ストリーム本体は .CFAUOVL オーバーレイ。WAVTAPE／MT／.CFAUOVL は uni2.d88、WAVTAPE／MT は tools.d88 `/BIN`（.CFAUOVL は `/SHARE`、fd.d88 にも）。詳細は `docs/programs/wavtape.md` と `docs/programs/mt.md`
  - USELOOP／DD／LOTST ― ループデバイス LO0:（仕様 §3.7.7、CFIO 版9）。USELOOP で通常ファイルを LO0: に束縛すると（一瞬のマウント）、その連続区間を生 256 バイトセクタデバイスとして読み書きでき、DD（if=/of=/bs=/count=/skip=/seek=）でセクタコピーや部分パッチができます。ストリーム本体は .CFLOOVL オーバーレイ。LO0: 上のファイル層消費者（DIR／COPY）は後続項目です。ddmap.d88 に収録（.CFLOOVL は fd.d88／tools.d88 `/SHARE` にも）。詳細は `docs/programs/useloop.md` と `docs/programs/dd.md`
  - DEVCTRL ― 統一デバイス管理（仕様 §3.7.7、2026-12-24 ユーザー提案）。`DEVCTRL /dev/<name> <sub> [args...]` が入口で、MT0／FS1T は MT、LO0 は USELOOP、ドライバ名は USE へ戻り実行（EMM プール＋PATHRUN）で委譲し、FD0／NULL 等は info／status を自前で答えます。既存の MT／USE／USELOOP は併存します。ddmap.d88 に収録（MT も同席追加）。詳細は `docs/programs/devctrl.md`
  - MMLDRV／MMLTST ― MML音楽ドライバ（仕様 §2.18、`src/mmldrv.z80`、消費者ライブラリ `src/mmllib.inc`）。PSG 3チャンネルのMMLをコアサービス層（§14.1）経由で演奏し、CTCチャンネル0のIM 2割込み駆動（turbo系）と消費者ポーリング駆動（素のX1）を自動選択します。モジュール側常駐で核は不変。`r mmldrv` / `g 4000` で導入、`g 4000 PLAY` でデモ曲。fd.d88／uni3.d88 に収録（fd.d88 は VSHOOT の BGM 用に 2026-12-19 追加、MON は cc2.d88 へ再配分）。詳細は `docs/programs/mmldrv.md`
  - MATCH3 ― Match 3 tiles Unlimited（`src/match3.z80`）。12×10フィールドに重ねた2×2セルタイルを最大7枚のタワーへ取り、同じ柄3枚連続で消すマッチスリー。ステージ自動生成（解の存在保証）＋連鎖ボーナス＋難易度上昇。PCG層とMMLドライバの最初の消費者で、素のX1でもラスタ同期ライタでPCG表示、GRAM取得時は市松・枠・星屑・カーソル枠のグラフィック背景（他所有者時はテキスト形式へ縮小）、MMLDRV常駐時はBGM＋効果音。`r match3` / `g 4000`、`g 4000 TEST` で自己検証。uni3.d88 に収録。詳細は `docs/programs/match3.md`
  - GGTST ― GGDRV ゲーム専用グラフィックライブラリ（`src/ggdrv.inc`）の実証（`src/ggtst.z80`）。PCGテキスト画面のダブルバッファ＋差分描画（原作第20話の面構成）と表示リスト解釈（第8話形式）を、ゲームが取り込む消費者側ライブラリとして提供。常駐モジュールではなく核・SYSVERは不変。`r ggtst` / `g 4000` でデモ、`g 4000 TEST` で自己検証（証拠0xE680「GGT1」）。fd.d88 に収録。詳細は `docs/programs/ggdrv.md`
  - SEDRV／SETST ― 効果音ドライバ（仕様 §2.19、`src/sedrv.z80`、消費者ライブラリ `src/selib.inc`）。MML音楽ドライバとは別系統（原作第21話）で、1チャンネル（既定2）を奪ってティックごとに再主張する仲裁により BGM と共存し、効果音同士は後勝ち上書き（原作準拠）。プリセット6種とパラメータ指定（周期／スイープ／長さ／音量／ノイズ）、ティックはゲームループの消費者ポーリング。モジュール側常駐で核は不変。`r sedrv` / `g 4000` で導入、`g 4000 PLAY` で全プリセット再生、`r setst` / `g 4000` で6群の実証（証拠0xE680「SET1」）。fd.d88 に収録（.EPOOL も fd.d88 へ追加）。詳細は `docs/programs/sedrv.md`
  - VSHOOT ― 縦スクロールシューティング（原作第21話、`src/vshoot.z80`）。MATCH3 に続く2本目の展示ゲームで、GGDRV（ダブルバッファ＋差分描画）と SEDRV（効果音、後勝ち上書き）の最初の本格消費者。描画20fps（3フレームで1描画）、自機2ドット単位移動＋専用描画、敵座標は固定小数点（整数11ビット＋小数5ビット）、効果音パターンは3フレーム毎に進行。PCG字形は素のX1でもラスタ同期ライタで定義、背景と弾はGRAM取得時にグラフィック描画（他所有者時はテキスト形式へ縮小）、SEDRV無しでは無音。`r vshoot` / `g 4000`、`g 4000 TEST` で自己検証11群（証拠0xE680「VST1」）、`g 4000 AUTO` でデモ。ツールデータ `VSDATA`（第25話）があればマップ背景・シナリオ出現・チップPCG・効果音パラメータ・MML BGM（MMLDRV常駐時、タイトル画面から）に使う。fd.d88 に収録（SEDRV／MMLDRV／VSDATA と同じ盤で1枚完結）。詳細は `docs/programs/vshoot.md`
  - RGEDIT ― RGCS エディタ群（原作第25話、`src/rgedit*.c`、C 実装）。マップ／シナリオ／ミュージックの原作3種にマップチップ／効果音を足した5モードで、VSHOOT のツールデータ `VSDATA`（1,648バイト固定、仕様§2.20）を編集する。`r rgedit` / `g 4000 map|scen|chip|se|music [NAME]`、`new|show|test` 引数形式。fd.d88 に VSHOOT と同盤でサンプル `VSDATA` 同梱（収録のため M4 は cc2.d88 へ再配分）。詳細は `docs/programs/rgedit.md`
  - IME ― ローマ字→半角カタカナ入力（ロードマップ139、`src/ime.z80`、問合せライブラリ `src/imelib.inc`）。HOOKSV 導入後 `r ime` / `g 4000` で常駐し（HOOKSV 無しでは旧方式フォールバック）、ESCでかなモードをトグル。標準シェル行入力でもKEYINプログラムでも変換が働き、CONOUT段と GETLIN 所有（空いている場合）で半角カタカナの表示と取り込みも可能です。変換表はEMM名前領域 `IMEDICT` へも書かれます。`images/shell.d88`／`images/uni.d88`／`images/uni3.d88` に収録。詳細は `docs/programs/ime.md`
  - GRAMON／GRAMOFF ― グラフィック面の表示切替（ロードマップ86、GVRAM表示規約。`src/gramon.z80`／`src/gramoff.z80`、共通本体 `src/gramctl.inc`）。グラフィック面は非表示がデフォルトで、GRAM へ描画するプログラムが自分で有効化し終了時に非表示へ戻します（MDV／KSCED はその作法、K／KANJI は表示デモのため有効のまま）。`r gramon` / `g 4000` で表示、`r gramoff` / `g 4000` で非表示。`images/font.d88` と `images/uni3.d88` に収録（2026-12-26、容量確保で `images/shell.d88` から外しました）。詳細は `docs/programs/gramon.md`
  - WIDTH ― テキスト桁数 40／80 の切替（ロードマップ232、TOS-V までの繋ぎ。`src/width.z80`）。状態はコンソール層が保持し DISP_MODE（`RST 08H`＋`DB 62H`、SYSVER 8）で切り替えます。`r width` / `g 4000 80` で 80 桁、`g 4000 40` で復帰、引数なしで現在桁数を表示します。実体は X1 のみ（他機種は定義済み失敗）。`images/shell.d88` と `images/uni3.d88` に収録。詳細は `docs/programs/width.md`
  - CAPSUM／CAPDET ― 能力サマリ／詳細表ドライバ（ロードマップ94。`src/capsum.z80`／`src/capdet.z80`、共通定義 `src/capdef.inc`）。サマリと詳細表は独立ドライバで、表示機能のない構成では CAPSUM だけを入れることもできます（`images/shell.d88` には両方、`images/uni.d88` には CAPSUM、`images/uni2.d88` には CAPDET を収録）。値は YES／NO／UNKNOWN の3値。`r capsum` / `g 4000 [ID]`。詳細は `docs/programs/capability.md`
  - SYSTST ― システムコール層（`RST 08H`＋番号、ロードマップ247）の実証プログラム。IOCS／ファイル層を番号形式だけで呼び、`SYSTST PASS` を表示します（RAMDISKを再初期化します）。標準シェルの `F` コマンドは番号形式へ移行済みです。詳細は `docs/syscall.md`
  - STDIOTST ― stdio ライブラリ実証（ロードマップ103。ライブラリは `src/stdiolib.inc`）。HOOKSV へ優先度200で登録され（不在時はフォールバック）、入力・出力をコンソール／バッファ／カスタムハンドラへ独立に切り替えます。リダイレクトの受け口で、シェル側意味論は TSCMSH の領分。`r stdiotst` / `g 4000`。`images/uni3.d88` に収録。詳細は `docs/programs/stdio.md`
  - RAYDEMO ― bf16 レイトレーシング・デモと自己検証（原作第41話。ライブラリは `src/bf16.inc`、本体 `src/raydemo.z80`）。乗算16KBテーブル・逆数128バイト・平方根256バイトの表を `bf_init` が生成し、球2個と市松模様の床を 160×100 レイで描画（グラフィック層経由、8色ディザ、面が無ければテキスト陰影へ縮退）。`r raydemo` / `g 4000`、`g 4000 -t` で自己検証6群＋実測1行。`images/uni3.d88` に収録。詳細は `docs/programs/raydemo.md`
  - WICS／WICSC ― 整数インタープリタ／コンパイラ互換サブセット（原作第14話。`src/wics.z80`／`src/wicsc.z80`＋ランタイム `src/wicsrt.z80`）。行番号・16ビット整数・DIM/DIM8・REPEAT-UNTIL・PRMODE・USR 関数と、X1 側 RST 28H 面（C＝機能番号 0〜27 → IOCS、終了時に旧ベクタ復帰）。`r wics` / `g 4000` 対話、`g 4000 SAMPLE.WIC` ファイル実行、`r wicsc` / `g 4000 SAMPLE.WIC SAMPLE` でランタイム込み単体実行ファイルを生成（1対1コード生成、`ASM` 埋め込み可、2回コンパイルでバイト一致）。各 `g 4000 -t` 自己検証。`images/uni3.d88` に .CFIO・WICS版ツール WGREP.WIC と収録（SAMPLE.WIC／WCAT.WIC／WWC.WIC は容量確保で外し、ソースは src/ に残存）。詳細は `docs/programs/wics.md`、`docs/programs/wicsc.md`、言語仕様は `docs/lang-wics.md`
  - CPP／CC ― C プリプロセッサとフル K&R C コンパイラ（CPP は `src/cpp00.c`〜`src/cpp05.c`＋`src/cpp.h`、CC は `src/cc00.c`〜`src/cc37.c`（旧 cc05〜cc08 は CPP へ移設）＋`src/cc.h`、プラットフォーム層 `src/tosplat.c`／`src/hostplat.c`、ランタイム `src/ccrt.z80`、ライブラリ `src/stdio.c`／`src/printf.c`／`src/string.c`／`src/stdlib.c`／`src/fcore.c`／`src/fcore2.c`／`src/math.c`／`src/math2.c`／`src/math3.c`）。K&R 第1版＋`enum`／`void`、ビットフィールド入り、浮動小数点は IEEE 754 単精度（float／double 同一、printf %f と math.h 数学関数付き）。プリプロセッサは別コマンド CPP に分離されています（2026-12-17）。`r cpp` / `g 4000 SRC.C SRC.I`、`r cc` / `g 4000 SRC.I OUT.OBJ` で TOSOBJ 1 オブジェクトを出力し、TLINK でリンクします（`g 4000 SAMPLE 4000 @LINK.LST`）。`g 4000 -S SRC.I OUT.Z80` ではラベル・EXT／PUB 付きアセンブリテキスト（NEWASM の TOSOBJ 入力形式）を出力し、手入れして NEWASM で再アセンブルできます。CPP 28,799 バイト＋CC 常駐 27,457 バイト＋オーバーレイ13本（`.CC1.OVL`〜`.CCD.OVL`、席 0xC000）で合計 100KB 超のため、収録は専用盤 `images/cc.d88` と相方盤 `images/cc2.d88`（malloc・数学関数・scheme のアーカイブ、SAR／TMAKE、サンプル）、第3盤 `images/cc3.d88`（clib 第2半分アーカイブ CLIB3.A／CLIB4.A、新規ヘッダ、自己検査サンプル、C版ツール）のみです。ライブラリは 2026-12-18 に K&R＋当時標準のフルセット化しました（棚卸しと例外は `docs/lang-cc.md`）。作業バッファに GRAM 48KB を使うため JCON／GRAM RAMDISK と併用できず、EMM が無いとオーバーレイ切り替えが遅くなります。第一世代はホスト gcc によるクロスビルド（`tools/ccbuild.py`）で、機上 CPP＋CC による自己再生成の第一歩（翻訳単位の一致）まで確認済みです。詳細は `docs/programs/cpp.md`／`docs/programs/cc.md`、言語仕様は `docs/lang-cc.md`
  - TPERL ― Tiny Perl（`src/tp00.c`〜`src/tp34.c`＋常駐コア `src/tpres.c`＋`src/tperl.h`、CC でコンパイル）。Perl の核（型のないスカラー／配列／ハッシュ・参照、強力な正規表現 `m//`・`s///`・`tr///`、モジュール機構 `use`／`require` と LIBPATH 探索 `@INC`）を載せた互換サブセットで、sub・sort/grep/map ブロック・eval・BEGIN/END・ファイル入出力（.CFIO 経由）を持ちます。`r tperl` / `g 4000 SCRIPT.PL [ARGS...]`、`-e` 一行実行も可。常駐 18,075 バイト＋オーバーレイ21本（`.TP1.OVL`〜`.TPL.OVL`、席 0xC000）のため収録は専用盤 `images/tperl.d88`（サンプル HELLO.PL／GREET.PM 入り）のみです。スクリプト上限 1,024 バイト。詳細は `docs/programs/tperl.md`、言語仕様は `docs/lang-tinyperl.md`
  - TPYTHON ― Tiny Python（`src/tpython.h`＋`src/tpython.c`〜`src/tpython6.c`、CC でコンパイル）。Python の核（int/str/list/bool/None、インデントブロック、関数と再帰、for/while、import sys、組み込み関数、文字列・リストメソッド、添字・スライス）を載せた互換サブセットで、整数のみ。`r tpython` / `g 4000 HELLO.PY`、`-c` 一行実行も可。スクリプト上限 3,840 バイト。収録は専用盤 `images/tpython.d88`（HELLO.PY 入り）。詳細は `docs/programs/tpython.md`、言語仕様は `docs/lang-tinypython.md`
  - TPROLOG ― Tiny Prolog（`src/tprolog.h`＋`src/tprolog.c`〜`src/tprolog16.c`、CC でコンパイル）。Prolog の核（事実・規則・単一化・バックトラッキング・カット・否定・findall、リストと算術、assert/retract）を載せた互換サブセットで、整数のみ。`r tprolog` / `g 4000 FAMILY.PRO`、`-c` 一行実行と対話プロンプトも可。スクリプト上限 1,280 バイト。収録は専用盤 `images/tprolog.d88`（FAMILY.PRO 入り）。詳細は `docs/programs/tprolog.md`、言語仕様は `docs/lang-tinyprolog.md`
  - TJULIA ― Tiny Julia（`src/tjulia.h`＋`src/tjulia.c`〜`src/tjulia65.c`、CC でコンパイル）。Julia の核（多重ディスパッチ、構造体、1始まり配列、範囲、内包表記、文字列補間、ブロードキャスト、Dict、クロージャ）を載せた互換サブセットで、整数のみ。`r tjulia` / `g 4000 HELLO.JL`、`-c` 一行実行と対話プロンプトも可。スクリプト上限 2,048 バイト。収録は専用盤 `images/tjulia.d88`（HELLO.JL 入り）。詳細は `docs/programs/tjulia.md`、言語仕様は `docs/lang-tinyjulia.md`
  - TFORTH ― Tiny Forth（`src/tforth.h`＋`src/tforth.c`〜`src/tforth7.c`、CC でコンパイル）。ANS Forth の核（スタック、コロン定義と RECURSE、IF/BEGIN/DO/CASE 制御、VARIABLE/CONSTANT/CREATE/VALUE、文字列、INCLUDE/EVALUATE、WORDS/SEE）を載せた互換サブセットで、セルは16ビット整数のみ。`r tforth` / `g 4000 HELLO.FTH`、`-c` 一行実行と対話プロンプトも可。スクリプト上限 1,280 バイト。収録は専用盤 `images/tforth.d88`（HELLO.FTH 入り）。詳細は `docs/programs/tforth.md`、言語仕様は `docs/lang-tinyforth.md`
  - TCASL ― CASLⅡ＋COMETⅡ（`src/tcasl.h`＋`src/tcasl.c`＋`src/tcasl2.c`、CC でコンパイル）。CASLⅡ全命令・START/END/DS/DC・IN/OUT/RPUSH/RPOPマクロ・リテラルと、GR0〜GR7／SP／PR／FRを持つCOMETⅡエミュレータ（メモリ4,096語）。`r tcasl` / `g 4000 HELLO.CASL`、`-t`トレース、`-r`レジスタ表示。収録は専用盤 `images/casl.d88`（HELLO.CASL 入り）。詳細は `docs/programs/tcasl.md`、言語仕様は `docs/lang-casl.md`
  - THSP ― Tiny HSP（`src/thsp.h`＋`src/thsp.c`〜`src/thsp8.c`、CC でコンパイル）。HSP（Hot Soup Processor）の核（型のない変数・配列、repeat/loop・while/wend・do/until・if/else・switch、goto/gosub/on＋ラベル、#deffunc/#defcfunc（int/str/var/local、再帰）、#define/#const/#enum/#include、ノート命令、exist/bload）をテキストコンソール向けに載せた互換サブセットで、整数は16ビットのみ。GUI・描画命令は無操作として受け付けます。`r thsp` / `g 4000 HELLO.HSP`、`-c` 一行実行と対話プロンプトも可。スクリプト上限 1,280 バイト。収録は専用盤 `images/thsp.d88`（HELLO.HSP 入り）。詳細は `docs/programs/thsp.md`、言語仕様は `docs/lang-tinyhsp.md`
  - TPJS ― Tiny PocketJS（`src/tpjs.h`＋`src/tpjs.c`〜`src/tpjs6.c`、CC でコンパイル）。JavaScript の核（整数/文字列/配列/真偽値、let/const/var、関数と再帰、for/while/for-of、console.log、Math、配列・文字列メソッド）を載せた互換サブセットで、整数のみ。`r tpjs` / `g 4000 HELLO.JS`、`-c` 一行実行も可。スクリプト上限 1,280 バイト。収録は専用盤 `images/tpjs.d88`（HELLO.JS 入り）。詳細は `docs/programs/tpjs.md`、言語仕様は `docs/lang-tinypocketjs.md`
  - TLUA ― Tiny Lua（`src/tlua.h`＋`src/tlua.c`〜`src/tlua15.c`＋`src/tluaovl.c`、CC でコンパイル）。Lua の核（テーブル、第一級関数と多値返却・可変長引数、local、if/while/repeat/数値・汎用 for、文字列連結 `..`、pairs/ipairs、pcall、string/math/table ライブラリ）を載せた互換サブセットで、整数のみ。`r tlua` / `g 4000 HELLO.LUA`、`-c` 一行実行と対話プロンプトも可。スクリプト上限 2,560 バイト。収録は専用盤 `images/tlua.d88`（HELLO.LUA 入り）。詳細は `docs/programs/tlua.md`、言語仕様は `docs/lang-tinylua.md`
  - TGO ― Tiny Go（`src/tgo.h`＋`src/tgo.c`〜`src/tgo19.c`＋`src/tgoovl.c`、CC でコンパイル）。Go の核（goroutine と channel、クロージャ、defer、select、スライス、fmt/strings/strconv）を載せた互換サブセットで、整数のみ。協調スケジューリングで、同時 goroutine は最大4。`r tgo` / `g 4000 HELLO.GO`、`-c` 一行実行も可。スクリプト上限 2,048 バイト。収録は専用盤 `images/tgo.d88`（HELLO.GO 入り）。詳細は `docs/programs/tgo.md`、言語仕様は `docs/lang-tinygo.md`
  - TERL ― Tiny Erlang（`src/terl.h`＋`src/terl.c`〜`src/terl14.c`＋`src/terlovl.c`、CC でコンパイル）。Erlang の核（プロセス spawn／!／receive・選択的受信・リンク、パターンマッチ関数節とガード、fun クロージャ、io:format／lists: BIF）を載せた互換サブセットで、整数のみ。協調スケジューリングで、同時プロセスは最大4。`r terl` / `g 4000 HELLO.ERL`、`-eval` 一行実行とシェルも可。スクリプト上限 1,536 バイト。収録は専用盤 `images/terl.d88`（HELLO.ERL 入り）。詳細は `docs/programs/terl.md`、言語仕様は `docs/lang-tinyerlang.md`
  - TOZ ― Tiny Oz（`src/toz.h`＋`src/toz.c`〜`src/toz13.c`＋`src/tozovl.c`、CC でコンパイル）。Oz の核（データフロー変数の単一代入・ユニフィケーション・束縛待ちサスペンド、`thread`、ポート／ストリーム、セル、レコード、`case` パターンマッチ、`fun`／`proc` クロージャ）を載せた互換サブセットで、整数のみ。協調スケジューリングで、同時スレッドは最大6。`r toz` / `g 4000 HELLO.OZ`、`-c` 一行実行とシェルも可。スクリプト上限 1,536 バイト。収録は専用盤 `images/toz.d88`（HELLO.OZ 入り）。詳細は `docs/programs/toz.md`、言語仕様は `docs/lang-tinyoz.md`
  - TLUCID ― Tiny Lucid（`src/tlucid.h`＋`src/tlucid.c`〜`src/tlucid4.c`、CC でコンパイル）。Lucid の核（全変数が無限の時系列ストリーム、需要駆動評価、`fby`／`first`／`next`／`current`／`asa`／`upon`／`wvr`、`where` 節、関数定義、`if-then-else-fi`）を載せた互換サブセットで、整数のみ。`r tlucid` / `g 4000 HELLO.LUC`、`-c` 一行実行とシェルも可。スクリプト上限 1,536 バイト。収録は専用盤 `images/tlucid.d88`（HELLO.LUC 入り）。詳細は `docs/programs/tlucid.md`、言語仕様は `docs/lang-tinylucid.md`
  - TRUST ― Tiny Rust（`src/trust.h`＋`src/trust.c`〜`src/trust20.c`＋`src/trustovl.c`、CC でコンパイル）。Rust の核（所有権と借用、`let`／`let mut`、`fn`、`match`、Option／Result と `?`、`println!` 等のマクロ、構造体と `impl`、クロージャ）を載せた互換サブセットで、整数のみ。借用検査は動的・字句的で、エラーは Rust のエラーコードと理由付き。`r trust` / `g 4000 HELLO.RS`、`-c` 一行実行とシェルも可。スクリプト上限 1,664 バイト。収録は専用盤 `images/trust.d88`（HELLO.RS 入り）。詳細は `docs/programs/trust.md`、言語仕様は `docs/lang-tinyrust.md`
  - TASH ― Tiny ash（`src/tash.h`＋`src/tash.c`〜`src/tash24.c`、CC でコンパイル、オーバーレイ13本）。POSIX sh の互換サブセット（クォート、変数／算術／コマンド置換、グロブ、パイプ、リダイレクト、ヒアドキュメント、if/while/for/case、関数、test、組み込み alias/getopts/trap EXIT 等）。`r tash` / `g 4000 HELLO.SH`、`-c` 一行実行、引数なし対話形式も可。スクリプト上限 1,024 バイト。収録は専用盤 `images/tash.d88`（HELLO.SH 入り）。詳細は `docs/programs/tash.md`、言語仕様は `docs/lang-tash.md`
  - TCOBOL / TFORT / TPASCAL ― Tiny古典言語（`src/tclas.h`＋`src/tclas.c`〜`src/tclas6.c` 共有コア、CC でコンパイル）。COBOL（部・WORKING-STORAGE・PERFORM・DISPLAY）、FORTRAN（DO ラベル・PRINT *・CALL）、Pascal（procedure/function・case）の核を載せた互換サブセットで、整数と短い文字列のみ。`r tcobol` / `g 4000 HELLO.COB`、`r tfort` / `g 4000 HELLO.FOR`、`r tpascal` / `g 4000 HELLO.PAS`、`-c` 一行実行も可。スクリプト上限 3,840 バイト。収録は専用盤 `images/tclas.d88`（HELLO サンプル3本入り）。詳細は `docs/programs/tclas.md`、言語仕様は `docs/lang-tinyclassical.md`
  - TIAD ― Tiny Intelligent Action Pad（`src/tiad.h`＋`src/tiad.c`＋`src/tiad2.c`〜`src/tiad7.c`、CC でコンパイル）。パッドを貼り合わせてアプリを作るテキストモードの GUI 環境（2026-12-19 再設計、作者の趣味枠）。共通スロット（id／name／x／y／w／h／visible／move-*／parent／children[]／depth／descendants）と root（非表示ルートパッド）／base／label／numin／textin／button／calc／dict／timer／counter／code の各パッド、編集／実行モード（Tab 選択・Enter 決定）、状態込み保存を持ちます。`TIAD TIADAPP list`、`TIAD TIADAPP set PRICE.value 300`、`TIAD TIADAPP run` の形。収録は専用盤 `images/tiad.d88`（サンプルアプリ TIADAPP 入り）。詳細は `docs/programs/tiad.md`
  - TUPL ― Tiny Update Propagation Language（`src/tupl.c`＋`src/tupl2.c`、CC でコンパイル）。旧 TIAD の改名。テキストパッドをスロット参照で接続し、値の変更が伝播して計算パッド・テキストパッドが再計算・再描画され、アクションパッドが発火するデータフロー言語（田中譲氏の IntelligentPad の更新伝播をテキストで再現、味付け）。`TUPL SAMPLEPAD set PRICE 250` の形。収録は `images/tiad.d88`（SAMPLEPAD 入り。cc3.d88 収録は 2026-12-24 に FEM ライブラリ追加の容量調整で外しました）。詳細は `docs/programs/tupl.md`
  - M4 ― マクロプロセッサ（`src/m4.c`＋`src/m4b.c`〜`src/m4f.c`、CC でコンパイル）。GNU m4 のサブセット（define／ifdef／ifelse／eval／include／divert／dnl／changequote 等、`format`／`regexp`／`syscmd` は対象外）で、主用途は NEWASM の前段。`r m4` / `g 4000 [-Dname[=v]] [-o OUT] [FILE...]`、標準出力はデータのみ。併録サンプル `MACRO.M4` を展開→NEWASM でアセンブル→実行まで確認済み。ヒープ 2KB のため深い再帰は制限あり。`images/cc2.d88` に収録（2026-12-18 に fd.d88 から再配分）。詳細は `docs/programs/m4.md`
  - LINT／PROF／SDBG ― C 開発補助ツール（`src/lint.c`＋`src/lint2.c`、`src/prof.c`＋`src/prof2.c`、`src/sdbg.c`＋`src/sdbg2.c`、共通 I/O シム `src/toolio.c`、CC でコンパイル）。LINT は C ソース静的チェッカ（複数ファイル横断、ストリーミング走査）、PROF は PC サンプル集計＋静的プロファイル、SDBG はシンボル名ブレークポイント・参照・書き換えのシンボリックデバッガ（RST 30H 方式、継続再開あり）。収録は専用盤 `images/cdev.d88`（サンプル入り）。詳細は `docs/programs/lint.md`、`docs/programs/prof.md`、`docs/programs/sdbg.md`
  - SCMCORE ― TinyBASIC／SmallC から Tiny Scheme を呼ぶための組み込みコア（`src/scmcore.z80`、コア本体は単体版と共有の `src/tscore.inc`、組み込み変種の生成は `tools/mkscmcore`）。TOSD ファイルとしてディスクに置かれ、言語側のプログラム開始時に自動で読み込まれます。TinyBASIC では `seval("式")`／`scall("名前", 引数...)`／`scmerr()`、SmallC では `scmeval`／`scmcall`／`scmerr` で Scheme の手続きを呼び、整数の結果を受け取ります。サンプルは `src/scm.tb` / `src/scm.c` です。ゲート版数3では文字列返し・文字列引数・配列フィル・マーク／リリースの経路も用意されています（言語関数の消費者は後続項目です）。標準シェルの `L` コマンドからも直接使えます（`l 式` で一度だけ評価、引数なしで REPL。`(reinit)` で初期化。詳細は `docs/programs/shell-l.md`）
  - YAHBI ― Hu-BASIC 互換インタープリタ（Yet Another Hu-BASIC Interpreter、愛称ヤービくん。`src/yahbi.z80`、言語コア `src/ybcore.inc`／`src/ybstmt.inc`、ファイル層 `src/ybfile.inc`、浮動小数点 `src/ybfp.inc`／`src/ybfp2.inc`）。公開仕様のみからクリーンルームで実装した逐次解釈インタープリタで、JIT は行いません。X1 Hu-BASIC の共通言語コア（5バイト浮動小数点、文字列、配列、FOR／WHILE／GOSUB／ON、DATA／READ、DEF FN、PRINT USING を除く書式なし印刷、INPUT$／INKEY$）を備え、ディスク命令は TOSD（旧形式／FS1）／RAMDISK／Hu-BASIC 形式（仕様 §3.8）に、テープは CSAVE／CLOAD に対応します。Scheme 連携は任意拡張で、`SEVAL("式")`／`SCALL("名前", 引数...)`／`SCMERR` が SCMCORE を遅延ロードして使います（.SCMCORE が無いディスクでも単体で完全に動作します）。形態は2つ：TOSD プログラム版（`r yahbi` / `g 4000`）と、標準シェル同梱で1回のロードで BASIC プロンプトに到達する単体パッケージ版（`images/yahbi.d88`）。グラフィック描画命令、MUSIC／PLAY、漢字命令、逐次ファイル（OPEN／PRINT#／INPUT#）、トークン形式 Bas の LOAD／SAVE は未対応です。サンプルは `src/fib.bas` / `src/guess.bas`

### 設計：機種依存部と共通部の分離

ソースはビルド時に include で組み立てる構成で、機種依存部
（`machine_*.inc`、`boot_*`、`kb_*`、`fd_*`、`tape_*`、`data_*`、
`kanji_*`、`template_*`）と共通部（`shell.inc`、`cmd_*.inc`、
`common.inc` など）がファイル単位で分離されています。本リポジトリ
には X1 用の機種依存部と共通部が入っています（共通ファイルは
他機種向けの記述を含む場合もそのまま収めています）。

## ビルド

必要なもの：Z80 クロスアセンブラ **pasmo**、python3、ホスト C コンパイラ **gcc**（CC の第一世代クロスビルド用。`GCC=/path/to/cc` で差し替え可）、make（POSIX 互換。GNU make／BSD make／Termux の make いずれも可）。

```sh
make          # build/ へ生成（変更が無ければ何もしない）
make images   # build/ に加え images/ へ配布イメージを生成
make check    # CI と同じ検査一式
make clean    # build/ と images/ の生成物を削除
```

ビルドの実体は従来どおり `./build.sh` で、Makefile は差分判定
（`src/`・`tools/`・`config/`・`dict/`・`docs/programs/`・
`build.sh`・`Makefile` の更新時刻を `build/.make-stamp` と比較）
だけを行います。変更が無ければ `build.sh` は再実行されません
（G64／Termux のような遅い環境向け）。`build/` にバイナリ
（tapeos.bin、tapeos-shell.bin、edas.bin、newasm.bin、sced.bin、
mced.bin など）とディスク／テープイメージが生成されます。
pasmo の場所は `PASMO=/path/to/pasmo make` で上書きできます
（`GCC=`・`KCFG=` も同様に素通しします。`KCFG=` 指定時は常に
再ビルドし、stamp は残しません。`PASMO=`／`GCC=` の変更は
`make clean` してから反映してください）。`./build.sh` を直接
回す従来の手順もそのまま使えます（その場合 stamp は更新され
ないため、次回 `make` は一度再ビルドします）。

アセンブラのバージョンは **Pasmo 0.5.3** に固定しています
（CI では Ubuntu 24.04 のパッケージ `pasmo=0.5.3-7` を使用し、
導入後にバージョンバナーを照合します）。ビルド成果物は契約
チェックでバイト単位に照合されるため、アセンブラの版が
変わると成果物が変わる可能性があります。開発環境で使用
している pasmo 0.5.3 バイナリ（amd64）の SHA-256 は
`d510ff3942203c010b6b299c7ba138480a55f16297a3bd2f9ee9ed3fb3f76ded`
です。

イメージは `make`（実体 `./build.sh`）が `build/` に生成し、
`make images` が `images/` へ配布形（`.d88`／`.img`／`.cmt`／
`.wav`／`tos-ipl.bin`）を揃えます（`images/*` は生成物のため
git 管理外で、同梱しません。追跡例外の `images/font.d88` と
ペルソナ盤 `images/persona-*.d88` は `make images`／`make clean`
のどちらでも触りません）。配布 `.d88` 全34枚の用途と収録物は
[盤毎概要](docs/disk-overview.md)、コマンドやシステム要素から
収録盤を引く場合は [逆引き目次](docs/disk-reverse-index.md) を
参照してください（どちらも実イメージ走査で生成）。

- `images/shell.d88` ― TapeOS 標準シェルの起動ディスクイメージ（埋め込み Scheme コア .SCMCORE、ファイル入出力モジュール .CFIO、単体版 Tiny Scheme TSCM、拡張シェル TSCMSH＋.SHBODY、TinyAWK（AWK＋サンプル）と SED（＋サンプル）入り。`l (+ 40 2)` のように標準シェルから直接 Scheme が使え、`r tscm` / `g 4000` で単体版も起動できます）
- `images/mced.d88` ― 標準シェル起動ディスク＋ MCED プログラムファイル入り。起動後に `r mced` / `g 4000` で MCED が使えます
- `images/mdv.d88` ― 標準シェル起動ディスク＋ MDV / SCED / KSCED プログラムファイルとサンプル文書（INDEX.MD / GUIDE.MD / REF.MD / JIS.MD / KANJI.MD）入り。漢字表示用の EPOOL / MDVOVL / KJOVL / .MISAKI8、かな漢字変換辞書 KJDICT と、チェーン先設定 MDV.CFG（内容は KSCED）も収録。起動後に `r mdv` / `g 4000` で INDEX.MD が開きます
- `images/calc.d88` ― 標準シェル起動ディスク＋ CALC／CALCCFG プログラムファイル、EMM プール用 .EPOOL、.EXCALC 標準モジュール、.EXCSFX 副作用系特殊形式モジュール、.EXCLAY レイアウト設定モジュールとサンプル（SAMPLE シート / SAMPLE.CSV）入り。起動後に `r calc` / `g 4000` で起動します
- `images/prt.d88` ― 標準シェル起動ディスク＋ PRT プログラムファイルとサンプル（PRTSMP.TXT / PRTSMP.BMP）入り。起動後に `r prt` / `g 4000` で起動し、ファイル名を聞かれるので印刷したいファイル名を入力します
- `images/tinybasic.d88` ― 標準シェル起動ディスク＋ TBC / YAHBC / TBI とサンプル（FIB.TB / CALC.TB / GAME.TB / SCM.TB / FIO.TB）、Scheme 組み込みコア SCMCORE と共通ファイルサービスモジュール CFIO 入り。起動後に `r tbc` / `g 4000` でコンパイル（SRC/OUT を聞かれます）、`r tbi` / `g 4000` で即実行できます
- `images/smallc.d88` ― 標準シェル起動ディスク＋ SCC / SCI とサンプル（FIB.C / CALC.C / GAME.C / SCM.C / FIO.C / LIT.C / SCDRV.C）、有名アルゴリズム教育用ライブラリ ALGO.C とサンプル ALGOSAMP.C / ALGOSAM2.C（docs/algorithms.md）、SmallC 版フィルター系ツール SCAT.C / SGREP.C / SWC.C（機上セルフビルド第1段、docs/programs/c-tools.md）、Scheme 組み込みコア .SCMCORE、ファイル入出力モジュール .CFIO、Scheme 駆動フロントエンド用 .SCIOVL4／.SCIOVL5／.EPOOL／FE0.SCM・FEA.SCM・FEB.SCM 入り。起動後に `r scc` / `g 4000` でコンパイル（SRC/OUT を聞かれます）、`r sci` / `g 4000` で即実行できます。SCI 対話モードで `SCDRV.C` を登録して `/s` と打つと Scheme フロントエンドに入ります
- `images/cc.d88` ― 標準シェル起動ディスク＋ CPP（C プリプロセッサ）／CC（フル K&R C コンパイラ）一式（常駐＋オーバーレイ `.CC1.OVL`〜`.CCD.OVL`、ランタイム `CCRT.OBJ`＋ライブラリアーカイブ `CLIB.A`／`MATHLIB.A`／ヘッダ、`SAMPLE.C`、`LINK.LST`）、TLINK、.FSMVEN／.FS2MOD／.FS2UTL、.EPOOL、.CFIO 入り。起動後に `r cpp` / `g 4000 SAMPLE.C RD0:SAMPLE.I`、`r cc` / `g 4000 RD0:SAMPLE.I RD0:SAMPLE.OBJ`、`r tlink` / `g 4000 RD0:SAMPLE 4000 @LINK.LST`（`CLIB2.A` は cc2.d88 から RAMDISK へ複写しておくこと。生成物は空きの少ない cc.d88 ではなく RAMDISK へ書きます）、`u 1`、`r sample` / `g 4000` でサンプルが走り `CC SAMPLE OK` と表示します。作業盤です
- `images/cc2.d88` ― CC 相方盤。標準シェル起動ディスク＋ `CLIB2.A`（stdlib／malloc／ctype／string 第2半分）／`MATHLIB2.A`（math.h 数学関数）／`SCHEME.A`、`MATH.H`、自己検査サンプル `MATHSAMP.C`／`MATHSMP2.C`、`SCHEME.H`／`SCMSAMP.C`／.SCMCORE、M4／`MACRO.M4`、TLINK／SAR／TMAKE／COPY／DIR、HOOKSV 入り
- `images/cc3.d88` ― CC 第3盤（2026-12-18 clib フルセット化）。標準シェル起動ディスク＋ `CLIB3.A`／`CLIB4.A`（stdio 第2半分・scanf・低レベル I/O・time 等）、新規ヘッダ一式（CTYPE.H／UNISTD.H／FCNTL.H／ERRNO.H／LIMITS.H／FLOAT.H／STDDEF.H／STDARG.H／ASSERT.H／SIGNAL.H／SETJMP.H／TIME.H／LOCALE.H／FEM.H と STDIO.H／STRING.H／STDLIB.H）、自己検査サンプル `CLIBTST.C`〜`CLIBTST4.C`、C版ツール CCAT／CWC／CGREP（詳細は `docs/programs/c-tools.md`）、TLINK／SAR／TMAKE／COPY／DIR 入り。リンク順序は CLIB4.A、CLIB3.A、CLIB2.A、CLIB.A です
- `images/tperl.d88` ― 標準シェル起動ディスク＋ TPERL（Tiny Perl）一式（常駐＋オーバーレイ `.TP1.OVL`〜`.TPL.OVL`、.FSMVEN／.FS2MOD／.FS2UTL／.EPOOL／.CFIO、サンプル `HELLO.PL` とモジュール `GREET.PM`）。起動後に `r tperl` / `g 4000 HELLO.PL` でモジュール読み込み・sort・正規表現のサンプルが走ります
- `images/ddmap.d88` ― 展示組み込みの dd-mmap 盤。標準シェル起動ディスク＋ DDMAP（デバイス直結 mmap 常駐形、interface-spec §3.7.8）一式（DDMAP＋DDHELLO／HEAPDEMO サンプル＋PATHRUN＋.CFIO／.CFDDOVL＋DDTST＋.EPOOL／.FSMVEN／.FS2MOD／.FS2UTL）。USELOOP／DD／LOTST／.CFLOOVL（ループデバイス LO0:、§3.7.7）も同席します。起動後に `r ddmap` / `g 4000 -v init`、`g 4000 put ddhello em0:ddhello`、`g 4000 exec em0:ddhello` で `DDHELLO @18` と表示します（配置ページは空き状態で変わります）。CC 生成像 CCHELLO＋TLINK 入力一式も同席し、`seat release` 後の `exec em0:cchello` で `CCHELLO OK` を実証できます（docs/programs/ddmap.md）。TMSH 内蔵 `pin`／`unpin` も使えます。詳細は `docs/programs/ddmap.md`
- `images/yahbi.d88` ― YAHBI（Hu-BASIC 互換インタープリタ）の単体パッケージ。起動すると標準シェルを経ずにそのまま BASIC プロンプト（Ready）になります。SCMCORE とサンプル（FIB / GUESS）入り。`BYE` で YAHBI を再初期化します
- `images/disasm.d88` ― 標準シェル起動ディスク＋ DISASM プログラムファイル入り。起動後に `r disasm` / `g 4000` で逆アセンブルできます（SRC/BASE、またはメモリ範囲 FROM/TO、DATA 範囲、OUT を聞かれます）
- `images/rdbg.d88` ― 標準シェル起動ディスク＋ RDBG プログラムファイル入り。起動後に `r rdbg` / `g 4000` でデバッガが使えます（`L ファイル名` で対象を読み、`B`／`G`／`C`／`U`／`D`／`M`／`R`、`Q` で標準シェルへ戻ります。`g 4000 ファイル名` で対象を読み込んだ状態での起動も可能）
- `images/edas.d88` ― 標準シェル起動ディスク＋ EDAS と EDIS モジュール入り。起動後に `r edas` / `g 4000` で EDAS が使え、`Z` コマンドで逆アセンブルできます（SRC にファイル名、空ならメモリ範囲 FROM/TO、続いて DATA 範囲を聞かれます）
- `images/fd.d88` ― 標準シェル起動ディスク＋ FDIR／FCOPY／FNEW／MKTOSD／REN／NEWFILE／TVI 入り。CP/M（X1-2D）／FAT12／Hu-BASIC の外来形式ディスクを判定・一覧・コピー・改名・初期化でき、MKTOSD で起動可能 FD を、MKTAPE で起動可能テープを実機上で作成でき、FS1T／MT でテープの保管・操作ができます（MKTAPE は shell.d88 にも収録）
- `images/uni.d88`／`images/uni2.d88`／`images/uni3.d88` ― Tiny UNI# DISK（3枚組）。1枚目は TSCMSH／TSCM／SCED、フィルター系（AWK／SED／GREP／WC／HEAD／TAIL／SORT／MORE／LESS）、ファイル・メディア系（REN／NEWFILE／IME 含む）、MDV（漢字表示用 MISAKI8 入り）、EDAS、NEWASM、DISASM とサンプル文書。2枚目は SCC／SCI、TBC／TBI、YAHBI、CALC、MCED、KSCED＋.KJDICT、TAR、S-OS／CP/M ラッパー、PRT（RDBG は1枚目）。3枚目は FS2 一式（.FSMVEN／.FS2MOD／.FS2UTL／FSUTIL／PATHRUN）と TSHELL／DIFF／PATCH／RCS／TLINK／SAR 等で、空きが大きく作業盤としても使えます。どれも単体で起動できる全部入り FS1 ディスクです。収録物と入れ替え手順は `docs/uni-disk.md`、手組み用の依存一覧は `docs/disk-inclusion-guide.md`
- `images/man.d88`／`images/man2.d88`／`images/man3.d88`／`images/man4.d88` ― man ページ盤4枚組（2026-12-19 追加）。どれも起動可能な標準シェル盤で、MAN 本体＋全トピック索引 `MANINDEX`＋個別文書 `docs/programs/` から生成した Shift_JIS ページ（`<トピック先頭8文字>.1`、別名コピー込み）をトピック順に分けて収録しています。起動後に `r man` / `g 4000 NAME`、`g 4000 -k キーワード`、`g 4000 -f NAME`、`g 4000 -w NAME`。無いページは所在盤を示します。詳細は `docs/programs/man.md`
- `images/root.d88` ― ルート盤（2026-12-19 追加）。Minix root disk 的カスタムイメージで、dd-mmap 環境（DDMAP／PATHRUN／OVLMGR／.CFIO／.CFDDOVL／USELOOP／DD）と便利モジュール（.GTLEDIT／.HISTMOD／RMM＋BLINK 等）全部入り、初期シェル TISH＋BLINK 自動有効（INITRC）、TSCM／TSCMSH、SCED／TVI、RESCTL、ファイル操作系（DIR／COPY 等）、フィルター系を1枚に収めた起動盤です。RAMDISK へコピーして FD を作業盤へ交換する運用を想定しています。詳細は `docs/root-disk.md`
- `images/tos.d88` ― TOS 標準セット盤（2026-12-21 追加）。root 盤の TOS 版で、INIT なし・常駐は明示ロード、標準常駐 GTLEDIT／RMM／BLINK／MON と標準外部コマンド PWD／CWD／CD／DIR／COPY／DEL／REN／NEWFILE／MKDIR／DELDIR（DIR／COPY `-r` 対応）入り。FS1 ボリューム（TOSD＋階層1段階・127エントリ、2026-12-21 実装）で、本盤自身の上で MKDIR／DELDIR／CWD／DIR -r／COPY -r が動きます（.FS1MOD／.FS1UTL 収録）。詳細は `docs/tos-disk.md`
- `images/tos.cmt` ― TOS 標準セットテープ。IPL の CMT ブート用核に続いて `.SHELL` と標準セット全件が並びます。テープ単独で起動でき（FD 不要）、TMSH プロンプトまで到達します。標準セットは TMSH の `t 名前` でロードできます（詳細は `docs/tos-disk.md`）
- `images/tos.wav` ― `tos.cmt` を変換した WAV 版です（ビット列は `.cmt` と同一です）
- `images/tapeos.cmt` ― テープイメージ（IPL の CMT ブート用、核のみ。次プログラムが無いため最小モニタへ落ちます。TMSH まで届くのは `tos.cmt` です）
- `images/tapeos.wav` ― `tapeos.cmt` を変換した WAV 版です。実機で再生して読み込ませる場合や、WAV のまま扱いたい場合はこちらを使ってください（ビット列は `.cmt` と同一です）
- `images/tsboot.cmt` ― Tiny Scheme 2段階ブートテープ（ローダー＋スクリプトブロック＋ TapeOS ＋ TSDEMO）。IPL の CMT ブートで Tiny Scheme シェルが立ち上がり、`run 1` で TapeOS、`run 2` で TSDEMO が起動します
- `images/tsboot.wav` ― `tsboot.cmt` を変換した WAV 版です（ビット列は `.cmt` と同一です）
- `images/font.d88` ― 漢字フォント（美咲フォント由来）のディスク

なお、FD 起動ディスクは2段階ブートになりました。IPL がシステム
領域から小さなブートスタブを読み、スタブが標準シェル本体（TOSD
ファイル .TOSBODY、再配置可能な TOSR 形式）をデータ領域から
読み込んで配置します。標準シェル本体が FD システム領域の容量制限
から解放されたための構造変更で、標準シェルの機能・操作は従来と
同一です（仕様 §5.7）。テープイメージは従来どおり本体を直接
読み込みます。

## 起動方法

実行にはパッチ版 xmil コアが必要です（TapeOS のテープ再生と
EMM／RAMDISK は、素の xmil には無い機能を使うため）。

1. パッチ版 xmil を入手する：
   **https://github.com/YORU-zz/xmil-libretro**（タグ
   `tapeos-patch-20261122-pin`、コミット `b245a69` で固定しています）。ビルド手順と
   X1 互換 IPL ROM の配置方法は同リポジトリの README を
   参照してください。
2. libretro フロントエンド（RetroArch 等）でコアを読み、
   `images/shell.d88` をフロッピーディスクとして起動します。
   IPL が FD から TapeOS を読み込み、標準シェルのプロンプトが
   出れば起動成功です（`h` コマンドでヘルプが表示されます）。
3. テープ起動を試す場合は、`images/tos.cmt` をテープとして
   セットし、IPL メニューから CMT ブートを選んでください。
   FD が無くても TMSH プロンプトまで到達します。
   パッチ版コアは `images/tapeos.wav` のような WAV 形式の
   テープもそのまま再生できます。

※ エミュレータ側の文字表示には、コア側のシステムフォント
（FNT0808.X1）が必要です。入手方法は xmil 側リポジトリの
README の案内（meister68k 氏の X1 互換フォント配布）に従って
ください。TapeOS 本体はこのフォントを同梱しません（漢字表示用
フォントは上記 font.d88 として TapeOS 側に含まれます）。

TapeOS というもの自体については `docs/about-tapeos.md` に
まとめています。
起動時の IPL-ROM の動き（ブートデバイス選択や内蔵モニタ）については
`docs/boot-and-ipl.md` に、標準シェルの最低限のコマンドについては
`docs/shell-commands.md` にまとめています。
実装の技術解説（モジュール別の設計と実装、原作との技術的差異、メモリマップ）は
`docs/tech/tech-00-index.md` から始まるシリーズにまとめています。
上層プログラムが依存してよい契約の正本は `docs/interface-spec.md`
（インターフェース仕様）です。検証の方法と結果は `docs/audit.md` に、
ROM・フォント等の出自とライセンスは `docs/rom-provenance.md` に
まとめています。契約チェック（`tools/contract-check.sh`）と
ROM 台帳チェック（`tools/check-rom-ledger`）は CI でも実行
しています。なお、ROM 台帳チェックはバイナリファイルの混入と
ハッシュの不一致を検出するもので、テキスト形式に変換された
データ（16 進ダンプ等）は検査の対象外です（限界の詳細は
`docs/rom-provenance.md` を参照してください）。

## TapeOS用S-OSラッパー

主人公が開発の息抜きに S-OS のゲームで遊ぶ為の改造として、S-OS の
システムコール規約を TOS 上に翻訳する自作モジュール群を暫定公開して
います。**S-OS 本体は権利上の理由により含めていません**（利用者が
別途用意する前提です）。公開に含まれるのは自作部分のみです。

- `SOSCRN`：画面・キーボード系コールの TOS 実装
  （[docs/programs/soscrn.md](docs/programs/soscrn.md)）
- `SOSFIL`：ファイル系コールの TOS 実装。コールレベル翻訳のみで
  物理フォーマット互換は行わず、名前変換規則で TOSD ファイルに
  対応付けます（[docs/programs/sosfil.md](docs/programs/sosfil.md)）。
  検証用自作テストバイナリ `SOSTST` も併録しています。

- `SOSWRAP`：両モジュールを同時常駐させる互換レイヤ＋ローダー。
  ゲストを名前指定ロードして実行し、標準シェルへ復帰します
  （[docs/programs/soswrap.md](docs/programs/soswrap.md)）。
  検証用自作ゲスト `SOSGST` と Scheme 起動スクリプト
  `SOSLD.SCM` も併録しています。
- `CPMWRAP`：TapeOS用CP/Mラッパー。CP/M 2.2 の BDOS/BIOS 規約を
  翻訳し、TPA 約34KB でゲストを実行して標準シェルへ復帰します
  （[docs/programs/cpmwrap.md](docs/programs/cpmwrap.md)）。
  主人公が開発の息抜きに CP/M のゲームで遊ぶ為の改造で、CP/M
  本体は含みません。検証用自作ゲスト `CPMGST` と Scheme 起動
  スクリプト `CPMLD.SCM` も併録しています。

## ライセンスとクレジット

- 本リポジトリのコードは **MIT License** です（`LICENSE`）。
- `images/font.d88` の漢字グリフは **美咲フォント**（門真 なむ /
  Num Kadoma 氏）由来です。クレジットと条件は `NOTICE` および
  同梱の `misaki.txt` を参照してください。
- 原作小説の著作権は原作者（辺根除音 氏）に帰属します。本
  リポジトリに小説本文は含まれていません。

## 関連リポジトリ

- パッチ版 xmil（実行環境）: https://github.com/YORU-zz/xmil-libretro
