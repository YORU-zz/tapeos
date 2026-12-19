# PROCMGR：プロセスイメージのファイル化と簡易マルチタスク受け皿

## 用途

実行中のプログラム（本体＋ヒープ＋スタック）を
MM0: 上の1ファイルとして扱うための管理コマンドです
（interface-spec §3.7.8）。原作第31話の構想
（本体・スタック・ヒープをファイル名で扱い、DIR で
使用状況を確認し、削除や先読みをする）と、簡易
マルチタスク実験の受け皿が核です。デバイス名、
PROC 形式、yield ベクタの作法は再現側の味付けです。

プロセスは台帳種別7の MM0: ファイルで、中身は
次の形です。

```
+0    PROC ヘッダー（256B、1ブロック）
+256  本体（RREL 形式がプロセス形式。平坦も可）
      ヒープ（RREL 本体内のヒープ領域）
末尾  スタック（256B、末尾から下向き）
```

ヘッダーには版・状態・本体種別・ブロックシフト
（現行8＝256B、将来変更可能な記録）・本体／
ヒープ／全体サイズ・配置先・保存状態
（PC・SP・IX・IY・AF/BC/DE/HL と裏レジスタ・
RST 18H ベクタとベースセル）・終了コード・
yield 回数・名前が入ります。残りは予約で、
将来の拡張に耐える形です。

切替は協調型です。子プログラムが yield ベクタ
（4003H）を CALL すると、その時点の機械状態が
ヘッダーへ保存され、状態は SUSPENDED になって
シェルへ戻ります。`resume` は保存状態を復元して
続きを実行します。停止中のプロセスはただの
ファイルなので、`DDMAP dir mm0:` で見え、
`DDMAP del`／`swapout`（EM0: への退避コピー）／
`get`／`put` の対象になります。複数の停止中
プロセスが MM0: に共存し、任意の順で再開できます
（簡易マルチタスクの受け皿。前面で走るのは1つ）。

停止中プロセスのバイト列は `peek`／`poke` で
上書きモードに読み書きできます。割り込み等で
止めた実行中プロセスをファイルとして読み書き
できれば、それだけで簡易デバッガになる、という
形の第一歩です（現行の停止手段は協調 yield。
割り込みによる強制停止は後続層です）。

## 起動形式

`r procmgr` → `g 4000 コマンド ...`（82 引数規約、
引数形式のみ、配置は 0x4000 固定）。成功時は
無言で、`list`／`info`／`peek` と子の出力だけが
表示されます（`-V` はバナーのみ）。終了コードは
ARGBUF+63 に入り、`run`／`resume` は子が終了
したとき子のコードを、yield したとき 0 を返します。

前提として DDMAP の初期化と、MM0: の連続空きが
要ります。席占有中でも低位空きゾーン
（0x0700–0x19FF、19 ブロック）へ入るプロセスは
そのまま起動でき、大きいものは `DDMAP seat release`
で席ゾーンをファイルへ返してから使います。確保は
高位ゾーン上詰めです。

```
PROCMGR run SRC NAME     SRCをプロセスとして起動
PROCMGR resume NAME      停止中プロセスを再開
PROCMGR list             プロセス一覧（名前 状態 サイズ）
PROCMGR info NAME        状態・PC・SP・ヒープ位置・yield回数
PROCMGR kill NAME        停止中／終了プロセスを削除
PROCMGR peek NAME OFFSET イメージの1バイトを16進表示
PROCMGR poke NAME OFFSET VALUE
                         イメージの1バイトを上書き（無言）
```

NAME は10文字までで、`MM0:NAME` 形式も受けます。
OFFSET はファイル先頭からの10進オフセットです
（ヒープ先頭は `info` の HEAPOFF）。状態は
READY／RUNNING／SUSPENDED／DONE です。終了した
プロセスも DONE として残り、`kill` で消えます
（削除・先読みという原作の操作感）。

子の作法：RREL 形式（[rrel.md](rrel.md)）で書き、
止まりたい所で `CALL 4003H` します。yield から
戻ったときレジスタは yield 時点のままです。
本体が RET すれば終了です。平坦形式も起動
できますが、配置先に依存しないコードである
ことが前提です（再配置はしません）。

## 実行例（ddmap.d88）

```
> r ddmap
> g 4000 init
> r ddmap
> g 4000 seat release
> r procmgr
> g 4000 run procsamp task1
PROC START C=0
> r procmgr
> g 4000 list
TASK1 SUSPENDED 1280
> r procmgr
> g 4000 peek task1 776
01
> r procmgr
> g 4000 poke task1 776 7
> r procmgr
> g 4000 resume task1
PROC RESUMED C=7
> r procmgr
> g 4000 resume task1
PROC DONE C=8
> r procmgr
> g 4000 kill task1
```

PROCSAMP はヒープのカウンタを増やしながら2回
yield する RREL サンプルです。停止中にカウンタ
（オフセット776）を 7 に書き換えると、再開後の
表示にそのまま現れます。

## 対称性・網羅性

| 操作 | 形 |
|---|---|
| 起動／再開 | run／resume |
| 停止 | 子の yield（4003H） |
| 一覧／詳細 | list／info（DDMAP dir でも見える） |
| 削除 | kill（DDMAP del でも可） |
| 読み／書き | peek／poke（上書きモード） |
| 退避／先読み | DDMAP swapout／swapin、get／put |
| 状態表示 | READY／RUNNING／SUSPENDED／DONE |

## 注意・制限

- 切替は協調型のみです。yield しないプログラムは
  止められません。割り込みによる強制停止と
  プリエンプティブな切替は後続層です。
- スタックは256B固定です。深い再帰や大きな
  ローカルは入りません。
- `swapout` で EM0: へ退避したプロセスは台帳
  種別がスワップ格納（6）に変わります。`swapin`
  後はヘッダーの PROC 署名で判定して種別7へ
  戻しますが、swapin の配置先は低位ゾーンのため、
  席ゾーンへ戻った像は常駐モジュールの再ロードで
  上書きされることがあります。その場合は
  `resume`／`info` が NOT A PROCESS IMAGE で
  清潔に拒否します。再開時の再配置は PC・SP・
  IX・IY のみで、スタック内の戻り番地は書き換え
  ません（移動後の再開は、スタックに戻り番地が
  残っていない yield 点でのみ安全です）。
- 席解放後に席ゾーンへ置いたプロセスは、後始末
  報告をしていない常駐の再ロードで壊れることが
  あります（DDMAP の席解放と同じ注意）。
- 本体サイズ上限は読み込みバッファの都合で
  約9.8KBです。単一ファイル64KB上限とは別です。
- 実機未検証です（xmil 実走で検証）。

## 収録ディスク

- `ddmap.d88`（PROCMGR＋PROCSAMP）

## 関連文書

- [ddmap.md](ddmap.md)
- [rrel.md](rrel.md)
- [interface-spec §3.7.8](../interface-spec.md)
