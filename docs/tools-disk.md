# ツール盤 tools.d88（FS2 標準ディレクトリ配置）

`images/tools.d88` は、標準ディレクトリ配置
（[interface-spec §3.7.6](interface-spec.md)）の実物です。
FS2 のデータディスクで、`.TOSBODY`／`.INIT` を
持たないため**単体では起動しません**（root／UNI#／
shell 等のシステムディスクは 2026-12-19 から FS2
階層で起動可能です、§3.7.2・§3.7.6）。UNI# DISK や
shell.d88 で起動してから差し替えて使います。空きはほぼ無く（2026-12-19 の CFIO 版9＋`.CFLOOVL` 追加で
TRUE／FALSE と PAGE.TXT／HELLO.TSH サンプルを、版10＋
`.CFAUOVL`＋WAVTAPE 追加で TAR を再配分）、
作業盤として使うなら先に不要ファイルを消してください。

## 配置

| 場所 | 内容 |
|---|---|
| `/BIN` | USE、TSCM、DIR、FSUTIL、MT、CAT、GREP、SORT、SED、AWK、LESS、DIFF、PATCH、RCS、COPY、REN、DEL、TLINK、SAR、SOSTST、SOSGST、SOSCRN、TISH（容量確保で順次外したもの：WC／HEAD／TOUCH／MORE／WAVTAPE／ECHO／DATE／TIME／CAL／REBUILD／NEWFILE／TMAKE 等は他盤にあります。TAIL は LESS 検索成長の容量確保で2026-12-29 B34に外しました。shell.d88／uni.d88／root.d88／tos.d88 にあります） |
| `/SHARE` | .CFIO、.CFDDOVL、.CFT1OVL、.CFHDOVL、.CFLOOVL、.CFAUOVL、.CFPIOVL、.TSCMOVL（LIBPATH 結線済みオーバーレイ） |
| `/LIB` | CLIB.A（CC ライブラリアーカイブ。CLIB2.A はフルセット化で大きくなり容量のため未収録、cc2.d88 参照。CLIB3.A／CLIB4.A は cc3.d88）、STDIO.H、STRING.H、STDLIB.H、MATH.H、SCHEME.H、SCMLIB.H、CTYPE.H、UNISTD.H、FCNTL.H、ERRNO.H（残りの新規ヘッダ LIMITS.H 等は容量のため cc3.d88 のみ）（MATHLIB.A／MATHLIB2.A／SCHEME.A は容量のため未収録。cc.d88／cc2.d88 参照） |
| `/ETC` | INITRC（起動スクリプト。init は `/ETC/INITRC` 優先、旧ルートへフォールバック） |
| `/DOC` | INDEX.MD、KANJI.MD（GUIDE.MD／REF.MD は表示範囲形の容量確保で2026-12-19に外しました。shell.d88 にあります） |
| `/SAMPLE` | SUM.AWK（RE.AWK／DATA.CSV／FRUIT.TXT／FIX.SED／VEG.TXT／KANJI.TXT は COPY -r 成長の容量確保で外しました。ソースは src/ に残存） |
| ルート | PATHRUN、.SHELL（-x 実行後の前面復元用）、.FSMVEN、.FS2MOD、.FS2WRT、.FS2UTL、FILER.SCM（ブートストラップ例外、§3.7.6） |

## 使い方

1. UNI# DISK（uni3.d88 等）か shell.d88 で起動します。
2. 起動時に既定形式（FS2）の主モジュールと
   ユーティリティ・オーバーレイが EMM へ退避されます
   （interface-spec §3.7.3）。手作業の常駐は不要です。
3. ディスクを tools.d88 へ差し替えます。
4. 既定 `PATH=FD0:/BIN;RD0:/BIN` のため、`/BIN` の
   コマンドは裸の名前で引けます。

```
r pathrun
g 4000 -x ECHO HELLO
g 4000 -v DIR
```

`-v` は見つかった候補パス（`FD0:/BIN/DIR`）を表示して
ロードします。実行は PATHRUN `-x`、または TISH の外部
実行（PATHRUN フォールバック）で行います。標準シェル
TMSH の `r 名前` はルートで見つからない場合に PATHRUN
へフォールバックしますが、ロード先が前面と重なるため
続く `g 4000` では実行できません（前面が再ロードされて
います）。実行形式は `-x` を使ってください。

## 制限・既知の問題（2026-12-17 実測）

- 標準シェル TMSH 単体では階層の中身は見えません
  （`f` はルートのみ）。一覧は DIR の `BIN/` 形式、
  移動・実行は FILER が代替経路です。
- 2026-12-17 の実走切り分け・修正で、DIR の `BIN/`
  一覧（30件）、FILER の階層移動（BIN 30件・LIB・DOC・
  SAMPLE）と BIN 内プログラム実行・復帰、TOUCH の
  FS2 既存ファイル mtime 再刻印と TMAKE の再ビルド
  判定（最新→TOUCH 後は再ビルド）を確認しています。
- EMM が無い環境でも、ブートスタブ常駐リーダー
  （§3.7.2「ブート」）が差し替え先 FS2 盤のルートから
  モジュールを再読込みするため、ユーティリティ入口
  （FORMAT／RENAME／REBUILD／ENUM）は成立します。
  ただし CP/M ゲスト TPA が常駐リーダーを上書きした
  後は定義済み失敗になります。
- 実機未検証です。エミュレータ（xmil）で PATH 検索・
  `-x` 実行・候補パス表示を確認しています。

自分用の配置を作る場合は、ホスト側 `tools/fs1v1`
（create／mkdir／put）で FS2 像を作り、同じ配置に
置いてください。`SOURCE_DATE_EPOCH` を設定すると
mtime が固定され、像がバイト再現可能になります
（build.sh はこれで tools.d88 を生成しています）。

CAT／MORE／LESS、GREP、WC、SED、AWK、WICS 系の CFIO ローダーは FS2 の `.CFIO` を FS2_PATH `/.CFIO` で解決して読み込み、ルートに無ければ `/SHARE/.CFIO` へフォールバックします（本盤では `/SHARE` 配置。旧ルート平置きも読めます）。TSCM の `.TSCMOVL` も同様に `/SHARE` 配置です。PATHRUN の `-x` 実行で CFIO 消費者を起動した場合も、復帰トランポリン（0xC700）と呼び出し側スタックの使用により、CFIO が PATHRUN 本体（0x9000席）を上書きしても正常に戻ります。ファイル指定は `FD0:/SAMPLE/SUM.AWK` のようなデバイス記述子が使えます。
