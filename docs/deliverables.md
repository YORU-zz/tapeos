# 成果物年表

この文書は、公開リポジトリ（tapeos および xmil-libretro）の履歴に基づく成果物の一覧です。新しい順に並べています。プロジェクトの作業開始は 2026-11-20 で、先行公開は 2026-11-22 です。[xmil] と付いた項目は xmil-libretro 側の成果物です。

利用者向けの使い方は [CALC](programs/calc.md)、[MDV](programs/mdv.md)、
[SCED](programs/sced.md)／[MCED](programs/mced.md)、
[デバッガ](programs/shell-x.md)／[RDBG](programs/rdbg.md) を参照してください。

## 2026-12-03

- Hu-BASIC 形式互換層（ロードマップ56）：55 の形式層に 3 つ目の形式として Hu-BASIC（X1 2D）を追加（仕様 §3.8）。署名接口 hubsig にブートヘッダの "Sys" 署名を登録し、S-OS のシステムディスクも Hu-BASIC と判定する。FDIR は一覧にファイル種別（BIN／BAS／ASC）とサイズを表示し、FCOPY は TOSD との双方向コピーに加えて方向 D で Hu-BASIC 上のファイル削除、FNEW は Hu-BASIC ディスクの初期化を拒否する。書込みは署名で確定できるためゲートなし。形式の解釈は公開資料（HuDisk の形式文書と L3DiskEx の仕様書）のみに基づくクリーン実装で、MZ 版 Hu-BASIC（反転形式）は対象外。ブートヘッダを持たないディスクは「不明」判定になる

- FDD ファイルシステム互換（ロードマップ55）：CP/M 形式（再現側定義 X1-2D）と FAT12（同 TOSFAT）の読み書きを TOSD と相互に行う互換層（仕様 §3.8）。判定専用の FDIR、双方向コピーの FCOPY、初期化の FNEW を fd.d88 に収録。形式判定は読み取りのみで、CP/M への書込みはヒューリスティクス判定のため利用者確認を必須とする。Hu-BASIC は 署名接口のみ（判定本体は後続項目）。FAT16 は現行媒体では適用外と判断

- OUROBO/DOS Filesystem ver.0（FS1）：空き目次による領域再利用と複数ブロックディレクトリ（FD 最大127ファイル／RAMDISK 最大31ファイル）を TOSD に追加（仕様 §3.7）。削除はディスクプログラム DEL、空き目次の再構築は REBUILD（fd.d88 に収録）。旧形式 FD は DEL／REBUILD がその場で FS1 へ移行する。標準シェル・EDAS・NEWASM・SCED・MDV・DISASM／.EDIS・PRT が FS1 に対応し、全ディスクイメージを FS1 形式で再生成。TinyBASIC／SmallC の両コンパイラは当時 FS1 ディスクからの読み取り専用だった（本体サイズ上限のため。後にロードマップ110 TOSW の核サービス化で全コマンドが FS1 書込み可になった。詳細は技術解説03）

## 2026-11-25

- CI 堅牢化：Pasmo 0.5.3-7 へのバージョン固定、ROM 台帳検査への拡張子ベース走査の併用
- 変更分類 A/B/C と承認ゲートの導入（仕様 §7.1、ベースライン再生成の機械的ゲート、変更履歴）
- CI ワークフロー（ビルド＋契約チェック＋台帳チェック＋スモーク）
- 監査ドキュメント（docs/audit.md）とスモークチェック
- ROM 出自台帳（許可リスト方式）と検査スクリプト
- 契約チェック（公開範囲の抜粋）の同梱
- インターフェース仕様の公開写し（docs/interface-spec.md）
- 技術解説シリーズ（docs/tech/、全13文書。C 処理系の系譜とプリンタの扱いについての追記を含む）
- 言語仕様（TinyBASIC、SmallC、Tiny Scheme）
- 使用例（docs/use-cases.md）
- 標準シェルコマンドの詳細リファレンス
- 起動と IPL-ROM の動き、標準シェルの最低限コマンドの文書
- TSDEMO 参照名の修正と tsboot の現行の標準シェルでの再生成

## 2026-11-24

- デバッガ改良（第56話）：二層リモートデバッガと標準シェル世代交代
- 単独デバッガを SDBG から RDBG（Relocatable Debugger）へ改名
- 単独デバッガ SDBG（TOSR 自己再配置＋逆アセンブル表示つき）
- README に実機未検証の注記を追加
- テープイメージの変換済み WAV 版（tapeos.wav／tsboot.wav）
- TinyBASIC／SmallC から Tiny Scheme を呼ぶ Scheme 呼び出し
- TinyBASIC 潜在バグ2件の修正
- EDAS への逆アセンブラ組み込み（Z コマンド＋.EDIS モジュール）
- DISASM（Z80 逆アセンブラ単体版）
- [xmil] RS-232C ボード（i8251）の追加

## 2026-11-23

- SmallC（SCC コンパイラ／SCI インタープリタ）と TinyBASIC 双方向変換
- wavclean（WAV 正規化／.cmt⇔WAV 変換ツール）
- Tiny Scheme 2段階ブートローダー（TSLOAD）
- TinyBASIC（TBC コンパイラ／TBI インタープリタ）
- [xmil] CMT の WAV 対応（再生／録音、固定しきい値）

## 2026-11-22

- MCED（MicroEmacs 風エディタ）
- TapeOS（Sharp X1）暫定版の先行公開スナップショット
- [xmil] 暫定版パッケージ（CC0 互換 IPL ROM の同梱、README、NOTICE、VERSION）
- [xmil] TapeOS パッチセット（CMT プレイヤー、EMM 1MB／RAMDISK、キーボード修正）

## 2026-11-20

- プロジェクトの作業開始（TapeOS 再現の着手）
