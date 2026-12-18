# OVLMGR：OVLS オーバーレイ容器マネージャ

## 用途

オーバーレイ専用構造 OVLS（interface-spec §3.7.8）の
差し替え・呼び出しを行う外部コマンドです。OVLS 容器は
ファイルヘッダー（32B）＋オーバーレイヘッダー表
（16B／モジュール）を 256B ブロックへ詰めた後ろに、
同サイズモジュール群（ゼロ詰め）が並ぶ形式です。
席は `DDMAP overlay NAME BLOCKS` で確保する MM0:
高位ゾーンのピン留め確保（種別2、サイズクラス
4／8／16／32／64 ブロック、スワップ・移動禁止）で、
差し替えは席を動かさず中身だけを入れ替えます。

- TOSR モジュールは配置時に一度だけ再配置し、トレーラ
  原点を席ページへ更新します。
- 平坦モジュールは容器の記録ロードページが席ページと
  一致する場合のみ差し替えできます。
- RREL モジュールは書換え無しでそのまま実行します。
- 台帳エントリは種別2＋ピンを保ち、世代が進みます。
  参照保持中（acquire 中）の差し替えは拒否します。

## 起動形式

`r ovlmgr` → `g 4000 コマンド ...`（82 引数規約、
引数形式のみ）。成功時は `info` の一覧以外無言です。
終了コードは ARGBUF+63 に入ります。

```
OVLMGR info SRC
OVLMGR swap SRC INDEX|NAME SEATNAME
OVLMGR call SEATNAME
OVLMGR -V
```

`call` は席の記録入口（swap が台帳へ記録）を参照数を
保持して呼びます。実行だけなら `DDMAP exec MM0:SEAT`
も使えます。

## 容器の生成（ホスト）

`tools/mkovl pack OUT.ovl NAME=FILE... [--load PAGE]`
で生成し、`list`／`extract`／`verify` が対になります。
ビルドでは DDOVL（DDHELLO／OVLHELLO の差し替え証明）、
FATOVL（FSMOD FAT16 系）、TSCOVL（TSCM モジュール群）、
CCOVLS（CC オーバーレイ群）を生成・検証します。
FSMOD／TSCM／CC の旧ローダーはそのまま動き続け、
容器化は段階移行です（両方向互換：旧ファイル不変）。

収録は ddmap.d88（OVLMGR＋DDOVL＋FATOVL）。
実機未検証（xmil 実走で検証）。
