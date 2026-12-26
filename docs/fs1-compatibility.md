# FS1 ver.0 / FS2 対応表（棚卸しと統一）

生成物です。編集は `tools/fscompat` の分類表で行い、`tools/fscompat` で再生成してください（CI が `--check` で陳腐化を検出します）。

## 方針

- 旧称 FS1 ver.1 は FS2 と呼ぶ（2026-12-21 確定）。独自 FAT16 は FS3（未実装）。FS1 ver.0 は削除しない。
- 展示前の統一条件は「全プログラムが両形式で安全」であること：両対応、ルート互換、または明示拒否のいずれかで、FS2 ボリュームを無言で壊す経路を持たない。
- システム盤は FS2 階層、単機能専用盤は平置き FS1 ver.0 （現行 20 盤中 FS2 20 枚 / FS1 ver.0 0 枚。盤毎の内訳は [disk-overview.md](disk-overview.md)）。
- 新規プログラムはこの表への登録が必須で、未登録は `tools/fscompat --check` が失敗する。

## 件数（文書単位）

| 分類 | 件数 | 意味 |
|---|---:|---|
| A 両対応・階層 | 72 | FS2 階層パス/16文字と FS1 ver.0 ルートの両方 |
| B 両対応・ルート互換 | 18 | 両形式で動くがルート10文字まで |
| C FS2のみ | 4 | FS1 ver.0 に対応物なし。非v1 は明示拒否 |
| D FS1 ver.0のみ・安全 | 9 | FS2 では拒否/空/意図的整形。無言破壊なし |
| M 混在 | 4 | 副機能ごとに A/B/D が割れる |
| E FS操作なし | 57 | 表示・ドライバ・診断・テープ・メモリのみ |
| 合計 | 164 | docs/programs の文書単位（1文書に複数コマンドを含む場合がある） |

## A 両対応・階層（72）

FS2 階層パス/16文字と FS1 ver.0 ルートの両方。

