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
  `.FSMVEN`／`.FS2MOD`／`.FS2UTL`／`.EPOOL` の遅延
  ロード）で、標準シェル TMSH のプロンプトが出ます。
- 標準常駐モジュールはすべて明示ロードです。
  GTLEDIT はドット無しの `GTLEDIT` として収録して
  あるため起動時には読み込まれず、`r gtledit` で
  明示的に読み込むと行内編集が有効になります
  （履歴モジュール `.HISTMOD` は標準セット外のため
  未収録で、履歴は使えません）。
- ボリュームは平坦な FS0／FS1 形式（現行 ver.0、
  127 エントリ）です。FS2 は TOS では外来形式として
  扱い、階層のある作業ボリューム（RD0 等）や外来盤に
  対して標準コマンドと F 系ツールで操作します。
  1段階階層の FS1 は未実装のため、本盤自身の上で
  `MKDIR`／`DELDIR` は `NOT AN FS2 VOLUME` と明示
  拒否します（`PWD`／`CWD` はルートとして
  `FD0:/` を表示・選択します）。階層操作は FS2 の
  作業・保存ボリューム側で行います。

## 収録物

| 分類 | ファイル |
|---|---|
| 起動系（自動） | .TOSBODY、.SHELL、.EPOOL、.FSMVEN、.FS2MOD、.FS2UTL |
| 標準常駐（明示ロード） | GTLEDIT、RMM、BLINK、MON |
| 標準外部コマンド | PWD、CWD、CD（CWD の別名）、DIR、COPY、DEL、REN、NEWFILE、MKDIR、DELDIR |
| 支援（標準セット外） | FSUTIL、FDIR、FCOPY、FNEW、REBUILD、MKTAPE、MKTOSD |

- DIR と COPY には階層対応の `-r` があります
  （[dir.md](programs/dir.md)、[copy.md](programs/copy.md)）。
- PWD／CWD／MKDIR／DELDIR は FSUTIL 本体に
  サブコマンドを焼き込んだ標準名コマンドです
  （[pwd.md](programs/pwd.md)、[cwd.md](programs/cwd.md)、
  [mkdir.md](programs/mkdir.md)、
  [deldir.md](programs/deldir.md)）。
- 支援枠は外来形式（FS2／CP/M／FAT／Hu-BASIC）の
  閲覧・複写・初期化と、起動媒体の作成です。
  標準セットの判定には含めません。

## 作業環境の構築手順（ユースケース一巡の前半）

```
>i 400                 RD0 を確保（ブロック数は16進）
>r copy
>g 4000 -r 0 1 *       標準セット一式を RD0 へ複写
                       （RD0 は平坦ボリュームのままです）
>r gtledit             行内編集を明示ロード
>r rmm
>g 4000                RMM READY
>r blink
>g 4000                BLINK ON
>r cwd
>g 4000 1 /            カレントを RD0 へ移す
```

以後は盤を編集閲覧盤・言語盤・保存盤へ入れ替えて
RD0 との間で `COPY` する運用です
（[TOS 展示仕様](tos-exhibit-spec.md)ユースケース一巡）。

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

- 1段階階層 FS1 は未実装です。本盤は平坦形式で、
  階層操作は FS2 の作業・保存ボリューム側で行います。
  平坦な本盤から空の RD0 を階層ボリューム化して
  複写する経路は、COPY の既知残件（複写中の
  `DISK ERROR`、後続項目で調査）があるため
  入れていません。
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
