# OVLMGR：OVLS／OVLA オーバーレイ容器マネージャ

## 用途

オーバーレイ専用構造 OVLS と、オーバーレイ付き
単一ファイル OVLA（interface-spec §3.7.8）の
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

## OVLA オーバーレイ付き単一ファイル（2026-12-22）

ページングバイナリの元アイディア「オーバーレイ
ファイルを本体にくっつける」の実装です。本体と
オーバーレイモジュール群を1ファイルにまとめ、
オーバーレイ持ちコマンドのファイル管理（コピー・
配布・盤収録）を1ファイルで済ませます。

形式は OVLS と同じヘッダー幾何の拡張です。
ファイルヘッダー 32B（マジック `OVLA`、版1、
ブロックシフト記録、モジュールサイズ／件数、
表オフセット、席クラス、ロードページ、
チェックサム）の後ろに本体記述子 16B（本体
サイズ・ロードアドレス・入口オフセット・種別
flat／TOSR／RREL・チェックサム・本体パディング
ブロック数）が入り、オーバーレイヘッダー表
（16B／モジュール、表オフセット 48）を 256B
ブロックへ詰めた後ろに、本体（256B ブロックへ
零パディング）、同サイズモジュール群が並びます。
モジュール i の位置は
`ヘッダー＋本体パディング＋i×モジュールサイズ`
で、席・世代・参照の規律は OVLS と同一です。

実行経路は2つに分かれます。

- 本体実行：システムローダー PATHRUN `-x 名前`
  が先頭セクタの OVLA ヘッダーを読み、本体だけを
  記録ロードアドレスへ読んで実行します（平坦は
  記述子入口、TOSR は従来どおり実行時再配置、
  RREL は書換え無し。読込形式（DESTHEX 指定）も
  本体だけを置きます）。オーバーレイ部分は
  メモリへ読みません。
- 差し替え：`OVLMGR info／swap／call` が同一
  ファイルを名前で開き直し、本体の後ろの
  モジュール群から差し替えます。info は本体行
  （`BODY SIZE … LOAD … ENTRY +… KIND …`）も
  表示します。

ファイルハンドル渡しは採用しませんでした。
根拠：exec を跨いで生きるファイルハンドル接口が
現行に無く（ARGBUF の引数・終了コードのみ）、
TSCM／CC の実ローダーもモジュールファイルを
名前で開き直すのが既存規約だからです。開き直し
方式なら核・前面を太らせず、PATHRUN（外部
ローダー）と OVLMGR（外部コマンド）だけで
閉じます。カーネル核は逼迫しているため、この
分担が前提です。

実例は ddmap.d88 の `OVLDEMO`（平坦本体 56B＋
DDHELLO／OVLHELLO モジュール）です。

```
r pathrun
g 4000 -x OVLDEMO            → OVLDEMO BODY @40
r ovlmgr
g 4000 info OVLDEMO          → 本体行＋モジュール一覧
r ddmap
g 4000 overlay SEAT 4
r ovlmgr
g 4000 swap OVLDEMO DDHELLO SEAT
g 4000 call SEAT             → DDHELLO @（席ページ）
```

対称性・網羅性・ユースケースのマトリクス：

| 操作 | OVLS 容器 | OVLA 単一ファイル | 備考 |
|---|---|---|---|
| 生成（pack／attach） | ○ mkovl pack | ○ mkovl attach | 本体種別は自動判定、--body-load／--body-entry 上書き可 |
| 一覧（list／info） | ○ | ○（本体行付き） | |
| 抽出（extract） | ○ モジュール | ○ モジュール＋`BODY` | |
| 分解（detach／unpack） | －（本体が無い） | ○ 本体＋OVLS 容器へ戻る | 往復でバイト一致 |
| 検証（verify） | ○ | ○（本体チェックサム・パディング含む） | |
| 本体実行 | ×（容器は実行形式でない） | ○ PATHRUN `-x` 本体のみ | 前面 `r` 直接読込は空きセル（下記） |
| swap／call | ○ | ○ 同一ファイルから | 席規律同一 |
| 旧→新（旧ファイル＋新コード） | ○ 不変 | － | DDOVL 等の別容器・別モジュール経路は残置 |
| 新→旧（新ファイル＋旧コード） | － | × 旧 PATHRUN はヘッダーを本体として読む／旧 OVLMGR はマジック不一致で定義済み失敗 | 破壊的変更ではなく新規形式。旧盤・旧コードの動作は不変 |

空きセルと理由：

- 前面 TMSH の `r 名前` 直接読込と `g 4000`
  連続実行（LASTPROG）は OVLA 非対応です。
  前面は核側で容量逼迫のため太らせず、PATHRUN
  `-x`（TISH 外部実行フォールバックも同経路）を
  正規ローダーとします。PATHRUN は OVLA 実行時に
  LASTPROG 記録を消すので、誤ってヘッダーを
  再実行することはありません。
- 本体実行中の自己差し替え（本体が自分の
  オーバーレイを swap する接口）はありません。
  OVLMGR は 0x4000 の外部コマンドで本体と席を
  共有するため常駐できません。差し替えは
  シェル経由の OVLMGR 呼び出し（開き直し）が
  正規形で、常駐マネージャー化は後続層です。
- テープ（FS1T／MT）上の OVLA 直接実行・swap は
  未対応です。PATHRUN／OVLMGR のセクタ読みは
  FD／RAMDISK 前提で、テープはアーカイブ経由
  （DDMAP put／get と同じ領分）です。
- 本体が 64KB 超・モジュール席クラス超は形式
  上限です（本体サイズ u16、席クラス最大
  64 ブロック）。それ以上はページング
  （tech-22、PGB1）の領分で、OVLA と共存します。

## 容器の生成（ホスト）

`tools/mkovl pack OUT.ovl NAME=FILE... [--load PAGE]
[--entry N]` で生成し、`list`／`extract`／`verify`
が対になります（`--entry` は入口オフセット記録、
FSMOD 容器は入口表先頭の 8）。OVLA は
`tools/mkovl attach OUT BODY NAME=FILE...
[--body-load ADDR] [--body-entry N]` で生成し、
`detach FILE BODYOUT [OUT.ovl]` が逆操作、
`extract FILE BODY OUT` で本体だけも取り出せます。
`list`／`verify` は両形式を受けます。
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

収録は ddmap.d88（OVLMGR＋DDOVL＋OVLDEMO＋FATOVL）。
OVLA 対応で PATHRUN が +2 レコード、OVLMGR が
+2 レコード育ち、空き0だった root.d88 は MORE
（LESS 残置、MORE は shell／tools／uni に残存）、
uni2.d88 は CPMGST（shell に残存）が外れました。
実機未検証（xmil 実走で検証）。
