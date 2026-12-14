# Tiny UNI DISK（images/uni.d88）

ロードマップ254。よく使うプログラム一式を1枚の FS1 ディスクに
まとめた「全部入り」イメージです。`./build.sh` で
`build/uni.d88` として生成され、同梱版が `images/uni.d88` です。

起動すると通常のシェルが立ち上がります。各プログラムは
`r 名前` / `g 4000` で起動します（TSCMSH は `r tscmsh` /
`g 4000`、MDV は `r mdv` / `g 4000` で INDEX.MD が開きます）。

## 収録物（53ファイル）

| 分類 | ファイル |
|---|---|
| 起動系 | TOSBODY（シェル核）、SHELL（CLI前面）、EPOOL（EMMプール）、GTLEDIT（行編集）、DBGOVL（デバッグスタブ対話部） |
| Scheme | TSCMSH＋SHBODY.SCM（拡張シェル）、TSCM（単体版 Tiny Scheme）、SCMCORE（組み込みコア） |
| エディタ／文書 | SCED、MDV＋MDVOVL＋MISAKI8（漢字表示）、INDEX.MD / GUIDE.MD / REF.MD / JIS.MD / KANJI.MD |
| フィルター系 | AWK / SED / GREP / WC / CAT（＋CFIO、サンプル SUM.AWK / RE.AWK / DATA.CSV / FRUIT.TXT / VEG.TXT / KANJI.TXT / PAGE.TXT） |
| ファイル・メディア系 | DEL / REBUILD / FDIR / FCOPY / FNEW / MKTOSD / MKTAPE / COPY |
| 言語 | SCC / SCI＋SCIOVL / SCIOVL2 / SCIOVL3（＋CFIO、サンプル FIB.C） |
| 開発系 | EDAS＋EDIS、NEWASM、DISASM |
| その他 | HELP、KANJI、RMM、BLINK、GRAMON、GRAMOFF、CAPSUM（詳細表CAPDETは分離実証として未収録） |

MDV のチェーン先エディタ設定 `MDV.CFG` は収録していないため、
`e` キーでは素の SCED が開きます。

## 容量と取捨選択

FS1 ディスクのデータ領域は 1232 ブロック（1ブロック=256バイト、
約315KB）です。本イメージは 1231 ブロックを使い、
**1 ブロック（256バイト）が空き**として残ります。保存作業は
RAMDISK や別ディスク併用がおすすめです。

収録しなかったものと理由：

- **FIX.SED**（SED のサンプルスクリプト、1ブロック）：
  システムコール層（ロードマップ247）で核が1ブロック分
  大きくなったため外しました。`images/shell.d88` には
  収録されています。

- **CALC 一式**（CALC＋EXCALC／EXCSFX／EXCLAY＋CALCCFG、約108ブロック）
  と **TBC／TBI 一式**（約101ブロック）、**MCED**（39ブロック）、
  **SCALC.SCM**（24ブロック）、**EDASR**（35ブロック）、
  **YAHBI**（78ブロック）、**RDBG**（40ブロック）、
  **PRT**（8ブロック）、**KEYMON**（4ブロック）：
  容量不足のため。それぞれ `images/calc.d88`、
  `images/tinybasic.d88`、`images/mced.d88`、`images/shell.d88`
  （SCALC）、`images/yahbi.d88`、`images/rdbg.d88`、
  `images/prt.d88` を使ってください。
- **TAR**（約48ブロック）：容量不足のため。`images/shell.d88`／`images/fd.d88` を使ってください。
- **MORE／LESS**（各約6〜7ブロック）：CAT 収録後の残容量では
  入りません。`images/shell.d88` を使ってください。
- **KSCED＋KJOVL＋KJDICT**（約232ブロック）：漢字表示には
  MISAKI8（247ブロック）も必要なため、MDV の漢字表示と
  両立しません。日本語編集は `images/mdv.d88`（KSCED＋辞書入り）
  を使ってください。

MISAKI8 を入れたのは、収録指定の MDV が漢字表示できる状態で
使えるようにするためです。これを外せば CALC や TBI は入りますが、
MDV の漢字が半角2セル表示に落ちます。

自分用に組み替えたくなったら
[コマンド別 .d88 収録ガイド](disk-inclusion-guide.md) と
[自分用のディスクイメージを作る](make-your-own-disk.md) を
参照してください。
