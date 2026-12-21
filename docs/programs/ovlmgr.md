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
も使えます。容器はヘッダー＋モジュール表だけを
読み、モジュール本体はセクタ単位でストリーミング
します（TSCOVL 36KB／CCOVLS 80KB のような
バッファに収まらない容器も swap できます。
チェックサムは席へ触る前に検証し、末尾の
部分セクタはバウンス経由でモジュール末尾より
先を書きません）。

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

## TSCM／CC 席（.OVLSEAT／.CCSEAT）

TSCM モジュール席 0xEFA0 は台帳では `.OVLSEAT`
予約（0xEF–0xFF、17 ブロック）が種別2＋ピン＋
予約のオーバーレイ席で、記録ロードは席基底
0xEFA0、使用可能容量は EP 管理表尾部を除く
4,192B です。CC モジュール席 0xC000 は
`.CCSEAT` 予約（24 ブロック、サイズクラス外の
固定席。プール席／ドライバ常駐域に重なるため
ビットマップは持たず、MM0: 目次のファイル枠は
11 件から 10 件になります）が同じ種別2席です。
TPERL／TASH／TPROLOG も同じマネージャと同じ
0xC000 席を共有します。

実ローダーは OVLMGR 本体を呼ぶ形にはしません
（切替えのたびに常駐本体が追い出されるため）。
FSMOD ベニアと同じく、常駐ローダー自身が席
規律を持ちます：実モジュールロードで世代++、
モジュール実行中は参照保持（外部 swap 拒否）、
ensure ヒットでは世代不変。手動 swap は
`OVLMGR swap TSCOVL FILE .OVLSEAT`／
`OVLMGR swap CCOVLS CC3 .CCSEAT` の形で正式
経路です。TSCM は次回 ensure で `TO`＋id
ヘッダ一致を確認して手動 swap を採用します。
CC モジュールはヘッダを持たないため採用判定が
できず、CC は需要時に再ロードします（手動
swap は配置＋台帳記録のみ）。席への `call` は
`PROGRAM SEAT: INTERNAL DISPATCH ONLY` で拒否
します（dispatch は常駐ローダーの入口スタブ
経由が正）。台帳が無い・メタが v3 でない・席
エントリが無い（切替え前の台帳では `.CCSEAT`
が無い）環境では規律へ参加せず、従来の固定席
ローダーがそのまま動きます。切替え前台帳でも
`.OVLSEAT` は予約として存在するため、TSCM の
世代・参照は記録され、手動 swap だけが種別で
拒否されます。モジュールファイル形式
（`.TSCMOVL` 可変長、`.CCn.OVL`）は不変で、
新旧盤・新旧コードの両方向互換を保ちます。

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
生成・検証のみです。FSMOD／TSCM／CC の実
ローダーは上記のとおり席規律へ接続済みで、
容器は手動 swap の正式経路、モジュール
ファイルはブートストラップ兼両方向互換の
裏付けとして残ります（旧ファイル不変、新容器は
旧ローダーでは読めません）。TSCOVL／CCOVLS の
盤収録は容量判断待ちです。

収録は ddmap.d88（OVLMGR＋DDOVL＋FATOVL）。
実機未検証（xmil 実走で検証）。
