# TOS 標準セット盤 tos.d88／tos.cmt（root 盤 TOS 版）

`images/tos.d88` は、[TOS 展示仕様](tos-exhibit-spec.md)の
標準セットを収めた TOS 起動盤です。DOS 側の
[root 盤 root.d88](root-disk.md)に対する TOS 版で、
2026-12-21 に追加しました。同じ標準セットは
テープイメージ `images/tos.cmt`（WAV 版
`images/tos.wav`）にも収録しています。

**実機での動作は未検証です**（エミュレータ xmil で確認）。

## 起動時の姿

- INIT はありません（`.INIT`／`INITRC` を収録しません）。
  起動時に自動で読み込まれるのはコアサービス層まで
  （`.TOSBODY`／`.SHELL` と、FS／MM に必要な
  `.FSMVEN`／`.FS1MOD`／`.FS1WRT`／`.FS1UTL`／`.FS2MOD`／`.FS2UTL`／`.EPOOL` の遅延
  ロード）で、標準シェル TMSH のプロンプトが出ます。
- 標準常駐モジュールはすべて明示ロードです。
  GTLEDIT はドット無しの `GTLEDIT` として収録して
  あるため起動時には読み込まれず、`r gtledit` で
  明示的に読み込むと行内編集が有効になります
  （履歴モジュール `.HISTMOD` は 2026-12-23 に収録
  しました。履歴は EMM と `.EPOOL` がある場合に
  有効で、無い環境では従来どおり無効です）。
- ボリュームは FS1 形式（TOSD＋階層1段階・127
  エントリ、2026-12-21 実装。interface-spec §3.7.9）
  です。本盤自身の上で `MKDIR`／`DELDIR`／`CWD`／
  `DIR -r`／`COPY -r` が動きます。FS2 は TOS では
  外来形式として扱い、一般階層の作業ボリュームや
  外来盤に対して標準コマンドと F 系ツールで操作します。
  旧コードで本盤を開くとルート読取り専用になります。

## 収録物

| 分類 | ファイル |
|---|---|
| 起動系（自動） | .TOSBODY、.SHELL、.EPOOL、.FSMVEN、.FS1MOD、.FS1WRT、.FS1UTL、.FS2MOD、.FS2UTL |
| 標準常駐（明示ロード） | GTLEDIT、RMM、BLINK、MON |
| 標準外部コマンド | PWD、CWD、CD（CWD の別名）、DIR、COPY、DEL、REN、NEWFILE、MKDIR、DELDIR |
| 支援（標準セット外） | FSUTIL、FDIR、FCOPY、FNEW、REBUILD、MKTAPE、MKTOSD、GRAMSV、GWDRV、RDGTST、TVI（スクリーンエディタ、2026-12-23 追加）、.HISTMOD（履歴、2026-12-23 追加） |

- DIR と COPY には階層対応の `-r` があります
  （[dir.md](programs/dir.md)、[copy.md](programs/copy.md)）。
- PWD／CWD／MKDIR／DELDIR は FSUTIL 本体に
  サブコマンドを焼き込んだ標準名コマンドです
  （[pwd.md](programs/pwd.md)、[cwd.md](programs/cwd.md)、
  [mkdir.md](programs/mkdir.md)、
  [deldir.md](programs/deldir.md)）。
- 支援枠は外来形式（FS2／CP/M／FAT／Hu-BASIC）の
  閲覧・複写・初期化と、起動媒体の作成です。
  標準セットの判定には含めません。GRAMSV／GWDRV は
  `i g`（GRAM 合成 RD0）がドライブ 0 から読み込むため
  本盤に収録しています（2026-12-22。無いと X1+GRAM
  縮小構成で RD0 を確保できませんでした）。RDGTST は
  その自己点検用です。テープ版には収録しません
  （`i g` の読み込み元は FD ドライブ 0 のみです）。

## 作業環境の構築手順（ユースケース一巡）

2026-12-22 に X1+GRAM 縮小構成と X1turboZ フル構成の
両方で xmil 実走検証しました（実機未検証）。RD0 は
どちらも最大 64KB（`i` の表示 `MAX 0100` ブロック）
で、標準セット全件＋エディタ＋SCI／SCC は同時には
収まりません。選択複写と段階削除が正規手順です。

### X1+GRAM 縮小構成

GRAM 合成は 256 ブロック（64KB）まで使えますが、
後半 64 ブロック（セグメント B）は 0x9000 席
モジュールや 0xB2C0 オーバーレイ（`.SCCOVL`／
`.SCIOVL6`）の配置領域と重なります。縮小手順では
`i g a0`（160 ブロック＝40KB、RD0 既定サイズ。
2026-12-23 確定）で確保し、GRAM の残り 32 ブロックと
セグメント B（メインメモリ側）を作業領域として
空けておきます。

