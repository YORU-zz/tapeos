# 機上セルフビルド再生成キット（第5段、2026-12-24〜25）

平坦リンクの C プログラムは、機上の CPP＋CC＋TLINK で
再生成できます。各本の TLINK 入力一覧を `src/<名前>.LST`
に置きました（crt OBJ＋翻訳単位 OBJ＋アーカイブ、
`tools/ccbuild.py` のリンク順と同一）。

| 本 | LST | crt |
|---|---|---|
| COBASE／LINT／PROF／SDBG／RGEDIT | `src/COBASE.LST` 等 | `CCRT.OBJ` |
| TUPL／TPYTHON／TPJS／TFORTH／THSP／TIAD／TCOBOL／TFORT／TPASCAL | `src/TUPL.LST` 等 | `CCRTCC.OBJ`（切詰め＋自前スタック） |
| TLUA | `src/TLUA.LST`＋`src/TL1.LST`〜`src/TL8.LST` | `CCRTTP.OBJ`＋`CCOSRT.OBJ`（常駐＋オーバーレイ、機上実証は未実施） |
| TERL | `src/TERL.LST`＋`src/TE1.LST`〜`src/TE7.LST` | `CCRTE.OBJ`＋`CCOSRT.OBJ`（常駐＋オーバーレイ、機上実証は未実施） |
| TOZ | `src/TOZ.LST`＋`src/TO1.LST`〜`src/TO9.LST` | `CCROZ.OBJ`＋`CCOSRT.OBJ`（常駐＋オーバーレイ、機上実証は未実施） |
| CPP | `src/CPP.LST` | `CPPRT.OBJ` |
| M4（第4段、cdev.d88 併録） | `src/M4.LST` | `CCRTM4.OBJ` |

手順は M4 と同形です（[programs/m4.md](programs/m4.md)）:
ソース＋ヘッダ、CPP／CC＋`.CC*.OVL`、TLINK、アーカイブ
（SCHEME/CLIB4/3/2/CLIB/MATHLIB/MATHLIB2）を作業盤
ルートに揃え、EMM 裏付け RD0（`i 400`）を確保し、
翻訳単位ごとに CPP→CC、最後に `TLINK -d1 @<名前>.LST`
でリンクします。TMAKE レシピから CC を呼ぶ形は
子呼び出しスワップアウト／PM exec 経由で使えます。

検証: `tools/check-selfbuild-stage5-kits-20261224.py` が
平坦15本と CC／TASH／TPERL／TPROLOG の
常駐＋オーバーレイ（13＋8＋21＋8本）のキット再リンクが
出荷像とバイト完全一致することを確認します。機上（xmil）実証は本ごとに子項目で
段階実施し、CPP／TPYTHON／TPJS／TFORTH の4本は
2026-12-25 に全26翻訳単位の CPP→CC（CPP 本体は
`-Os`、他は既定 `-O1`）と機上 TLINK リンクまで
出荷像とバイト完全一致を確認しました（CPP 31,206B、
TPYTHON 35,236B、TPJS 34,725B、TFORTH 38,281B）。
続く TIAD／TCOBOL／TFORT／TPASCAL／THSP の5本も
2026-12-25 に全30翻訳単位（TCLAS 系の共有単位を含む）
の CPP→CC と機上 TLINK リンクまで出荷像とバイト
完全一致を確認しました（TIAD 40,887B、TCOBOL
27,553B、TFORT 28,379B、TPASCAL 29,945B、THSP
38,863B）。
作業盤は FS0 のため、10文字を超える TU 名の OBJ は
`T0.OBJ` 等へ改名し LST 側も合わせてリンクします
（OBJ 内の MODULE 名は不変）。アーカイブはこの9本では
引き込みメンバーが無いため、空の TOSAR を同名で置いて
リンクしました。フルアーカイブ一式は 2D 作業盤＋RD0 に
収まらないため、実アーカイブ引き込みの機上実証は
空きセルです。