| 文書 | 備考 |
|---|---|
| [awk](programs/awk.md) | 記述子対応 |
| [cc](programs/cc.md) | FS2_PATH 階層・16文字（2026-12-22）。poolload は v1 未対応 |
| [cfiler](programs/cfiler.md) | FS2 サービス直接＋旧形式ルート |
| [cfiotst](programs/cfiotst.md) | CFIO 検証 |
| [cobase](programs/cobase.md) | 表パス指定（B14） |
| [copy](programs/copy.md) | 再帰 -r 含む |
| [cpp](programs/cpp.md) | FS2_PATH 階層・16文字（2026-12-22） |
| [cwd](programs/cwd.md) | FSUTIL 標準名版（CD 別名）。v0 はルート形式のみ |
| [dd](programs/dd.md) | CFIO 経由 |
| [del](programs/del.md) |  |
| [devctrl](programs/devctrl.md) | 委譲先 MT/USE/USELOOP/PIPE＋PATHRUN 解決 |
| [diffpatch](programs/diffpatch.md) | DIFF/PATCH |
| [dir](programs/dir.md) |  |
| [dterm](programs/dterm.md) | CON/SE 直結、エスケープ子は PATHRUN 解決 |
| [edas](programs/edas.md) |  |
| [filer](programs/filer.md) | TSCM 原始手続き経由 |
| [fmt](programs/fmt.md) | CFIO 経由階層（B14確認） |
| [grep](programs/grep.md) | 記述子対応 |
| [head](programs/head.md) | 記述子対応 |
| [init](programs/init.md) | INITRC/SHELL= は階層解決 |
| [jcon](programs/jcon.md) | フォント/辞書はFS2_PATH /SHARE+ルート、旧形式検索も |
| [lint](programs/lint.md) | CFIO 経由階層（B14確認） |
| [m4](programs/m4.md) | CFIO 経由階層（B14確認） |
| [man](programs/man.md) | 記述子対応 |
| [mced](programs/mced.md) |  |
| [mdv](programs/mdv.md) |  |
| [newasm](programs/newasm.md) |  |
| [newfile](programs/newfile.md) |  |
| [obase](programs/obase.md) | 表パス指定、TSCM経由（B14） |
| [pagebin](programs/pagebin.md) | pl_search 解決。64KB超容器は FS2 のみ置ける |
| [pager](programs/pager.md) | CAT/MORE/LESS |
| [pipe](programs/pipe.md) | 名前付きパイプ管理、CFIO/EMM 名前台帳経由 |
| [prof](programs/prof.md) | CFIO 経由階層（B14確認） |
| [prt](programs/prt.md) | FD0:/RD0:/RD1:＋階層（B14） |
| [pwd](programs/pwd.md) | FSUTIL 標準名版。v0 はルート表示 |
| [rcs](programs/rcs.md) |  |
| [rebuild](programs/rebuild.md) | v1 は FS2_REBUILD。旧バイナリは v1 破壊（警告） |
| [ren](programs/ren.md) |  |
| [rgcs](programs/rgcs.md) |  |
| [sar](programs/sar.md) |  |
| [scalc](programs/scalc.md) | TSCM 経由階層（B14） |
| [sced](programs/sced.md) |  |
| [sdbg](programs/sdbg.md) | CFIO 経由階層（B14確認） |
| [sed](programs/sed.md) | 記述子対応 |
| [shell-f](programs/shell-f.md) | ENUM 一覧 |
| [sort](programs/sort.md) | 記述子対応 |
| [sxfer](programs/sxfer.md) | CFIO stdio 経由、SE 直結 |
| [tail](programs/tail.md) | 記述子対応 |
| [tar](programs/tar.md) |  |
| [tash](programs/tash.md) | fs2spec 階層（B14） |
| [tcasl](programs/tcasl.md) | fs2spec 階層（B14） |
| [tclas](programs/tclas.md) | fs2spec 階層（B14） |
| [terl](programs/terl.md) | fs2spec 階層（B14） |
| [tgo](programs/tgo.md) | fs2spec 階層（B14） |
| [tjulia](programs/tjulia.md) | fs2spec 階層（B14） |
| [tlink](programs/tlink.md) |  |
| [tlua](programs/tlua.md) | fs2spec 階層（B14） |
| [touch](programs/touch.md) | 記述子対応 |
| [toz](programs/toz.md) | fs2spec 階層（B14） |
| [tperl](programs/tperl.md) | CFIO 経由階層（B14確認） |
| [tpjs](programs/tpjs.md) | fs2spec 階層（B14） |
| [tprolog](programs/tprolog.md) | fs2spec 階層（B14） |
| [tpython](programs/tpython.md) | fs2spec 階層（B14） |
| [trust](programs/trust.md) | fs2spec 階層（B14） |
| [tscm](programs/tscm.md) | load/file/stream 階層（B14）。現ドライブのみ |
| [tscmsh](programs/tscmsh.md) | TSCM 原始手続き経由階層（B14） |
| [tupl](programs/tupl.md) | fs2spec 階層（B14） |
| [tvi](programs/tvi.md) |  |
| [use](programs/use.md) | pl_search 解決（PATH/LIBPATH/ルート） |
| [useloop](programs/useloop.md) |  |
| [vshoot](programs/vshoot.md) | fs2cons 結線済み |
| [wc](programs/wc.md) | 記述子対応 |

## B 両対応・ルート互換（18）

両形式で動くがルート10文字まで。

| 文書 | 備考 |
|---|---|
| [calc](programs/calc.md) | 互換接口ルート |
| [calccfg](programs/calccfg.md) | fmtprog 層。v1 ルート対応（2026-12-20） |
| [fcopy](programs/fcopy.md) | TOSD 側ルート。v1 対応（2026-12-20） |
| [ksced](programs/ksced.md) | 容量上限10,239/10,240Bで対象外（B14実測） |
| [resctl](programs/resctl.md) | モジュール読込はルート探索 |
| [shell-r](programs/shell-r.md) | 互換接口ルート |
| [shell-w](programs/shell-w.md) | 互換接口ルート |
| [smallc](programs/smallc.md) | CFIO ローダー。poolload は v1 未対応 |
| [stdio](programs/stdio.md) | CFIO 経由。階層は呼び側の名前検証次第 |
| [tforth](programs/tforth.md) | 像がドライバ席0xD000を跨ぐためルート（B14空きセル） |
| [thsp](programs/thsp.md) | 像がドライバ席0xD000を跨ぐためルート（B14空きセル） |
| [tiad](programs/tiad.md) | 像がドライバ席0xD000を跨ぐためルート（B14空きセル） |
| [tinybasic](programs/tinybasic.md) | tblib poolload は v1 未対応 |
| [tlucid](programs/tlucid.md) | 像がドライバ席0xD000を跨ぐためルート（B14空きセル） |
| [wics](programs/wics.md) | CFIO ローダーのみ v1 対応 |
| [wics-tools](programs/wics-tools.md) | ルート10文字 |
| [wicsc](programs/wicsc.md) | CFIO ローダーのみ v1 対応 |
| [yahbc](programs/yahbc.md) | TBC と同一コア、ルート10文字 |