```
>i g a0                GRAM 合成 RD0 を確保（既定40KB）
>r gtledit             行内編集を明示ロード（読むだけ）
>n i                   メインメモリプール初期化
>r rmm
>g 4000                RMM常駐
>r blink
>g 4000                カーソル点滅（BLINK ON表示）
>r copy
>g 4000 0 1 copy del newfile tvi
                       標準コマンドの選択複写
>u 1                   カレントを RD0 へ
（images/edas.d88 へ入替え）r copy → g 4000 0 1 edas
                       編集（EDAS／TVI）
>r del
>g 4000 1 edas tvi     40KBに収める段階削除
（images/smallc.d88 へ入替え）r copy → g 4000 0 1 sci .sciovl6
（保存盤 images/tos.d88 へ入替え）r copy → g 4000 0 1 fib.c
                       SCI 実行
>r del
>g 4000 1 sci .sciovl6
（images/smallc.d88 へ入替え）r copy → g 4000 0 1 scc .sccovl
（保存盤 images/tos.d88 へ入替え）SCC コンパイル（g 4000 fib.c hello）→ 実行
>r copy
>g 4000 1 0 fib.c hello
                       成果物を保存盤へ
```

盤を入れ替えた後の `r copy` は RD0 上の COPY を
読みます（カレントは RD0 のまま）。SCI の `-s`
実行形は `sci`＋`.sciovl6` で足りますが、対話形
（REPL）は `.sciovl`／`.sciovl2`／`.sciovl3` も
カレントドライブに必要で、無いとエラー7に
なります（2026-12-23 人柱指摘）。対話形を使う
場合は EDAS／TVI を段階削除してから
`g 4000 0 1 sci .sciovl .sciovl2 .sciovl3 .sciovl6`
と複写してください。SCC は `scc`＋`.sccovl`
（`.OBJ` 出力時のみ `.sccobj` も）が必要です。
引数形 `g 4000 fib.c hello` で対話なしに
コンパイルできます（2026-12-23 追加）。SCI／SCC の
ソース・オーバーレイ・出力はカレントドライブに
追随します（2026-12-22。従来は FD 固定で、言語盤を
抜くとエラー 7 になりました）。

### X1turboZ フル構成

```
>i 100                 EMM 裏付け RD0 を確保（64KB）
>r gtledit             行内編集を明示ロード（読むだけ）
>n i                   メインメモリプール初期化
>r rmm
>g 4000                RMM常駐
>r blink
>g 4000                カーソル点滅（BLINK ON表示）
>r copy
>g 4000 -r 0 1 copy del newfile cwd mkdir deldir
>u 1                   カレントを RD0 へ
（以下、縮小構成と同じ段階手順）
```

`i 400`（256KB）は現行 xmil の EMM 容量では
確保できません。`i` で `MAX` を確認してから
確保してください。標準セット全件の `COPY -r 0 1 *`
も RD0 64KB には収まりません（本盤の収録物は
約 185KB）。

### RD0 を FS1 階層ボリュームにする手順

`i`（`i 100`／`i g a0`／`i m …`）で初期化した RD0 は
平坦な FS0 形式で、そのままでは MKDIR は
`NOT A HIERARCHY VOLUME` で拒否されます。FS1 化の
ゲスト側手順は2経路あります（2026-12-22 整備、
xmil 実走確認・実機未検証）。

1. **COPY `-r` 選択複写（推奨）**: 空の RD0 へ FS1 の
   本盤から `-r` 付きで複写すると、宛先が自動で FS1 に
   整形されてからファイルが入ります。上のフル構成の
   `g 4000 -r 0 1 copy del newfile cwd mkdir deldir`
   がその形で、複写後の RD0 では MKDIR／CWD／PWD／
   DELDIR がそのまま動きます。縮小構成でも
   `g 4000 -r 0 1 copy del newfile` と `-r` を付ければ
   同じです（データ開始が1ブロック後退する分、
   使える容量は FS0 より256バイト減ります）。
   `-r` の無い通常複写は従来どおり平坦 FS0 のままで、
   縮小一巡の従来手順は変わりません。空でない FS0
   宛先は整形されません（平置きのまま）。
2. **FSUTIL 明示整形**: 複写前に空の RD0 を整形します。

   ```
   >i 100                 （または i g a0）
   >r fsutil
   >g 4000 1 format fs1   RD0 を FS1 に整形（破壊的・成功時無言）
   ```

   整形でそのドライブのカレントディレクトリは
   ルートに戻ります。RD1（ドライブ2）は形式上同じ
   指定ができますが、現行 xmil では RD1 への消費者
   アクセス（DIR／COPY／FSUTIL）自体が `NO TOSD DISK`
   等で失敗する既存不具合があり、FS1 化も
   `DISK ERROR` になります（2026-12-22 実測。
   RD0 の手順とは別項目で切り分けが必要です）。

