# TapeOS 技術解説シリーズ 索引

TapeOS の各構成モジュールについて、実装の要点と、原作小説との技術的差異を根拠付きで解説するシリーズです。構成は古典的な OS 解説書（MINIX 本など）の型に倣い、導入にあたる土台の章から構成モジュール別の章へ進みます。各文書は「役割と設計」「実装の要点」「原作との技術的差異」「数値まとめ」の構成で、章の中でも設計（なぜそうしたか）を実装の前に置きます。差異には原作側の根拠（話数）と再現側の理由を必ず添えています。

- tech-01-shell.md — 標準シェル／モニタ：起動、コマンドディスパッチ、常駐配置とサイズ上限の話です
- tech-02-iocs.md — IOCS：28エントリの固定コール表、拡張IOCSとシリアル追加、配置アドレスの差異です
- tech-03-filesystem.md — TOSDファイルシステムとドライブ層：FD／RAMDISK／EMM、追記型確保の形式です
- tech-04-tape.md — テープ層：HuBASIC互換の論理形式、機種別物理層、4800bps化とWAV相互運用です
- tech-05-tinybasic.md — TinyBASIC：共有フロントエンドを持つコンパイラと関数単位遅延JITインタープリタです
- tech-06-smallc.md — SmallC：CサブセットのコンパイラとJIT、clibとTOS適応の記録です
- tech-07-tiny-scheme.md — Tiny Scheme：テープ先頭ローダーの単体版と、言語へ埋め込むSCMCOREです
- tech-08-tools.md — ツール群：エディタ2本、アセンブラ2本、逆アセンブラの系譜と共存です
- tech-09-debugger.md — デバッガ：常駐スタブ、単独デバッガ、二層リモートデバッガの3形態です
- tech-10-serial.md — シリアル／RS-232C：i8251ボードのコア側モデルとPTYブリッジです
- tech-11-kanji-font.md — 漢字・フォント層：美咲フォント由来のグリフ供給とKANJI表示です
- tech-12-memory-map.md — X1のメモリマップ：常駐配置の一覧と簡易図、機種差の注記です
- tech-13-ramdisk.md — RAMDISKとセルアドレス方式：GRAMをそのまま線形ストアに使えない理由と、EMM／GRAM合成裏付けの仕組みの解説です

読み方の目安：全体像は01→02→03→04の順が土台で、言語系（05〜07）とツール系（08）は独立に読めます。09と10は互いに関連します。
- tech-14-cc-toolchain.md — CCとツールチェーン：K&R C、オーバーレイ構成、TLINK／SAR／TMAKEです
- tech-15-wics.md — WICS：インタープリタとコンパイラ、RST 28H面とツール変換です
- tech-16-fs1-ver1.md — FS2と外来形式：階層化、FSMOD差し替え、PATH／LIBPATH、CFIO並行オープンです
- tech-17-jcon-hook.md — 日本語コンソールとフック管理：JCON、HOOKSV、JPリソースの一般化です
- tech-18-kernel-shell.md — カーネルとシェルの概念整理：二層モデル、システムコール、KernelConfigです

- tech-19-dd-mmap.md — dd-mmap：メモリをファイルとして見る根幹機能。MM0:／EM0:／GR0:／SG0:／SYS:、ゾンビ遅延解放、pin 上詰め、生存導線です
- tech-20-execution-forms.md — 実行形式：平坦・TOSR・RREL の三つ巴、生成経路、RREL オーバーヘッド実測です
- tech-21-overlay-process.md — オーバーレイとプロセス：OVLS／OVLMGR、プロセスイメージのファイル化と peek／poke 簡易デバッガです
- tech-22-paging-binary.md — ページングバイナリとオーバーレイの比較検証：協調ゲート形、2KBページ推奨、実バイナリサイズ材料です
- tech-23-kernel-core-diet.md — カーネルコアのサイズ予算：核9,214/9,216バイトの内訳実測、逃がし候補、圧縮と旧経路の判断材料です
- tech-24-pool-buffer-segment.md — プール／バッファのセグメント方式統一：接口統一・台帳非一本化の判断と対象外の理由です

いきなりこの OS 環境に放り込まれた人は、まず tech-19 の「最初に踏む手順（生存導線）」から読んでください。メモリの中身が `dir` で見える、という一点が分かれば、常駐・実行・スワップの話が全部つながります。次に tech-01（シェル）と tech-12（メモリマップ）、実行形式で迷ったら tech-20、大きなプログラムの収め方と止めたプロセスの読み書きは tech-21 です。
