# Tiny UNI# DISK（images/uni.d88＋images/uni2.d88＋images/uni3.d88、3枚組）

ロードマップ254。よく使うプログラム一式を FS1 ディスクに
まとめた「全部入り」イメージです。2026-12-14 から2枚組、
2026-12-15 から3枚組になりました（ユーザー決定「3枚組でも
いい」）。X1 無印互換の 2D ディスク（320KB）が容量の
天井のため、入りきらない分を次の盤へ移し、以前は容量不足で
外していたものも含めて収録しています。3枚目は空きが大きく、
サンプルを読み込んで変更して保存する作業盤としても使えます。
`./build.sh` で `build/uni.d88`、`build/uni2.d88`、
`build/uni3.d88` として生成され、同梱版が `images/` 配下の
同名ファイルです。

名称について: 旧称は UNI DISK で、UNIX をもじった ASCII 発の UNI+ に由来する名前でした。2026-12-18 に、MSX++／MSX2# の命名へのリスペクトとして UNI# DISK へ改名しました。イメージファイル名（`uni.d88`／`uni2.d88`／`uni3.d88`）とこの文書のファイル名は、旧手順・旧リンクとの互換のため変更していません。

どれも単体で起動でき、通常の標準シェルが立ち上がります。
2026-12-19 から3枚とも FS2 階層ボリュームです
（コマンドは `/BIN`、ドット名オーバーレイは `/SHARE`、
`INITRC` は `/ETC`、ルートはブートストラップ例外のみ。
interface-spec §3.7.2・§3.7.6）。コマンド実行は TISH
外部実行／PATHRUN `-x` が正規経路で、標準シェル TMSH の
`r 名前` はルートで外れると PATHRUN へフォールバック
しますが続く `g 4000` では実行できません。

## 1枚目 uni.d88

日常使いの1枚です。

| 分類 | ファイル |
|---|---|
| 起動系 | .TOSBODY（標準シェル核）、.INIT＋INITRC（外部init・起動スクリプト）、.SHELL（CLI前面）、.EPOOL（EMMプール）、.GTLEDIT（行編集）、.HISTMOD（コマンドライン履歴）、.DBGOVL（デバッグスタブ対話部）、.SEROVL（シリアル／BEEP 本体、2026-12-22 核ダイエットで需要時ロード化）。2枚目・3枚目には .INIT は入っておらず、標準シェルが直接起動します |
| Scheme | TSCMSH＋.SHBODY（拡張シェル）、TSCM（単体版 Tiny Scheme）、.TSCMOVL（TSCM／TSCMSH必須オーバーレイ）、.SCMCORE（組み込みコア）、.CFIO |
| エディタ／文書 | SCED、MDV＋.MDVOVL＋.MISAKI8（漢字表示）。INDEX.MD は TLINK の TOSR `-r` 化（2026-12-18）で3枚目から外しました（shell.d88 と tools.d88 の /DOC にあります）。GUIDE.MD / REF.MD は TMSH PIN/UNPIN 内蔵化の前面成長（2026-12-18）で、KANJI.MD は PATHRUN 復帰トランポリンの生再ロード化（2026-12-18）で、それぞれ3枚目から外しました（tools.d88 の /DOC にあります） |
| フィルター系 | AWK / SED / GREP / HEAD / TAIL / SORT / MORE / LESS（WC は2026-12-24に INIT サブディレクトリ対応の容量確保で1枚目から外しました。shell.d88／root.d88／tools.d88 にあります。HEAD／TAIL／SORT は2026-12-19追加、容量確保で RDBG は rdbg.d88 のみになりました。CAT は .SYSOVL 追加で外しました。shell.d88 と tools.d88 にあります。サンプル KANJI.TXT / PAGE.TXT は前面 PIN/UNPIN 成長で3枚目から外しました。SUM.AWK は tools.d88 の /SAMPLE にあります。RE.AWK / DATA.CSV / FRUIT.TXT / FIX.SED / VEG.TXT / KANJI.TXT は容量確保で外し、ソースは src/ に残存します） |
| ファイル・メディア系 | DEL / FDIR / FCOPY / FNEW / COPY / REN（MKTOSD は SORT 外部マージ成長の容量確保で2026-12-26に1枚目から外しました。fd.d88／shell.d88／tos.d88 にあります。NEWFILE は容量都合で fd.d88 のみ。MKTAPE は表示範囲形で TSCM／TSCMSH が各1レコード増えた容量確保で2026-12-19に3枚目へ移しました） |
| 開発系 | NEWASM（EDAS＋.EDIS は2026-12-19階層化の容量再配分で3枚目へ移しました。DISASMも3枚目です） |
| その他 | （RDBG は HEAD／TAIL／SORT 追加の容量確保で2026-12-19に外しました。rdbg.d88 にあります。CAPSUM／CAPDET は init 分離の容量確保で fd.d88 へ、その後 CFIO 版10 成長で cc2.d88 へ移しました。IME／GRAMON／GRAMOFF／DATE／TIME／CAL／HELP／KANJI は3枚目へ移しました。RDBG はロードマップ777で2枚目から移しました） |

