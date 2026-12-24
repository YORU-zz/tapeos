# 機上セルフビルド再生成キット（第5段、2026-12-24）

平坦リンクの C プログラムは、機上の CPP＋CC＋TLINK で
再生成できます。各本の TLINK 入力一覧を `src/<名前>.LST`
に置きました（crt OBJ＋翻訳単位 OBJ＋アーカイブ、
`tools/ccbuild.py` のリンク順と同一）。

| 本 | LST | crt |
|---|---|---|
| COBASE／LINT／PROF／SDBG／RGEDIT | `src/COBASE.LST` 等 | `CCRT.OBJ` |
| TUPL／TPYTHON／TPJS／TFORTH／THSP／TIAD／TCOBOL／TFORT／TPASCAL | `src/TUPL.LST` 等 | `CCRTCC.OBJ`（切詰め＋自前スタック） |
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
全15本のキット再リンクが出荷像とバイト完全一致する
ことを確認します。機上（xmil）実証は本ごとに子項目で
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

空きセル: オーバーレイ形の CC／TASH／TPERL／TPROLOG は
平坦キットにできません（オーバーレイマネージャ生成が
機上に無い）。子項目で扱います。SCC 向け書き換えは
M4 と同判断で未実施です。

注意: 機上 TLINK は 2026-12-24 に拡張済みです
（32モジュール／1,024グローバル／768シンボル／
スパン49,152B、EMM ステージング）。上記9本の像
（最大 TIAD 40,887B）も機上リンクの上限内です。
大像リンクには EMM プールが必要です。