## C FS2のみ（4）

FS1 ver.0 に対応物なし。非v1 は明示拒否。

| 文書 | 備考 |
|---|---|
| [deldir](programs/deldir.md) | FSUTIL 標準名版。v0 は明示拒否 |
| [fs1t](programs/fs1t.md) | v1 ボリュームのテープ保管 |
| [fsutil](programs/fsutil.md) | mkdir/rmdir/deldir/link。cd/pwd は v0 ルートでも可 |
| [mkdir](programs/mkdir.md) | FSUTIL 標準名版。v0 は明示拒否 |

## D FS1 ver.0のみ・安全（9）

FS2 では拒否/空/意図的整形。無言破壊なし。

| 文書 | 備考 |
|---|---|
| [fdir](programs/fdir.md) | 外来一覧。TOSD v1 は判定して案内 |
| [fnew](programs/fnew.md) | 外来整形。TOSD v1 は拒否 |
| [kanji](programs/kanji.md) | 旧目次走査。v1 では見つからない |
| [mktape](programs/mktape.md) | テープ像作成。v0 前提 |
| [mktosd](programs/mktosd.md) | v0 整形（意図的破壊操作） |
| [shell-i](programs/shell-i.md) | v0 で初期化（意図的破壊操作） |
| [sosfil](programs/sosfil.md) | 13+3→10文字変換。ゲスト互換 |
| [soswrap](programs/soswrap.md) | 13+3→10文字変換。ゲスト互換 |
| [yahbi](programs/yahbi.md) | LOAD/SAVE/FILES は v0。SAVE は v1 拒否、LOAD は空 |

## M 混在（4）

副機能ごとに A/B/D が割れる。

| 文書 | 備考 |
|---|---|
| [cpmwrap](programs/cpmwrap.md) | 8.3→10文字。FS2 ルート改名/削除は FS2 経由、検索は空 |
| [ddmap](programs/ddmap.md) | セグメント台帳は形式中立、ファイル操作はルート互換 |
| [diagnostics](programs/diagnostics.md) | FS2TST 等は v1、他は形式中立 |
| [tmake](programs/tmake.md) | 対象は記述子対応、Makefile/レシピはルート |

## E FS操作なし（57）

表示・ドライバ・診断・テープ・メモリのみ。

