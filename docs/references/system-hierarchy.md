# TapeOS システム階層図（現状／将来像）

2026-12-13 作成、2026-12-25 改訂（棚卸しB42）。材料：
interface-spec §11「層構造とシェルサービス層」、公開 docs、
2026-12-25 時点の実装状態。旧版は 247〜250 を「検討」と
記していましたが、いずれも実装済みのため現状側へ移し、
dd-mmap 層を図本体へ組み込みました。

層の数え方は interface-spec §11 に従う：下から第0層コア、
第1層 IOCS、第2層シェル（＋シェルサービス層）、第3層ドライバ、
第4層互換レイヤ、第5層言語、第6層バインディング、第7層アプリ。
247 のシステムコール層と dd-mmap メモリ台帳層は、第2層と
第3層の間にあるコアサービス層（第2.5層）として描きます。

状態表記：実装・公開済み／キュー投入済み／
ロードマップ登録済み未投入／検討段階で未確定／
作業希望（記録のみ）。

---

## 1. 現状（2026-12-25）

### 1.1 Mermaid

```mermaid
flowchart TB
subgraph L7["第7層 アプリ"]
CALC["CALC 表計算＋モジュール群"]
MDV["MDV Markdownビューア"]
FILTER["フィルター族 awk/sed/grep/wc 等"]
FILEOP["ファイル操作系 DIR/COPY/DEL 等"]
GAME["ゲーム MATCH3/VSHOOT 等"]
WP["日本語ワープロ 45（登録のみ）"]
end
subgraph L6["第6層 バインディング／言語ライブラリ"]
CFIO["CFIO 共通ファイル接口（版9）"]
SCMCALL["Scheme呼出 scmeval/scmcall＋統一ABI 249<br/>CC消費者済み、SmallC消費者は後続"]
CLIB["clib（CC/SCC共通、SCCLIB.A）"]
end
subgraph L5["第5層 言語"]
LANG["TinyBASIC / SmallC(SCC/SCI) / CC・CPP<br/>TSCM・TSCMSH / YAHBI / WICS"]
SHELF["Tiny言語棚 Perl/Python/JS/Forth/HSP/Julia<br/>Lua/Go/Erlang/Oz/Lucid/Rust/Prolog/古典/CASL II"]
EDIT["SCED/MCED/KSCED/TVI"]
ASM["EDAS/NEWASM/DISASM/TLINK/TMAKE"]
end
subgraph L4["第4層 互換レイヤ（ラッパー）"]
SOS["S-OSラッパー"]
CPM["CP/Mラッパー"]
end
subgraph L3["第3層 ドライバ"]
FMT["形式層 FS0/FS1/FS2・FAT・CP/M・Hu-BASIC・minix"]
DEV["/DEV デバイス層・USE/DEVCTRL"]
DRV["JCON/HOOKSV・MMLDRV/SEDRV・GGDRV/GRAMSV<br/>HDDRV(HD0:)・シリアル/PTY・プリンタ"]
end
subgraph L25["第2.5層 コアサービス層"]
SYS247["247 システムコール層 RST 08H＋番号<br/>IOCS席/シェルサービス/FS2/ENV"]
DISP248["248 ディスプレイ層 60H-63H<br/>グラフィック層 70H-71H"]
PSG250["250 PSG層 80H-82H／PCG層 90H-91H"]
PM["PM層 A0H-A1H（PM_EXEC/PM_INFO）"]
DDMMAP["dd-mmap メモリ台帳 MM0:/EM0:/EM1:/GR0:/SG0:/SYS:<br/>OVLA/OVLMGR・PROCMGR・FEM"]
end
subgraph L2["第2層 シェル＋シェルサービス層"]
FRONT["CLI前面 TMSH（差し替え可能、TISH/TSCMSHも前面候補）"]
SVC["シェルサービス表（247番号空間と共存）"]
FSRES["FS常駐層＋書込みサービス"]
EPOOL["EMMプール・名前参照 NMADR"]
end
subgraph L1["第1層 IOCS"]
IOCS["IOCS呼出テーブル（互換として残存）"]
end
subgraph L0["第0層 コア（エミュレータ／IPL）"]
XMIL["xmil X1（EMM 16MB・RS-232C）"]
Q88["QUASI88 PC-8801"]
EMUZ["CSCP EmuZ MZ"]
WASM["WASM版X1（公開は19判断待ち）"]
end
L7 --> L6 --> L5
L5 --> L4
L5 --> L3
L4 --> L25
L3 --> L25
L25 --> L2 --> L1 --> L0
FRONT --> SVC
DDMMAP --> EPOOL
```

