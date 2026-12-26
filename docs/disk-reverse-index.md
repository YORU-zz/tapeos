# コマンド・システム要素 逆引き目次（収録盤）

コマンドやシステム要素の名前から、それがどの盤のどのパスに入っているかを引くための目次です。実イメージ `build/*.d88` の走査で生成しています（`tools/mkdiskdocs`）。盤ごとの全体像は[盤毎概要](disk-overview.md) を参照してください。

## コマンド・プログラム（179 件）

| 要素 | 説明 | 収録盤：パス |
|---|---|---|
| `AWK` | TinyAWK（小さい AWK）（[個別文書](programs/awk.md)） | [shell.d88](disk-overview.md#shell-d88):`BIN/AWK`、[tools.d88](disk-overview.md#tools-d88):`BIN/AWK`、[uni.d88](disk-overview.md#uni-d88):`BIN/AWK` |
| `BLINK` | カーソル点滅の常駐モジュール（RMM 上） | [root.d88](disk-overview.md#root-d88):`BIN/BLINK`、[tos.d88](disk-overview.md#tos-d88):`BLINK`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/BLINK` |
| `CAL` | 日時・カレンダー（[個別文書](programs/datetime.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/CAL`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/CAL` |
| `CALC` | 表計算（[個別文書](programs/calc.md)） | [calc.d88](disk-overview.md#calc-d88):`CALC`、[uni2.d88](disk-overview.md#uni2-d88):`BIN/CALC` |
| `CALCCFG` | CALC 設定プログラム（[個別文書](programs/calccfg.md)） | [calc.d88](disk-overview.md#calc-d88):`CALCCFG` |
| `CAPDET` | 能力サマリ／詳細表ドライバ（[個別文書](programs/capability.md)） | [cdev.d88](disk-overview.md#cdev-d88):`CAPDET` |
| `CAPSUM` | 能力サマリ／詳細表ドライバ（[個別文書](programs/capability.md)） | [cdev.d88](disk-overview.md#cdev-d88):`CAPSUM` |
| `CAT` | テキストファイル表示（[個別文書](programs/pager.md)） | [cdev.d88](disk-overview.md#cdev-d88):`CAT`、[root.d88](disk-overview.md#root-d88):`BIN/CAT`、[shell.d88](disk-overview.md#shell-d88):`BIN/CAT`、[tools.d88](disk-overview.md#tools-d88):`BIN/CAT` |
| `CC` | フル K&R C コンパイラ（専用盤 cc.d88）（[個別文書](programs/cc.md)） | [cc.d88](disk-overview.md#cc-d88):`BIN/CC` |
| `CCAT` | C版ツール CCAT／CWC／CGREP（[個別文書](programs/c-tools.md)） | [cc3.d88](disk-overview.md#cc3-d88):`BIN/CCAT` |
| `CCHELLO` | CC 生成 TOSR 像の DDMAP exec 実証サンプル | [ddmap.d88](disk-overview.md#ddmap-d88):`CCHELLO` |
| `CD` | カレントディレクトリ変更（[個別文書](programs/cwd.md)） | [tos.d88](disk-overview.md#tos-d88):`CD` |
| `CFILER` | C 実装の簡易ファイルマネージャー（戻る exec 基盤 rexec）（[個別文書](programs/cfiler.md)） | [cdev.d88](disk-overview.md#cdev-d88):`CFILER` |
| `CFIOTST` | CFIO の検証プログラム | [ddmap.d88](disk-overview.md#ddmap-d88):`CFIOTST` |
| `CGREP` | C版ツール CCAT／CWC／CGREP（[個別文書](programs/c-tools.md)） | [cc3.d88](disk-overview.md#cc3-d88):`BIN/CGREP` |
| `COBASE` | OUROBase 小さいデータベース C版（形式互換、2048バイト上限）（[個別文書](programs/cobase.md)） | [calc.d88](disk-overview.md#calc-d88):`COBASE`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/COBASE` |
| `COPY` | ファイルコピー／ディスク丸ごとコピー（[個別文書](programs/copy.md)） | [cc2.d88](disk-overview.md#cc2-d88):`BIN/COPY`、[cc3.d88](disk-overview.md#cc3-d88):`BIN/COPY`、[cdev.d88](disk-overview.md#cdev-d88):`COPY`、[root.d88](disk-overview.md#root-d88):`BIN/COPY`、[tools.d88](disk-overview.md#tools-d88):`BIN/COPY`、[tos.d88](disk-overview.md#tos-d88):`COPY` |
| `CPMGST` | CPMWRAP 検証用 CP/M ゲスト | [shell.d88](disk-overview.md#shell-d88):`BIN/CPMGST` |
| `CPMTST` | CP/M 外来形式の破壊的 FD 検証プログラム（スクラッチ像専用） | [fd.d88](disk-overview.md#fd-d88):`BIN/CPMTST` |
| `CPMWRAP` | TapeOS用CP/Mラッパー（互換レイヤ＋ローダー）（[個別文書](programs/cpmwrap.md)） | [shell.d88](disk-overview.md#shell-d88):`BIN/CPMWRAP` |
| `CPP` | C プリプロセッサ（CC の前段、専用盤 cc.d88）（[個別文書](programs/cpp.md)） | [cc.d88](disk-overview.md#cc-d88):`BIN/CPP` |
| `CWC` | C版ツール CCAT／CWC／CGREP（[個別文書](programs/c-tools.md)） | [cc3.d88](disk-overview.md#cc3-d88):`BIN/CWC` |
| `CWD` | カレントディレクトリ変更（[個別文書](programs/cwd.md)） | [tos.d88](disk-overview.md#tos-d88):`CWD` |
| `DATE` | 日時・カレンダー（[個別文書](programs/datetime.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/DATE`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/DATE` |
| `DD` | ブロックコピー（[個別文書](programs/dd.md)） | [ddmap.d88](disk-overview.md#ddmap-d88):`DD`、[root.d88](disk-overview.md#root-d88):`BIN/DD` |
| `DDHELLO` | dd-mmap 実行サンプル（TOSR） | [ddmap.d88](disk-overview.md#ddmap-d88):`DDHELLO`、[tash.d88](disk-overview.md#tash-d88):`DDHELLO` |
| `DDMAP` | デバイス直結 mmap（dd-mmap）（[個別文書](programs/ddmap.md)） | [ddmap.d88](disk-overview.md#ddmap-d88):`DDMAP`、[root.d88](disk-overview.md#root-d88):`BIN/DDMAP` |
| `DDTST` | dd-mmap の検証プログラム | [ddmap.d88](disk-overview.md#ddmap-d88):`DDTST` |
| `DEL` | ファイルの削除（[個別文書](programs/del.md)） | [root.d88](disk-overview.md#root-d88):`BIN/DEL`、[tools.d88](disk-overview.md#tools-d88):`BIN/DEL`、[tos.d88](disk-overview.md#tos-d88):`DEL` |
| `DELDIR` | 空ディレクトリ削除（[個別文書](programs/deldir.md)） | [tos.d88](disk-overview.md#tos-d88):`DELDIR` |
| `DEVCTRL` | 統一デバイス管理（/dev/<name> 入口）（[個別文書](programs/devctrl.md)） | [ddmap.d88](disk-overview.md#ddmap-d88):`DEVCTRL` |
| `DIFF` | 差分作成と適用（unified diff）（[個別文書](programs/diffpatch.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/DIFF`、[tools.d88](disk-overview.md#tools-d88):`BIN/DIFF`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/DIFF` |
| `DIR` | TOSD ディスクの一覧（[個別文書](programs/dir.md)） | [casl.d88](disk-overview.md#casl-d88):`DIR`、[cc2.d88](disk-overview.md#cc2-d88):`BIN/DIR`、[cc3.d88](disk-overview.md#cc3-d88):`BIN/DIR`、[cdev.d88](disk-overview.md#cdev-d88):`DIR`、[root.d88](disk-overview.md#root-d88):`BIN/DIR`、[tash.d88](disk-overview.md#tash-d88):`BIN/DIR`、[tclas.d88](disk-overview.md#tclas-d88):`DIR`、[terl.d88](disk-overview.md#terl-d88):`DIR`、[tforth.d88](disk-overview.md#tforth-d88):`DIR`、[tgo.d88](disk-overview.md#tgo-d88):`DIR`、[thsp.d88](disk-overview.md#thsp-d88):`DIR`、[tiad.d88](disk-overview.md#tiad-d88):`DIR`、[tjulia.d88](disk-overview.md#tjulia-d88):`BIN/DIR`、[tlua.d88](disk-overview.md#tlua-d88):`BIN/DIR`、[tlucid.d88](disk-overview.md#tlucid-d88):`DIR`、[tools.d88](disk-overview.md#tools-d88):`BIN/DIR`、[tos.d88](disk-overview.md#tos-d88):`DIR`、[toz.d88](disk-overview.md#toz-d88):`DIR`、[tpjs.d88](disk-overview.md#tpjs-d88):`DIR`、[tprolog.d88](disk-overview.md#tprolog-d88):`BIN/DIR`、[tpython.d88](disk-overview.md#tpython-d88):`DIR`、[trust.d88](disk-overview.md#trust-d88):`DIR` |
| `DISASM` | 逆アセンブラ（[個別文書](programs/disasm.md)） | [disasm.d88](disk-overview.md#disasm-d88):`DISASM`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/DISASM` |
| `DTERM` | シリアル・ダム端末（CON⇔SE直結、Ctrl-]エスケープでローカルコマンド／SXFER実行） | [ddmap.d88](disk-overview.md#ddmap-d88):`DTERM` |
| `ECHO` | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） | [casl.d88](disk-overview.md#casl-d88):`ECHO`、[cdev.d88](disk-overview.md#cdev-d88):`ECHO`、[tash.d88](disk-overview.md#tash-d88):`BIN/ECHO`、[tclas.d88](disk-overview.md#tclas-d88):`ECHO`、[terl.d88](disk-overview.md#terl-d88):`ECHO`、[tforth.d88](disk-overview.md#tforth-d88):`ECHO`、[tgo.d88](disk-overview.md#tgo-d88):`ECHO`、[thsp.d88](disk-overview.md#thsp-d88):`ECHO`、[tiad.d88](disk-overview.md#tiad-d88):`ECHO`、[tjulia.d88](disk-overview.md#tjulia-d88):`BIN/ECHO`、[tlua.d88](disk-overview.md#tlua-d88):`BIN/ECHO`、[tlucid.d88](disk-overview.md#tlucid-d88):`ECHO`、[toz.d88](disk-overview.md#toz-d88):`ECHO`、[tpjs.d88](disk-overview.md#tpjs-d88):`ECHO`、[tprolog.d88](disk-overview.md#tprolog-d88):`BIN/ECHO`、[tpython.d88](disk-overview.md#tpython-d88):`ECHO`、[trust.d88](disk-overview.md#trust-d88):`ECHO` |
| `EDAS` | 行エディタ＋アセンブラ（[個別文書](programs/edas.md)） | [edas.d88](disk-overview.md#edas-d88):`EDAS`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/EDAS` |
| `EP56TEST` | IOCS 診断テスト（[個別文書](programs/ep56test.md)） | [ep56.d88](disk-overview.md#ep56-d88):`EP56TEST` |
| `FALSE` | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） | [casl.d88](disk-overview.md#casl-d88):`FALSE`、[cdev.d88](disk-overview.md#cdev-d88):`FALSE`、[root.d88](disk-overview.md#root-d88):`BIN/FALSE`、[tash.d88](disk-overview.md#tash-d88):`BIN/FALSE`、[tclas.d88](disk-overview.md#tclas-d88):`FALSE`、[terl.d88](disk-overview.md#terl-d88):`FALSE`、[tforth.d88](disk-overview.md#tforth-d88):`FALSE`、[tgo.d88](disk-overview.md#tgo-d88):`FALSE`、[thsp.d88](disk-overview.md#thsp-d88):`FALSE`、[tiad.d88](disk-overview.md#tiad-d88):`FALSE`、[tjulia.d88](disk-overview.md#tjulia-d88):`BIN/FALSE`、[tlua.d88](disk-overview.md#tlua-d88):`BIN/FALSE`、[tlucid.d88](disk-overview.md#tlucid-d88):`FALSE`、[toz.d88](disk-overview.md#toz-d88):`FALSE`、[tpjs.d88](disk-overview.md#tpjs-d88):`FALSE`、[tprolog.d88](disk-overview.md#tprolog-d88):`BIN/FALSE`、[tpython.d88](disk-overview.md#tpython-d88):`FALSE`、[trust.d88](disk-overview.md#trust-d88):`FALSE` |
| `FATTST` | DOS-FAT16 外来形式の破壊的 FD 検証プログラム（スクラッチ像専用） | [fd.d88](disk-overview.md#fd-d88):`BIN/FATTST` |
| `FCOPY` | 外来形式⇔TOSD のファイル複写（[個別文書](programs/fcopy.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/FCOPY`、[root.d88](disk-overview.md#root-d88):`BIN/FCOPY`、[tos.d88](disk-overview.md#tos-d88):`FCOPY`、[uni.d88](disk-overview.md#uni-d88):`BIN/FCOPY` |
| `FDIR` | 外来形式ディスクの一覧（[個別文書](programs/fdir.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/FDIR`、[root.d88](disk-overview.md#root-d88):`BIN/FDIR`、[tos.d88](disk-overview.md#tos-d88):`FDIR`、[uni.d88](disk-overview.md#uni-d88):`BIN/FDIR` |
| `FIB` | フィボナッチ数列サンプル（YAHBI） | [yahbi.d88](disk-overview.md#yahbi-d88):`FIB` |
| `FMT` | ソースフォーマッタ（[個別文書](programs/fmt.md)） | [cdev.d88](disk-overview.md#cdev-d88):`FMT` |
| `FNEW` | 外来ディスクの新規フォーマット（[個別文書](programs/fnew.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/FNEW`、[tos.d88](disk-overview.md#tos-d88):`FNEW` |
| `FS1T` | テープ・ブロックデバイス（FS2 をテープへ）（[個別文書](programs/fs1t.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/FS1T` |
| `FS2TST` | FS2 の検証プログラム（破壊的スイート含む） | [fd.d88](disk-overview.md#fd-d88):`BIN/FS2TST` |
| `FSUTIL` | FS2 ディレクトリ／リンク操作（[個別文書](programs/fsutil.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/FSUTIL`、[root.d88](disk-overview.md#root-d88):`BIN/FSUTIL`、[shell.d88](disk-overview.md#shell-d88):`BIN/FSUTIL`、[tools.d88](disk-overview.md#tools-d88):`BIN/FSUTIL`、[tos.d88](disk-overview.md#tos-d88):`FSUTIL`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/FSUTIL` |
| `GFXCTL` | 収録ファイル | [ddmap.d88](disk-overview.md#ddmap-d88):`GFXCTL` |
| `GFXSET` | フォント・グラフィック・テキストディスプレイドライバと実証（[個別文書](programs/gfxdrv.md)） | [ddmap.d88](disk-overview.md#ddmap-d88):`GFXSET` |
| `GFXTST` | フォント・グラフィック・テキストディスプレイドライバと実証（[個別文書](programs/gfxdrv.md)） | [ddmap.d88](disk-overview.md#ddmap-d88):`GFXTST` |
| `GGTST` | ゲーム専用グラフィックドライバ（PCGテキスト面ダブルバッファ＋差分描画＋表示リスト）と実証（[個別文書](programs/ggdrv.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/GGTST` |
| `GRAMOFF` | グラフィック面の表示切替（[個別文書](programs/gramon.md)） | [font.d88](disk-overview.md#font-d88):`GRAMOFF`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/GRAMOFF` |
| `GRAMON` | グラフィック面の表示切替（[個別文書](programs/gramon.md)） | [font.d88](disk-overview.md#font-d88):`GRAMON`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/GRAMON` |
| `GRAMSV` | GRAM リソース管理層（プール席モジュール） | [tos.d88](disk-overview.md#tos-d88):`GRAMSV`、[uni3.d88](disk-overview.md#uni3-d88):`GRAMSV` |
| `GREP` | テキスト検索（[個別文書](programs/grep.md)） | [root.d88](disk-overview.md#root-d88):`BIN/GREP`、[shell.d88](disk-overview.md#shell-d88):`BIN/GREP`、[tools.d88](disk-overview.md#tools-d88):`BIN/GREP`、[uni.d88](disk-overview.md#uni-d88):`BIN/GREP` |
| `GUESS` | 数当てゲーム・サンプル（YAHBI） | [yahbi.d88](disk-overview.md#yahbi-d88):`GUESS` |
| `GWDRV` | GRAM 窓ドライバ（プール席モジュール） | [tos.d88](disk-overview.md#tos-d88):`GWDRV`、[uni3.d88](disk-overview.md#uni3-d88):`GWDRV` |
| `GWTST` | GRAM 窓ドライバと実証（[個別文書](programs/gwdrv.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/GWTST` |
| `HDDRV` | SASI HDD ブロックドライバと実証（[個別文書](programs/hddrv.md)） | [ddmap.d88](disk-overview.md#ddmap-d88):`HDDRV`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/HDDRV` |
| `HDDTST` | SASI HDD ブロックドライバと実証（[個別文書](programs/hddrv.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/HDDTST` |
| `HDFTST` | 収録ファイル | [fd.d88](disk-overview.md#fd-d88):`BIN/HDFTST` |
| `HEAD` | 先頭行・先頭バイトの表示（[個別文書](programs/head.md)） | [root.d88](disk-overview.md#root-d88):`BIN/HEAD`、[uni.d88](disk-overview.md#uni-d88):`BIN/HEAD` |
| `HEAPDEMO` | 収録ファイル | [ddmap.d88](disk-overview.md#ddmap-d88):`HEAPDEMO` |
| `HELP` | 詳細ヘルプ（[個別文書](programs/help.md)） | [ep56.d88](disk-overview.md#ep56-d88):`HELP`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/HELP` |
| `HOOKSV` | フック管理者（KEYIN／CONOUT チェーン＋GETLIN 単一所有）と実証（[個別文書](programs/hooksv.md)） | [smallc.d88](disk-overview.md#smallc-d88):`HOOKSV`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/HOOKSV` |
| `HOOKTST` | フック管理者（KEYIN／CONOUT チェーン＋GETLIN 単一所有）と実証（[個別文書](programs/hooksv.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/HOOKTST` |
| `IME` | ローマ字→半角カタカナ入力（[個別文書](programs/ime.md)） | [shell.d88](disk-overview.md#shell-d88):`BIN/IME`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/IME` |
| `JCON` | 日本語コンソールドライバ（全角2セル表示＋SKK変換）と実証（[個別文書](programs/jcon.md)） | [uni3.d88](disk-overview.md#uni3-d88):`BIN/JCON` |
| `JCONTST` | 日本語コンソールドライバ（全角2セル表示＋SKK変換）と実証（[個別文書](programs/jcon.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/JCONTST` |
| `KANJI` | 漢字表示（[個別文書](programs/kanji.md)） | [ep56.d88](disk-overview.md#ep56-d88):`KANJI`、[font.d88](disk-overview.md#font-d88):`KANJI`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/KANJI` |
| `KEYMON` | キー監視サンプル常駐モジュール（RMM 上） | [fd.d88](disk-overview.md#fd-d88):`BIN/KEYMON` |
| `KPROF` | カーネルプロファイラ表示（KPROF構成の計測表）（[個別文書](programs/kprof.md)） | [cdev.d88](disk-overview.md#cdev-d88):`KPROF` |
| `KSCED` | 漢字表示対応 SCED（[個別文書](programs/ksced.md)） | [mdv.d88](disk-overview.md#mdv-d88):`KSCED`、[uni2.d88](disk-overview.md#uni2-d88):`BIN/KSCED` |
| `LESS` | テキストファイル表示（[個別文書](programs/pager.md)） | [root.d88](disk-overview.md#root-d88):`BIN/LESS`、[shell.d88](disk-overview.md#shell-d88):`BIN/LESS`、[tools.d88](disk-overview.md#tools-d88):`BIN/LESS` |
| `LINT` | C ソース静的チェッカ（[個別文書](programs/lint.md)） | [cdev.d88](disk-overview.md#cdev-d88):`LINT` |
| `LOTST` | ループデバイス LO0: の検証プログラム | [ddmap.d88](disk-overview.md#ddmap-d88):`LOTST` |
| `M4` | マクロプロセッサ（NEWASM 前段）（[個別文書](programs/m4.md)） | [cdev.d88](disk-overview.md#cdev-d88):`M4` |
| `MAN` | マニュアルページの表示（[個別文書](programs/man.md)） | [man.d88](disk-overview.md#man-d88):`BIN/MAN`、[man2.d88](disk-overview.md#man2-d88):`BIN/MAN`、[man3.d88](disk-overview.md#man3-d88):`BIN/MAN`、[man4.d88](disk-overview.md#man4-d88):`BIN/MAN` |
| `MCED` | モードレス Emacs 風エディタ（[個別文書](programs/mced.md)） | [mced.d88](disk-overview.md#mced-d88):`MCED`、[uni2.d88](disk-overview.md#uni2-d88):`BIN/MCED` |
| `MDV` | Markdown ビューワー（[個別文書](programs/mdv.md)） | [mdv.d88](disk-overview.md#mdv-d88):`MDV`、[uni.d88](disk-overview.md#uni-d88):`BIN/MDV` |
| `MKDIR` | ディレクトリ作成（[個別文書](programs/mkdir.md)） | [tos.d88](disk-overview.md#tos-d88):`MKDIR` |
| `MKTAPE` | 起動可能テープの作成（[個別文書](programs/mktape.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/MKTAPE`、[tos.d88](disk-overview.md#tos-d88):`MKTAPE` |
| `MKTOSD` | 起動可能FDの作成（[個別文書](programs/mktosd.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/MKTOSD`、[tos.d88](disk-overview.md#tos-d88):`MKTOSD` |
| `MMLDRV` | MML音楽ドライバ（PSG 3チャンネル、CTC割込み／ポーリング）と実証（[個別文書](programs/mmldrv.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/MMLDRV`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/MMLDRV` |
| `MMLTST` | MML音楽ドライバ（PSG 3チャンネル、CTC割込み／ポーリング）と実証（[個別文書](programs/mmldrv.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/MMLTST` |
| `MNXTST` | minix-fs 外来形式の破壊的 FD 検証プログラム（スクラッチ像専用） | [fd.d88](disk-overview.md#fd-d88):`BIN/MNXTST` |
| `MON` | 単独機械語モニタ（標準シェル E／M の分離先、逆アセンブル付き）（[個別文書](programs/mon.md)） | [cdev.d88](disk-overview.md#cdev-d88):`MON`、[tos.d88](disk-overview.md#tos-d88):`MON` |
| `MORE` | テキストファイル表示（[個別文書](programs/pager.md)） | [root.d88](disk-overview.md#root-d88):`BIN/MORE`、[shell.d88](disk-overview.md#shell-d88):`BIN/MORE` |
| `MT` | テープ操作（mt 相当）（[個別文書](programs/mt.md)） | [ddmap.d88](disk-overview.md#ddmap-d88):`MT`、[fd.d88](disk-overview.md#fd-d88):`BIN/MT`、[tools.d88](disk-overview.md#tools-d88):`BIN/MT`、[uni2.d88](disk-overview.md#uni2-d88):`BIN/MT` |
| `NEWASM` | アセンブラ単体（[個別文書](programs/newasm.md)） | [uni.d88](disk-overview.md#uni-d88):`BIN/NEWASM` |
| `NEWFILE` | サイズ0ファイルの作成（[個別文書](programs/newfile.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/NEWFILE`、[tos.d88](disk-overview.md#tos-d88):`NEWFILE` |
| `OVLDEMO` | OVLA オーバーレイ付き単一ファイルの実証（本体＋DDHELLO／OVLHELLO） | [ddmap.d88](disk-overview.md#ddmap-d88):`OVLDEMO` |
| `OVLMGR` | OVLS オーバーレイ容器／OVLA 単一ファイルの差し替え・呼び出し（席は MM0: 高位ピン確保。本体実行は PATHRUN `-x` が本体のみ読込）（[個別文書](programs/ovlmgr.md)） | [ddmap.d88](disk-overview.md#ddmap-d88):`OVLMGR`、[root.d88](disk-overview.md#root-d88):`BIN/OVLMGR` |
| `PAGEBIN` | ページングバイナリ実行（PGB1、2KBページ＋8KB窓＋協調ゲート、64KB超単一像）（[個別文書](programs/pagebin.md)） | [pagebin.d88](disk-overview.md#pagebin-d88):`PAGEBIN` |
| `PATCH` | 差分作成と適用（unified diff）（[個別文書](programs/diffpatch.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/PATCH`、[tools.d88](disk-overview.md#tools-d88):`BIN/PATCH`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/PATCH` |
| `PIPE` | 名前付きパイプ管理（/DEV/PIPE/<署名><順>）（[個別文書](programs/pipe.md)） | [ddmap.d88](disk-overview.md#ddmap-d88):`PIPE` |
| `PROCLOOP` | PROCMGR プリエンプション用サンプル（yieldしないループ） | [ddmap.d88](disk-overview.md#ddmap-d88):`PROCLOOP` |
| `PROCMGR` | プロセスイメージのファイル化と簡易マルチタスク受け皿（[個別文書](programs/procmgr.md)） | [ddmap.d88](disk-overview.md#ddmap-d88):`PROCMGR` |
| `PROCSAMP` | PROCMGR 用サンプル・プロセスイメージ | [ddmap.d88](disk-overview.md#ddmap-d88):`PROCSAMP` |
| `PROF` | プロファイラ（サンプル集計＋静的）（[個別文書](programs/prof.md)） | [cdev.d88](disk-overview.md#cdev-d88):`PROF` |
| `PRT` | 印刷（[個別文書](programs/prt.md)） | [prt.d88](disk-overview.md#prt-d88):`PRT`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/PRT` |
| `PWD` | カレントディレクトリ表示（[個別文書](programs/pwd.md)） | [tos.d88](disk-overview.md#tos-d88):`PWD` |
| `RAYDEMO` | bf16 レイトレーシング・デモと自己検証（原作第41話）（[個別文書](programs/raydemo.md)） | [uni3.d88](disk-overview.md#uni3-d88):`BIN/RAYDEMO` |
| `RCS` | 単一ファイルの版管理（ci/co/log）（[個別文書](programs/rcs.md)） | [tools.d88](disk-overview.md#tools-d88):`BIN/RCS`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/RCS` |
| `RDBG` | 単独デバッガ（[個別文書](programs/rdbg.md)） | [rdbg.d88](disk-overview.md#rdbg-d88):`RDBG` |
| `RDGTST` | GRAM 合成 RAMDISK の実証（[個別文書](programs/rdgtst.md)） | [tos.d88](disk-overview.md#tos-d88):`RDGTST` |
| `REBUILD` | 空き目次の再構築（[個別文書](programs/rebuild.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/REBUILD`、[tos.d88](disk-overview.md#tos-d88):`REBUILD`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/REBUILD` |
| `REN` | ファイル名変更（[個別文書](programs/ren.md)） | [root.d88](disk-overview.md#root-d88):`BIN/REN`、[tools.d88](disk-overview.md#tools-d88):`BIN/REN`、[tos.d88](disk-overview.md#tos-d88):`REN`、[uni.d88](disk-overview.md#uni-d88):`BIN/REN` |
| `RESCTL` | リソース管理（標準シェル i／n／z の外部コマンド版）（[個別文書](programs/resctl.md)） | [root.d88](disk-overview.md#root-d88):`BIN/RESCTL`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/RESCTL` |
| `RGCS` | PCG／外字エディタ（GAIJI8 作成・編集）（[個別文書](programs/rgcs.md)） | [mdv.d88](disk-overview.md#mdv-d88):`RGCS`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/RGCS` |
| `RGEDIT` | RGCS エディタ群（マップ／シナリオ／ミュージック／マップチップ／効果音、原作第25話）（[個別文書](programs/rgedit.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/RGEDIT` |
| `RHDEMO` | 二層リモートデバッガの自己書き換え検証デモ | [ep56.d88](disk-overview.md#ep56-d88):`RHDEMO` |
| `RHFMT` | 二層リモートデバッガの16進ダンプ整形ヘルパ | [ep56.d88](disk-overview.md#ep56-d88):`RHFMT` |
| `RHIO` | 二層リモートデバッガの機械語 I/O ヘルパ | [ep56.d88](disk-overview.md#ep56-d88):`RHIO` |
| `RMM` | 常駐モジュール基盤と BLINK／KEYMON（[個別文書](programs/rmm.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/RMM`、[root.d88](disk-overview.md#root-d88):`BIN/RMM`、[shell.d88](disk-overview.md#shell-d88):`BIN/RMM`、[tos.d88](disk-overview.md#tos-d88):`RMM`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/RMM` |
| `RRELDEMO` | RREL 形式の実証プログラム | [ddmap.d88](disk-overview.md#ddmap-d88):`RRELDEMO` |
| `RSTUB` | 二層リモートデバッガのターゲット側最小スタブ | [ep56.d88](disk-overview.md#ep56-d88):`RSTUB` |
| `SAR` | オブジェクトアーカイブ（Small AR、TOSAR 1）（[個別文書](programs/sar.md)） | [cc2.d88](disk-overview.md#cc2-d88):`BIN/SAR`、[cc3.d88](disk-overview.md#cc3-d88):`BIN/SAR`、[fd.d88](disk-overview.md#fd-d88):`BIN/SAR`、[tools.d88](disk-overview.md#tools-d88):`BIN/SAR` |
| `SCC` | SmallC コンパイラ | [smallc.d88](disk-overview.md#smallc-d88):`SCC`、[uni2.d88](disk-overview.md#uni2-d88):`BIN/SCC` |
| `SCED` | モーダル tiny-vim 風エディタ（[個別文書](programs/sced.md)） | [cdev.d88](disk-overview.md#cdev-d88):`SCED`、[mdv.d88](disk-overview.md#mdv-d88):`SCED`、[root.d88](disk-overview.md#root-d88):`BIN/SCED`、[uni.d88](disk-overview.md#uni-d88):`BIN/SCED` |
| `SCI` | SmallC インタープリタ | [smallc.d88](disk-overview.md#smallc-d88):`SCI`、[uni2.d88](disk-overview.md#uni2-d88):`BIN/SCI` |
| `SCM` | Tiny Scheme ゲート呼び出しサンプル（YAHBI） | [yahbi.d88](disk-overview.md#yahbi-d88):`SCM` |
| `SDBG` | シンボリックデバッガ（[個別文書](programs/sdbg.md)） | [cdev.d88](disk-overview.md#cdev-d88):`SDBG` |
| `SED` | ストリームエディタ（[個別文書](programs/sed.md)） | [root.d88](disk-overview.md#root-d88):`BIN/SED`、[shell.d88](disk-overview.md#shell-d88):`BIN/SED`、[tools.d88](disk-overview.md#tools-d88):`BIN/SED`、[uni.d88](disk-overview.md#uni-d88):`BIN/SED` |
| `SEDRV` | 効果音ドライバ（MMLとは別系統、後勝ち上書き、BGM共存仲裁）と実証（[個別文書](programs/sedrv.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/SEDRV` |
| `SETST` | 効果音ドライバ（MMLとは別系統、後勝ち上書き、BGM共存仲裁）と実証（[個別文書](programs/sedrv.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/SETST` |
| `SORT` | 行の並べ替え（[個別文書](programs/sort.md)） | [root.d88](disk-overview.md#root-d88):`BIN/SORT`、[shell.d88](disk-overview.md#shell-d88):`BIN/SORT`、[tools.d88](disk-overview.md#tools-d88):`BIN/SORT`、[uni.d88](disk-overview.md#uni-d88):`BIN/SORT` |
| `SOSCRN` | S-OS画面・キーコールのTOS実装（[個別文書](programs/soscrn.md)） | [shell.d88](disk-overview.md#shell-d88):`BIN/SOSCRN` |
| `SOSFIL` | S-OSファイルコールのTOS実装（[個別文書](programs/sosfil.md)） | [shell.d88](disk-overview.md#shell-d88):`BIN/SOSFIL` |
| `SOSGST` | SOSWRAP 検証用 S-OS ゲスト | [tools.d88](disk-overview.md#tools-d88):`BIN/SOSGST` |
| `SOSMTST` | S-OS 外来形式の破壊的 FD 検証プログラム（スクラッチ像専用） | [fd.d88](disk-overview.md#fd-d88):`BIN/SOSMTST` |
| `SOSTST` | SOSFIL 検証対象サンプル | [tools.d88](disk-overview.md#tools-d88):`BIN/SOSTST` |
| `SOSWRAP` | TapeOS用S-OSラッパー（互換レイヤ＋ローダー）（[個別文書](programs/soswrap.md)） | [shell.d88](disk-overview.md#shell-d88):`BIN/SOSWRAP` |
| `SXFER` | シリアル・ファイル転送（X/Y/ZMODEM・Kermit） | [ddmap.d88](disk-overview.md#ddmap-d88):`SXFER` |
| `TAIL` | 末尾行・末尾バイトの表示（[個別文書](programs/tail.md)） | [root.d88](disk-overview.md#root-d88):`BIN/TAIL`、[shell.d88](disk-overview.md#shell-d88):`BIN/TAIL`、[tools.d88](disk-overview.md#tools-d88):`BIN/TAIL`、[uni.d88](disk-overview.md#uni-d88):`BIN/TAIL` |
| `TAR` | ustar アーカイバ（LZRC 圧縮対応）（[個別文書](programs/tar.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/TAR` |
| `TASH` | Tiny ash（POSIX sh サブセット） | [tash.d88](disk-overview.md#tash-d88):`BIN/TASH` |
| `TBC` | TinyBASIC コンパイラ | [tinybasic.d88](disk-overview.md#tinybasic-d88):`TBC`、[uni2.d88](disk-overview.md#uni2-d88):`BIN/TBC` |
| `TBI` | TinyBASIC インタープリタ | [ep56.d88](disk-overview.md#ep56-d88):`TBI`、[tinybasic.d88](disk-overview.md#tinybasic-d88):`TBI`、[uni2.d88](disk-overview.md#uni2-d88):`BIN/TBI` |
| `TCASL` | CASLⅡ＋COMETⅡエミュレータ（[個別文書](programs/tcasl.md)） | [casl.d88](disk-overview.md#casl-d88):`TCASL` |
| `TCOBOL` | Tiny古典言語（[個別文書](programs/tclas.md)） | [tclas.d88](disk-overview.md#tclas-d88):`TCOBOL` |
| `TERL` | Tiny Erlang（プロセス・パターンマッチ・receive）（[個別文書](programs/terl.md)） | [terl.d88](disk-overview.md#terl-d88):`TERL` |
| `TFORT` | Tiny古典言語（[個別文書](programs/tclas.md)） | [tclas.d88](disk-overview.md#tclas-d88):`TFORT` |
| `TFORTH` | Tiny Forth（スタック・コロン定義・制御構造）（[個別文書](programs/tforth.md)） | [tforth.d88](disk-overview.md#tforth-d88):`TFORTH` |
| `TGO` | Tiny Go（goroutine・channel・クロージャ）（[個別文書](programs/tgo.md)） | [tgo.d88](disk-overview.md#tgo-d88):`TGO` |
| `THSP` | Tiny HSP（repeat・goto/gosub・deffunc）（[個別文書](programs/thsp.md)） | [thsp.d88](disk-overview.md#thsp-d88):`THSP` |
| `TIAD` | Tiny Intelligent Action Pad（テキストモードのパッドGUI）（[個別文書](programs/tiad.md)） | [tiad.d88](disk-overview.md#tiad-d88):`TIAD` |
| `TIME` | 日時・カレンダー（[個別文書](programs/datetime.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/TIME`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/TIME` |
| `TISH` | 小さいシェル（[個別文書](programs/tshell.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/TISH`、[root.d88](disk-overview.md#root-d88):`BIN/TISH`、[shell.d88](disk-overview.md#shell-d88):`BIN/TISH`、[tools.d88](disk-overview.md#tools-d88):`BIN/TISH`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/TISH` |
| `TJULIA` | Tiny Julia（多重ディスパッチ・構造体・内包表記）（[個別文書](programs/tjulia.md)） | [tjulia.d88](disk-overview.md#tjulia-d88):`BIN/TJULIA` |
| `TLINK` | 機上リンカー（TOSOBJ 1／TOSAR 1 アーカイブ）（[個別文書](programs/tlink.md)） | [cc2.d88](disk-overview.md#cc2-d88):`BIN/TLINK`、[cc3.d88](disk-overview.md#cc3-d88):`BIN/TLINK`、[ddmap.d88](disk-overview.md#ddmap-d88):`TLINK`、[fd.d88](disk-overview.md#fd-d88):`BIN/TLINK`、[tools.d88](disk-overview.md#tools-d88):`BIN/TLINK` |
| `TLUA` | Tiny Lua（テーブル・第一級関数・多値返却）（[個別文書](programs/tlua.md)） | [tlua.d88](disk-overview.md#tlua-d88):`BIN/TLUA` |
| `TLUCID` | Tiny Lucid（時系列ストリーム・fby・asa／upon／wvr）（[個別文書](programs/tlucid.md)） | [tlucid.d88](disk-overview.md#tlucid-d88):`TLUCID` |
| `TMAKE` | Tiny Make（依存関係による再ビルド）（[個別文書](programs/tmake.md)） | [cc2.d88](disk-overview.md#cc2-d88):`BIN/TMAKE`、[cdev.d88](disk-overview.md#cdev-d88):`TMAKE` |
| `TOUCH` | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/TOUCH`、[root.d88](disk-overview.md#root-d88):`BIN/TOUCH`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/TOUCH` |
| `TOZ` | Tiny Oz（データフロー変数・thread・ポート／ストリーム）（[個別文書](programs/toz.md)） | [toz.d88](disk-overview.md#toz-d88):`TOZ` |
| `TPASCAL` | Tiny古典言語（[個別文書](programs/tclas.md)） | [tclas.d88](disk-overview.md#tclas-d88):`TPASCAL` |
| `TPERL` | Tiny Perl（正規表現・モジュール機構付き）（[個別文書](programs/tperl.md)） | [tperl.d88](disk-overview.md#tperl-d88):`BIN/TPERL` |
| `TPJS` | Tiny PocketJS（関数・配列・console.log）（[個別文書](programs/tpjs.md)） | [tpjs.d88](disk-overview.md#tpjs-d88):`TPJS` |
| `TPROLOG` | Tiny Prolog（単一化・バックトラッキング・カット）（[個別文書](programs/tprolog.md)） | [tprolog.d88](disk-overview.md#tprolog-d88):`BIN/TPROLOG` |
| `TPYTHON` | Tiny Python（関数・リスト・インデントブロック）（[個別文書](programs/tpython.md)） | [tpython.d88](disk-overview.md#tpython-d88):`TPYTHON` |
| `TRUE` | UNIX 定番の外部コマンド（[個別文書](programs/touch.md)） | [casl.d88](disk-overview.md#casl-d88):`TRUE`、[cdev.d88](disk-overview.md#cdev-d88):`TRUE`、[root.d88](disk-overview.md#root-d88):`BIN/TRUE`、[tash.d88](disk-overview.md#tash-d88):`BIN/TRUE`、[tclas.d88](disk-overview.md#tclas-d88):`TRUE`、[terl.d88](disk-overview.md#terl-d88):`TRUE`、[tforth.d88](disk-overview.md#tforth-d88):`TRUE`、[tgo.d88](disk-overview.md#tgo-d88):`TRUE`、[thsp.d88](disk-overview.md#thsp-d88):`TRUE`、[tiad.d88](disk-overview.md#tiad-d88):`TRUE`、[tjulia.d88](disk-overview.md#tjulia-d88):`BIN/TRUE`、[tlua.d88](disk-overview.md#tlua-d88):`BIN/TRUE`、[tlucid.d88](disk-overview.md#tlucid-d88):`TRUE`、[toz.d88](disk-overview.md#toz-d88):`TRUE`、[tpjs.d88](disk-overview.md#tpjs-d88):`TRUE`、[tprolog.d88](disk-overview.md#tprolog-d88):`BIN/TRUE`、[tpython.d88](disk-overview.md#tpython-d88):`TRUE`、[trust.d88](disk-overview.md#trust-d88):`TRUE` |
| `TRUST` | Tiny Rust（所有権・借用・match・Option／Result）（[個別文書](programs/trust.md)） | [trust.d88](disk-overview.md#trust-d88):`TRUST` |
| `TSCM` | 単体版 Tiny Scheme（[個別文書](programs/tscm.md)） | [calc.d88](disk-overview.md#calc-d88):`TSCM`、[root.d88](disk-overview.md#root-d88):`BIN/TSCM`、[shell.d88](disk-overview.md#shell-d88):`BIN/TSCM`、[tools.d88](disk-overview.md#tools-d88):`BIN/TSCM`、[uni.d88](disk-overview.md#uni-d88):`BIN/TSCM`、[uni2.d88](disk-overview.md#uni2-d88):`BIN/TSCM` |
| `TSCMSH` | 拡張シェル（TSCMSH＋.SHBODY）（[個別文書](programs/tscmsh.md)） | [root.d88](disk-overview.md#root-d88):`BIN/TSCMSH`、[shell.d88](disk-overview.md#shell-d88):`BIN/TSCMSH`、[uni.d88](disk-overview.md#uni-d88):`BIN/TSCMSH` |
| `TSHELL` | TISH（小さいシェル）の旧ファイル名 | [fd.d88](disk-overview.md#fd-d88):`BIN/TSHELL` |
| `TUPL` | Tiny Update Propagation Language（スロット伝播、旧TIAD）（[個別文書](programs/tupl.md)） | [tiad.d88](disk-overview.md#tiad-d88):`TUPL` |
| `TVI` | 小さい vi 風スクリーンエディタ（[個別文書](programs/tvi.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/TVI`、[root.d88](disk-overview.md#root-d88):`BIN/TVI`、[shell.d88](disk-overview.md#shell-d88):`BIN/TVI`、[tos.d88](disk-overview.md#tos-d88):`TVI`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/TVI` |
| `USE` | ドライバの組み込み／切り離し（[個別文書](programs/use.md)） | [ddmap.d88](disk-overview.md#ddmap-d88):`USE`、[smallc.d88](disk-overview.md#smallc-d88):`USE`、[tools.d88](disk-overview.md#tools-d88):`BIN/USE`、[tos.d88](disk-overview.md#tos-d88):`USE` |
| `USELOOP` | ループデバイス LO0: の束縛（[個別文書](programs/useloop.md)） | [ddmap.d88](disk-overview.md#ddmap-d88):`USELOOP`、[root.d88](disk-overview.md#root-d88):`BIN/USELOOP` |
| `VSHOOT` | 縦スクロールシューティング（原作第21話、GGDRV＋SEDRV消費者、2本目の展示ゲーム）（[個別文書](programs/vshoot.md)） | [fd.d88](disk-overview.md#fd-d88):`BIN/VSHOOT` |
| `WAVTAPE` | テープ音声と WAV の往復（/DEV/AUX）（[個別文書](programs/wavtape.md)） | [uni2.d88](disk-overview.md#uni2-d88):`BIN/WAVTAPE` |
| `WC` | 行数・文字数・バイト数カウント（[個別文書](programs/wc.md)） | [root.d88](disk-overview.md#root-d88):`BIN/WC` |
| `WICS` | 整数インタープリタ互換サブセット（原作第14話）（[個別文書](programs/wics.md)） | [uni3.d88](disk-overview.md#uni3-d88):`BIN/WICS` |
| `WICSC` | WICSコンパイラ互換サブセット（原作第14話）（[個別文書](programs/wicsc.md)） | [uni3.d88](disk-overview.md#uni3-d88):`BIN/WICSC` |
| `WIDTH` | テキスト桁数の切替（40／80）（[個別文書](programs/width.md)） | [root.d88](disk-overview.md#root-d88):`BIN/WIDTH`、[uni3.d88](disk-overview.md#uni3-d88):`BIN/WIDTH` |
| `YAHBC` | TinyBASIC コンパイラ（スクリプト形） | [tinybasic.d88](disk-overview.md#tinybasic-d88):`YAHBC` |
| `YAHBI` | Hu-BASIC 互換インタープリタ（[個別文書](programs/yahbi.md)） | [uni2.d88](disk-overview.md#uni2-d88):`BIN/YAHBI`、[yahbi.d88](disk-overview.md#yahbi-d88):`YAHBI` |

## 起動・システム要素／ライブラリ／共有モジュール（149 件）

| 要素 | 説明 | 収録盤：パス |
|---|---|---|
| `.CFAUOVL` | CFIO の /DEV/AUX 音声ストリーム・オーバーレイ | [fd.d88](disk-overview.md#fd-d88):`SHARE/.CFAUOVL`、[tools.d88](disk-overview.md#tools-d88):`SHARE/.CFAUOVL`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.CFAUOVL` |
| `.CFDDOVL` | CFIO の dd: ストリーム・オーバーレイ | [ddmap.d88](disk-overview.md#ddmap-d88):`.CFDDOVL`、[pagebin.d88](disk-overview.md#pagebin-d88):`.CFDDOVL`、[pagebin.d88](disk-overview.md#pagebin-d88):`SHARE/.CFDDOVL`、[root.d88](disk-overview.md#root-d88):`SHARE/.CFDDOVL`、[tools.d88](disk-overview.md#tools-d88):`SHARE/.CFDDOVL` |
| `.CFHDOVL` | CFIO の HD 系ストリーム・オーバーレイ | [ddmap.d88](disk-overview.md#ddmap-d88):`.CFHDOVL`、[tools.d88](disk-overview.md#tools-d88):`SHARE/.CFHDOVL` |
| `.CFIO` | 共通ファイル入出力モジュール | [calc.d88](disk-overview.md#calc-d88):`.CFIO`、[casl.d88](disk-overview.md#casl-d88):`.CFIO`、[cc.d88](disk-overview.md#cc-d88):`SHARE/.CFIO`、[cc2.d88](disk-overview.md#cc2-d88):`SHARE/.CFIO`、[cc3.d88](disk-overview.md#cc3-d88):`SHARE/.CFIO`、[cdev.d88](disk-overview.md#cdev-d88):`.CFIO`、[ddmap.d88](disk-overview.md#ddmap-d88):`.CFIO`、[man.d88](disk-overview.md#man-d88):`SHARE/.CFIO`、[man2.d88](disk-overview.md#man2-d88):`SHARE/.CFIO`、[man3.d88](disk-overview.md#man3-d88):`SHARE/.CFIO`、[man4.d88](disk-overview.md#man4-d88):`SHARE/.CFIO`、[pagebin.d88](disk-overview.md#pagebin-d88):`.CFIO`、[pagebin.d88](disk-overview.md#pagebin-d88):`SHARE/.CFIO`、[root.d88](disk-overview.md#root-d88):`SHARE/.CFIO`、[shell.d88](disk-overview.md#shell-d88):`SHARE/.CFIO`、[smallc.d88](disk-overview.md#smallc-d88):`.CFIO`、[tash.d88](disk-overview.md#tash-d88):`.CFIO`、[tclas.d88](disk-overview.md#tclas-d88):`.CFIO`、[terl.d88](disk-overview.md#terl-d88):`.CFIO`、[tforth.d88](disk-overview.md#tforth-d88):`.CFIO`、[tgo.d88](disk-overview.md#tgo-d88):`.CFIO`、[thsp.d88](disk-overview.md#thsp-d88):`.CFIO`、[tiad.d88](disk-overview.md#tiad-d88):`.CFIO`、[tinybasic.d88](disk-overview.md#tinybasic-d88):`.CFIO`、[tjulia.d88](disk-overview.md#tjulia-d88):`.CFIO`、[tlua.d88](disk-overview.md#tlua-d88):`.CFIO`、[tlucid.d88](disk-overview.md#tlucid-d88):`.CFIO`、[tools.d88](disk-overview.md#tools-d88):`SHARE/.CFIO`、[toz.d88](disk-overview.md#toz-d88):`.CFIO`、[tperl.d88](disk-overview.md#tperl-d88):`.CFIO`、[tpjs.d88](disk-overview.md#tpjs-d88):`.CFIO`、[tprolog.d88](disk-overview.md#tprolog-d88):`.CFIO`、[tpython.d88](disk-overview.md#tpython-d88):`.CFIO`、[trust.d88](disk-overview.md#trust-d88):`.CFIO`、[uni.d88](disk-overview.md#uni-d88):`SHARE/.CFIO`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.CFIO`、[uni3.d88](disk-overview.md#uni3-d88):`SHARE/.CFIO` |
| `.CFLOOVL` | CFIO の LO0: ループデバイス・オーバーレイ | [ddmap.d88](disk-overview.md#ddmap-d88):`.CFLOOVL`、[fd.d88](disk-overview.md#fd-d88):`SHARE/.CFLOOVL`、[tools.d88](disk-overview.md#tools-d88):`SHARE/.CFLOOVL` |
| `.CFPIOVL` | CFIO の /DEV/PIPE 名前付きパイプ・オーバーレイ | [ddmap.d88](disk-overview.md#ddmap-d88):`.CFPIOVL`、[fd.d88](disk-overview.md#fd-d88):`SHARE/.CFPIOVL`、[tools.d88](disk-overview.md#tools-d88):`SHARE/.CFPIOVL`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.CFPIOVL` |
| `.CFPTOVL` | CFIO の /DEV/PTY 擬似端末オーバーレイ | [ddmap.d88](disk-overview.md#ddmap-d88):`.CFPTOVL`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.CFPTOVL` |
| `.CFSEOVL` | CFIO の /DEV/SE シリアル・オーバーレイ | [ddmap.d88](disk-overview.md#ddmap-d88):`.CFSEOVL`、[fd.d88](disk-overview.md#fd-d88):`SHARE/.CFSEOVL`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.CFSEOVL` |
| `.CFT1OVL` | CFIO のテープ系ストリーム・オーバーレイ | [fd.d88](disk-overview.md#fd-d88):`SHARE/.CFT1OVL`、[tools.d88](disk-overview.md#tools-d88):`SHARE/.CFT1OVL` |
| `.CPMMOD` | CP/M 外来形式モジュール | [fd.d88](disk-overview.md#fd-d88):`.CPMMOD`、[shell.d88](disk-overview.md#shell-d88):`.CPMMOD`、[uni3.d88](disk-overview.md#uni3-d88):`.CPMMOD` |
| `.DBGOVL` | デバッグスタブ対話部オーバーレイ | [calc.d88](disk-overview.md#calc-d88):`.DBGOVL`、[casl.d88](disk-overview.md#casl-d88):`.DBGOVL`、[cc2.d88](disk-overview.md#cc2-d88):`.DBGOVL`、[cc3.d88](disk-overview.md#cc3-d88):`.DBGOVL`、[cdev.d88](disk-overview.md#cdev-d88):`.DBGOVL`、[ddmap.d88](disk-overview.md#ddmap-d88):`.DBGOVL`、[disasm.d88](disk-overview.md#disasm-d88):`.DBGOVL`、[edas.d88](disk-overview.md#edas-d88):`.DBGOVL`、[ep56.d88](disk-overview.md#ep56-d88):`.DBGOVL`、[fd.d88](disk-overview.md#fd-d88):`.DBGOVL`、[mced.d88](disk-overview.md#mced-d88):`.DBGOVL`、[mdv.d88](disk-overview.md#mdv-d88):`.DBGOVL`、[pagebin.d88](disk-overview.md#pagebin-d88):`.DBGOVL`、[prt.d88](disk-overview.md#prt-d88):`.DBGOVL`、[rdbg.d88](disk-overview.md#rdbg-d88):`.DBGOVL`、[root.d88](disk-overview.md#root-d88):`SHARE/.DBGOVL`、[shell.d88](disk-overview.md#shell-d88):`.DBGOVL`、[smallc.d88](disk-overview.md#smallc-d88):`.DBGOVL`、[tash.d88](disk-overview.md#tash-d88):`.DBGOVL`、[tclas.d88](disk-overview.md#tclas-d88):`.DBGOVL`、[terl.d88](disk-overview.md#terl-d88):`.DBGOVL`、[tforth.d88](disk-overview.md#tforth-d88):`.DBGOVL`、[tgo.d88](disk-overview.md#tgo-d88):`.DBGOVL`、[thsp.d88](disk-overview.md#thsp-d88):`.DBGOVL`、[tiad.d88](disk-overview.md#tiad-d88):`.DBGOVL`、[tinybasic.d88](disk-overview.md#tinybasic-d88):`.DBGOVL`、[tjulia.d88](disk-overview.md#tjulia-d88):`.DBGOVL`、[tlua.d88](disk-overview.md#tlua-d88):`.DBGOVL`、[tlucid.d88](disk-overview.md#tlucid-d88):`.DBGOVL`、[toz.d88](disk-overview.md#toz-d88):`.DBGOVL`、[tperl.d88](disk-overview.md#tperl-d88):`.DBGOVL`、[tpjs.d88](disk-overview.md#tpjs-d88):`.DBGOVL`、[tprolog.d88](disk-overview.md#tprolog-d88):`.DBGOVL`、[tpython.d88](disk-overview.md#tpython-d88):`.DBGOVL`、[trust.d88](disk-overview.md#trust-d88):`.DBGOVL`、[uni.d88](disk-overview.md#uni-d88):`.DBGOVL`、[uni2.d88](disk-overview.md#uni2-d88):`.DBGOVL`、[uni3.d88](disk-overview.md#uni3-d88):`.DBGOVL`、[yahbi.d88](disk-overview.md#yahbi-d88):`.DBGOVL` |
| `.EDIS` | EDAS 内蔵逆アセンブラ・モジュール | [edas.d88](disk-overview.md#edas-d88):`.EDIS`、[uni3.d88](disk-overview.md#uni3-d88):`SHARE/.EDIS` |
| `.EPOOL` | EMM プールドライバ（名前参照サービス含む） | [calc.d88](disk-overview.md#calc-d88):`.EPOOL`、[casl.d88](disk-overview.md#casl-d88):`.EPOOL`、[cc2.d88](disk-overview.md#cc2-d88):`.EPOOL`、[cdev.d88](disk-overview.md#cdev-d88):`.EPOOL`、[ddmap.d88](disk-overview.md#ddmap-d88):`.EPOOL`、[fd.d88](disk-overview.md#fd-d88):`.EPOOL`、[mdv.d88](disk-overview.md#mdv-d88):`.EPOOL`、[pagebin.d88](disk-overview.md#pagebin-d88):`.EPOOL`、[root.d88](disk-overview.md#root-d88):`SHARE/.EPOOL`、[shell.d88](disk-overview.md#shell-d88):`.EPOOL`、[smallc.d88](disk-overview.md#smallc-d88):`.EPOOL`、[tash.d88](disk-overview.md#tash-d88):`.EPOOL`、[tclas.d88](disk-overview.md#tclas-d88):`.EPOOL`、[terl.d88](disk-overview.md#terl-d88):`.EPOOL`、[tforth.d88](disk-overview.md#tforth-d88):`.EPOOL`、[tgo.d88](disk-overview.md#tgo-d88):`.EPOOL`、[thsp.d88](disk-overview.md#thsp-d88):`.EPOOL`、[tiad.d88](disk-overview.md#tiad-d88):`.EPOOL`、[tinybasic.d88](disk-overview.md#tinybasic-d88):`.EPOOL`、[tjulia.d88](disk-overview.md#tjulia-d88):`.EPOOL`、[tlua.d88](disk-overview.md#tlua-d88):`.EPOOL`、[tlucid.d88](disk-overview.md#tlucid-d88):`.EPOOL`、[tos.d88](disk-overview.md#tos-d88):`.EPOOL`、[toz.d88](disk-overview.md#toz-d88):`.EPOOL`、[tperl.d88](disk-overview.md#tperl-d88):`.EPOOL`、[tpjs.d88](disk-overview.md#tpjs-d88):`.EPOOL`、[tprolog.d88](disk-overview.md#tprolog-d88):`.EPOOL`、[tpython.d88](disk-overview.md#tpython-d88):`.EPOOL`、[trust.d88](disk-overview.md#trust-d88):`.EPOOL`、[uni.d88](disk-overview.md#uni-d88):`.EPOOL`、[uni2.d88](disk-overview.md#uni2-d88):`.EPOOL`、[uni3.d88](disk-overview.md#uni3-d88):`.EPOOL` |
| `.EXCALC` | CALC 拡張オーバーレイ（[個別文書](programs/excalc.md)） | [calc.d88](disk-overview.md#calc-d88):`.EXCALC`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.EXCALC` |
| `.EXCLAY` | CALC 列幅・書式レイアウト・モジュール | [calc.d88](disk-overview.md#calc-d88):`.EXCLAY` |
| `.EXCSFX` | CALC 副作用系特殊形式モジュール | [calc.d88](disk-overview.md#calc-d88):`.EXCSFX`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.EXCSFX` |
| `.FATMOD` | DOS-FAT16 外来形式主モジュール | [fd.d88](disk-overview.md#fd-d88):`.FATMOD`、[shell.d88](disk-overview.md#shell-d88):`.FATMOD`、[uni3.d88](disk-overview.md#uni3-d88):`.FATMOD` |
| `.FATUTL` | DOS-FAT16 ユーティリティ・オーバーレイ | [fd.d88](disk-overview.md#fd-d88):`.FATUTL`、[shell.d88](disk-overview.md#shell-d88):`.FATUTL`、[uni3.d88](disk-overview.md#uni3-d88):`.FATUTL` |
| `.FS1MOD` | FS1 主モジュール | [fd.d88](disk-overview.md#fd-d88):`.FS1MOD`、[root.d88](disk-overview.md#root-d88):`SHARE/.FS1MOD`、[shell.d88](disk-overview.md#shell-d88):`.FS1MOD`、[tos.d88](disk-overview.md#tos-d88):`.FS1MOD`、[uni2.d88](disk-overview.md#uni2-d88):`.FS1MOD`、[uni3.d88](disk-overview.md#uni3-d88):`.FS1MOD` |
| `.FS1UTL` | FS1 ユーティリティ・モジュール | [fd.d88](disk-overview.md#fd-d88):`.FS1UTL`、[tos.d88](disk-overview.md#tos-d88):`.FS1UTL`、[uni3.d88](disk-overview.md#uni3-d88):`.FS1UTL` |
| `.FS1WRT` | FS1 書込みモジュール | [fd.d88](disk-overview.md#fd-d88):`.FS1WRT`、[root.d88](disk-overview.md#root-d88):`SHARE/.FS1WRT`、[shell.d88](disk-overview.md#shell-d88):`.FS1WRT`、[tos.d88](disk-overview.md#tos-d88):`.FS1WRT`、[uni3.d88](disk-overview.md#uni3-d88):`.FS1WRT` |
| `.FS2MOD` | FS2 主モジュール | [casl.d88](disk-overview.md#casl-d88):`.FS2MOD`、[cc.d88](disk-overview.md#cc-d88):`.FS2MOD`、[cc2.d88](disk-overview.md#cc2-d88):`.FS2MOD`、[cc3.d88](disk-overview.md#cc3-d88):`.FS2MOD`、[cdev.d88](disk-overview.md#cdev-d88):`.FS2MOD`、[ddmap.d88](disk-overview.md#ddmap-d88):`.FS2MOD`、[fd.d88](disk-overview.md#fd-d88):`.FS2MOD`、[man.d88](disk-overview.md#man-d88):`.FS2MOD`、[man2.d88](disk-overview.md#man2-d88):`.FS2MOD`、[man3.d88](disk-overview.md#man3-d88):`.FS2MOD`、[man4.d88](disk-overview.md#man4-d88):`.FS2MOD`、[pagebin.d88](disk-overview.md#pagebin-d88):`.FS2MOD`、[root.d88](disk-overview.md#root-d88):`SHARE/.FS2MOD`、[shell.d88](disk-overview.md#shell-d88):`.FS2MOD`、[tash.d88](disk-overview.md#tash-d88):`.FS2MOD`、[tclas.d88](disk-overview.md#tclas-d88):`.FS2MOD`、[terl.d88](disk-overview.md#terl-d88):`.FS2MOD`、[tforth.d88](disk-overview.md#tforth-d88):`.FS2MOD`、[tgo.d88](disk-overview.md#tgo-d88):`.FS2MOD`、[thsp.d88](disk-overview.md#thsp-d88):`.FS2MOD`、[tiad.d88](disk-overview.md#tiad-d88):`.FS2MOD`、[tjulia.d88](disk-overview.md#tjulia-d88):`.FS2MOD`、[tlua.d88](disk-overview.md#tlua-d88):`.FS2MOD`、[tlucid.d88](disk-overview.md#tlucid-d88):`.FS2MOD`、[tools.d88](disk-overview.md#tools-d88):`.FS2MOD`、[tos.d88](disk-overview.md#tos-d88):`.FS2MOD`、[toz.d88](disk-overview.md#toz-d88):`.FS2MOD`、[tperl.d88](disk-overview.md#tperl-d88):`.FS2MOD`、[tpjs.d88](disk-overview.md#tpjs-d88):`.FS2MOD`、[tprolog.d88](disk-overview.md#tprolog-d88):`.FS2MOD`、[tpython.d88](disk-overview.md#tpython-d88):`.FS2MOD`、[trust.d88](disk-overview.md#trust-d88):`.FS2MOD`、[uni.d88](disk-overview.md#uni-d88):`.FS2MOD`、[uni2.d88](disk-overview.md#uni2-d88):`.FS2MOD`、[uni3.d88](disk-overview.md#uni3-d88):`.FS2MOD` |
| `.FS2UTL` | FS2 ユーティリティ・オーバーレイ | [casl.d88](disk-overview.md#casl-d88):`.FS2UTL`、[cc2.d88](disk-overview.md#cc2-d88):`.FS2UTL`、[cc3.d88](disk-overview.md#cc3-d88):`.FS2UTL`、[cdev.d88](disk-overview.md#cdev-d88):`.FS2UTL`、[ddmap.d88](disk-overview.md#ddmap-d88):`.FS2UTL`、[fd.d88](disk-overview.md#fd-d88):`.FS2UTL`、[pagebin.d88](disk-overview.md#pagebin-d88):`.FS2UTL`、[root.d88](disk-overview.md#root-d88):`SHARE/.FS2UTL`、[shell.d88](disk-overview.md#shell-d88):`.FS2UTL`、[tash.d88](disk-overview.md#tash-d88):`.FS2UTL`、[tclas.d88](disk-overview.md#tclas-d88):`.FS2UTL`、[terl.d88](disk-overview.md#terl-d88):`.FS2UTL`、[tforth.d88](disk-overview.md#tforth-d88):`.FS2UTL`、[tgo.d88](disk-overview.md#tgo-d88):`.FS2UTL`、[thsp.d88](disk-overview.md#thsp-d88):`.FS2UTL`、[tiad.d88](disk-overview.md#tiad-d88):`.FS2UTL`、[tjulia.d88](disk-overview.md#tjulia-d88):`.FS2UTL`、[tlua.d88](disk-overview.md#tlua-d88):`.FS2UTL`、[tlucid.d88](disk-overview.md#tlucid-d88):`.FS2UTL`、[tools.d88](disk-overview.md#tools-d88):`.FS2UTL`、[tos.d88](disk-overview.md#tos-d88):`.FS2UTL`、[toz.d88](disk-overview.md#toz-d88):`.FS2UTL`、[tperl.d88](disk-overview.md#tperl-d88):`.FS2UTL`、[tpjs.d88](disk-overview.md#tpjs-d88):`.FS2UTL`、[tprolog.d88](disk-overview.md#tprolog-d88):`.FS2UTL`、[tpython.d88](disk-overview.md#tpython-d88):`.FS2UTL`、[trust.d88](disk-overview.md#trust-d88):`.FS2UTL`、[uni.d88](disk-overview.md#uni-d88):`.FS2UTL`、[uni2.d88](disk-overview.md#uni2-d88):`.FS2UTL`、[uni3.d88](disk-overview.md#uni3-d88):`.FS2UTL` |
| `.FS2WRT` | システム用モジュール（ドット名） | [casl.d88](disk-overview.md#casl-d88):`.FS2WRT`、[cc.d88](disk-overview.md#cc-d88):`.FS2WRT`、[cc2.d88](disk-overview.md#cc2-d88):`.FS2WRT`、[cc3.d88](disk-overview.md#cc3-d88):`.FS2WRT`、[cdev.d88](disk-overview.md#cdev-d88):`.FS2WRT`、[ddmap.d88](disk-overview.md#ddmap-d88):`.FS2WRT`、[fd.d88](disk-overview.md#fd-d88):`.FS2WRT`、[man.d88](disk-overview.md#man-d88):`.FS2WRT`、[man2.d88](disk-overview.md#man2-d88):`.FS2WRT`、[man3.d88](disk-overview.md#man3-d88):`.FS2WRT`、[man4.d88](disk-overview.md#man4-d88):`.FS2WRT`、[pagebin.d88](disk-overview.md#pagebin-d88):`.FS2WRT`、[root.d88](disk-overview.md#root-d88):`SHARE/.FS2WRT`、[shell.d88](disk-overview.md#shell-d88):`.FS2WRT`、[tash.d88](disk-overview.md#tash-d88):`.FS2WRT`、[tclas.d88](disk-overview.md#tclas-d88):`.FS2WRT`、[terl.d88](disk-overview.md#terl-d88):`.FS2WRT`、[tforth.d88](disk-overview.md#tforth-d88):`.FS2WRT`、[tgo.d88](disk-overview.md#tgo-d88):`.FS2WRT`、[thsp.d88](disk-overview.md#thsp-d88):`.FS2WRT`、[tiad.d88](disk-overview.md#tiad-d88):`.FS2WRT`、[tjulia.d88](disk-overview.md#tjulia-d88):`.FS2WRT`、[tlua.d88](disk-overview.md#tlua-d88):`.FS2WRT`、[tlucid.d88](disk-overview.md#tlucid-d88):`.FS2WRT`、[tools.d88](disk-overview.md#tools-d88):`.FS2WRT`、[tos.d88](disk-overview.md#tos-d88):`.FS2WRT`、[toz.d88](disk-overview.md#toz-d88):`.FS2WRT`、[tperl.d88](disk-overview.md#tperl-d88):`.FS2WRT`、[tpjs.d88](disk-overview.md#tpjs-d88):`.FS2WRT`、[tprolog.d88](disk-overview.md#tprolog-d88):`.FS2WRT`、[tpython.d88](disk-overview.md#tpython-d88):`.FS2WRT`、[trust.d88](disk-overview.md#trust-d88):`.FS2WRT`、[uni.d88](disk-overview.md#uni-d88):`.FS2WRT`、[uni2.d88](disk-overview.md#uni2-d88):`.FS2WRT`、[uni3.d88](disk-overview.md#uni3-d88):`.FS2WRT` |
| `.FSMVEN` | FSMOD ベニア（外来形式モジュールの遅延ロード基盤） | [casl.d88](disk-overview.md#casl-d88):`.FSMVEN`、[cc.d88](disk-overview.md#cc-d88):`.FSMVEN`、[cc2.d88](disk-overview.md#cc2-d88):`.FSMVEN`、[cc3.d88](disk-overview.md#cc3-d88):`.FSMVEN`、[cdev.d88](disk-overview.md#cdev-d88):`.FSMVEN`、[ddmap.d88](disk-overview.md#ddmap-d88):`.FSMVEN`、[fd.d88](disk-overview.md#fd-d88):`.FSMVEN`、[pagebin.d88](disk-overview.md#pagebin-d88):`.FSMVEN`、[root.d88](disk-overview.md#root-d88):`SHARE/.FSMVEN`、[shell.d88](disk-overview.md#shell-d88):`.FSMVEN`、[tash.d88](disk-overview.md#tash-d88):`.FSMVEN`、[tclas.d88](disk-overview.md#tclas-d88):`.FSMVEN`、[terl.d88](disk-overview.md#terl-d88):`.FSMVEN`、[tforth.d88](disk-overview.md#tforth-d88):`.FSMVEN`、[tgo.d88](disk-overview.md#tgo-d88):`.FSMVEN`、[thsp.d88](disk-overview.md#thsp-d88):`.FSMVEN`、[tiad.d88](disk-overview.md#tiad-d88):`.FSMVEN`、[tjulia.d88](disk-overview.md#tjulia-d88):`.FSMVEN`、[tlua.d88](disk-overview.md#tlua-d88):`.FSMVEN`、[tlucid.d88](disk-overview.md#tlucid-d88):`.FSMVEN`、[tools.d88](disk-overview.md#tools-d88):`.FSMVEN`、[tos.d88](disk-overview.md#tos-d88):`.FSMVEN`、[toz.d88](disk-overview.md#toz-d88):`.FSMVEN`、[tperl.d88](disk-overview.md#tperl-d88):`.FSMVEN`、[tpjs.d88](disk-overview.md#tpjs-d88):`.FSMVEN`、[tprolog.d88](disk-overview.md#tprolog-d88):`.FSMVEN`、[tpython.d88](disk-overview.md#tpython-d88):`.FSMVEN`、[trust.d88](disk-overview.md#trust-d88):`.FSMVEN`、[uni.d88](disk-overview.md#uni-d88):`.FSMVEN`、[uni2.d88](disk-overview.md#uni2-d88):`.FSMVEN`、[uni3.d88](disk-overview.md#uni3-d88):`.FSMVEN` |
| `.GFXDRV` | フォント・グラフィック・テキストディスプレイドライバと実証（[個別文書](programs/gfxdrv.md)） | [ddmap.d88](disk-overview.md#ddmap-d88):`.GFXDRV` |
| `.GTLEDIT` | 行内編集エンジン | [calc.d88](disk-overview.md#calc-d88):`.GTLEDIT`、[casl.d88](disk-overview.md#casl-d88):`.GTLEDIT`、[cc.d88](disk-overview.md#cc-d88):`.GTLEDIT`、[cc2.d88](disk-overview.md#cc2-d88):`.GTLEDIT`、[cc3.d88](disk-overview.md#cc3-d88):`.GTLEDIT`、[cdev.d88](disk-overview.md#cdev-d88):`.GTLEDIT`、[ddmap.d88](disk-overview.md#ddmap-d88):`.GTLEDIT`、[disasm.d88](disk-overview.md#disasm-d88):`.GTLEDIT`、[edas.d88](disk-overview.md#edas-d88):`.GTLEDIT`、[ep56.d88](disk-overview.md#ep56-d88):`.GTLEDIT`、[fd.d88](disk-overview.md#fd-d88):`.GTLEDIT`、[mced.d88](disk-overview.md#mced-d88):`.GTLEDIT`、[mdv.d88](disk-overview.md#mdv-d88):`.GTLEDIT`、[pagebin.d88](disk-overview.md#pagebin-d88):`.GTLEDIT`、[prt.d88](disk-overview.md#prt-d88):`.GTLEDIT`、[rdbg.d88](disk-overview.md#rdbg-d88):`.GTLEDIT`、[root.d88](disk-overview.md#root-d88):`SHARE/.GTLEDIT`、[shell.d88](disk-overview.md#shell-d88):`.GTLEDIT`、[smallc.d88](disk-overview.md#smallc-d88):`.GTLEDIT`、[tash.d88](disk-overview.md#tash-d88):`.GTLEDIT`、[tclas.d88](disk-overview.md#tclas-d88):`.GTLEDIT`、[terl.d88](disk-overview.md#terl-d88):`.GTLEDIT`、[tforth.d88](disk-overview.md#tforth-d88):`.GTLEDIT`、[tgo.d88](disk-overview.md#tgo-d88):`.GTLEDIT`、[thsp.d88](disk-overview.md#thsp-d88):`.GTLEDIT`、[tiad.d88](disk-overview.md#tiad-d88):`.GTLEDIT`、[tinybasic.d88](disk-overview.md#tinybasic-d88):`.GTLEDIT`、[tjulia.d88](disk-overview.md#tjulia-d88):`.GTLEDIT`、[tlua.d88](disk-overview.md#tlua-d88):`.GTLEDIT`、[tlucid.d88](disk-overview.md#tlucid-d88):`.GTLEDIT`、[toz.d88](disk-overview.md#toz-d88):`.GTLEDIT`、[tperl.d88](disk-overview.md#tperl-d88):`.GTLEDIT`、[tpjs.d88](disk-overview.md#tpjs-d88):`.GTLEDIT`、[tprolog.d88](disk-overview.md#tprolog-d88):`.GTLEDIT`、[tpython.d88](disk-overview.md#tpython-d88):`.GTLEDIT`、[trust.d88](disk-overview.md#trust-d88):`.GTLEDIT`、[uni.d88](disk-overview.md#uni-d88):`.GTLEDIT`、[uni2.d88](disk-overview.md#uni2-d88):`.GTLEDIT`、[uni3.d88](disk-overview.md#uni3-d88):`.GTLEDIT`、[yahbi.d88](disk-overview.md#yahbi-d88):`.GTLEDIT` |
| `.HISTMOD` | コマンドライン履歴モジュール | [calc.d88](disk-overview.md#calc-d88):`.HISTMOD`、[casl.d88](disk-overview.md#casl-d88):`.HISTMOD`、[cc2.d88](disk-overview.md#cc2-d88):`.HISTMOD`、[cc3.d88](disk-overview.md#cc3-d88):`.HISTMOD`、[cdev.d88](disk-overview.md#cdev-d88):`.HISTMOD`、[ddmap.d88](disk-overview.md#ddmap-d88):`.HISTMOD`、[mdv.d88](disk-overview.md#mdv-d88):`.HISTMOD`、[pagebin.d88](disk-overview.md#pagebin-d88):`.HISTMOD`、[root.d88](disk-overview.md#root-d88):`SHARE/.HISTMOD`、[shell.d88](disk-overview.md#shell-d88):`.HISTMOD`、[smallc.d88](disk-overview.md#smallc-d88):`.HISTMOD`、[tash.d88](disk-overview.md#tash-d88):`.HISTMOD`、[tclas.d88](disk-overview.md#tclas-d88):`.HISTMOD`、[terl.d88](disk-overview.md#terl-d88):`.HISTMOD`、[tforth.d88](disk-overview.md#tforth-d88):`.HISTMOD`、[tgo.d88](disk-overview.md#tgo-d88):`.HISTMOD`、[thsp.d88](disk-overview.md#thsp-d88):`.HISTMOD`、[tiad.d88](disk-overview.md#tiad-d88):`.HISTMOD`、[tinybasic.d88](disk-overview.md#tinybasic-d88):`.HISTMOD`、[tjulia.d88](disk-overview.md#tjulia-d88):`.HISTMOD`、[tlua.d88](disk-overview.md#tlua-d88):`.HISTMOD`、[tlucid.d88](disk-overview.md#tlucid-d88):`.HISTMOD`、[tos.d88](disk-overview.md#tos-d88):`.HISTMOD`、[toz.d88](disk-overview.md#toz-d88):`.HISTMOD`、[tperl.d88](disk-overview.md#tperl-d88):`.HISTMOD`、[tpjs.d88](disk-overview.md#tpjs-d88):`.HISTMOD`、[tprolog.d88](disk-overview.md#tprolog-d88):`.HISTMOD`、[tpython.d88](disk-overview.md#tpython-d88):`.HISTMOD`、[trust.d88](disk-overview.md#trust-d88):`.HISTMOD`、[uni.d88](disk-overview.md#uni-d88):`.HISTMOD`、[uni2.d88](disk-overview.md#uni2-d88):`.HISTMOD`、[uni3.d88](disk-overview.md#uni3-d88):`.HISTMOD` |
| `.INIT` | 外部 init（起動スクリプト INITRC の実行と初期シェル選択） | [ddmap.d88](disk-overview.md#ddmap-d88):`.INIT`、[fd.d88](disk-overview.md#fd-d88):`.INIT`、[pagebin.d88](disk-overview.md#pagebin-d88):`.INIT`、[root.d88](disk-overview.md#root-d88):`SHARE/.INIT`、[shell.d88](disk-overview.md#shell-d88):`.INIT`、[uni.d88](disk-overview.md#uni-d88):`.INIT` |
| `.KJDICT` | SKK かな漢字変換辞書 | [mdv.d88](disk-overview.md#mdv-d88):`.KJDICT`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.KJDICT` |
| `.KJOVL` | KSCED 漢字表示・SKK 変換オーバーレイ | [mdv.d88](disk-overview.md#mdv-d88):`.KJOVL`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.KJOVL` |
| `.MDVOVL` | MDV 漢字描画オーバーレイ | [mdv.d88](disk-overview.md#mdv-d88):`.MDVOVL`、[uni.d88](disk-overview.md#uni-d88):`SHARE/.MDVOVL` |
| `.MISAKI8` | 美咲フォント由来の漢字グリフ | [mdv.d88](disk-overview.md#mdv-d88):`.MISAKI8`、[uni.d88](disk-overview.md#uni-d88):`SHARE/.MISAKI8` |
| `.MNXCMT` | minix-fs 確定オーバーレイ | [fd.d88](disk-overview.md#fd-d88):`.MNXCMT`、[shell.d88](disk-overview.md#shell-d88):`.MNXCMT`、[uni3.d88](disk-overview.md#uni3-d88):`.MNXCMT` |
| `.MNXDEL` | minix-fs 削除オーバーレイ | [fd.d88](disk-overview.md#fd-d88):`.MNXDEL`、[shell.d88](disk-overview.md#shell-d88):`.MNXDEL`、[uni3.d88](disk-overview.md#uni3-d88):`.MNXDEL` |
| `.MNXFMT` | minix-fs 整形オーバーレイ | [fd.d88](disk-overview.md#fd-d88):`.MNXFMT`、[shell.d88](disk-overview.md#shell-d88):`.MNXFMT`、[uni3.d88](disk-overview.md#uni3-d88):`.MNXFMT` |
| `.MNXMKL` | minix-fs 作成・リンクオーバーレイ | [fd.d88](disk-overview.md#fd-d88):`.MNXMKL`、[shell.d88](disk-overview.md#shell-d88):`.MNXMKL`、[uni3.d88](disk-overview.md#uni3-d88):`.MNXMKL` |
| `.MNXMOD` | minix-fs 外来形式主モジュール | [fd.d88](disk-overview.md#fd-d88):`.MNXMOD`、[shell.d88](disk-overview.md#shell-d88):`.MNXMOD`、[uni3.d88](disk-overview.md#uni3-d88):`.MNXMOD` |
| `.MNXRB` | minix-fs 改名・再構築オーバーレイ | [fd.d88](disk-overview.md#fd-d88):`.MNXRB`、[shell.d88](disk-overview.md#shell-d88):`.MNXRB`、[uni3.d88](disk-overview.md#uni3-d88):`.MNXRB` |
| `.MNXUTL` | minix-fs 列挙オーバーレイ | [fd.d88](disk-overview.md#fd-d88):`.MNXUTL`、[shell.d88](disk-overview.md#shell-d88):`.MNXUTL`、[uni3.d88](disk-overview.md#uni3-d88):`.MNXUTL` |
| `.MNXWRT` | minix-fs 書込みオーバーレイ | [fd.d88](disk-overview.md#fd-d88):`.MNXWRT`、[shell.d88](disk-overview.md#shell-d88):`.MNXWRT`、[uni3.d88](disk-overview.md#uni3-d88):`.MNXWRT` |
| `.PMOVL` | システム用モジュール（ドット名） | [pagebin.d88](disk-overview.md#pagebin-d88):`.PMOVL`、[shell.d88](disk-overview.md#shell-d88):`.PMOVL` |
| `.SCCOBJ` | システム用モジュール（ドット名） | [smallc.d88](disk-overview.md#smallc-d88):`.SCCOBJ`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.SCCOBJ` |
| `.SCCOVL` | システム用モジュール（ドット名） | [smallc.d88](disk-overview.md#smallc-d88):`.SCCOVL`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.SCCOVL` |
| `.SCHOVL` | システム用モジュール（ドット名） | [fd.d88](disk-overview.md#fd-d88):`.SCHOVL`、[pagebin.d88](disk-overview.md#pagebin-d88):`.SCHOVL`、[shell.d88](disk-overview.md#shell-d88):`.SCHOVL`、[uni.d88](disk-overview.md#uni-d88):`.SCHOVL`、[uni2.d88](disk-overview.md#uni2-d88):`.SCHOVL`、[uni3.d88](disk-overview.md#uni3-d88):`.SCHOVL` |
| `.SCIOVL` | SCI 対話モード／Scheme フロントエンド用オーバーレイ | [smallc.d88](disk-overview.md#smallc-d88):`.SCIOVL`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.SCIOVL` |
| `.SCIOVL2` | SCI 対話モード／Scheme フロントエンド用オーバーレイ | [smallc.d88](disk-overview.md#smallc-d88):`.SCIOVL2`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.SCIOVL2` |
| `.SCIOVL3` | SCI 対話モード／Scheme フロントエンド用オーバーレイ | [smallc.d88](disk-overview.md#smallc-d88):`.SCIOVL3`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.SCIOVL3` |
| `.SCIOVL4` | SCI 対話モード／Scheme フロントエンド用オーバーレイ | [smallc.d88](disk-overview.md#smallc-d88):`.SCIOVL4` |
| `.SCIOVL5` | SCI 対話モード／Scheme フロントエンド用オーバーレイ | [smallc.d88](disk-overview.md#smallc-d88):`.SCIOVL5` |
| `.SCIOVL6` | SCI 対話モード／Scheme フロントエンド用オーバーレイ | [smallc.d88](disk-overview.md#smallc-d88):`.SCIOVL6`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.SCIOVL6` |
| `.SCMCOLD` | SCMCORE 冷モジュール（reader／printer） | [ep56.d88](disk-overview.md#ep56-d88):`.SCMCOLD`、[shell.d88](disk-overview.md#shell-d88):`SHARE/.SCMCOLD`、[smallc.d88](disk-overview.md#smallc-d88):`.SCMCOLD`、[tinybasic.d88](disk-overview.md#tinybasic-d88):`.SCMCOLD`、[uni3.d88](disk-overview.md#uni3-d88):`SHARE/.SCMCOLD`、[yahbi.d88](disk-overview.md#yahbi-d88):`.SCMCOLD` |
| `.SCMCORE` | Scheme エンジン ABI（SCMCORE） | [cc2.d88](disk-overview.md#cc2-d88):`SHARE/.SCMCORE`、[ep56.d88](disk-overview.md#ep56-d88):`.SCMCORE`、[root.d88](disk-overview.md#root-d88):`SHARE/.SCMCORE`、[shell.d88](disk-overview.md#shell-d88):`SHARE/.SCMCORE`、[smallc.d88](disk-overview.md#smallc-d88):`.SCMCORE`、[tinybasic.d88](disk-overview.md#tinybasic-d88):`.SCMCORE`、[uni.d88](disk-overview.md#uni-d88):`SHARE/.SCMCORE`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.SCMCORE`、[uni3.d88](disk-overview.md#uni3-d88):`SHARE/.SCMCORE`、[yahbi.d88](disk-overview.md#yahbi-d88):`.SCMCORE` |
| `.SCMCORE2` | SCMCORE 数値塔ディスパッチャ（常駐） | [ep56.d88](disk-overview.md#ep56-d88):`.SCMCORE2`、[shell.d88](disk-overview.md#shell-d88):`SHARE/.SCMCORE2`、[smallc.d88](disk-overview.md#smallc-d88):`.SCMCORE2`、[tinybasic.d88](disk-overview.md#tinybasic-d88):`.SCMCORE2`、[uni3.d88](disk-overview.md#uni3-d88):`SHARE/.SCMCORE2`、[yahbi.d88](disk-overview.md#yahbi-d88):`.SCMCORE2` |
| `.SCMNTA` | SCMCORE 数値塔本体モジュールA（BigInt／Single） | [ep56.d88](disk-overview.md#ep56-d88):`.SCMNTA`、[shell.d88](disk-overview.md#shell-d88):`SHARE/.SCMNTA`、[smallc.d88](disk-overview.md#smallc-d88):`.SCMNTA`、[tinybasic.d88](disk-overview.md#tinybasic-d88):`.SCMNTA`、[uni3.d88](disk-overview.md#uni3-d88):`SHARE/.SCMNTA`、[yahbi.d88](disk-overview.md#yahbi-d88):`.SCMNTA` |
| `.SCMNTB` | SCMCORE 数値塔本体モジュールB（BigInt／Single） | [ep56.d88](disk-overview.md#ep56-d88):`.SCMNTB`、[shell.d88](disk-overview.md#shell-d88):`SHARE/.SCMNTB`、[smallc.d88](disk-overview.md#smallc-d88):`.SCMNTB`、[tinybasic.d88](disk-overview.md#tinybasic-d88):`.SCMNTB`、[uni3.d88](disk-overview.md#uni3-d88):`SHARE/.SCMNTB`、[yahbi.d88](disk-overview.md#yahbi-d88):`.SCMNTB` |
| `.SCMNTC` | SCMCORE 数値塔本体モジュールC（BigInt／Single） | [ep56.d88](disk-overview.md#ep56-d88):`.SCMNTC`、[shell.d88](disk-overview.md#shell-d88):`SHARE/.SCMNTC`、[smallc.d88](disk-overview.md#smallc-d88):`.SCMNTC`、[tinybasic.d88](disk-overview.md#tinybasic-d88):`.SCMNTC`、[uni3.d88](disk-overview.md#uni3-d88):`SHARE/.SCMNTC`、[yahbi.d88](disk-overview.md#yahbi-d88):`.SCMNTC` |
| `.SEROVL` | システム用モジュール（ドット名） | [ddmap.d88](disk-overview.md#ddmap-d88):`.SEROVL`、[ep56.d88](disk-overview.md#ep56-d88):`.SEROVL`、[fd.d88](disk-overview.md#fd-d88):`.SEROVL`、[pagebin.d88](disk-overview.md#pagebin-d88):`.SEROVL`、[shell.d88](disk-overview.md#shell-d88):`.SEROVL`、[tos.d88](disk-overview.md#tos-d88):`.SEROVL`、[uni.d88](disk-overview.md#uni-d88):`.SEROVL`、[uni2.d88](disk-overview.md#uni2-d88):`.SEROVL`、[uni3.d88](disk-overview.md#uni3-d88):`.SEROVL`、[yahbi.d88](disk-overview.md#yahbi-d88):`.SEROVL` |
| `.SHBODY` | TSCMSH シェル本体（Scheme スクリプト） | [root.d88](disk-overview.md#root-d88):`SHARE/.SHBODY`、[shell.d88](disk-overview.md#shell-d88):`.SHBODY`、[uni.d88](disk-overview.md#uni-d88):`.SHBODY` |
| `.SHELL` | 標準シェル TMSH の CLI 前面 | [calc.d88](disk-overview.md#calc-d88):`.SHELL`、[casl.d88](disk-overview.md#casl-d88):`.SHELL`、[cc.d88](disk-overview.md#cc-d88):`.SHELL`、[cc2.d88](disk-overview.md#cc2-d88):`.SHELL`、[cc3.d88](disk-overview.md#cc3-d88):`.SHELL`、[cdev.d88](disk-overview.md#cdev-d88):`.SHELL`、[ddmap.d88](disk-overview.md#ddmap-d88):`.SHELL`、[disasm.d88](disk-overview.md#disasm-d88):`.SHELL`、[edas.d88](disk-overview.md#edas-d88):`.SHELL`、[ep56.d88](disk-overview.md#ep56-d88):`.SHELL`、[fd.d88](disk-overview.md#fd-d88):`.SHELL`、[man.d88](disk-overview.md#man-d88):`.SHELL`、[man2.d88](disk-overview.md#man2-d88):`.SHELL`、[man3.d88](disk-overview.md#man3-d88):`.SHELL`、[man4.d88](disk-overview.md#man4-d88):`.SHELL`、[mced.d88](disk-overview.md#mced-d88):`.SHELL`、[mdv.d88](disk-overview.md#mdv-d88):`.SHELL`、[pagebin.d88](disk-overview.md#pagebin-d88):`.SHELL`、[prt.d88](disk-overview.md#prt-d88):`.SHELL`、[rdbg.d88](disk-overview.md#rdbg-d88):`.SHELL`、[root.d88](disk-overview.md#root-d88):`SHARE/.SHELL`、[shell.d88](disk-overview.md#shell-d88):`.SHELL`、[smallc.d88](disk-overview.md#smallc-d88):`.SHELL`、[tash.d88](disk-overview.md#tash-d88):`.SHELL`、[tclas.d88](disk-overview.md#tclas-d88):`.SHELL`、[terl.d88](disk-overview.md#terl-d88):`.SHELL`、[tforth.d88](disk-overview.md#tforth-d88):`.SHELL`、[tgo.d88](disk-overview.md#tgo-d88):`.SHELL`、[thsp.d88](disk-overview.md#thsp-d88):`.SHELL`、[tiad.d88](disk-overview.md#tiad-d88):`.SHELL`、[tinybasic.d88](disk-overview.md#tinybasic-d88):`.SHELL`、[tjulia.d88](disk-overview.md#tjulia-d88):`.SHELL`、[tlua.d88](disk-overview.md#tlua-d88):`.SHELL`、[tlucid.d88](disk-overview.md#tlucid-d88):`.SHELL`、[tools.d88](disk-overview.md#tools-d88):`.SHELL`、[tos.d88](disk-overview.md#tos-d88):`.SHELL`、[toz.d88](disk-overview.md#toz-d88):`.SHELL`、[tperl.d88](disk-overview.md#tperl-d88):`.SHELL`、[tpjs.d88](disk-overview.md#tpjs-d88):`.SHELL`、[tprolog.d88](disk-overview.md#tprolog-d88):`.SHELL`、[tpython.d88](disk-overview.md#tpython-d88):`.SHELL`、[trust.d88](disk-overview.md#trust-d88):`.SHELL`、[uni.d88](disk-overview.md#uni-d88):`.SHELL`、[uni2.d88](disk-overview.md#uni2-d88):`.SHELL`、[uni3.d88](disk-overview.md#uni3-d88):`.SHELL`、[yahbi.d88](disk-overview.md#yahbi-d88):`.SHELL` |
| `.SOSMOD` | S-OS／Hu-BASIC 外来形式主モジュール | [fd.d88](disk-overview.md#fd-d88):`.SOSMOD`、[shell.d88](disk-overview.md#shell-d88):`.SOSMOD`、[uni3.d88](disk-overview.md#uni3-d88):`.SOSMOD` |
| `.SOSUTL` | S-OS／Hu-BASIC ユーティリティ・オーバーレイ | [fd.d88](disk-overview.md#fd-d88):`.SOSUTL`、[shell.d88](disk-overview.md#shell-d88):`.SOSUTL`、[uni3.d88](disk-overview.md#uni3-d88):`.SOSUTL` |
| `.SYSOVL` | 核サービス用オーバーレイ（PCG ライタ等） | [fd.d88](disk-overview.md#fd-d88):`.SYSOVL`、[pagebin.d88](disk-overview.md#pagebin-d88):`.SYSOVL`、[root.d88](disk-overview.md#root-d88):`SHARE/.SYSOVL`、[shell.d88](disk-overview.md#shell-d88):`.SYSOVL`、[uni.d88](disk-overview.md#uni-d88):`.SYSOVL`、[uni2.d88](disk-overview.md#uni2-d88):`.SYSOVL`、[uni3.d88](disk-overview.md#uni3-d88):`.SYSOVL` |
| `.TBIOVL` | TBI 対話基盤／Scheme フロントエンド用オーバーレイ | [tinybasic.d88](disk-overview.md#tinybasic-d88):`.TBIOVL`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.TBIOVL` |
| `.TBIOVL2` | TBI 対話基盤／Scheme フロントエンド用オーバーレイ | [tinybasic.d88](disk-overview.md#tinybasic-d88):`.TBIOVL2`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.TBIOVL2` |
| `.TBIOVL3` | TBI 対話基盤／Scheme フロントエンド用オーバーレイ | [tinybasic.d88](disk-overview.md#tinybasic-d88):`.TBIOVL3` |
| `.TBIOVL4` | TBI 対話基盤／Scheme フロントエンド用オーバーレイ | [tinybasic.d88](disk-overview.md#tinybasic-d88):`.TBIOVL4` |
| `.TE1.OVL` | 言語処理系のオーバーレイ | [terl.d88](disk-overview.md#terl-d88):`.TE1.OVL` |
| `.TE2.OVL` | 言語処理系のオーバーレイ | [terl.d88](disk-overview.md#terl-d88):`.TE2.OVL` |
| `.TE3.OVL` | 言語処理系のオーバーレイ | [terl.d88](disk-overview.md#terl-d88):`.TE3.OVL` |
| `.TE4.OVL` | 言語処理系のオーバーレイ | [terl.d88](disk-overview.md#terl-d88):`.TE4.OVL` |
| `.TE5.OVL` | 言語処理系のオーバーレイ | [terl.d88](disk-overview.md#terl-d88):`.TE5.OVL` |
| `.TE6.OVL` | 言語処理系のオーバーレイ | [terl.d88](disk-overview.md#terl-d88):`.TE6.OVL` |
| `.TE7.OVL` | 言語処理系のオーバーレイ | [terl.d88](disk-overview.md#terl-d88):`.TE7.OVL` |
| `.TG1.OVL` | 言語処理系のオーバーレイ | [tgo.d88](disk-overview.md#tgo-d88):`.TG1.OVL` |
| `.TG2.OVL` | 言語処理系のオーバーレイ | [tgo.d88](disk-overview.md#tgo-d88):`.TG2.OVL` |
| `.TG3.OVL` | 言語処理系のオーバーレイ | [tgo.d88](disk-overview.md#tgo-d88):`.TG3.OVL` |
| `.TG4.OVL` | 言語処理系のオーバーレイ | [tgo.d88](disk-overview.md#tgo-d88):`.TG4.OVL` |
| `.TG5.OVL` | 言語処理系のオーバーレイ | [tgo.d88](disk-overview.md#tgo-d88):`.TG5.OVL` |
| `.TG6.OVL` | 言語処理系のオーバーレイ | [tgo.d88](disk-overview.md#tgo-d88):`.TG6.OVL` |
| `.TG7.OVL` | 言語処理系のオーバーレイ | [tgo.d88](disk-overview.md#tgo-d88):`.TG7.OVL` |
| `.TG8.OVL` | 言語処理系のオーバーレイ | [tgo.d88](disk-overview.md#tgo-d88):`.TG8.OVL` |
| `.TG9.OVL` | 言語処理系のオーバーレイ | [tgo.d88](disk-overview.md#tgo-d88):`.TG9.OVL` |
| `.TGA.OVL` | 言語処理系のオーバーレイ | [tgo.d88](disk-overview.md#tgo-d88):`.TGA.OVL` |
| `.TGB.OVL` | 言語処理系のオーバーレイ | [tgo.d88](disk-overview.md#tgo-d88):`.TGB.OVL` |
| `.TO1.OVL` | 言語処理系のオーバーレイ | [toz.d88](disk-overview.md#toz-d88):`.TO1.OVL` |
| `.TO2.OVL` | 言語処理系のオーバーレイ | [toz.d88](disk-overview.md#toz-d88):`.TO2.OVL` |
| `.TO3.OVL` | 言語処理系のオーバーレイ | [toz.d88](disk-overview.md#toz-d88):`.TO3.OVL` |
| `.TO4.OVL` | 言語処理系のオーバーレイ | [toz.d88](disk-overview.md#toz-d88):`.TO4.OVL` |
| `.TO5.OVL` | 言語処理系のオーバーレイ | [toz.d88](disk-overview.md#toz-d88):`.TO5.OVL` |
| `.TO6.OVL` | 言語処理系のオーバーレイ | [toz.d88](disk-overview.md#toz-d88):`.TO6.OVL` |
| `.TO7.OVL` | 言語処理系のオーバーレイ | [toz.d88](disk-overview.md#toz-d88):`.TO7.OVL` |
| `.TO8.OVL` | 言語処理系のオーバーレイ | [toz.d88](disk-overview.md#toz-d88):`.TO8.OVL` |
| `.TO9.OVL` | 言語処理系のオーバーレイ | [toz.d88](disk-overview.md#toz-d88):`.TO9.OVL` |
| `.TOSBODY` | TMSH 核（TapeOS Kernel）の TOSR イメージ | [calc.d88](disk-overview.md#calc-d88):`.TOSBODY`、[casl.d88](disk-overview.md#casl-d88):`.TOSBODY`、[cc.d88](disk-overview.md#cc-d88):`.TOSBODY`、[cc2.d88](disk-overview.md#cc2-d88):`.TOSBODY`、[cc3.d88](disk-overview.md#cc3-d88):`.TOSBODY`、[cdev.d88](disk-overview.md#cdev-d88):`.TOSBODY`、[ddmap.d88](disk-overview.md#ddmap-d88):`.TOSBODY`、[disasm.d88](disk-overview.md#disasm-d88):`.TOSBODY`、[edas.d88](disk-overview.md#edas-d88):`.TOSBODY`、[ep56.d88](disk-overview.md#ep56-d88):`.TOSBODY`、[fd.d88](disk-overview.md#fd-d88):`.TOSBODY`、[man.d88](disk-overview.md#man-d88):`.TOSBODY`、[man2.d88](disk-overview.md#man2-d88):`.TOSBODY`、[man3.d88](disk-overview.md#man3-d88):`.TOSBODY`、[man4.d88](disk-overview.md#man4-d88):`.TOSBODY`、[mced.d88](disk-overview.md#mced-d88):`.TOSBODY`、[mdv.d88](disk-overview.md#mdv-d88):`.TOSBODY`、[pagebin.d88](disk-overview.md#pagebin-d88):`.TOSBODY`、[prt.d88](disk-overview.md#prt-d88):`.TOSBODY`、[rdbg.d88](disk-overview.md#rdbg-d88):`.TOSBODY`、[root.d88](disk-overview.md#root-d88):`.TOSBODY`、[shell.d88](disk-overview.md#shell-d88):`.TOSBODY`、[smallc.d88](disk-overview.md#smallc-d88):`.TOSBODY`、[tash.d88](disk-overview.md#tash-d88):`.TOSBODY`、[tclas.d88](disk-overview.md#tclas-d88):`.TOSBODY`、[terl.d88](disk-overview.md#terl-d88):`.TOSBODY`、[tforth.d88](disk-overview.md#tforth-d88):`.TOSBODY`、[tgo.d88](disk-overview.md#tgo-d88):`.TOSBODY`、[thsp.d88](disk-overview.md#thsp-d88):`.TOSBODY`、[tiad.d88](disk-overview.md#tiad-d88):`.TOSBODY`、[tinybasic.d88](disk-overview.md#tinybasic-d88):`.TOSBODY`、[tjulia.d88](disk-overview.md#tjulia-d88):`.TOSBODY`、[tlua.d88](disk-overview.md#tlua-d88):`.TOSBODY`、[tlucid.d88](disk-overview.md#tlucid-d88):`.TOSBODY`、[tos.d88](disk-overview.md#tos-d88):`.TOSBODY`、[toz.d88](disk-overview.md#toz-d88):`.TOSBODY`、[tperl.d88](disk-overview.md#tperl-d88):`.TOSBODY`、[tpjs.d88](disk-overview.md#tpjs-d88):`.TOSBODY`、[tprolog.d88](disk-overview.md#tprolog-d88):`.TOSBODY`、[tpython.d88](disk-overview.md#tpython-d88):`.TOSBODY`、[trust.d88](disk-overview.md#trust-d88):`.TOSBODY`、[uni.d88](disk-overview.md#uni-d88):`.TOSBODY`、[uni2.d88](disk-overview.md#uni2-d88):`.TOSBODY`、[uni3.d88](disk-overview.md#uni3-d88):`.TOSBODY`、[yahbi.d88](disk-overview.md#yahbi-d88):`.TOSBODY` |
| `.TR1.OVL` | 言語処理系のオーバーレイ | [trust.d88](disk-overview.md#trust-d88):`.TR1.OVL` |
| `.TR2.OVL` | 言語処理系のオーバーレイ | [trust.d88](disk-overview.md#trust-d88):`.TR2.OVL` |
| `.TR3.OVL` | 言語処理系のオーバーレイ | [trust.d88](disk-overview.md#trust-d88):`.TR3.OVL` |
| `.TR4.OVL` | 言語処理系のオーバーレイ | [trust.d88](disk-overview.md#trust-d88):`.TR4.OVL` |
| `.TR5.OVL` | 言語処理系のオーバーレイ | [trust.d88](disk-overview.md#trust-d88):`.TR5.OVL` |
| `.TR6.OVL` | 言語処理系のオーバーレイ | [trust.d88](disk-overview.md#trust-d88):`.TR6.OVL` |
| `.TR7.OVL` | 言語処理系のオーバーレイ | [trust.d88](disk-overview.md#trust-d88):`.TR7.OVL` |
| `.TR8.OVL` | 言語処理系のオーバーレイ | [trust.d88](disk-overview.md#trust-d88):`.TR8.OVL` |
| `.TR9.OVL` | 言語処理系のオーバーレイ | [trust.d88](disk-overview.md#trust-d88):`.TR9.OVL` |
| `.TRA.OVL` | 言語処理系のオーバーレイ | [trust.d88](disk-overview.md#trust-d88):`.TRA.OVL` |
| `.TRB.OVL` | 言語処理系のオーバーレイ | [trust.d88](disk-overview.md#trust-d88):`.TRB.OVL` |
| `.TSCMOVL` | TSCM オーバーレイ原始手続き群 | [calc.d88](disk-overview.md#calc-d88):`.TSCMOVL`、[root.d88](disk-overview.md#root-d88):`SHARE/.TSCMOVL`、[shell.d88](disk-overview.md#shell-d88):`SHARE/.TSCMOVL`、[tools.d88](disk-overview.md#tools-d88):`SHARE/.TSCMOVL`、[uni.d88](disk-overview.md#uni-d88):`SHARE/.TSCMOVL`、[uni2.d88](disk-overview.md#uni2-d88):`SHARE/.TSCMOVL` |
| `ASSERT.H` | C ヘッダファイル | [cc3.d88](disk-overview.md#cc3-d88):`LIB/ASSERT.H` |
| `CCHELL.OBJ` | CCHELLO のオブジェクト（TLINK -r 入力） | [ddmap.d88](disk-overview.md#ddmap-d88):`CCHELL.OBJ` |
| `CCRT.OBJ` | CC ランタイム・オブジェクト | [cc.d88](disk-overview.md#cc-d88):`LIB/CCRT.OBJ`、[ddmap.d88](disk-overview.md#ddmap-d88):`CCRT.OBJ` |
| `CCRTM4.OBJ` | 収録ファイル | [cdev.d88](disk-overview.md#cdev-d88):`CCRTM4.OBJ` |
| `CLIB.A` | CC 基本ライブラリ・アーカイブ | [cc.d88](disk-overview.md#cc-d88):`LIB/CLIB.A`、[ddmap.d88](disk-overview.md#ddmap-d88):`CLIB.A`、[tools.d88](disk-overview.md#tools-d88):`LIB/CLIB.A` |
| `CLIB2.A` | CC ライブラリ第2アーカイブ（stdlib／malloc 等） | [cc2.d88](disk-overview.md#cc2-d88):`LIB/CLIB2.A` |
| `CLIB3.A` | CC ライブラリ第3アーカイブ（stdio 第2半分等） | [cc3.d88](disk-overview.md#cc3-d88):`LIB/CLIB3.A` |
| `CLIB4.A` | CC ライブラリ第4アーカイブ（scanf／低レベル I/O 等） | [cc3.d88](disk-overview.md#cc3-d88):`LIB/CLIB4.A` |
| `CTYPE.H` | C ヘッダファイル | [cc3.d88](disk-overview.md#cc3-d88):`LIB/CTYPE.H`、[tools.d88](disk-overview.md#tools-d88):`LIB/CTYPE.H` |
| `DDOVL` | dd-mmap 用オーバーレイ | [ddmap.d88](disk-overview.md#ddmap-d88):`DDOVL`、[root.d88](disk-overview.md#root-d88):`DDOVL` |
| `ERRNO.H` | C ヘッダファイル | [cc3.d88](disk-overview.md#cc3-d88):`LIB/ERRNO.H`、[tools.d88](disk-overview.md#tools-d88):`LIB/ERRNO.H` |
| `FCNTL.H` | C ヘッダファイル | [cc3.d88](disk-overview.md#cc3-d88):`LIB/FCNTL.H`、[tools.d88](disk-overview.md#tools-d88):`LIB/FCNTL.H` |
| `FEM.H` | C ヘッダファイル | [cc3.d88](disk-overview.md#cc3-d88):`LIB/FEM.H` |
| `FLOAT.H` | C ヘッダファイル | [cc3.d88](disk-overview.md#cc3-d88):`LIB/FLOAT.H` |
| `GTLEDIT` | 行内編集エンジン（明示ロード用、ドット無し） | [font.d88](disk-overview.md#font-d88):`GTLEDIT`、[tos.d88](disk-overview.md#tos-d88):`GTLEDIT` |
| `INITRC` | 起動スクリプト（常駐読み込み・初期シェル指定） | [ddmap.d88](disk-overview.md#ddmap-d88):`INITRC`、[fd.d88](disk-overview.md#fd-d88):`ETC/INITRC`、[pagebin.d88](disk-overview.md#pagebin-d88):`INITRC`、[root.d88](disk-overview.md#root-d88):`ETC/INITRC`、[shell.d88](disk-overview.md#shell-d88):`ETC/INITRC`、[tools.d88](disk-overview.md#tools-d88):`ETC/INITRC`、[uni.d88](disk-overview.md#uni-d88):`ETC/INITRC` |
| `LIMITS.H` | C ヘッダファイル | [cc3.d88](disk-overview.md#cc3-d88):`LIB/LIMITS.H` |
| `LOCALE.H` | C ヘッダファイル | [cc3.d88](disk-overview.md#cc3-d88):`LIB/LOCALE.H` |
| `M4.H` | C ヘッダファイル | [cdev.d88](disk-overview.md#cdev-d88):`M4.H` |
| `MATH.H` | C ヘッダファイル | [cc2.d88](disk-overview.md#cc2-d88):`LIB/MATH.H`、[tools.d88](disk-overview.md#tools-d88):`LIB/MATH.H` |
| `MATHLIB.A` | CC 浮動小数点ライブラリ | [cc.d88](disk-overview.md#cc-d88):`LIB/MATHLIB.A` |
| `MATHLIB2.A` | CC 数学関数ライブラリ | [cc2.d88](disk-overview.md#cc2-d88):`LIB/MATHLIB2.A` |
| `MDV.CFG` | MDV チェーン先エディタ設定 | [mdv.d88](disk-overview.md#mdv-d88):`MDV.CFG` |
| `MISAKI8` | 美咲フォント由来の漢字グリフ（ドット無し旧名） | [font.d88](disk-overview.md#font-d88):`MISAKI8` |
| `PATHRUN` | PATH／LIBPATH 検索ローダー | [calc.d88](disk-overview.md#calc-d88):`PATHRUN`、[cc.d88](disk-overview.md#cc-d88):`PATHRUN`、[cc2.d88](disk-overview.md#cc2-d88):`PATHRUN`、[cc3.d88](disk-overview.md#cc3-d88):`PATHRUN`、[cdev.d88](disk-overview.md#cdev-d88):`PATHRUN`、[ddmap.d88](disk-overview.md#ddmap-d88):`PATHRUN`、[fd.d88](disk-overview.md#fd-d88):`PATHRUN`、[pagebin.d88](disk-overview.md#pagebin-d88):`PATHRUN`、[root.d88](disk-overview.md#root-d88):`PATHRUN`、[shell.d88](disk-overview.md#shell-d88):`PATHRUN`、[tash.d88](disk-overview.md#tash-d88):`PATHRUN`、[tiad.d88](disk-overview.md#tiad-d88):`PATHRUN`、[tjulia.d88](disk-overview.md#tjulia-d88):`PATHRUN`、[tlua.d88](disk-overview.md#tlua-d88):`PATHRUN`、[tools.d88](disk-overview.md#tools-d88):`PATHRUN`、[tperl.d88](disk-overview.md#tperl-d88):`PATHRUN`、[tprolog.d88](disk-overview.md#tprolog-d88):`PATHRUN`、[uni.d88](disk-overview.md#uni-d88):`PATHRUN`、[uni2.d88](disk-overview.md#uni2-d88):`PATHRUN`、[uni3.d88](disk-overview.md#uni3-d88):`PATHRUN` |
| `REXEC.H` | C ヘッダファイル | [cc2.d88](disk-overview.md#cc2-d88):`LIB/REXEC.H` |
| `SCCLIB.A` | オブジェクト・アーカイブ（ライブラリ） | [smallc.d88](disk-overview.md#smallc-d88):`SCCLIB.A` |
| `SCCRT.OBJ` | 収録ファイル | [smallc.d88](disk-overview.md#smallc-d88):`SCCRT.OBJ` |
| `SCHEME.A` | CC から SCMCORE を呼ぶライブラリ | [cc2.d88](disk-overview.md#cc2-d88):`LIB/SCHEME.A` |
| `SCHEME.H` | C ヘッダファイル | [cc2.d88](disk-overview.md#cc2-d88):`LIB/SCHEME.H`、[tools.d88](disk-overview.md#tools-d88):`LIB/SCHEME.H` |
| `SCMLIB.H` | C ヘッダファイル | [cc2.d88](disk-overview.md#cc2-d88):`LIB/SCMLIB.H`、[tools.d88](disk-overview.md#tools-d88):`LIB/SCMLIB.H` |
| `SETJMP.H` | C ヘッダファイル | [cc3.d88](disk-overview.md#cc3-d88):`LIB/SETJMP.H` |
| `SHELL` | 標準シェル前面の旧形式イメージ（ドット無し旧名） | [font.d88](disk-overview.md#font-d88):`SHELL` |
| `SIGNAL.H` | C ヘッダファイル | [cc3.d88](disk-overview.md#cc3-d88):`LIB/SIGNAL.H` |
| `STDARG.H` | C ヘッダファイル | [cc3.d88](disk-overview.md#cc3-d88):`LIB/STDARG.H` |
| `STDDEF.H` | C ヘッダファイル | [cc3.d88](disk-overview.md#cc3-d88):`LIB/STDDEF.H` |
| `STDIO.H` | C ヘッダファイル | [cc2.d88](disk-overview.md#cc2-d88):`LIB/STDIO.H`、[cc3.d88](disk-overview.md#cc3-d88):`LIB/STDIO.H`、[tools.d88](disk-overview.md#tools-d88):`LIB/STDIO.H` |
| `STDLIB.H` | C ヘッダファイル | [cc3.d88](disk-overview.md#cc3-d88):`LIB/STDLIB.H`、[tools.d88](disk-overview.md#tools-d88):`LIB/STDLIB.H` |
| `STRING.H` | C ヘッダファイル | [cc3.d88](disk-overview.md#cc3-d88):`LIB/STRING.H`、[tools.d88](disk-overview.md#tools-d88):`LIB/STRING.H` |
| `TIME.H` | C ヘッダファイル | [cc3.d88](disk-overview.md#cc3-d88):`LIB/TIME.H` |
| `TOSBODY` | TMSH 核の旧形式イメージ（ドット無し旧名） | [font.d88](disk-overview.md#font-d88):`TOSBODY` |
| `UNISTD.H` | C ヘッダファイル | [cc3.d88](disk-overview.md#cc3-d88):`LIB/UNISTD.H`、[tools.d88](disk-overview.md#tools-d88):`LIB/UNISTD.H` |

## サンプル・文書・設定・データ・man ページ（291 件）

| 要素 | 説明 | 収録盤：パス |
|---|---|---|
| `ALGO.C` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`ALGO.C` |
| `ALGOSAM2.C` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`ALGOSAM2.C` |
| `ALGOSAM3.C` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`ALGOSAM3.C` |
| `ALGOSAMP.C` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`ALGOSAMP.C` |
| `AWK.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/AWK.1` |
| `C-TOOLS.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/C-TOOLS.1` |
| `CAL.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/CAL.1` |
| `CALC.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/CALC.1` |
| `CALC.C` | 表計算（[個別文書](programs/calc.md)） のサンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`CALC.C` |
| `CALC.TB` | 表計算（[個別文書](programs/calc.md)） のサンプル／付随ファイル | [tinybasic.d88](disk-overview.md#tinybasic-d88):`CALC.TB` |
| `CALCCFG.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/CALCCFG.1` |
| `CAPABILI.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/CAPABILI.1` |
| `CAPDET.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/CAPDET.1` |
| `CAPSUM.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/CAPSUM.1` |
| `CAT.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/CAT.1` |
| `CC.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/CC.1` |
| `CCAT.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/CCAT.1` |
| `CCHELLO.C` | CCHELLO の C ソース | [ddmap.d88](disk-overview.md#ddmap-d88):`CCHELLO.C` |
| `CFILER.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/CFILER.1` |
| `CFIOTST.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/CFIOTST.1` |
| `CGREP.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/CGREP.1` |
| `COBASE.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/COBASE.1` |
| `COPY.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/COPY.1` |
| `CPMWRAP.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/CPMWRAP.1` |
| `CPP.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/CPP.1` |
| `CWC.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/CWC.1` |
| `CWD.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/CWD.1` |
| `DATE.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/DATE.1` |
| `DATETIME.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/DATETIME.1` |
| `DD.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/DD.1` |
| `DDMAP.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/DDMAP.1` |
| `DEL.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/DEL.1` |
| `DELDIR.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/DELDIR.1` |
| `DEVCTRL.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/DEVCTRL.1` |
| `DIAGNOST.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/DIAGNOST.1` |
| `DIFF.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/DIFF.1` |
| `DIFFPATC.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/DIFFPATC.1` |
| `DIR.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/DIR.1` |
| `DISASM.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/DISASM.1` |
| `DTERM.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/DTERM.1` |
| `ECHO.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/ECHO.1` |
| `EDAS.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/EDAS.1` |
| `EDIS.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/EDIS.1` |
| `EMMDIAG.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/EMMDIAG.1` |
| `EP56TEST.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/EP56TEST.1` |
| `ESCM-TSC.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/ESCM-TSC.1` |
| `EXCALC.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/EXCALC.1` |
| `FALSE.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/FALSE.1` |
| `FAMILY.PRO` | サンプル／付随ファイル | [tprolog.d88](disk-overview.md#tprolog-d88):`FAMILY.PRO` |
| `FATOVL` | FAT 系オーバーレイ | [ddmap.d88](disk-overview.md#ddmap-d88):`FATOVL` |
| `FCOPY.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/FCOPY.1` |
| `FDDIAG.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/FDDIAG.1` |
| `FDIR.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/FDIR.1` |
| `FE0.SCM` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`FE0.SCM` |
| `FE1.SCM` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`FE1.SCM`、[tinybasic.d88](disk-overview.md#tinybasic-d88):`FE1.SCM` |
| `FEA.SCM` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`FEA.SCM` |
| `FEB.SCM` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`FEB.SCM` |
| `FEDRV.SCM` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`FEDRV.SCM`、[tinybasic.d88](disk-overview.md#tinybasic-d88):`FEDRV.SCM` |
| `FIB.C` | フィボナッチ数列サンプル（YAHBI） のサンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`FIB.C` |
| `FIB.TB` | フィボナッチ数列サンプル（YAHBI） のサンプル／付随ファイル | [tinybasic.d88](disk-overview.md#tinybasic-d88):`FIB.TB` |
| `FILER.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/FILER.1` |
| `FILER.SCM` | FILER 本体（Scheme スクリプト、TSCM 上で実行） | [shell.d88](disk-overview.md#shell-d88):`FILER.SCM`、[tools.d88](disk-overview.md#tools-d88):`FILER.SCM` |
| `FIO.C` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`FIO.C` |
| `FIO.TB` | サンプル／付随ファイル | [tinybasic.d88](disk-overview.md#tinybasic-d88):`FIO.TB` |
| `FMT.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/FMT.1` |
| `FMTSMP.C` | サンプル／付随ファイル | [cdev.d88](disk-overview.md#cdev-d88):`FMTSMP.C` |
| `FNEW.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/FNEW.1` |
| `FS1T.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/FS1T.1` |
| `FSUTIL.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/FSUTIL.1` |
| `GAME.C` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`GAME.C` |
| `GAME.TB` | サンプル／付随ファイル | [tinybasic.d88](disk-overview.md#tinybasic-d88):`GAME.TB` |
| `GFX.CFG` | サンプル／付随ファイル | [ddmap.d88](disk-overview.md#ddmap-d88):`GFX.CFG` |
| `GFXDRV.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/GFXDRV.1` |
| `GGDRV.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/GGDRV.1` |
| `GGTST.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/GGTST.1` |
| `GRAMOFF.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/GRAMOFF.1` |
| `GRAMON.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/GRAMON.1` |
| `GRAMSV.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/GRAMSV.1` |
| `GREET.PM` | サンプル／付随ファイル | [tperl.d88](disk-overview.md#tperl-d88):`GREET.PM` |
| `GREP.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/GREP.1` |
| `GRMTST.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/GRMTST.1` |
| `GUIDE.MD` | サンプル／付随ファイル | [mdv.d88](disk-overview.md#mdv-d88):`GUIDE.MD` |
| `GWDRV.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/GWDRV.1` |
| `GWTST.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/GWTST.1` |
| `HDDRV.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/HDDRV.1` |
| `HDDTST.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/HDDTST.1` |
| `HEAD.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/HEAD.1` |
| `HELLO.CASL` | 収録ファイル | [casl.d88](disk-overview.md#casl-d88):`HELLO.CASL` |
| `HELLO.COB` | サンプル／付随ファイル | [tclas.d88](disk-overview.md#tclas-d88):`HELLO.COB` |
| `HELLO.ERL` | 収録ファイル | [terl.d88](disk-overview.md#terl-d88):`HELLO.ERL` |
| `HELLO.FOR` | サンプル／付随ファイル | [tclas.d88](disk-overview.md#tclas-d88):`HELLO.FOR` |
| `HELLO.FTH` | 収録ファイル | [tforth.d88](disk-overview.md#tforth-d88):`HELLO.FTH` |
| `HELLO.GO` | 収録ファイル | [tgo.d88](disk-overview.md#tgo-d88):`HELLO.GO` |
| `HELLO.HSP` | 収録ファイル | [thsp.d88](disk-overview.md#thsp-d88):`HELLO.HSP` |
| `HELLO.JL` | 収録ファイル | [tjulia.d88](disk-overview.md#tjulia-d88):`HELLO.JL` |
| `HELLO.JS` | サンプル／付随ファイル | [tpjs.d88](disk-overview.md#tpjs-d88):`HELLO.JS` |
| `HELLO.LUA` | 収録ファイル | [tlua.d88](disk-overview.md#tlua-d88):`HELLO.LUA` |
| `HELLO.LUC` | 収録ファイル | [tlucid.d88](disk-overview.md#tlucid-d88):`HELLO.LUC` |
| `HELLO.OZ` | 収録ファイル | [toz.d88](disk-overview.md#toz-d88):`HELLO.OZ` |
| `HELLO.PAS` | サンプル／付随ファイル | [tclas.d88](disk-overview.md#tclas-d88):`HELLO.PAS` |
| `HELLO.PL` | サンプル／付随ファイル | [tperl.d88](disk-overview.md#tperl-d88):`HELLO.PL` |
| `HELLO.PY` | サンプル／付随ファイル | [tpython.d88](disk-overview.md#tpython-d88):`HELLO.PY` |
| `HELLO.RS` | 収録ファイル | [trust.d88](disk-overview.md#trust-d88):`HELLO.RS` |
| `HELLO.SH` | サンプル／付随ファイル | [tash.d88](disk-overview.md#tash-d88):`HELLO.SH` |
| `HELP.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/HELP.1` |
| `HOOKSV.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/HOOKSV.1` |
| `HOOKTST.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/HOOKTST.1` |
| `IME.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/IME.1` |
| `INDEX.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/INDEX.1` |
| `INDEX.MD` | サンプル／付随ファイル | [mdv.d88](disk-overview.md#mdv-d88):`INDEX.MD` |
| `INIT.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/INIT.1` |
| `JCON.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/JCON.1` |
| `JCONTST.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/JCONTST.1` |
| `JIS.MD` | サンプル／付随ファイル | [mdv.d88](disk-overview.md#mdv-d88):`JIS.MD` |
| `KANJI.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/KANJI.1` |
| `KANJI.MD` | 漢字表示（[個別文書](programs/kanji.md)） のサンプル／付随ファイル | [mdv.d88](disk-overview.md#mdv-d88):`KANJI.MD` |
| `KPROF.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/KPROF.1` |
| `KSCED.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/KSCED.1` |
| `LESS.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/LESS.1` |
| `LINK.LST` | TLINK 用リンクリスト（サンプル） | [cc.d88](disk-overview.md#cc-d88):`LINK.LST` |
| `LINT.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/LINT.1` |
| `LINTSMP.C` | サンプル／付随ファイル | [cdev.d88](disk-overview.md#cdev-d88):`LINTSMP.C` |
| `LIT.C` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`LIT.C` |
| `M4.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/M4.1` |
| `M4.C` | マクロプロセッサ（NEWASM 前段）（[個別文書](programs/m4.md)） のサンプル／付随ファイル | [cdev.d88](disk-overview.md#cdev-d88):`M4.C` |
| `M4.LST` | マクロプロセッサ（NEWASM 前段）（[個別文書](programs/m4.md)） のサンプル／付随ファイル | [cdev.d88](disk-overview.md#cdev-d88):`M4.LST` |
| `M4B.C` | サンプル／付随ファイル | [cdev.d88](disk-overview.md#cdev-d88):`M4B.C` |
| `M4C.C` | サンプル／付随ファイル | [cdev.d88](disk-overview.md#cdev-d88):`M4C.C` |
| `M4D.C` | サンプル／付随ファイル | [cdev.d88](disk-overview.md#cdev-d88):`M4D.C` |
| `M4E.C` | サンプル／付随ファイル | [cdev.d88](disk-overview.md#cdev-d88):`M4E.C` |
| `M4F.C` | サンプル／付随ファイル | [cdev.d88](disk-overview.md#cdev-d88):`M4F.C` |
| `M4G.C` | サンプル／付随ファイル | [cdev.d88](disk-overview.md#cdev-d88):`M4G.C` |
| `M4H.C` | サンプル／付随ファイル | [cdev.d88](disk-overview.md#cdev-d88):`M4H.C` |
| `MACRO.M4` | M4 サンプルマクロ | [cdev.d88](disk-overview.md#cdev-d88):`MACRO.M4` |
| `MAN.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/MAN.1` |
| `MANINDEX` | man 全トピック索引 | [man.d88](disk-overview.md#man-d88):`MAN/MANINDEX`、[man2.d88](disk-overview.md#man2-d88):`MAN/MANINDEX`、[man3.d88](disk-overview.md#man3-d88):`MAN/MANINDEX`、[man4.d88](disk-overview.md#man4-d88):`MAN/MANINDEX` |
| `MATCH3.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/MATCH3.1` |
| `MATHSMP2.C` | サンプル／付随ファイル | [cc2.d88](disk-overview.md#cc2-d88):`SAMPLE/MATHSMP2.C` |
| `MCED.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/MCED.1` |
| `MDV.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/MDV.1` |
| `MKDIR.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/MKDIR.1` |
| `MKTAPE.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/MKTAPE.1` |
| `MKTOSD.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/MKTOSD.1` |
| `MMLDRV.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/MMLDRV.1` |
| `MMLTST.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/MMLTST.1` |
| `MON.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/MON.1` |
| `MORE.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/MORE.1` |
| `MT.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/MT.1` |
| `NEWASM.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/NEWASM.1` |
| `NEWFILE.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/NEWFILE.1` |
| `OBASE.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/OBASE.1` |
| `OBASE.SCM` | OBASE 本体（Scheme スクリプト、TSCM 上で実行） | [calc.d88](disk-overview.md#calc-d88):`OBASE.SCM`、[shell.d88](disk-overview.md#shell-d88):`OBASE.SCM` |
| `OBBLOB.SCM` | サンプル／付随ファイル | [calc.d88](disk-overview.md#calc-d88):`OBBLOB.SCM`、[shell.d88](disk-overview.md#shell-d88):`OBBLOB.SCM` |
| `OBBROW.SCM` | サンプル／付随ファイル | [calc.d88](disk-overview.md#calc-d88):`OBBROW.SCM`、[shell.d88](disk-overview.md#shell-d88):`OBBROW.SCM` |
| `OBIMP.SCM` | サンプル／付随ファイル | [calc.d88](disk-overview.md#calc-d88):`OBIMP.SCM`、[shell.d88](disk-overview.md#shell-d88):`OBIMP.SCM` |
| `OBMEMO.SCM` | サンプル／付随ファイル | [calc.d88](disk-overview.md#calc-d88):`OBMEMO.SCM`、[shell.d88](disk-overview.md#shell-d88):`OBMEMO.SCM` |
| `OBSQL.SCM` | サンプル／付随ファイル | [calc.d88](disk-overview.md#calc-d88):`OBSQL.SCM`、[shell.d88](disk-overview.md#shell-d88):`OBSQL.SCM` |
| `OVLMGR.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/OVLMGR.1` |
| `PAGEBIN.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/PAGEBIN.1` |
| `PAGER.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/PAGER.1` |
| `PATCH.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/PATCH.1` |
| `PGDEMO` | 収録ファイル | [pagebin.d88](disk-overview.md#pagebin-d88):`PGDEMO` |
| `PIPE.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/PIPE.1` |
| `PM.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/PM.1` |
| `PROCMGR.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/PROCMGR.1` |
| `PROF.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/PROF.1` |
| `PROF.MAP` | プロファイラ（サンプル集計＋静的）（[個別文書](programs/prof.md)） のサンプル／付随ファイル | [cdev.d88](disk-overview.md#cdev-d88):`PROF.MAP` |
| `PROF.SMP` | プロファイラ（サンプル集計＋静的）（[個別文書](programs/prof.md)） のサンプル／付随ファイル | [cdev.d88](disk-overview.md#cdev-d88):`PROF.SMP` |
| `PRT.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/PRT.1` |
| `PRTSMP.BMP` | サンプル／付随ファイル | [prt.d88](disk-overview.md#prt-d88):`PRTSMP.BMP` |
| `PRTSMP.TXT` | サンプル／付随ファイル | [prt.d88](disk-overview.md#prt-d88):`PRTSMP.TXT` |
| `PWD.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/PWD.1` |
| `RAYDEMO.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/RAYDEMO.1` |
| `RCS.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/RCS.1` |
| `RDBG.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/RDBG.1` |
| `RDGTST.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/RDGTST.1` |
| `REBUILD.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/REBUILD.1` |
| `REF.MD` | サンプル／付随ファイル | [mdv.d88](disk-overview.md#mdv-d88):`REF.MD` |
| `REN.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/REN.1` |
| `RESCTL.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/RESCTL.1` |
| `RGCS.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/RGCS.1` |
| `RGEDIT.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/RGEDIT.1` |
| `RHDBG.TB` | サンプル／付随ファイル | [ep56.d88](disk-overview.md#ep56-d88):`RHDBG.TB` |
| `RMM.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/RMM.1` |
| `RREL.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/RREL.1` |
| `SAMPLE` | CALC サンプルシート | [calc.d88](disk-overview.md#calc-d88):`SAMPLE` |
| `SAMPLE.C` | CALC サンプルシート のサンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`SAMPLE.C` |
| `SAMPLE.CSV` | CALC サンプルシート のサンプル／付随ファイル | [calc.d88](disk-overview.md#calc-d88):`SAMPLE.CSV` |
| `SAMPLEPAD` | TUPL サンプルパッド | [tiad.d88](disk-overview.md#tiad-d88):`SAMPLEPAD` |
| `SAR.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/SAR.1` |
| `SCALC.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/SCALC.1` |
| `SCAT.C` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`SCAT.C` |
| `SCCSELF1.C` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`SCCSELF1.C` |
| `SCCSELF2.C` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`SCCSELF2.C` |
| `SCCSELF3.C` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`SCCSELF3.C` |
| `SCCSELF4.C` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`SCCSELF4.C` |
| `SCCSELF5.C` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`SCCSELF5.C` |
| `SCDRV.C` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`SCDRV.C` |
| `SCDRV.TB` | サンプル／付随ファイル | [tinybasic.d88](disk-overview.md#tinybasic-d88):`SCDRV.TB` |
| `SCED.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/SCED.1` |
| `SCM.C` | Tiny Scheme ゲート呼び出しサンプル（YAHBI） のサンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`SCM.C` |
| `SCM.TB` | Tiny Scheme ゲート呼び出しサンプル（YAHBI） のサンプル／付随ファイル | [tinybasic.d88](disk-overview.md#tinybasic-d88):`SCM.TB` |
| `SDBG.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/SDBG.1` |
| `SDBG.MAP` | シンボリックデバッガ（[個別文書](programs/sdbg.md)） のサンプル／付随ファイル | [cdev.d88](disk-overview.md#cdev-d88):`SDBG.MAP` |
| `SED.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/SED.1` |
| `SEDRV.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/SEDRV.1` |
| `SETST.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/SETST.1` |
| `SGREP.C` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`SGREP.C` |
| `SHELL-A.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/SHELL-A.1` |
| `SHELL-B.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/SHELL-B.1` |
| `SHELL-C.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/SHELL-C.1` |
| `SHELL-D.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/SHELL-D.1` |
| `SHELL-E.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/SHELL-E.1` |
| `SHELL-F.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/SHELL-F.1` |
| `SHELL-G.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/SHELL-G.1` |
| `SHELL-H.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/SHELL-H.1` |
| `SHELL-I.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/SHELL-I.1` |
| `SHELL-J.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/SHELL-J.1` |
| `SHELL-K.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/SHELL-K.1` |
| `SHELL-L.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/SHELL-L.1` |
| `SHELL-M.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/SHELL-M.1` |
| `SHELL-N.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/SHELL-N.1` |
| `SHELL-Q.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/SHELL-Q.1` |
| `SHELL-R.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/SHELL-R.1` |
| `SHELL-S.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/SHELL-S.1` |
| `SHELL-T.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/SHELL-T.1` |
| `SHELL-U.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/SHELL-U.1` |
| `SHELL-V.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/SHELL-V.1` |
| `SHELL-W.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/SHELL-W.1` |
| `SHELL-X.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/SHELL-X.1` |
| `SIG.C` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`SIG.C` |
| `SMALLC.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/SMALLC.1` |
| `SORT.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/SORT.1` |
| `SOSCRN.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/SOSCRN.1` |
| `SOSFIL.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/SOSFIL.1` |
| `SOSWRAP.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/SOSWRAP.1` |
| `STDIO.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/STDIO.1` |
| `STRUCT.C` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`STRUCT.C` |
| `SWC.C` | サンプル／付随ファイル | [smallc.d88](disk-overview.md#smallc-d88):`SWC.C` |
| `SXFER.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/SXFER.1` |
| `TAIL.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/TAIL.1` |
| `TAR.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/TAR.1` |
| `TASH.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/TASH.1` |
| `TCASL.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/TCASL.1` |
| `TCLAS.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/TCLAS.1` |
| `TCOBOL.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/TCOBOL.1` |
| `TERL.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/TERL.1` |
| `TFORT.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/TFORT.1` |
| `TFORTH.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/TFORTH.1` |
| `TGO.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/TGO.1` |
| `THSP.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/THSP.1` |
| `TIAD.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/TIAD.1` |
| `TIADAPP` | TIAD サンプルアプリ | [tiad.d88](disk-overview.md#tiad-d88):`TIADAPP` |
| `TIME.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/TIME.1` |
| `TINY-SCH.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/TINY-SCH.1` |
| `TINYBASI.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/TINYBASI.1` |
| `TISH.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/TISH.1` |
| `TJULIA.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/TJULIA.1` |
| `TLINK.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/TLINK.1` |
| `TLUA.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/TLUA.1` |
| `TLUCID.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/TLUCID.1` |
| `TMAKE.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/TMAKE.1` |
| `TOUCH.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/TOUCH.1` |
| `TOZ.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/TOZ.1` |
| `TPASCAL.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/TPASCAL.1` |
| `TPERL.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/TPERL.1` |
| `TPJS.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/TPJS.1` |
| `TPROLOG.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/TPROLOG.1` |
| `TPYTHON.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/TPYTHON.1` |
| `TRUE.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/TRUE.1` |
| `TRUST.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/TRUST.1` |
| `TSCM.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/TSCM.1` |
| `TSCMSH.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/TSCMSH.1` |
| `TSHELL.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/TSHELL.1` |
| `TUPL.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/TUPL.1` |
| `TVI.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/TVI.1` |
| `USE.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/USE.1` |
| `USELOOP.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/USELOOP.1` |
| `VSDATA` | VSHOOT ツール用サンプルデータ | [fd.d88](disk-overview.md#fd-d88):`VSDATA` |
| `VSHOOT.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/VSHOOT.1` |
| `WAVTAPE.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/WAVTAPE.1` |
| `WC.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/WC.1` |
| `WCAT.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/WCAT.1` |
| `WGREP.1` | man ページ | [man4.d88](disk-overview.md#man4-d88):`MAN/WGREP.1` |
| `WICS-TOO.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/WICS-TOO.1` |
| `WICS.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/WICS.1` |
| `WICSC.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/WICSC.1` |
| `WIDTH.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/WIDTH.1` |
| `WWC.1` | man ページ | [man2.d88](disk-overview.md#man2-d88):`MAN/WWC.1` |
| `YAHBC.1` | man ページ | [man3.d88](disk-overview.md#man3-d88):`MAN/YAHBC.1` |
| `YAHBI.1` | man ページ | [man.d88](disk-overview.md#man-d88):`MAN/YAHBI.1` |
