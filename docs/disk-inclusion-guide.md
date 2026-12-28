# コマンド別 .d88 収録ガイド

ロードマップ255。自分用のディスクイメージを手組みするとき、
各コマンドについて「どのファイルを入れればよいか」「それぞれが
何なのか」「無いとどうなるか（縮小動作）」を一覧化したものです。
組み立て手順そのものは
[自分用のディスクイメージを作る](make-your-own-disk.md)、
全部入りの一例は [Tiny UNI# DISK](uni-disk.md) を参照してください。
同梱盤そのものの収録物は [盤毎概要](disk-overview.md)、
要素名から収録盤を引く場合は
[逆引き目次](disk-reverse-index.md) が正本です
（どちらも実イメージ走査で生成）。

単体で起動せず、利用者が名前で直接指定もしない
オーバーレイ系モジュール（核・前面・ドライバ・言語
オーバーレイ等）のファイル名は、先頭に「.」を付けます
（ロードマップ195、常設規則。新規モジュールも最初から
この形で命名します）。一覧表示で隠す機能はありません。

FS2 ボリュームでは標準ディレクトリ配置
（interface-spec §3.7.6：コマンドは `/BIN`、リンク用ライブラリ・ヘッダは
`/LIB`、結線済みオーバーレイ等の共有モジュールは
`/SHARE`、設定は `/ETC`、文書は
`/DOC`、サンプルは `/SAMPLE`、起動系と FSMOD
モジュール等はルート例外）に従ってください。ドット名
オーバーレイ（`.CFIO`／`.TSCMOVL` 等）はルート優先・
無ければ同ドライブ `/SHARE`、次に旧 `/LIB` の順で
探されるため、FS2 では `/SHARE` 配置が標準で、
旧ルート平置き・旧 `/LIB` 配置も従来どおり
読めます。`INITRC` は `/ETC/INITRC` 優先・旧ルート
フォールバックです。
実物は [tools.d88](tools-disk.md) と、2026-12-19 から
FS2 階層で起動する root／uni／uni2／uni3／shell／fd／
man／man2／man3／man4／cc／cc2／cc3 です（単機能専用盤は
平置き FS0 のまま。man ページは `/MAN`）。標準シェル TMSH
単体では階層の中身は見えないため、一覧は DIR の `BIN/`
形式、移動・実行は FILER を使います（現行の制限は
tools-disk.md の既知の問題を参照）。

ロードアドレスは `tools/putfiles` に渡す記録値です。
`0` は「直接実行せず、プログラムがファイルとして読む
データ／モジュール」を意味します。プログラム本体そのものが
無い場合、標準シェルの `r 名前` は `?` になります。

0x9000 へロードされるモジュール（.SCMCORE／.CFIO／.EDIS）は
互いに排他的です。住人はプールヘッダの ID（+24）で判定
され、異なる住人を上書きしたロードは破壊ロードフラグ
（+28）に記録されます（仕様 §2.13）。旧モジュール
（ヘッダ無し）もマジック判定でそのまま使えます。

## 起動系（全ディスク共通の土台）

| ファイル | ロード | 何か | 無い場合 |
|---|---|---|---|
| （システム領域のブートスタブ） | ― | IPL が読む2段階ブートの第1段。`tools/mkd88` が書き込む | 起動しない |
| .TOSBODY | 0x2000 | TMSH核の TOSR イメージ（実配置は標準 0x1C00） | ブートスタブが停止する |
| .SHELL | 0x4000 | 標準シェルの CLI 前面 | 最小モニタで起動する |
| .EPOOL | 0xD000 | EMM プールドライバ | EMM プールなしで起動。プール依存機能（MDV/KSCED の漢字表示、CALC モジュールの同時常駐、TSCM の外来形式アクセス等）が縮小する |
| .DBGOVL | 0xEFA0 | デバッグスタブ対話部（標準シェル `x` で読込） | `x` が `NO DBGOVL` になりスタブに入れない（常駐核の捕捉・メールボックス署名は残る）。現在ドライブが RAMDISK の時は FD へフォールバックする |
| .GTLEDIT | 0xE180 | 行内編集エンジン | 行入力が末尾追加＋BS のみになる |
| .HISTMOD | 0x9000 | コマンドライン履歴モジュール（プール席、.EPOOL と同じディスクに収録） | ↑↓履歴が無効になる（行内編集は継続）。EMM／.EPOOL が無い場合も同様に縮退する |

## Scheme 系

| コマンド | 必要ファイル | 無い場合の縮小動作 |
|---|---|---|
| TSCM | TSCM（0x4000）＋**.TSCMOVL（0、必須。FS2 では `/SHARE` 配置可）**。任意：AUTO.SCM（起動時自動評価）、.CFIO（0x9000、外来形式アクセス用）、.EPOOL | .TSCMOVL が無いとオーバーレイ原始手続き（数値塔・ファイル・ストリーム等）が失敗する。.CFIO／.EPOOL が欠けると外来形式操作はエラー（`file-exists?` は `#f`）。EMM が無いと大きいスクリプト読み込み・外部実行が失敗する（オーバーレイ自体はGRAM／ディスク再読込みへ縮退） |
| TSCMSH | TSCMSH（0x4000）＋**.SHBODY（0、必須）**＋**.TSCMOVL（0、必須。FS2 では `/SHARE` 配置可）**。任意：AUTO.SCM / AUTO.SH | .SHBODY が無いと `NO .SHBODY` で終了する。.TSCMOVL が無いとシェル本体の原始手続きが失敗する |
| SCALC | SCALC.SCM（0）＋TSCM（0x4000）。`r tscm` / `g 4000 SCALC.SCM` | TSCM が無ければ実行できない。保存機能自体がない |
| FILER | FILER.SCM（0）＋TSCM（0x4000）。`r tscm` / `g 4000 FILER.SCM` | TSCM が無ければ実行できない |
| OBASE | OBASE.SCM（0）＋TSCM（0x4000）。`r tscm` / `g 4000 OBASE.SCM`。テーブルファイル `NAME.OB` は利用者が作る | TSCM が無ければ実行できない。テーブルは384バイト上限の小テーブル専用 |
| 標準シェル `l` | .SCMCORE（0x9000、ゲートv9）＋.SCMCORE2（0xC800、数値塔ディスパッチャ、記述子版数2）＋.SCMNTA/B/C・.SCMCOLD（0xEFA0、fetchページング）。Lが自動読込・登録。SCI／TBIオーバーレイ席と競合 | `NO SCMCORE` で標準シェルへ戻る。数値塔一式の収録はshell／tinybasic／smallc／yahbi／ep56／uni3（cc／uni／uni2には無し）。本体モジュールが欠けると塔演算はE_TAPE |

## エディタ・文書系

| コマンド | 必要ファイル | 無い場合の縮小動作 |
|---|---|---|
| SCED | SCED（0x4000）のみ | EMM が無いと主メモリ裏付け（6KB×2 バッファ、`NO EMM - RAM MODE 6KB X2`）で起動し、読込み・保存上限も 6KB になる。フル容量（24KB×2）には EMM が必要 |
| KSCED | KSCED（0x4000）＋.KJOVL（0x8000、漢字表示・全角かな・SKK変換）＋.KJDICT（0、SKK辞書）＋.MISAKI8（0、フォント）＋.EPOOL。EMM 必須（EMM が無いと `EMM NOT FOUND` で起動しない） | .KJOVL／.MISAKI8／.EPOOL のいずれかが無いと半角2セル表示（編集・保存は継続）。.KJOVL が無いと全角かな切替・SKK変換が始まらない。.KJDICT が無いと変換時に `NO DICT`（かな確定は可能）。.MISAKI8 が無くても入力・変換は働き候補字形は `?`。任意：GAIJI8（0、外字フォント。無いと外字は〓表示） |
| MCED | MCED（0x4000）のみ。EMM 領域を使用 | 付随ファイル依存なし |
| MDV | MDV（0x4000）＋.MDVOVL（0x8000、漢字描画と MDV.CFG 読み取り）＋.MISAKI8（0）＋.EPOOL。任意：MDV.CFG（0、チェーン先エディタ選択）、INDEX.MD（0、既定文書）、チェーン先 SCED または KSCED | .MDVOVL／.MISAKI8／.EPOOL が揃わないと漢字は半角2セル表示。MDV.CFG が無いとチェーン先は SCED。指定エディタが無いと `NO EDITOR` で閲覧継続。INDEX.MD が無いと `OPEN:` プロンプト。任意：GAIJI8（0、外字フォント。無いと外字は〓表示） |

## フィルター系（全て .CFIO 必須）

| コマンド | 必要ファイル | 無い場合の縮小動作 |
|---|---|---|
| AWK | AWK（0x4000）＋.CFIO（0x9000）。サンプル SUM.AWK / RE.AWK / DATA.CSV | .CFIO が無いと `NO CFIO` で戻る |
| TPERL | TPERL（0x4000）＋.TP1.OVL〜.TPL.OVL（0xC000）＋.CFIO（0x9000）＋.EPOOL（0xD000、任意）＋.FSMVEN／.FS2MOD／.FS2UTL。サンプル HELLO.PL / GREET.PM | オーバーレイが無いと `TPERL: NO .TPn.OVL` で戻る。専用盤 images/tperl.d88 収録 |
| DDMAP | DDMAP（0x4000）＋DDHELLO（TOSR サンプル、記録ロード 0xBC00）＋PATHRUN（0x4000、TOSR システムローダー）＋.EPOOL（0xD000、EM0:/EM1: 裏付け。任意）＋.CFIO（0x9000）＋.CFDDOVL（0xC600、CFIO dd ストリーム。任意）＋DDTST（検証、任意） | .EPOOL が無いと EM0:/EM1: 無効で MM0:/GR0: のみ。.CFDDOVL が無いと CFIO の dd 接頭辞だけ失敗。専用盤 images/ddmap.d88 と tools.d88（/SHARE/.CFDDOVL）収録 |
| SED | SED（0x4000）＋.CFIO。サンプル FRUIT.TXT / FIX.SED | 同上 |
| GREP | GREP（0x4000）＋.CFIO。サンプル FRUIT.TXT / VEG.TXT | 同上。入力ファイルが無い場合は無言で飛ばし終了コード2、残りを検索 |
| WC | WC（0x4000）＋.CFIO。サンプル KANJI.TXT | 同上。入力ファイルが無い場合は無言で飛ばし終了コード1、残りを数える |
| HEAD / TAIL / SORT | HEAD／TAIL／SORT（各0x4000、共通本体 src/filter.inc）＋.CFIO。サンプル FRUIT.TXT | 同上。入力ファイルが無い場合は無言で飛ばし終了コード1、残りを処理。保持容量は HEAD／TAIL 9,216バイト（HEAD遅延形・TAIL保持形の -o 時は5,120バイト）。SORT は小入力 RAM・大入力は中間ファイル `.SORTTMP0/1`（書込み可能な FD／RD ボリューム直下が必要）で外部マージ |
| CAT | CAT（0x4000）＋.CFIO。サンプル PAGE.TXT / KANJI.TXT | .CFIO が無いと `NO CFIO` で戻る。入力ファイルが無い場合は無言で飛ばし終了コード1、残りを表示 |
| MORE | MORE（0x4000）＋.CFIO。サンプル PAGE.TXT | 同上 |
| LESS | LESS（0x4000）＋.CFIO。サンプル PAGE.TXT | 同上。14,848バイト／1,024行超は先頭のみ（`TRUNC` 表示） |
| MAN | MAN（0x4000）＋.CFIO＋MANINDEX＋ページ実体 `<トピック先頭8文字>.1`（docs/programs から tools/mkmanpages で生成、別名コピー込み） | .CFIO が無いと `NO CFIO` で戻る。ページは専用 man 盤3枚組（images/man.d88／man2.d88／man3.d88、`/MAN` 配置。MAN 本体は `/BIN`、.CFIO は `/SHARE`）に分けて収録し、各盤に全索引が入るため無いページは所在盤を示す。日本語表示は JCON 環境で（無ければ半角グリフ化け）。手組み盤では MAN＋.CFIO＋MANINDEX＋必要なページだけでも動く |
| TVI | TVI（0x4000）のみ。FS1 層内蔵、CFIO 不要 | 付随ファイル依存なし。ネイティブ形式（TOSD 旧形式／FS1／RAMDISK）のみ、12,288バイト超のファイルは開けない |
| TISH | TISH（0x4000）のみ。付随ファイル不要 | 無い場合は標準シェル TMSH／TSCMSH で代替可。子が常駐席 0xC600–0xDF7F を上書きすると戻れない場合がある（通常経路は席退避で復元）。PATH 検索フォールバックには PATHRUN（0x4000）も置く |

## ファイル・メディア系

| コマンド | 必要ファイル | 無い場合の縮小動作 |
|---|---|---|
| DEL | DEL（0x4000）のみ。修復用に REBUILD 併録がおすすめ | FS1 空き目次が壊れていると `INDEX DAMAGED - RUN REBUILD` で削除しない |
| REBUILD | REBUILD（0x4000）のみ | 記述子自体が壊れたディスクは `NO TOSD DISK` で修復範囲外 |
| DIR | DIR（0x4000）のみ。FS1 層内蔵、CFIO 不要 | 付随ファイル依存なし。無い場合は標準シェルの `F` で代替可（ドライブ・パターン指定と空き表示なし） |
| DATE／TIME／CAL | 各プログラム（0x4000）のみ。.CFIO 不要 | 付随ファイル依存なし。無い場合は標準シェルの `C` で日時表示のみ代替可（スクリプト実行とカレンダーなし）。RTC の無い機種では `NO RTC`（CAL の年月明示は可） |
| DIFF／PATCH | 各プログラム（0x4000）のみ。.CFIO 不要 | 付随ファイル依存なし。unified diff 形式で GNU diff/patch と相互運用。uni3.d88に収録 |
| RCS | RCS（0x4000）のみ。.CFIO 不要 | 付随ファイル依存なし。アーカイブは対象ファイルと同じドライブの `FILE,V`。DIFF 併録がおすすめ（旧版との差分確認）。uni3.d88に収録（shell.d88からは外しました） |
| FDIR | FDIR（0x4000）のみ | 付随ファイル依存なし |
| FCOPY | FCOPY（0x4000）のみ | 付随ファイル依存なし |
| FNEW | FNEW（0x4000）のみ | 付随ファイル依存なし |
| MKTOSD | MKTOSD（0x4000）。源ディスクに .TOSBODY＋.SHELL（必須）、.EPOOL / .GTLEDIT / MKTOSD 自身（任意） | .TOSBODY／.SHELL が無い源では書き込み前に中止。任意ファイルは入らなければ `SKIPPED` で省略 |
| MKTAPE | MKTAPE（0x4000）。源ディスクの条件は MKTOSD と同じ | 同上。4800bps 版TMSHから書いたテープは IPL 起動不可 |
| FS1T | FS1T（0x4000、fd.d88 のみ。shell.d88／UNI# セットは満杯） | テープ・ブロックデバイス（interface-spec §4.7）。単体で完結し、FS2 サービスに依存しない。put は実デッキ専用（エミュレータ不可） |
| MT | MT（0x4000、fd.d88／uni2.d88＋tools.d88 `/BIN`。shell.d88 は満杯） | テープ操作（mt 相当、interface-spec §4.8）。単体で完結。wtest／rec はテープを消す操作（引数形式は Y 必須）。play／rec は /DEV/AUX の搬送担当 |
| WAVTAPE | WAVTAPE（0x4000、uni2.d88。2026-12-24に tools.d88 から外れた）＋.CFIO（版10）＋.CFAUOVL（0xC600、fd.d88／uni2.d88／tools.d88 `/SHARE`） | テープ音声と WAV の往復（interface-spec §3.7.7／§4.8）。8000Hz 1ビット矩形波。rec 出力はカレントドライブのルート（FS2で16文字以内・180秒まで、旧形式は10文字以内・8秒まで）、play は Y 必須。X1 専用 |
| USELOOP / DD / LOTST | USELOOP（0x4000）＋DD（0x4000）＋LOTST（0x4000、検証）＋.CFIO（0x9000）＋.CFLOOVL（0xC600、CFIO LO ストリーム） | ループデバイス LO0:（interface-spec §3.7.7）。USELOOP で束縛した通常ファイルを生セクタデバイスとして扱い、DD でセクタコピーする。.CFLOOVL が無いと LO0: open／照会はエラー 1。ddmap.d88 に収録（.CFLOOVL のみ fd.d88／tools.d88 `/SHARE` にも。USELOOP／DD 本体は容量都合で ddmap.d88 のみ） |
| TAR | TAR（0x4000）のみ。LZRC コーデック内蔵、CFIO 不要 | 付随ファイル依存なし。アーカイブと対象ファイルは同じドライブ（`-d1` で RAMDISK） |
| COPY | COPY（0x4000）のみ。FS1 層内蔵、CFIO 不要 | 付随ファイル依存なし。コピー先は初期化済み TOSD 媒体が必要（RAMDISK は標準シェル `I` で初期化） |
| REN | REN（0x4000）のみ。FS1／外来形式層内蔵、CFIO 不要 | 付随ファイル依存なし。RAMDISK へ移せば FD を対象ディスクに差し替えて使える |
| NEWFILE | NEWFILE（0x4000）のみ。FS1 層内蔵、CFIO 不要 | 付随ファイル依存なし。ネイティブ形式（TOSD 旧形式／FS1／RAMDISK）のみ。RAMDISK へ移せば FD を対象ディスクに差し替えて使える |
| M4 | M4（0x4000）＋サンプル MACRO.M4＋機上再生成キット（M4.C〜M4H.C／M4.H／CCRTM4.OBJ／M4.LST）。再生成には CPP／CC（cc.d88）・TLINK／COPY と EMM 裏付け RD0（`i 400`）が要る。.CFIO が起動ドライブのルートまたは `/SHARE`（旧 `/LIB` 配置も可） に必要 | NEWASM 前段のマクロプロセッサ。cdev.d88 に収録（2026-12-22 に cc2.d88 から移動、2026-12-24 に再生成キット併録のため CFIOTST が cdev.d88 から外れ ddmap.d88 のみになった）。NEWASM 本体は uni.d88 のままなので、作業盤／RAMDISK へ複写して使う。`-o` 出力は GRAM バッファ経由。詳細は [programs/m4.md](programs/m4.md) |
| RGEDIT | RGEDIT（0x4000）＋サンプル VSDATA。.CFIO が起動ドライブのルートまたは `/SHARE`（旧 `/LIB` 配置も可） に必要 | VSHOOT ツールデータ VSDATA のエディタ群（第25話、仕様§2.20）。VSHOOT／SEDRV と同盤の fd.d88 に収録し、編集→プレイが1枚で完結する。詳細は [programs/rgedit.md](programs/rgedit.md) |
| TLINK | TLINK（0x4000）のみ。FS1 層内蔵、CFIO 不要 | 付随ファイル依存なし。入力・出力は同一ドライブ（`-d1` で RAMDISK）。TOSAR 1 アーカイブ入力対応（未定義シンボルを定義するメンバーだけ引き込む）。uni3.d88 と shell.d88／fd.d88／cc.d88 に収録 |
| SAR | SAR（0x4000）のみ。FS1 層内蔵、CFIO 不要 | TOSAR 1 オブジェクトアーカイブ（Small AR）の作成・一覧・取り出し・削除。付随ファイル依存なし。fd.d88／uni3.d88／cc2.d88 に収録（shell.d88 は満杯のため未収録。cc.d88 からは CC `-S` オーバーレイ収録のため 2026-12-17 に外しました） |
| TMAKE | TMAKE（0x4000）のみ。付随ファイル不要 | Makefile とレシピのプログラムはカレントドライブのルートに置く。常駐席 0xC600–0xCF7F は TISH 席 0xC600–0xDF7F の前半と共有（同時使用不可）。uni3.d88／cc2.d88 に収録（cc.d88 からは CC `-S` オーバーレイ収録のため外しました） |
| TOUCH／ECHO／TRUE／FALSE | 各プログラム（0x4000）のみ。付随ファイル不要 | TOUCH は FS2 の mtime 更新（FS0 では空作成のみ）と TMAKE の相方。ECHO／TRUE／FALSE は TISH 組み込みの外部版でレシピ用。uni3.d88／fd.d88 に収録、ECHO／TRUE は cc.d88 にも収録（TOUCH／FALSE は cc.d88 に収まらない） |
| SOSCRN | SOSCRN（0x4000）のみ。X1専用 | 付随ファイル依存なし。tools.d88に収録（2026-12-28、棚卸し B33 の SOSFIL／SOSWRAP 成長で shell.d88 から移動）。ファイル系コールは未対応スタブ（ファイル担当は SOSFIL） |
| SOSWRAP | SOSWRAP（0x4000）。検証ゲスト SOSGST（0x8000 記録）と Scheme 起動 SOSLD.SCM（TSCM 経由、EMM 要）も併録。X1専用 | SOSGST が無いと既定ゲスト実行が失敗する（ゲスト名引数で別プログラムを指定可）。セッション中は前面再ロード・.EPOOL ロード不可 |
| CPMWRAP | CPMWRAP（0x4000、BDOS/BIOS 本体内蔵）。Scheme 起動 CPMLD.SCM（TSCM 経由、EMM 要）も併録。検証ゲスト CPMGST（0x0100 記録）は uni3.d88 収録（2026-12-28、棚卸し B33 の容量措置で shell.d88 から移動）。核 .TOSBODY が読めると TPA 約34KB、読めないと小 TPA。X1専用 | CPMGST が無いと既定ゲスト実行が失敗する（ゲスト名引数で別プログラムを指定可）。セッション中のディスク交換時は標準シェル復帰不可 |
| SOSFIL | SOSFIL（0x4000）。サンプルの検証対象として SOSTST（0x8000 記録）も併録。X1専用 | SOSTST が無いとサンプルのロード・実行検証が失敗する（モジュール自体は付随ファイル依存なし）。セッション中は前面再ロード・.EPOOL ロード不可（テーブル帯の退避・復元方式のため） |

## 言語系

| コマンド | 必要ファイル | 無い場合の縮小動作 |
|---|---|---|
| SCC / SCI | SCC（0x4000）＋.SCCOVL（0xB2C0）＋.SCCOBJ（0xB2C0、`.OBJ` 出力用）＋SCCLIB.A（分割リンク用）、SCI（0x4000）＋.SCIOVL6（0xB2C0）＋.SCIOVL / .SCIOVL2 / .SCIOVL3（各 0xC800、SCI 対話モード用）。ソース・出力はカレントドライブ追随（2026-12-22）、オーバーレイはカレント→FD 探索（2026-12-26）で、RD0 へ複写すれば言語盤なしで編集・実行ループが回ります。.SCMCORE／.CFIO の自動ロードは媒体探索順 RAMDISK（RD0→RD1）→FD です（2026-12-26）。Scheme 駆動フロントエンド（`/s`、ロードマップ158）用に .SCIOVL4（0xC800）／.SCIOVL5（0xD000）／.EPOOL（0xD000）／FE1.SCM（フロントエンド本体、TBI共用）・FE0.SCM・FEA.SCM・FEB.SCM（チャンク）と SCDRV.C。プログラム機能用に .SCMCORE（0x9000、Scheme 呼び出し）＋.SCMCORE2／.SCMNTA/B/C（数値塔。登録はLのみでSmallCライブラリは未登録）と .CFIO（0x9000、ファイル入出力）は相互排他。サンプル FIB.C 等（0x8000 記録） | .CFIO が無いと `fopen` が 0 を返す（止まらない）。.SCMCORE が無いと `scmeval`／`scmcall` が 0、`scmerr()` が 251 を返す（止まらない）。両方使うプログラムでは Scheme 側が優先され `fopen` は 0。.SCIOVL4／.SCIOVL5／.EPOOL／チャンクが無いと `/s` だけが使えません（対話モード自体は動きます） |
| TBC / TBI | TBC（0x4000。ソース・出力はカレントドライブ追随、2026-12-26）、TBI（0x4000。初期セッションドライブは起動時カレント、オーバーレイはセッション→FD 探索）＋.TBIOVL（0xC800、対話基盤）＋.TBIOVL2（0x7000、編集モード等）。.SCMCORE／.CFIO の自動ロードは媒体探索順 RAMDISK（RD0→RD1）→FD です（2026-12-26）。Scheme 駆動フロントエンド（`/s`、ロードマップ159）用に .TBIOVL3（0xC800）／.TBIOVL4（0xD800）／.EPOOL（0xD000）／FE1.SCM（SCI共用）。.SCMCORE＋.SCMCORE2／.SCMNTA/B/C（登録はLのみ）／.CFIO は SCC 側と同じ。サンプル FIB.TB 等 | 従来形は .TBIOVL なしでも動作。対話モードで .TBIOVL が無いとエラー7。.TBIOVL2 が無いと該当コマンドだけ `NG`。.SCMCORE が無いと Scheme 関数は 0、`scmerr()` は 251 |
| YAHBI | YAHBI（0x4000）。任意：.SCMCORE（0x9000、SEVAL／SCALL 用）＋.SCMCORE2／.SCMNTA/B/C（数値塔、登録はLのみ） | .SCMCORE が無くても全機能動作。SEVAL／SCALL は 0、`SCMERR` は 251 |
| CPP / CC | CPP（0x4000、31,206 バイト、付随ファイルなし）＋CC（0x4000、常駐 32,240 バイト）＋.CC1.OVL〜.CCD.OVL 13本（各 0xC000 記録、席容量 6,144 バイト。`.CCB.OVL`〜`.CCD.OVL` は `-S` 逆アセンブラ）＋ランタイム CCRT.OBJ＋ライブラリアーカイブ CLIB.A（STDIO／STDIOF／PRINTF／STRING メンバー）／MATHLIB.A（FCORE／FCORE2。浮動小数点演算と printf %f 書式化。printf を使うプログラムは必須）＋ヘッダ STDIO.H／STRING.H／STDLIB.H＋LINK.LST。stdlib／malloc／ctype／string 第2半分の CLIB2.A、数学関数 MATHLIB2.A と SCHEME.A、MATH.H、サンプル MATHSAMP.C／MATHSMP2.C／SCMSAMP.C、アーカイブ保守用 SAR、分割コンパイル用 TMAKE、HOOKSV は相方盤 cc2.d88。stdio 第2半分・scanf・低レベル I/O・time の CLIB3.A／CLIB4.A、新規ヘッダ、自己検査サンプル CLIBTST.C〜CLIBTST4.C、C版ツール CCAT／CWC／CGREP は第3盤 cc3.d88（2026-12-18 clib フルセット化。リンク順序は CLIB4.A、CLIB3.A、CLIB2.A、CLIB.A）。リンク用に TLINK。NEWASM は uni.d88 収録のため、`-S` 出力のアセンブルは盤交換か作業盤への複写が必要です。.FSMVEN／.FS2MOD（FS1 目録走査。無いと旧形式15件までしか見えず .CC8.OVL 以降が見つからず、PATHRUN の /BIN 探索も失敗します。.FS2UTL は2026-12-20に cc.d88 から外しました。FORMAT／ENUM／RENAME／REBUILD の書込み系で、cc2.d88／cc3.d88 にあります）、.EPOOL（EMM オーバーレイ先読み）、.CFIO（生成プログラムのファイル入出力）も併録が前提 | CC の入力は CPP の前処理済みテキストです。オーバーレイが欠けると `CC: NO .CCn.OVL` で起動しない。CC 本体は `/BIN`、全オーバーレイは `/SHARE` が標準配置です（cc.d88 は2026-12-19から FS2 階層。旧ルート平置きもルート優先で読めます）。.EPOOL／EMM が無いとオーバーレイ切り替えが FD セクタ読み込みになりかなり遅い。GRAM を作業バッファに使うため JCON／GRAM RAMDISK と併用不可（`CC: NO GRAM`）。`LINK.LST` の `RD0:CLIB2.A` は cc2.d88 から RAMDISK へ複写しておくこと。一式 100KB 超で UNI# DISK には入らないため専用盤 cc.d88＋相方盤 cc2.d88＋第3盤 cc3.d88 に収録。.SCMCOREは cc2.d88 にありますが.SCMCORE2は収録していません |

## 開発系

| コマンド | 必要ファイル | 無い場合の縮小動作 |
|---|---|---|
| EDAS | EDAS（0x4000）＋.EDIS（0x9000、`Z` 逆アセンブル用） | .EDIS が無いと `Z` は `?` 表示。編集・アセンブルは継続 |
| NEWASM | NEWASM（0x4000）のみ | 付随ファイル依存なし。ソース／出力は FD・RAMDISK 混在可（名前の前に `0`／`1`） |
| DISASM | DISASM（0x4000）のみ | 入力ファイルが無い場合はエラー7。uni3.d88に収録（uni.d88からは移動） |
| RDBG | RDBG（0x4000 記録、TOSR 自己再配置）のみ | 対象ファイルが無い場合は `ERR 7` でプロンプト継続 |

## 表計算・その他

| コマンド | 必要ファイル | 無い場合の縮小動作 |
|---|---|---|
| CALC | CALC（0x4000）。任意モジュール .EXCALC / .EXCSFX / .EXCLAY（各 0 記録）。複数モジュール同時使用には .EPOOL＋EMM。任意設定 .CALC.CFG。サンプル SAMPLE / SAMPLE.CSV | モジュールなしでも本体は完結。.EXCALC が無いと MIN／MAX 等は `#ERR`、CSV は `NO EXCALC`。.EXCSFX が無いとボタン形式は `ERROR`／`#ERR`。.EXCLAY が無いと列幅・書式・Ctrl+Y は `NO EXCLAY`（貼り付けは原文に縮小）。EMM／.EPOOL が無いとモジュールは同時1つだけ常駐。設定が無い／壊れている場合は内蔵既定値 |
| CALCCFG | CALCCFG（0x4000）。編集対象 .CALC.CFG は無くてもよい | 対象が無い／壊れている場合は既定値から開始 |
| HELP | HELP（0x4000）のみ | 付随ファイル依存なし |
| KANJI | KANJI（0x4000）＋.MISAKI8（FD ドライブ0上） | フォントが無い／形式が違うと `<名前> FONT NOT FOUND ON DISK` で終了。RAMDISK 上の .MISAKI8 は読まない |
| RMM / BLINK / KEYMON | RMM / BLINK / KEYMON（各 0x4000。KEYMON は fd.d88 のみ、RMM は shell.d88／fd.d88／uni3.d88、BLINK は fd.d88／uni3.d88（前面 PIN/UNPIN 成長で shell.d88 から移転））。プールは ENSURE 需要で自動伸長（事前初期化不要） | プールが伸長できない場合は `POOL CANNOT GROW`。RMM 未常駐で登録すると `NO RMM (INSTALL RMM FIRST)`。BLINK 未インストール時はカーソル点滅なし |
| IME | IME（0x4000）。プールは ENSURE 需要で自動伸長（事前初期化不要）、HOOKSV 導入推奨（登録者として働く。無ければ旧方式フォールバック） | プールが伸長できない場合は `POOL CANNOT GROW`。EMMが無い場合は辞書のEMMコピーなしで変換のみ働く（`IME ON (NO EMM DICT)`）。JCON 併用は HOOKSV→JCON→IME→JCON 再導入の順。root.d88／uni3.d88 に収録（shell.d88 からは SORT 外部マージ成長の容量確保で2026-12-26に外しました）（uni.d88からは3枚目へ移動） |
| PRT | PRT（0x4000）。サンプル PRTSMP.TXT / PRTSMP.BMP | 指定ファイルが無いと `NO FILE`。RAMDISK 上ファイルは読めない |
| GRAMON / GRAMOFF | GRAMON / GRAMOFF（各 0x4000） | 付随ファイル依存なし。uni3.d88に収録（uni.d88からは移動）。無い場合はグラフィック面の表示切替ができない（デフォルト非表示のまま。K／MDV／KSCED の表示は各プログラムが自分で有効化する） |
| RGCS | RGCS（0x4000） | 付随ファイル依存なし。外字フォント GAIJI8（0、任意。無ければ新規作成）の作成・編集。生ダンプ RGCS.PCG の書き出しは tools/mkgaiji の入力。uni3.d88／mdv.d88 に収録（shell.d88 は満杯で未収録） |
| WIDTH | WIDTH（0x4000） | 付随ファイル依存なし。テキスト桁数 40／80 の切替と現在桁数の表示（ロードマップ232、DISP_MODE 使用のため新核必須）。無い場合は 40 桁のまま。shell.d88／fd.d88 に収録（2026-12-17 に uni3.d88 から移動） |
| MON | MON（0x4000） | 付随ファイル依存なし。単独機械語モニタ（D／E／M／U／G／Q、U は共有デコード部で逆アセンブル）。標準シェル内蔵だった E／M の分離先で、内蔵は D＋G／J の最小救急用に縮小。cc2.d88 に収録（2026-12-19 に fd.d88 から移動。MMLDRV の fd.d88 収録に伴う容量再配分）。詳細は [programs/mon.md](programs/mon.md) |
| RESCTL | RESCTL（0x4000） | 付随ファイル依存なし。標準シェル `i`／`n`／`z` 相当のリソース管理（RAMDISK裏付け・常駐イメージ・EMM名前層）の外部コマンド版で、TISH／TSCMSH からも実行できます。`i g` にはドライブ0の GRAMSV／GWDRV が必要です。shell.d88／fd.d88 に収録（2026-12-17 に uni3.d88 から移動）（uni.d88 は満杯で未収録）。収録に伴い SYSTST／IMETEST は uni3.d88 から uni2.d88 へ移動し、FILER 差分描画の増分で fd.d88 へ移りました（2026-12-17） |
| CAPSUM / CAPDET | CAPSUM / CAPDET（各 0x4000、互いに独立） | 付随ファイル依存なし。CAPDETが無くてもCAPSUMのサマリ問い合わせは完結する（表示なし構成向け）。CAPSUMが無いとサマリは引けない。fd.d88 に収録（init 分離で .INIT＋INITRC の容量を確保するため shell.d88／uni.d88 から移動） |
| .INIT / INITRC | .INIT（0x4000 前面像）＋INITRC（起動スクリプト、任意。FS2 では `/ETC/INITRC` 優先、旧ルートも可） | 外部 init。核は .INIT を先に試し、無ければ .SHELL を直接読むため、.INIT が無くても従来どおり起動する。常駐読み込み行の対象プログラムと .EPOOL は同じディスクにあることが前提。root.d88／shell.d88／fd.d88／uni.d88（1枚目）に収録。常駐行と `SHELL=` の対象は裸の名前ならルートで外れれば `/BIN` も探し、`/` を含むパス指定なら任意のサブディレクトリから読みます（2026-12-24）。詳細は [programs/init.md](programs/init.md) |
| STDIOTST | STDIOTST（0x4000） | 付随ファイル依存なし。stdio ライブラリ自体は `src/stdiolib.inc` として使うプログラムへ組み込む形（要 `src/nmlib.inc`／`src/hooklib.inc` 先行インクルード）で、ディスク上の付随ファイルは要らない。HOOKSV 導入後なら管理者経路、無ければフォールバック経路で実証する |
| SYSTST | SYSTST（0x4000） | 付随ファイル依存なし。番号形式のシステムコール層（ロードマップ247）を使うので新核必須。実行時にRAMDISKを64ブロックで再初期化・整形する。fd.d88 に収録（RESCTL 収録に伴い uni3.d88 から uni2.d88 へ、FILER 差分描画の増分で fd.d88 へ移動。TLINK のアーカイブ対応で shell.d88 が溢れたため shell.d88 からは外した経緯があります） |
| GWDRV / GWTST | GWDRV（0x9000 プール席モジュール）/ GWTST（0x4000） | GWDRV は単体で完結（付随ファイル依存なし）。GWTST は GWDRV を先に読み込む必要がある。GWDRV は .SCMCORE / .CFIO / .EDIS と同席で排他。GWDRV は uni3.d88 と shell.d88 に収録（GWTST は 2026-12-17 に容量都合で uni3.d88／shell.d88 から外し、fd.d88 のみ） |
| GRAMSV / GRMTST | GRAMSV（0x9000 プール席モジュール）/ GRMTST（0x4000） | GRAMSV は単体で完結。GRMTST は GRAMSV を先に読み込む必要がある。GWDRV / .SCMCORE / .CFIO / .EDIS と同席で排他（所有状態はワークページに残る）。GRMTST は2026-12-24に fd.d88 から外れ src/ から生成可能（GRAMSV は uni3.d88）（shell.d88 は満杯のため未収録）。WICS版ツール WCAT.WIC／WWC.WIC／WGREP.WIC も fd.d88 に収録（2026-12-17 に uni3.d88 から移動） |
| RDGTST | RDGTST（0x4000） | GRAM 合成 RAMDISK の実証。先に `i g 100` が必要で、そのためドライブ 0 に GRAMSV / GWDRV が必要。対象ブロックを破壊するので実行後は `i g 100` で再フォーマットする。fd.d88 に収録（2026-12-17 に uni3.d88 から移動） |
| GGTST | GGTST（0x4000） | GGDRV（`src/ggdrv.inc`、ゲーム取り込み型ライブラリ）の実証。付随ファイル依存なし（ダブルバッファは実行時に 0x6000 のワークRAMを使う）。fd.d88 に収録（uni3.d88 の空き 1 レコードに対し 8 レコード必要なため。実証プログラムの fd.d88 配置前例に倣う） |
| SEDRV / SETST | SEDRV（0x4000 インストーラ、常駐体は MM プール3ブロック）/ SETST（0x4000） | SEDRV は単体で完結（プールは自動伸長）。SETST は SEDRV 導入後に実行し、BGM共存・CTC群には MMLDRV（fd.d88／uni3.d88）も要る（不在時は証拠フラグ2で縮退）。fd.d88 に収録（uni3.d88 の空き 1 レコードに対し 13 レコード必要なため）。名前参照サービスは .EPOOL 内にあるため、fd.d88 単独起動でも常駐インストーラ（SEDRV、RMM系）が働くよう .EPOOL（15レコード）も fd.d88 へ追加した |
| VSHOOT | VSHOOT（0x4000） | 単体で完結（GGDRV は取り込み型ライブラリ、ダブルバッファは実行時に 0x7000 のワークRAM）。SEDRV 常駐時のみ効果音、無ければ無音。PCG 定義可否で表示が切り替わる（素のX1は代替グリフ）。fd.d88 に収録（UNI# 系は uni／uni2 満杯・uni3 空き1レコードに22レコードが入らず、SEDRV／GGTST と同じ盤で起動・導入・プレイが1枚で完結するため） |
| RAYDEMO | RAYDEMO（0x4000）のみ。bf16 ライブラリは `src/bf16.inc` として組み込み済みで、表は実行時に生成する | 付随ファイル依存なし。グラフィック面が無い／層呼出し失敗時はテキスト陰影表示へ縮退。fd.d88 に収録（2026-12-17 に uni3.d88 から移動）（shell.d88 は満杯のため未収録） |
| WICS / WICSC | WICS（0x4000）＋WICSC（0x4000）＋SAMPLE.WIC＋.CFIO（0x9000、ファイル入出力用） | .CFIO が無いディスクでは WICS は対話と自己検証のみ、WICSC は自己検証のみで、ファイル実行・コンパイルは失敗します。生成プログラムはランタイム込み単体で、ファイル入出力を使う場合のみ .CFIO が要ります。fd.d88 に収録（2026-12-17 に uni3.d88 から移動）（shell.d88 は満杯のため未収録） |
| HOOKSV / HOOKTST | HOOKSV（0x4000 インストーラ、常駐体は MM プール）/ HOOKTST（0x4000） | HOOKSV は単体で完結（プールは自動伸長）。HOOKTST は HOOKSV 導入後に実行する。fd.d88 に収録（2026-12-17 に uni3.d88 から移動） |
| JCON / JCONTST | JCON（0x4000 インストーラ、常駐体は MM プール）/ JCONTST（0x4000） | JCON は HOOKSV 必須（無いと導入拒否）。フォント／辞書は共有 EMM 割当て MDVFONT／GAIJI8／.KJDICT を再利用し、無ければ JCON が .MISAKI8／GAIJI8／.KJDICT ファイルから読み込む（現ドライブ→FD0、/SHARE/→ルート、2026-12-25 B13）。IME 併用時は HOOKSV→JCON→IME→JCON 再導入の順（IME は uni3.d88 にも収録。.KJDICT／.MISAKI8 は未収録）。JCONTST は容量都合で 2026-12-17 に uni3.d88 から fd.d88 へ移動 |
| HDDRV / HDDTST | HDDRV（0x4000 インストーラ、常駐体は MM プール）/ HDDTST（0x4000） | HDDRV は単体で完結（プールは自動伸長）。SASI HDD デバイス（xmil コア、`XMIL_HDD_IMAGE`）が無い環境では `NO HDD`。HDDTST は HDDRV 導入後、FS2 整形済みイメージ接続時に実行する（末尾3ブロック破壊）。fd.d88 に収録（2026-12-17 に uni3.d88 から移動） |
| MMLDRV / MMLTST | MMLDRV（0x4000 インストーラ、常駐体は MM プール12ブロック（読み戻しバッファ含む））/ MMLTST（0x4000） | MMLDRV は単体で完結（プールは自動伸長）。導入時に駆動モードを自動選択し、CTC（turbo系）が応答すれば割込み駆動、無ければポーリング駆動になる。MMLTST は MMLDRV 導入後に実行する。MMLDRV は fd.d88／uni3.d88、MMLTST は fd.d88 に収録（MMLDRV の fd.d88 収録は 2026-12-19、VSHOOT の BGM を1枚で完結させるため。MON が cc2.d88 へ移動） |
| MATCH3 | MATCH3（0x4000） | 単体で完結。MMLDRV 常駐時のみ音楽（BGM＋効果音）、無ければ無音。PCG 定義可否で表示が切り替わる（素のX1でもラスタ同期ライタでPCG表示、定義失敗時のみ代替グリフ）。GRAM取得時はグラフィック背景、他所有者時はテキスト形式。uni3.d88 に収録 |

## 容量の目安

FS1 ディスクのデータ領域は 1232 ブロック（約315KB）です。
大きいのは .MISAKI8（247ブロック）、.KJDICT（169）、
TSCM／TSCMSH（各72）＋.TSCMOVL（51）、YAHBI（78）、SCI（53）、SCC（52）、
CALC（48）、FCOPY（46）あたりです。全部入りの実例（2枚組の配分と入れ替え手順）は
[Tiny UNI# DISK](uni-disk.md) にあります。

| .FSMVEN / .FS2MOD / .FS2UTL / .FATMOD / .FATUTL / FATTST / .SOSMOD / .SOSUTL / SOSMTST / .MNXMOD / .MNXUTL / .MNXWRT / .MNXCMT / .MNXDEL / .MNXMKL / .MNXFMT / .MNXRB / MNXTST / .CPMMOD / CPMTST / FS2TST / FSUTIL | .FSMVEN（0xEFA0、.DBGOVL と相互退避）/ .FS2MOD・.FS2UTL・.FATMOD・.FATUTL・.SOSMOD・.SOSUTL・.MNXMOD・.MNXUTL・.MNXWRT・.MNXCMT・.MNXDEL・.MNXMKL・.MNXFMT・.MNXRB・.CPMMOD（0xD000 ドライバ常駐域を共有、.EPOOL と相互退避）/ FS2TST・FATTST・SOSMTST・MNXTST・CPMTST・FSUTIL（0x4000） | FSMOD 枠（interface-spec §3.7.3）と FS2 形式（§3.7.2）。.FSMVEN／.FS2MOD／.FS2UTL は遅延ロードされる付随ファイルで、データディスク交換前に常駐させるためシステムディスク側に置く。FS2 には3点とも必要である（.FS2UTL は FORMAT／ENUM／RENAME／REBUILD のユーティリティ・オーバーレイ。旧 FS2FMT の改名・拡張）。FSUTIL は mkdir／rmdir／link／cd／pwd／path／libpath／which の消費者で、FS2 操作には上記3点が要る。PATHRUN は PATH／LIBPATH 検索ローダー（interface-spec §3.7.4）で、標準シェル `r` と TISH の外部実行フォールバックが使う。モジュール群は UNI# 3枚目 uni3.d88 と shell.d88／fd.d88 に収録。破壊的検証プログラム FS2TST／CPMTST／FATTST／SOSMTST は 2026-12-17 のデバイス記述子対応による容量都合で shell.d88／uni3.d88 から外し、fd.d88 等に残します（MNXTST も fd.d88 のみ）。FS2TST は検証プログラム（引数なし RAMDISK スイート、`FD` は FD を FS2 整形する破壊的スイート、`CHK` は無傷確認）。.FATMOD／.FATUTL は DOS-FAT16 外来形式（形式 ID 3、§3.8 TOSFAT16）の主／ユーティリティ・モジュールで、FAT16 ボリューム主張時に遅延ロードされる（ユーティリティは FORMAT／ENUM／RENAME／REBUILD）。FATTST はその破壊的 FD 検証プログラム（スクラッチ像専用、FAT16 整形する）。.SOSMOD／.SOSUTL は S-OS 外来形式（形式 ID 4、§3.8 Hu-BASIC 系）の主／ユーティリティ・モジュールで、S-OS ボリューム主張時に遅延ロードされる（ユーティリティは FORMAT／ENUM／RENAME／REBUILD）。SOSMTST はその破壊的 FD 検証プログラム（スクラッチ像専用、S-OS 整形する）。.MNXMOD は minix-fs 外来形式（形式 ID 5、§3.8）の主モジュール、.MNXUTL／.MNXWRT／.MNXCMT／.MNXDEL／.MNXMKL／.MNXFMT／.MNXRB は入口クラス別オーバーレイ（ENUM／ALLOC／COMMIT／DELETE・RMDIR／MKDIR・LINK／FORMAT／RENAME・REBUILD）で、minix ボリューム主張・書込み時に遅延ロードされる。外来盤へ交換する前には退避のみ FORMAT（interface-spec §3.7.3）で事前退避が要る。MNXTST はその破壊的 FD 検証プログラム（スクラッチ像専用。minix ボリュームを生書き込みで構築して読み書き・整形し、ディスク交換後にホスト作成盤も読み書きする）。.CPMMOD は CP/M 外来形式（形式 ID 2、§3.8）の主モジュールで、CP/M ボリューム主張時に遅延ロードされる。CPMTST はその破壊的 FD 検証プログラム（スクラッチ像専用、CP/M 整形する）。テスト形式 FSMTST／FSMPRF は製品像に収録せず、検証像 `build/fsmod-test.d88` のみである |

FS1 モジュール配置（2026-12-21、三分割後）：tos／fd／uni3 盤は .FS1MOD＋.FS1WRT＋.FS1UTL、shell／root／uni2 盤は容量都合で .FS1MOD＋.FS1WRT のみ（uni2 は .FS1UTL が入らなくなった）。その他盤には配置していません（モジュール不在盤＋座席追い出し時は定義済み失敗で、ルート読取りは常駐層が担います）。