### 1.2 ASCII

```
第7層 アプリ
CALC(+モジュール) MDV フィルター族 ファイル操作系 ゲーム群
[ワープロ45:登録のみ]
第6層 バインディング
CFIO(版9) scmeval/scmcall+統一ABI249(CC消費者済み)
clib(CC/SCC共通)
第5層 言語
TinyBASIC SmallC(SCC/SCI) CC/CPP TSCM/TSCMSH YAHBI WICS
Tiny言語棚(Perl/Python/JS/Forth/HSP/Julia/Lua/Go/Erlang/
Oz/Lucid/Rust/Prolog/古典言語/CASL II)
SCED/MCED/KSCED/TVI EDAS/NEWASM/DISASM/TLINK/TMAKE
第4層 互換レイヤ
S-OSラッパー CP/Mラッパー
第3層 ドライバ
形式層 FS0/FS1/FS2・FAT・CP/M・Hu-BASIC・minix
/DEV・USE/DEVCTRL JCON/HOOKSV MMLDRV/SEDRV GGDRV/GRAMSV
HDDRV(HD0:ファイル層) シリアル/PTY(DTERM/SXFER) プリンタ
第2.5層 コアサービス層
247 システムコール層(RST 08H+番号、IOCS表と共存)
248 ディスプレイ層/グラフィック層 250 PSG層/PCG層
PM層(PM_EXEC) dd-mmap台帳(MM0:/EM0:/EM1:/GR0:/SG0:/SYS:)
OVLA/OVLMGR PROCMGR FEM(全メモリ統一管理)
第2層 シェル＋シェルサービス層
CLI前面 TMSH(差し替え可能) シェルサービス表 FS常駐層
EMMプール・名前参照
第1層 IOCS
呼出テーブル(互換残存)
第0層 コア
xmil(X1) QUASI88(PC-8801) CSCP EmuZ(MZ) WASM(19判断待ち)
```

### 1.3 層ごとの現状説明