MDV のチェーン先エディタ設定 `MDV.CFG` は1枚目には
収録していないため、`e` キーでは素の SCED が開きます
（KSCED は2枚目にあります）。

## 2枚目 uni2.d88

言語・表計算・日本語編集・互換ラッパーの1枚です。

| 分類 | ファイル |
|---|---|
| 起動系 | .TOSBODY、.SHELL、.EPOOL、.HISTMOD、.GTLEDIT、.DBGOVL、.SEROVL |
| Scheme | TSCM＋.TSCMOVL（必須オーバーレイ）、.SCMCORE、.CFIO（FILER.SCMはB22 fetchステージングの前面成長の容量確保で2026-12-26に2枚目から外しました。shell.d88と1枚目にあります）、OBASE.SCM（COBASE（C版）は2026-12-19階層化の容量再配分で3枚目へ移しました。SCALC.SCM は容量の都合で2枚目から外しました。shell.d88 にはあります） |
| 言語 | SCC / SCI＋.SCIOVL / .SCIOVL2 / .SCIOVL3（FIB.C は前面成長の容量確保で外しました。smallc.d88 にあります。Scheme 駆動フロントエンド用 .SCIOVL4／.SCIOVL5／FE0.SCM 等は容量の都合で未収録のため `/s` は使えません。`images/smallc.d88` を使ってください）、TBC / TBI＋.TBIOVL / .TBIOVL2（FIB.TB / CALC.TB は同理由で外しました。tinybasic.d88 にあります）、YAHBI（FIB サンプルは同理由で外しました。GUESS は容量の都合で `images/yahbi.d88` のみ） |
| 表計算 | CALC＋CALCCFG＋.EXCALC / .EXCSFX / .EXCLAY（SAMPLE / SAMPLE.CSV は容量都合で calc.d88 のみ） |
| エディタ | MCED、KSCED＋.KJOVL＋.KJDICT（＋MDV.CFG） |
| 互換ラッパー | CPMWRAP / CPMGST / CPMLD.SCM（CP/M）。S-OS系（SOSCRN／SOSFIL／SOSWRAP／SOSTST／SOSGST／SOSLD.SCM）は3枚目へ移しました |
| その他 | MT／WAVTAPE＋.CFAUOVL（テープ音声と WAV の往復、2026-12-19 追加。PIPEはB22の.TSCMOVL成長の容量確保で2026-12-26に2枚目から外しました。fd.d88にあります。TAR は CFIO 版10 成長で2枚目から外しました。fd.d88 にあります（shell.d88 からも HEAD／TAIL／SORT 追加で2026-12-19に外しました）。RMM／STDIOTST／PRT は3枚目です） |

## 3枚目 uni3.d88

FS2 と PATH／LIBPATH（interface-spec §3.7.4）の
実務盤です。HOOKSV v2 の成長でほぼ満杯になり、
KEYMON（サンプル。fd.d88 にはあります）は外しました。
TOUCH／ECHO／TRUE／FALSE の収録で CFIOTST（実証。
fd.d88 にあります）も外しました。

