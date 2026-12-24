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
ことを確認します。機上（xmil）での全 TU コンパイル
実証は本ごとに子項目で段階実施します。

空きセル: オーバーレイ形の CC／TASH／TPERL／TPROLOG は
平坦キットにできません（オーバーレイマネージャ生成が
機上に無い）。子項目で扱います。SCC 向け書き換えは
M4 と同判断で未実施です。

注意: 機上 TLINK の出力スパン上限は 27,648B で、
CPP/TPYTHON/TPJS/TFORTH/THSP/TIAD/TCOBOL/TFORT/
TPASCAL の像はこれを超えます。キット再リンクの
バイト一致はホスト TLINK で確認済みですが、機上
リンクには TLINK ステージング／シンボル表拡張が
前提です（子項目）。(b)小群6本は上限内です。