| 文書 | 備考 |
|---|---|
| [c-tools](programs/c-tools.md) | グループ文書 |
| [capability](programs/capability.md) |  |
| [datetime](programs/datetime.md) |  |
| [disasm](programs/disasm.md) | メモリ/像の表示 |
| [edis](programs/edis.md) | モジュール読込はローダー任せ |
| [emmdiag](programs/emmdiag.md) |  |
| [ep56test](programs/ep56test.md) |  |
| [escm-tscm-tsload](programs/escm-tscm-tsload.md) | テープ/常駐 |
| [excalc](programs/excalc.md) | CALC 拡張モジュール |
| [fddiag](programs/fddiag.md) |  |
| [gfxdrv](programs/gfxdrv.md) | ドライバ |
| [ggdrv](programs/ggdrv.md) | ドライバ |
| [gramon](programs/gramon.md) |  |
| [gramsv](programs/gramsv.md) | ドライバ |
| [gwdrv](programs/gwdrv.md) | ドライバ |
| [hddrv](programs/hddrv.md) | ドライバ |
| [help](programs/help.md) |  |
| [hooksv](programs/hooksv.md) |  |
| [ime](programs/ime.md) |  |
| [kprof](programs/kprof.md) | 計測表の表示のみ |
| [match3](programs/match3.md) |  |
| [mmldrv](programs/mmldrv.md) | ドライバ |
| [mon](programs/mon.md) |  |
| [mt](programs/mt.md) | テープ装置 |
| [ovlmgr](programs/ovlmgr.md) | オーバーレイ読込はローダー任せ |
| [pm](programs/pm.md) | プロセス管理サービス |
| [procmgr](programs/procmgr.md) | プロセス像は dd-mmap 経由 |
| [raydemo](programs/raydemo.md) |  |
| [rdbg](programs/rdbg.md) |  |
| [rdgtst](programs/rdgtst.md) |  |
| [rgedit](programs/rgedit.md) | RGEDIT 本体は CFIO 経由ルート |
| [rmm](programs/rmm.md) | 常駐モジュール |
| [rrel](programs/rrel.md) |  |
| [sedrv](programs/sedrv.md) | ドライバ |
| [shell-a](programs/shell-a.md) | シェル組み込み |
| [shell-b](programs/shell-b.md) | シェル組み込み |
| [shell-c](programs/shell-c.md) | シェル組み込み |
| [shell-d](programs/shell-d.md) | シェル組み込み |
| [shell-e](programs/shell-e.md) | シェル組み込み |
| [shell-g](programs/shell-g.md) | シェル組み込み |
| [shell-h](programs/shell-h.md) | シェル組み込み |
| [shell-j](programs/shell-j.md) | シェル組み込み |
| [shell-k](programs/shell-k.md) | シェル組み込み |
| [shell-l](programs/shell-l.md) | シェル組み込み |
| [shell-m](programs/shell-m.md) | シェル組み込み |
| [shell-n](programs/shell-n.md) | シェル組み込み |
| [shell-q](programs/shell-q.md) | シェル組み込み |
| [shell-s](programs/shell-s.md) | シェル組み込み |
| [shell-t](programs/shell-t.md) | シェル組み込み |
| [shell-u](programs/shell-u.md) | シェル組み込み |
| [shell-v](programs/shell-v.md) | シェル組み込み |
| [shell-x](programs/shell-x.md) | シェル組み込み |
| [soscrn](programs/soscrn.md) |  |
| [tiny-scheme](programs/tiny-scheme.md) | FSファイル操作なし（テープのみ、B14確認） |
| [tshell](programs/tshell.md) | シェル前面 |
| [wavtape](programs/wavtape.md) | テープ装置。ファイルは CFIO 経由 |
| [width](programs/width.md) |  |

## ホストツール

| ツール | 対応 | 備考 |
|---|---|---|
| tostools | 両対応 | FS2 実処理は隣接 fs1v1 へ委譲。単体では旧形式・FS0・FS1 まで |
| fs1v1 | v1のみ | 非v1 は明示拒否 |
| fs1t | v1のみ | テープ容器⇔v1像 |
| fs1check | 両判定 | v1 は fs1-ver1 と分類し fs1v1 へ案内（2026-12-20） |
| putfiles | 旧形式・FS0・FS1 | --fs0 平坦／--fs1 階層で作成、append は記述子判定。FS2像は拒否して不変（tostools へ案内）。盤生成の主力 |
| putfile / putfont | v0のみ | 空盤へ1件 |
| mkdiskdocs | 両対応 | tostools 経由で実像走査 |
| mkd88 / hddimg | 形式中立 | 器/容量のみ |
| mkmanpages | v0名前提 | 名前を10文字に収める。man盤自体は v1 |
| cpmfs / fatfs / sosfs / minixfs | 外来専用 | FS1像は拒否 |

## 既知の残件

- 旧 REBUILD バイナリは FS2 を破壊する（形式側では止められない。interface-spec §3.7.2）。
- clib/tblib の poolload、ccrt の CFIO ローダー、YAHBI の .SCMCORE 探索は FS2 自体に未対応（interface-spec §3.7.4）。
- D 分類（YAHBI/KANJI/JCON 等）の階層対応は、FS2 統一時か個別項目で扱う。
- 実機未検証。分類はソース・文書の実物確認に基づく。
