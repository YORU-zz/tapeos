# ドキュメント目次

TapeOS の公開文書の一覧です。目的別に並べています。

## まず読む

- [TapeOS について](about-tapeos.md) ― 何を再現し、どういう考え方で
  作り、どこへ向かっているか。全体像はこちらから。
- [TOS 展示仕様](tos-exhibit-spec.md) ― TOS/DOS 分離と展示条件
  （X1+GRAM で TOS 縮小動作、X1turboZ でフル確認）の判定基準、
  FS 用語、標準セット、ユースケース一巡。
- [展示セット定義](exhibit-sets.md) ― 旧3セット定義とホストセット、
  縮退動作、由来区分（原作再現／味付け／+α）。展示条件は
  TOS 展示仕様が置き換えます。
- [README](../README.md) ― リポジトリの入口。起動方法とビルド済み
  イメージの案内もこちらにあります。

## 使う

- [起動と IPL-ROM の動き](boot-and-ipl.md) ― 起動した時に画面の
  向こうで何が起きているか。
- [自分用のディスクイメージを作る](make-your-own-disk.md) ―
  標準シェル入りの起動ディスクに自分のファイルを入れる手順。
- [tostools](tostools.md) ― ホスト側から .d88 イメージの
  目録表示・ファイル追加／取り出し／削除を行う CLI。
- [ホスト開発一巡](host-toolchain.md) ― ホスト編集→hostscc
  （実 SCC をホストで実行）→tostools put→RetroArch／xmil
  テストの一巡と、pasmo／TLINK／tostools の役割分担。
- [m4ソースリンカー](m4-source-linker.md) ― アセンブリ
  ライブラリをルーチンごとのm4マクロに分割し、使う分だけ
  展開してバイナリを小さくする仕組み。
- [ホストツール リファレンス](host-tools.md) ― tools/ 配下の
  ホスト側コマンド全件（putfiles の --rawname 等を含む）。
- [tos-mdv](tos-mdv.md) ― ゲスト側 MDV 互換のホスト用
  Markdown ビューワー。表示サイズ・枠・リサイズ追従つき。