| 分類 | ファイル |
|---|---|
| 起動系 | .TOSBODY、.SHELL、.EPOOL、.HISTMOD、.GTLEDIT、.DBGOVL、.SEROVL |
| FS2 | .FSMVEN、.FS2MOD、.FS2UTL、FSUTIL、REBUILD（cd／pwd／path／libpath／which 含む）、PATHRUN、DIR |
| シェル | TISH、TVI（TSCMSH＋.SHBODY＋.TSCMOVL の重複は2026-12-19階層化の容量再配分で外しました。1枚目にあります） |
| 開発系（再配分） | EDAS＋.EDIS（1枚目から）、COBASE（2枚目から） |
| Scheme | .SCMCORE＋.SCMCORE2／.SCMNTA/B/C／.SCMCOLD（数値塔一式、BigInt／Single。標準シェルLが自動読込・登録） |
| その他 | DATE、TIME、CAL、HELP、KANJI、BLINK、RMM、DIFF、PATCH、RCS、TLINK、SAR、TMAKE、TOUCH、ECHO、TRUE、FALSE、GWDRV、GRAMSV、RAYDEMO、HOOKSV、JCON、HDDRV、MMLDRV、IME、WIDTH、RGCS、DISASM、GRAMON、GRAMOFF、（S-OS系 SOSCRN／SOSFIL／SOSWRAPとMKTAPEは容量確保で3枚目から外しました。SOSFIL／SOSWRAPはshell.d88、SOSCRNはtools.d88（2026-12-28、棚卸しB33）、MKTAPEはfd.d88にあります。検証用 GRMTST／HOOKTST／HDDTST／MMLTST／STDIOTST は前面・RESCTL 成長の容量確保で fd.d88 へ、SOSTST／SOSGST は FDIR 成長の容量確保で tools.d88 へ移しました（2026-12-26））、PRT、WICS＋WICSC＋WGREP.WIC＋.CFIO（SAMPLE.WIC／WCAT.WIC／WWC.WIC は容量確保で外し、ソースは src/ に残存）（INDEX.MD は TLINK TOSR `-r` 化で、GUIDE.MD／REF.MD／KANJI.TXT／PAGE.TXT は前面 PIN/UNPIN 成長で、KANJI.MD は PATHRUN トランポリン成長で外しました、2026-12-18） |

CPP／CC（C プリプロセッサ＋フル K&R C コンパイラ）は
3枚目にも収録していません。CPP＋CC 常駐＋オーバーレイ
13本＋ライブラリ一式で 100KB 超あり、3枚目の空きに
収まらないためです。専用盤 `images/cc.d88`（標準シェル
起動可能、CPP／CC 一式＋TLINK 収録）と相方盤
`images/cc2.d88`（malloc・数学関数・scheme の
アーカイブ、SAR／TMAKE、サンプル）を使ってください。
詳細は [programs/cpp.md](programs/cpp.md) と
[programs/cc.md](programs/cc.md) を参照してください。

## ディスクの入れ替え方

- 2枚目だけでも起動できます。1枚目で起動してから
  ディスクを差し替えても、標準シェルはそのまま使えます
  （プログラムの読み込みは差し替え後のディスクから
  行われます）。
- **KSCED の漢字フォント `.MISAKI8` は1枚目にだけ
  入っています。** KSCED で漢字表示・かな漢字変換の
  候補字形まで使う場合は、先に1枚目で MDV を一度
  起動してください。フォントが EMM プールの名前付き
  割当て `MDVFONT` に読み込まれ、ディスクを2枚目へ
  差し替えた後も KSCED がそれを再利用します。
  この手順を踏まない場合でも KSCED の編集・保存・変換
  自体は働きますが、候補の字形は `?` 表示になります。
- 保存作業は RAMDISK や別ディスクの併用がおすすめです。
  起動ディスクを RAMDISK へ丸ごとコピーしてから FD を
  保存用に差し替える運用は COPY の文書を参照して
  ください。

## 容量について