- **第0層 コア**：機種そのもの。xmil は EMM 16MB・RS-232C 等の
自家パッチ入り。WASM 版は単体動作まで済み、公開は 19
パッケージ判断待ちです。
- **第1層 IOCS**：呼出テーブル固定配置が契約で、互換として
残存します。247 の番号形式でも席の入口を実行するため、
フック（入口差し替え）は両形式で効きます。
- **第2層 シェル＋シェルサービス層**：核（カーネル）＋
CLI 前面 TMSH に分離済みで、前面は差し替え可能です。
シェルサービス表は 247 番号空間（40H〜5FH）と共存します。
- **第2.5層 コアサービス層**：247 システムコール化
（RST 08H＋インライン番号）、248 ディスプレイ／
グラフィック分離、250 PSG／PCG サービス、PM
（プロセス実行サービス）はいずれも実装済みです。
dd-mmap（2026-12-18 常駐化）のメモリ台帳層
MM0:／EM0:／EM1:／GR0:／SG0:／SYS: の上に OVLA
オーバーレイとプロセスイメージが乗り、FEM が
全メモリ統一管理を担います。詳細は tech-19〜21 を
参照してください。
- **第3層 ドライバ**：形式層は FS0（平坦127件）／
FS1（1階層）／FS2（一般階層・16文字名）と外来形式
（FAT・CP/M・Hu-BASIC・minix）が揃い、HD0: ファイル層
（2026-12-24）も実装済みです。表示系は JCON／HOOKSV、
音楽・効果音は MMLDRV／SEDRV、/DEV と USE／DEVCTRL が
デバイスの着脱を担います。
- **第4層 互換レイヤ**：S-OS／CP/M ラッパー。
本体は同梱せず利用者調達です。
- **第5層 言語**：BASIC／C（SmallC・CC）／Scheme／
YAHBI／WICS に加え、Tiny 言語棚（Perl・Python・
PocketJS・Forth・HSP・Julia・Lua・Go・Erlang・Oz・
Lucid・Rust・Prolog・古典言語・CASL II）が並びます。
数値塔の BCD は見送り確定（2026-12-17）で型予約のみです。
- **第6層 バインディング**：CFIO で外来形式対応を
言語横断で共有します。249 統一 ABI（ゲート版数7）は
CC 消費者まで済みで、SmallC 等の消費者追随は後続です。
- **第7層 アプリ**：CALC、MDV、フィルター族、
ファイル操作系、ゲーム群が済み。ワープロ 45 は登録のみです。

---

## 2. 将来像（今後の変更込み）

247〜250 は実装済みのため将来像から外しました。残る
将来要素は、消費者追随と展示判断に連動するものが中心です。

- **249 消費者追随**：SmallC 等の統一 ABI 消費者
（棚卸しB21）。CC は済みです。
- **136 フォントドライバ／137 TOS-V**：登録のみ・長期。
JCON が現行の日本語コンソールで、フォント／辞書の
ファイル読込は後続（棚卸しB13）です。
- **42 グラフィックドライバ**：248 の分割で
ディスプレイ層／グラフィック層として実現済みの部分と、
GGDRV／GRAMSV が担う部分に分かれています。
- **FS3／FS4**：ROS 化時の形式（原作独自 FAT16 の
本命は FS2 が担当中）。展示後の話です。
- **19 WASM 公開**：同梱セット・由来確定・配布の
判断待ちです。
- **ROS 化**：16ビット先行（8086／68000／RISC-V）、
POSIX＋自前 μT-Kernel、dd-mmap は ROS に持ち込みません
（2026-12-23 方針）。

## 3. 現状→将来の差分一覧

| # | 変更 | 層 | 状態 |
|---|---|---|---|
| 247 | システムコール化 | 2.5 | 実装済み（RST 08H＋番号、IOCS表と共存） |
| 248 | 表示/描画分離 | 2.5/3 | 実装済み（ディスプレイ層60H-63H、グラフィック層70H-71H） |
| 249 | Scheme ABI統一 | 6/2.5 | ゲート版数7＋CC消費者済み、他言語消費者後続 |
| 250 | PSG/PCGサービス | 2.5 | 実装済み（PSG層80H-82H、PCG層90H-91H） |
| dd-mmap | メモリ台帳層 | 2.5 | 実装済み（MM0:/EM0:/EM1:/GR0:/SG0:/SYS:、OVLA、FEM） |
| PM | プロセス実行サービス | 2.5 | 実装済み（A0H-A1H） |
| 136 | フォントドライバ | 3 | 登録のみ（JCONが現行） |
| 137 | TOS-V | 3 | 登録のみ・長期 |
| 45 | 日本語ワープロ | 7 | 登録のみ |
| 19 | WASM公開 | 0/成果物 | 判断待ち |

## 4. 注意

- 本図は 2026-12-25 時点の姿です。層の骨格は
interface-spec §11 が正で、本図はその要約です。
- 「第2.5層」は説明用の仮称で、正式な層名ではありません。
- 実機未検証：上記の実装はほぼ xmil 等のエミュレータ
検証で、実機確認は進んでいません。