`cwd 1 work` のように CWD で RD0 のサブディレクトリへ
移るとカレントドライブも RD0 に切り替わります。
その後 FD 上のプログラムを `r` で読む場合は先に
`u 0` で FD へ戻すか、RD0 へ複写済みのコマンドを
使ってください。

### 空きセル
- MCED／SCED はファイルを開けません
  （`NOT FOUND`／`FILE TOO BIG`、2026-12-22 実測）。
  編集は EDAS か、本盤収録の TVI（スクリーン
  エディタ、`r tvi` → `g 4000 ファイル名`）で
  行ってください（2026-12-23）。
- テープ単独では GRAM 合成 RD0 を確保できません
  （`i g` は FD の GRAMSV／GWDRV を読みます）。
  テープ起動後に本盤を入れれば `i g a0` が使えます
  （実走確認済み）。
- PWD／CWD／MKDIR／DELDIR／DIR／REN は縮小構成の
  RD0 には複写しません（容量のため。RD0 自体は
  `-r` 選択複写で FS1 化できますが、階層コマンドを
  載せる容量は EDAS／SCI／SCC と競合します。一覧は
  TMSH の `f`、ドライブ切替えは `u` で行います）。

## テープイメージ tos.cmt／tos.wav

- 先頭は IPL の CMT ブートで読まれる核
  （`tapeos.cmt` と同形）で、続いて `.SHELL`、
  `.EPOOL` と標準セット全件（GTLEDIT／RMM／BLINK／
  MON／PWD／CWD／CD／MKDIR／DELDIR／DIR／COPY／DEL／
  REN／NEWFILE）が通常のテーププログラムとして
  並びます。TMSH の `t 名前` で名前指定ロード
  できます（例 `t rmm` → `g 4000`）。
- テープ単独で起動できます（2026-12-21）。核は
  FD の `.INIT`／`.SHELL` を先に試し、どちらも
  読めなければテープの次のプログラムを前面として
  読みます。IPL の CMT ブート直後はテープヘッドが
  核データの直後にあるため、2番目の `.SHELL`
  （ロードアドレス 0x4000、入口 JP 2本を検証）が
  読まれて TMSH プロンプトまで到達します。FD は
  不要です（xmil で FD イジェクト状態の実走確認、
  実機未検証）。MKTAPE で作るテープ（核＋`.SHELL`
  ＋…）も同じ経路で起動します。
- 逆に FD 起動で前面が欠けた盤では、最小モニタへ
  落ちる前にテープの次プログラムを試すため、
  テープ信号が無いと読取タイムアウト（約1秒）分
  モニタ到達が遅れます。次プログラムが前面像で
  ないテープ（`tapeos.cmt` のように次が無い場合を
  含む）では従来どおり最小モニタへ落ちます。
- テープ起動では `.FSMVEN`／`.FS2MOD`／`.FS2UTL`／
  `.EPOOL` は自動ロードされません（FD からの遅延
  ロードのみ）。システムファイル入りの FD を
  入れれば需要時に読み込まれます。前面復元の
  媒体層も FD のみで、テープからの再読込は
  しません（RAMDISK 退避層と EMM 黄金コピー層が
  通常の復帰を担います）。
- テープは旧式の追加保存とアーカイブ用で、
  ブロック単位ランダムアクセスや直接実行は
  しません（TOS 凍結範囲）。

## 制限・空きセル

- FS1 の階層は1段階までです（2段階目は明示エラー）。
  空の宛先への `COPY -r` は、一括（`*`）・
  ディレクトリ・選択ファイルのいずれでも、元が FS1
  なら宛先も FS1 に自動整形します（2026-12-22。
  選択ファイル形は同日に追加）。`-r` の無い通常複写と
  空でない宛先は整形しません。FS2 元を複写する場合は
  宛先が FS2 に自動整形されます。明示整形は
  `FSUTIL [0|1|2] format FS1|FS2` です（上記手順）。
- HISTMOD（履歴）、JCON／IME、言語棚、エディタは
  未収録です。編集閲覧盤・言語盤を別に使います。
- DOS 側の起動盤（root／shell／uni 等）は TOS 起動盤
  ではないため、標準セットの収録対象外です。
  TOS フォーク時点で各 TOS 盤へ同じセットを
  含めるのが展示仕様の定めです。
- テープ起動時のコアサービス層（FS2／EPOOL）の
  自動ロードと、前面復元媒体層のテープ対応は
  空きセルです（上記）。
- 実機未検証です（エミュレータ xmil で確認）。