FS1 ディスクのデータ領域は1枚あたり 1232 ブロック
（1ブロック=256バイト、約315KB）です。SCMCORE第2版
（数値塔）でTSCM／SCMCOREが大きくなり、`.SCMCORE2`が
増えたため、DISASM／IME／GRAMON／GRAMOFFを1枚目から
3枚目へ、S-OS系を2枚目から3枚目へ移しました。
`.SCMCORE2`はshell／tinybasic／smallc／yahbi／ep56／
uni3に収録し、cc／uni／uni2には収録していません
（uni／uni2の標準シェルLでは数値塔モジュールなしです）。
RCSはshell.d88から外し、uni3にあります。TSCMSH stdio結線（2026-12-16）でTSCM／TSCMSH／.SHBODYが増えてshell.d88が溢れたため、PATCHはshell.d88から外しました（fd.d88とUNI集合には収録）。PATH／LIBPATH 対応（前面の PATHRUN
フォールバック、TSCM プリミティブ）で1枚目が再び溢れた
ため、2026-12-15 のユーザー決定で3枚組化し、DATE／
TIME／CAL／HELP／KANJI を1枚目から、RMM／STDIOTST を
2枚目から3枚目へ移しました。あわせて FS2 一式
（.FSMVEN／.FS2MOD／.FS2UTL／FSUTIL／PATHRUN）と TISH／
DIFF／PATCH／RCS／TLINK／GWDRV 等、2枚組に入らなかった
ものも3枚目に収録しています。ロードマップ
179（2HD メディア切替）で標準シェル核が1ブロック分大きくなり
1枚目が溢れたため、CAPDET を2枚目へ移しました（CAPSUM と
CAPDET は互いに独立したドライバです）。ファイル操作系の無言化（-v オプション
追加）で各プログラムが少し大きくなったため、HELP・
KANJI・KEYMON は1枚目から2枚目へ移しました。さらに
.SCMCORE のオート GC 化（ロードマップ151、+759バイト）で
2枚目が1ブロック溢れたため、RMM（6ブロック）と
SYSTST（7ブロック）を入れ替えて収めています。Scheme フロントエンド（ロードマップ159）でオーバーレイが増えたため、KEYMON は2枚目から外しました（現在は `images/fd.d88` に収録しています）。CALC モジュール自動読み込み（CALCCFG が3ブロック増）で2枚目が溢れたため、PRT のサンプル PRTSMP.TXT／PRTSMP.BMP（3ブロック）は2枚目から外しました（`images/prt.d88` には収録しています）。外字フォント読み込みで .KJOVL が2ブロック増えて2枚目が再び溢れたため、CAPDET は1枚目へ戻しました（EDAS 統合で1枚目に空きが戻っていたためで、CAPSUM と再び同居します）。TSCM のストリーム原始手続き追加で TSCM が両盤とも4ブロック増えて2枚目が溢れたため、HELP・KANJI（8ブロック）は1枚目へ移しました。FS2 消費者追随（標準シェル F の ENUM 一覧、TSCM `(dir-list)`、COPY／REN／DEL／REBUILD の FS2 対応）で前面・TSCM・各コマンドが増えて1枚目が8ブロック溢れ、2枚目も空きが無かったため、実証・デモの SYSTST／BLINK（12ブロック）を1枚目から外しました（`images/shell.d88` には収録）。.FSMVEN／.FS2MOD／.FS2UTL／FSUTIL は3枚目に収録しています。FILER 差分描画で FILER.SCM が増えて2枚目が溢れたため、実証用の SYSTST／IMETEST は `images/fd.d88` へ移しました（2026-12-17）。

以前の1枚版で容量不足のため外していた CALC 一式、
TBC／TBI、MCED、SCALC、YAHBI、RDBG、PRT、
KEYMON、TAR、MORE／LESS、KSCED＋.KJOVL＋.KJDICT、
REN、NEWFILE、IME、CAPDET と、システムコール層
（ロードマップ247）の際に外した FIX.SED は、2枚組化で
すべて収録しました。専用キット（EP56 の二層デバッガ
一式など）と一部のテストプログラムは、それぞれの
専用イメージ（`images/ep56.d88` 等）を使ってください。

展示セット（素の X1／主人公構成から改造除去／主人公構成
そのまま）との対応候補と、同梱確定が展示パッケージ判断待ち
であることは [展示セット定義](exhibit-sets.md) を参照して
ください。

階層配置のツール盤は [tools.d88](tools-disk.md)（FS2、標準ディレクトリ配置）を参照してください。UNI# セット自体も2026-12-19から起動可能な FS2 階層ボリュームです（1枚目・2枚目へ .FSMVEN／.FS2MOD／.FS2UTL を追加し、目次ブロック分と合わせて溢れた分は上記の再配分で吸収しました。空きは1枚目3・2枚目22・3枚目49ブロック、実測）。

自分用に組み替えたくなったら
[コマンド別 .d88 収録ガイド](disk-inclusion-guide.md) と
[自分用のディスクイメージを作る](make-your-own-disk.md) を
参照してください。

デバイス記述子対応（2026-12-17）で各コマンドが増えて3枚とも溢れたため、破壊的検証プログラム FS2TST／CPMTST／FATTST／SOSMTST は3枚目から外しました（`images/fd.d88` 等に残ります）。REBUILD は1枚目から3枚目へ移し、GUESS サンプルは2枚目から外しました（`images/yahbi.d88` に残ります）。CFIO の FS2 ローダー追加で RDGTST は `images/fd.d88` へ移し、PATHRUN の復帰トランポリン追加で HELLO.TSH は3枚目から外しました（`images/tools.d88` の `/SAMPLE` に残ります）。

dd-mmap（2026-12-18 常駐化）は展示に基本組み込みますが、
UNI# 3枚は満杯のため現行は専用盤 `images/ddmap.d88` と
`images/tools.d88`（`/SHARE/.CFDDOVL`）収録です。
UNI# 本体への収録は再配分を伴うためロードマップ19の
同梱確定で扱います。