- [Tiny UNI# DISK](uni-disk.md) ― 全部入りイメージ images/uni.d88＋images/uni2.d88＋images/uni3.d88（3枚組）
  の収録物一覧と、容量による取捨選択の記録。
- [ツール盤 tools.d88](tools-disk.md) ― FS2 標準ディレクトリ配置（/BIN・/LIB・/SHARE・/DOC・/SAMPLE）のデータディスク。
- [ルート盤 root.d88](root-disk.md) ― Minix root disk 的カスタムイメージ。dd-mmap 環境＋TISH 初期シェル＋BLINK 自動有効、TSCM／SCED／TVI／RESCTL／ファイル操作／フィルター入り1枚完結起動盤。
- [第1分冊 Z80機械語とアセンブラ入門](book-vol1-z80-assembler-intro.md) ―
  原作第39話書籍1冊目の再現側。TOS縮小動作一巡、TMSH、Z80入門、
  EDAS/NEWASM簡単説明、作例BOOK1（ファイル入出力含む、xmil実走・実機未検証）。
- [第2分冊 共通IOCS利用方法と開発ツール群詳細](book-vol2-iocs-tools-smallc.md) ―
  原作2冊目（TinyBASICコンパイラ本）とは異なる再編。IOCS席・RST 08H、
  M4/NEWASM/TLINK/CC詳細、SmallCの壁（CC用ライブラリ不可）、作例BOOK2。
- [TOS 標準セット盤 tos.d88／tos.cmt](tos-disk.md) ― root 盤の TOS 版。INIT なし・常駐は明示ロード、標準常駐 GTLEDIT／RMM／BLINK／MON と標準外部コマンド一式入り。テープ版 tos.cmt／tos.wav は単独起動で TMSH まで到達。
- [未結線・後続任せ・未実装の棚卸し](unwired-inventory.md) ― 2026-12-19時点の残件分類（判断待ち／実施可能／記録のみ）と推奨順の要約。
- [盤毎概要（全 .d88 イメージ）](disk-overview.md) ―
  同梱40盤の用途・形式・収録物全件（実イメージ走査で生成）。
- [FS1 ver.0 / FS2 対応表](fs1-compatibility.md) ―
  全プログラムの対応分類と統一条件（生成物、tools/fscompat）。
- [ファイル指定規約](file-specification.md) ― DOS 共通のファイル
  指定形式、長さ・深さの規約提案、デバイス対称性マトリクス、
  FS 用語の新旧対応と判断事項。
- [コマンド・システム要素 逆引き目次](disk-reverse-index.md) ―
  要素名から収録盤とパスを引く目次（実イメージ走査で生成）。
- [コマンド別 .d88 収録ガイド](disk-inclusion-guide.md) ―
  手組みディスク用に、コマンドごとの必要ファイルと
  無い場合の縮小動作を一覧化したもの。
- [標準シェルの最低限コマンド](shell-commands.md) ― 最初に必要になる
  コマンドだけ。
- [標準シェルコマンド リファレンス](shell-command-reference.md) ―
  全コマンドの詳細。
- [独自拡張シェル作成規約](shell-convention.md) ― 自分で拡張シェルを
  作る時の常駐席・引数・終了コード・環境変数の規約。
- [コマンドリファレンス（完全版）](command-reference.md) ―
  標準シェル組み込みコマンドとディスク上の全プログラムを網羅した一冊。
- [クイックリファレンス](quick-reference.md) ― 1〜2ページの早見表。
- [個別文書の一覧](programs/index.md) ― コマンド／プログラムごとの
  利用者向け個別文書。
- [CALC 利用ガイド](programs/calc.md) ― 表計算の入力・式・CSV。
- [GGDRV／GGTST](programs/ggdrv.md) ― ゲーム専用グラフィック
  ライブラリ（PCGダブルバッファ＋差分描画）と実証。
- [GFXDRV／GFXSET／GFXTST](programs/gfxdrv.md) ― フォント・
  グラフィック・テキストディスプレイドライバ（B20）と実証。
- [SEDRV／SETST](programs/sedrv.md) ― 効果音ドライバ
  （MMLとは別系統、後勝ち上書き、BGM共存）と実証。
- [VSHOOT](programs/vshoot.md) ― 縦スクロール
  シューティング（原作第21話、2本目の展示ゲーム）。
- [MDV の使い方](programs/mdv.md) ― Markdown ビューワー。
- [SCED](programs/sced.md)／[MCED](programs/mced.md)／[KSCED](programs/ksced.md)
  ― エディタのキー操作。
- [デバッガ](programs/shell-x.md)／[RDBG](programs/rdbg.md)／
  [リモートデバッグプロトコル](remote-debug-protocol.md)
- [シリアル／PTY 外部ターミナル接続手順](serial-pty-terminal.md) ―
  DTERM と逆側（DEVCTRL /dev/pty bind se）、XMIL_SERIAL の配線。
- [使用例（ユースケース）](use-cases.md) ― 場面ごとの操作の流れ。
- [Termux で読む・いじる](termux.md) ― Android の Termux で
  リポジトリを扱う小技。
- [参考資料目次](references/INDEX.md) ― references 配下の一覧。
- [システム階層図](references/system-hierarchy.md) ― 現状と将来像の
  層構成図（参考資料）。
- [Z80 オペコード完全表](references/z80-opcodes.md) ― 全プレフィックス面の
  自作表（EDAS固定表と照合済み）。
- [Z80 8進パターン逆引き表](references/z80-octal-patterns.md) ― 8進分解の
  読み方と用途・定石からの逆引き。
- [X1 ハードウェアリファレンス](references/x1-hardware.md) ― TapeOS視点の
  確認済み範囲（出典明記）。
- [IOCS および拡張 IOCS 解説](references/iocs.md) ― 接口の案内
  （正本は interface-spec）。
- [用語集](references/glossary.md) ― 概念・形式・命名の早見表。
- [システムコール層（RST 08H）](syscall.md) ― 番号で呼ぶ核サービス
  （ロードマップ247）と実証プログラム SYSTST。
- [ABI 一覧と対称性](abi.md) ― 言語⇔機械語・言語⇔言語の
  呼出経路マトリクス、CC⇔アセンブリ呼出規約、空きセルの明記。

## 言語仕様

- [TinyBASIC 言語仕様（TBI／TBC）](lang-tinybasic.md)
- [SmallC 言語仕様（SCC／SCI）](lang-smallc.md)
- [有名アルゴリズム ライブラリとサンプル](algorithms.md) ―
  ALGO.C（整列・探索・文字列・グラフ・数値・圧縮／暗号の教材版）と
  サンプル3本。対象マトリクスと空きセルの理由つき。
- [CC 言語仕様（フル K&R C）](lang-cc.md)
- [SCC と CC の違い](lang-scc-cc-comparison.md) ― SmallC とフル K&R C の対照表、使い分け、空きセル。
- [Tiny Scheme 言語仕様](lang-tiny-scheme.md)
- [WICS 言語仕様（互換サブセット）](lang-wics.md)
- [Tiny Perl 言語仕様（TPERL）](lang-tinyperl.md)
- [Tiny ash 言語仕様（TASH、POSIX sh サブセット）](lang-tash.md)
- [Tiny古典言語 言語仕様（TCOBOL / TFORT / TPASCAL）](lang-tinyclassical.md)
- [Tiny Python 言語仕様](lang-tinypython.md)
- [Tiny PocketJS 言語仕様](lang-tinypocketjs.md)
- [Tiny Lua 言語仕様](lang-tinylua.md)
- [Tiny Go 言語仕様](lang-tinygo.md)
- [Tiny Erlang 言語仕様](lang-tinyerlang.md)
- [Tiny Oz 言語仕様](lang-tinyoz.md)
- [Tiny Lucid 言語仕様](lang-tinylucid.md)
- [Tiny Rust 言語仕様](lang-tinyrust.md)
- [Tiny Prolog 言語仕様](lang-tinyprolog.md)
- [Tiny Forth 言語仕様](lang-tinyforth.md)
- [CASLⅡ言語仕様](lang-casl.md)
- [Tiny HSP 言語仕様](lang-tinyhsp.md)
- [Tiny Julia 言語仕様](lang-tinyjulia.md)
- [TinyAWK 言語仕様](lang-tinyawk.md)
- [sed 言語仕様](lang-sed.md)

## 技術解説

- [技術解説シリーズ索引](tech/tech-00-index.md) ― モジュール別の
  設計と実装、原作との技術的差異を根拠付きで解説するシリーズの
  入口です。
- [技術解説19 dd-mmap](tech/tech-19-dd-mmap.md) ― メモリを
  ファイルとして見る根幹機能。放り込まれた人は生存導線から。
- [技術解説20 実行形式](tech/tech-20-execution-forms.md) ―
  平坦・TOSR・RREL の使い分け。
- [技術解説21 オーバーレイとプロセス](tech/tech-21-overlay-process.md) ―
  席の差し替えとプロセスイメージのファイル化。
- [技術解説22 ページングバイナリ比較](tech/tech-22-paging-binary.md) ―
  オーバーレイとの比較検証と最適ページサイズ。
- [技術解説23 カーネルコアのダイエット余地](tech/tech-23-kernel-core-diet.md) ―
  核9,214/9,216バイトの内訳と逃がし候補。

## 仕様と記録

- [インターフェース仕様](interface-spec.md) ― 上層プログラムが
  依存してよい契約の正本。
- [監査（全スイート回帰）の方法と結果](audit.md)
- [KJDICT 辞書形式](kjdict-format.md) ― かな漢字変換辞書の
  バイナリ形式仕様（KSCED 段0、139 と共有設計）。
- [ROM・フォント等の出自とライセンス](rom-provenance.md)
- [成果物年表](deliverables.md) ― 公開リポジトリの履歴に基づく
  成果物の一覧（新しい順）。
