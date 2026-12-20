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

## FSMOD 席（.DRIVER）

FSMOD モジュール席 0xD000 は、dd-mmap 台帳では
`.DRIVER` 予約（16 ブロック）が種別2＋ピン＋予約の
オーバーレイ席になっています（interface-spec
§3.7.3）。FSMOD 容器（FS2OVL／FATOVL／SOSOVL／
MNXOVL／CPOVL、平坦 0xD000、入口表 +8）を
`OVLMGR swap FATOVL FATMOD .DRIVER` のように手動
swap でき、核ベニアは次回 ensure でヘッダ一致を
確認してそのモジュールを採用します。ベニア自身の
ensure ロード／主モジュール EMM 復元も同じ席規律
（世代++、実行中参照保持。オーバーレイ dispatch
尾部の復元は世代を進めません）で記録されるため、
モジュール実行中
の外部 swap は拒否されます。dispatch 自体は核
ベニア経由が正であり、この席への `call` は
`FSMOD SEAT: KERNEL DISPATCH ONLY` で拒否します。
台帳が無い環境では従来の固定席ローダーがそのまま
動きます（ブートストラップ）。

## 容器の生成（ホスト）

`tools/mkovl pack OUT.ovl NAME=FILE... [--load PAGE]
[--entry N]` で生成し、`list`／`extract`／`verify`
が対になります（`--entry` は入口オフセット記録、
FSMOD 容器は入口表先頭の 8）。
ビルドでは DDOVL（DDHELLO／OVLHELLO の差し替え証明）、
FSMOD 全形式容器（FS2OVL／FATOVL／SOSOVL／MNXOVL／
CPOVL）、TSCOVL（TSCM モジュール群）、
CCOVLS（CC オーバーレイ群）を生成・検証します。
盤収録は FATOVL のみ（ddmap.d88）で、他形式容器は
生成・検証のみです。TSCM／CC の旧ローダーはそのまま
動き続け、容器化は段階移行です（両方向互換：旧
ファイル不変）。FSMOD は上記のとおり席規律へ
接続済みです。

収録は ddmap.d88（OVLMGR＋DDOVL＋FATOVL）。
実機未検証（xmil 実走で検証）。