オーバーレイ形の CC は 2026-12-25 にキット化しました。
常駐像は `src/CC.LST`（配置開始 0x4000）、13本の
オーバーレイは `src/CC1.LST`〜`src/CCD.LST`（席
0xC000）でリンクします。常駐は隙間なく詰まる配置の
ため、機上 TLINK の通常配置（`BASE REL` は配置
ポインタ順、絶対モジュールは自 `BASE`）でホスト側
`ccbuild.py` の配置と一致します。マネージャ
（`CCMGR.OBJ`）・スタブ表（`CCSTUB.OBJ`）・群ごとの
ABS モジュール（`CCABS1.OBJ`〜`CCABSD.OBJ`）は TU
OBJ のシンボル表から導出され、マネージャ本体は
`tools/ccovl.z80.tmpl` のアセンブルで得られます。
導出にもアセンブル＋OBJ 化にも機上ツールが無いため、
生成済み OBJ を crt（`CCRTCC.OBJ`／`CCFS2.OBJ`／
`CCOSRT.OBJ`）と同格でキットに同梱します
（`tools/ccbuild.py` が `build/cc/` へステージ）。
C 翻訳単位は全37本（常駐8本＋13群29本、`-Os`）で、
機上（xmil）CPP→CC の OBJ がホスト生成とバイト完全
一致し、機上 TLINK の常駐像 32,240B とオーバーレイ
13本も出荷像とバイト完全一致しました（2026-12-25）。
作業盤 FS0 では10文字を超える `TOSPLAT.OBJ`／
`TOSCOLD.OBJ` を `T0.OBJ` 等へ改名し LST 側も合わせます。
実証では `cc22.c` の機上コンパイルがオーバーレイ呼出
深さ128を超えて落ちたため、CC のマネージャだけ深さを
192へ広げました（常駐 32,240B）。
出荷形の OVLA 単一ファイル化（`tools/mkovl attach`）は
機上 MKOVL が無いため空きセルです。旧形式の
`.CC1.OVL`〜`.CCD.OVL` 別ファイル形式はマネージャの
フォールバックとして現行でも読めます。

オーバーレイ形の TASH／TPERL／TPROLOG も
2026-12-25 に CC と同形でキット化しました。
常駐は `src/TASH.LST`（20,477B）／
`src/TPERL.LST`（18,447B）／`src/TPROLOG.LST`
（32,729B）、オーバーレイは席 0xC000 で
`src/TA1.LST`〜`TA8.LST`（8本）／
`src/TP1.LST`〜`TPL.LST`（21本）／
`src/TQ1.LST`〜`TQ8.LST`（8本）をリンクします。
crt は3本共通の切詰め形 `CCRTTP.OBJ` で、
マネージャ／スタブ／ABS（`TAMGR.OBJ` 等）は
CC と同じ理由で生成済み OBJ をキット同梱します
（`tools/ccbuild.py` が `build/cc/` へステージ）。
TASH の `tashexec` はアセンブリを pasmo＋OBJ 化
したもので機上生成手段が未実証のため、
`TAEXEC.OBJ` として生成済みを同梱します。
C 翻訳単位は TASH 22本・TPERL 38本・
TPROLOG 17本（いずれも既定 `-O1`）で、
機上（xmil）CPP→CC の OBJ がホスト生成と
バイト完全一致し、機上 TLINK の常駐像3本と
オーバーレイ37本も出荷像とバイト完全一致
しました（2026-12-25）。作業盤 FS0 では
10文字を超える OBJ 名（`TASHGLOB.OBJ`／
`TPROLOGOVL.OBJ` 等）を `T0.OBJ` 等へ改名し
LST 側も合わせます（MODULE 名は不変）。
10文字を超えるソース名（`tprolog10.c`〜
`tprolog16.c`／`tprologovl.c`）も短い別名で
作業盤へ置き、生成 OBJ の MODULE 行だけ
元の名へ戻して比べます。
実証では TA1 の機上リンクが1バイトだけ
出荷像と違い、機上 TLINK の RELB 処理が
直接配置経路で保持レジスタ DE を壊して
再配置ワードの低バイトを潰す欠陥を
見つけて直しました（`src/tlink.z80` の
`img_ensure`、2026-12-25）。
出荷形の OVLA 単一ファイル化は CC と同じく
機上 MKOVL が無いため空きセルで、旧形式の
`.TAn.OVL`／`.TPn.OVL`／`.TQn.OVL` 別ファイル
形式はマネージャのフォールバックで読めます。

空きセル: マネージャ／スタブ／ABS と
`tashexec` の機上生成、OVLA 単一ファイル化の
機上実行です。SCC 向け書き換えは M4 と同判断で
未実施です。

注意: 機上 TLINK は 2026-12-24 に拡張済みです
（32モジュール／1,024グローバル／768シンボル／
スパン49,152B、EMM ステージング）。上記9本の像
（最大 TIAD 40,887B）も機上リンクの上限内です。
大像リンクには EMM プールが必要です。
