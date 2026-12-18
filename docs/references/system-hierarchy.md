# TapeOS システム階層図（現状／将来像）

2026-12-13 作成。材料：`~/workspace/ourobo-ros/module-dependencies.md`
（2026-11-24 版、層の骨格）、interface-spec §11「層構造とシェル
サービス層」（2026-12-10 命名）、公開 docs、2026-12-13 時点の
ロードマップ状態。

層の数え方は interface-spec §11 に従う：下から第0層コア、
第1層 IOCS、第2層シェル（＋シェルサービス層）、第3層ドライバ、
第4層互換レイヤ、第5層言語、第6層バインディング、第7層アプリ。

状態表記：実装・公開済み／キュー実行中・投入済み／
ロードマップ登録済み未投入／検討段階で未確定／
作業希望（記録のみ）。

---

## 1. 現状（2026-12-13）

### 1.1 Mermaid

```mermaid
flowchart TB
subgraph L7["第7層 アプリ"]
CALC["CALC 表計算<br/>EXCALC/EXCLAY/EXCSFX モジュール"]
MDV["MDV/MDV Markdownビューア"]
FILTER["フィルター族 awk/sed/grep/wc"]
FILEOP["ファイル操作系 FDIR/FCOPY/FNEW 等"]
WP["日本語ワープロ 45"]
end
subgraph L6["第6層 バインディング／言語ライブラリ"]
CFIO["CFIO 共通ファイル接口<br/>0x9000、SCMCOREと相互排他"]
SCMCALL["Scheme呼出 seval/scall<br/>返り値取得は言語ごとに不統一"]
BASCVT["bascvt BASIC⇔C"]
end
subgraph L5["第5層 言語"]
TBI["TinyBASIC TBI/TBC"]
SCI["SmallC SCC/SCI"]
TSCM["TSCM 単体Tiny Scheme<br/>プリミティブ100個"]
TSCMSH["TSCMSH 拡張シェル<br/>.SHBODY"]
YAHBI["YAHBI Hu-BASIC互換"]
EDIT["SCED/MCED<br/>KSCED段1漢字表示段2"]
ASM["EDAS/EDIS/NEWASM/DISASM"]
end
subgraph L4["第4層 互換レイヤ（ラッパー）"]
SOS["S-OSラッパー 50/52/53/51"]
CPM["CP/Mラッパー 54"]
end
subgraph L3["第3層 ドライバ"]
FMT["形式層 FS1/ FAT・CP/M形式 55<br/>Hu-BASIC形式 56"]
PRT["プリンタドライバ 62"]
GFX["グラフィックドライバ 42<br/>表示/描画が複合した姿"]
FONT["フォントドライバ 136"]
TOSV["TOS-V 仮想コンソール 137"]
end
subgraph L2["第2層 シェル＋シェルサービス層"]
FRONT["CLI前面 TMSH<br/>差し替え可能（TSCMSHも前面候補）"]
SVC["シェルサービス表 v4・19入口<br/>FS/プール/スケジューラ機械部161"]
FS1RES["FS1常駐層＋書込みサービス110<br/>FS_WRITE/ALLOC/COMMIT"]
EPOOL["EMMプール 121/ 名前参照NMADR 140"]
RMM["常駐モジュール基盤 RMM 104<br/>BLINK/KEYMON"]
ARGS["引数バッファ 82"]
end
subgraph L1["第1層 IOCS"]
IOCS["IOCS呼出テーブル<br/>X1/PC88 0xE400系、MZ 0xC400系<br/>CONOUTは0x7F以上無視"]
RST28["RST 28H ラッパー（MZのみ）"]
RST30["RST 30H デバッグスタブ"]
end
subgraph L0["第0層 コア（エミュレータ／IPL）"]
XMIL["xmil X1EMM 16MB・RS-232C・CTC/パレットはfork側"]
Q88["QUASI88 PC-8801"]
EMUZ["CSCP EmuZ MZ"]
WASM["WASM版X1単体 164<br/>公開は19判断待ち"]
end
L7 --> L6 --> L5
L5 --> L4
L5 --> L3
L4 --> L2
L3 --> L2
L2 --> L1 --> L0
FRONT --> SVC
SVC --> FS1RES
EDIT --> MDV
```

### 1.2 ASCII

```
第7層 アプリ
CALC(+EXCALC/EXCLAY/EXCSFX) MDV/MDV awk/sed/grep/wc
ファイル操作系(FDIR/FCOPY/FNEW等) [ワープロ45:登録のみ]
第6層 バインディング
CFIO(外来形式の共通ファイル接口) seval/scall(Scheme呼出)
bascvt(BASIC<->C)
第5層 言語
TinyBASIC(TBI/TBC) SmallC(SCC/SCI) TSCM TSCMSH(+.SHBODY)
YAHBI(Hu-BASIC互換) SCED/MCED/KSCED(段1済・段2進行中)
EDAS/EDIS/NEWASM/DISASM
第4層 互換レイヤ
S-OSラッパー(50/52/53/51:進行中) [CP/Mラッパー54:登録のみ]
第3層 ドライバ
形式層: FS1 / FAT・CP/M形式55 / Hu-BASIC形式56 プリンタ62
[グラフィック42:登録のみ] [フォント136:登録のみ]
[TOS-V 137:登録のみ・長期]
第2層 シェル＋シェルサービス層
CLI前面 TMSH(差し替え可能)
シェルサービス表v4(19入口) FS1常駐層 EMMプール121
名前参照140 RMM104 引数バッファ82 スケジューラ機械部161
※FS1書込みは核サービス化済み（110 TOSW、全保存コマンド対応）
第1層 IOCS
呼出テーブル(X1/PC88 0xE400系、MZ 0xC400系)
RST 28H(MZラッパー) RST 30H(デバッグスタブ) RST 38H=IM1
第0層 コア
xmil(X1, EMM16MB) QUASI88(PC-8801) CSCP EmuZ(MZ)
WASM版X1単体164(公開は19判断待ち)
```

### 1.3 層ごとの現状説明

- **第0層 コア**：機種そのもの。xmil は EMM 16MB・RS-232C 等の
自家パッチ入り（上流候補はキーボード修正・RS-232C・EMM 1MB 形、
EMM 16MB と CTC は fork 側）。164 WASM は殻＋接着層分離で
ブラウザ単体動作まで済み、公開は 19 パッケージ判断待ち。
- **第1層 IOCS**：呼出テーブル固定配置が契約。原作の 2000H 系
配置との乖離は既知で、展示前移行せず由来文書で告知する決定。
CONOUT は 0x7F 以上無視（漢字表示は MDV/KSCED が GRAM 直描きで
回避）。予約席は尽き、以後の追加はサービス表入口か契約変更。
- **第2層 シェル＋シェルサービス層**：163 で「サービス核＋CLI
前面」に物理分離済み（テープ機は単一像）。サービス表 v4・
19 入口、FS1 常駐層、EMM プール、名前参照、RMM、引数規約、
スケジューラ機械部が常駐側。FS1 書込みは 110 TOSW で核サービス
（入口 4 FS_WRITE／17 FS_ALLOC／18 FS_COMMIT）となり、保存機能を
持つ全コマンドが FS1 ディスクへ書けるようになった。
- **第3層 ドライバ**：形式層（FS1/FAT/CP/M/Hu-BASIC）と
プリンタは済み。グラフィック 42・フォント 136・TOS-V 137 は
登録のみで、表示系はまだ各アプリの直描きに散っている。
- **第4層 互換レイヤ**：S-OS 系が進行中、CP/M 54 はその後。
本体は同梱せず利用者調達。標準シェル退避は BankRAM/EMM 有無を
ローダーが吸収する決定。
- **第5層 言語**：BASIC/C/Scheme/YAHBI/エディタ/機械語ツールが
揃った。TSCMSH で Scheme 製シェル前面も成立。KSCED は段1
（漢字表示）済み、段2（全角かな）進行中、段3（SKK 変換）予定。
- **第6層 バインディング**：CFIO で外来形式ディスク対応を
言語横断で共有（.SCMCORE と 0x9000 相互排他）。Scheme 呼出は
言語ごとに返り値取得が不統一（249 の動機）。
- **第7層 アプリ**：CALC（モジュール群込み）、MDV、フィルター族、
ファイル操作系が済み。ワープロ 45 は登録のみ。

---

## 2. 将来像（今後の変更込み）

未確定要素にはを付ける。247 は独立検討・集約済みで
方向は合意だが、呼出し規約の最終形（RST 08H＋インライン番号が
本命）と段取りは段0仕様確定待ち。248 は 247 とセットで単独では
投げない方針。249/250 は検討登録。FS1 ディレクトリは希望段階。

### 2.1 Mermaid

```mermaid
flowchart TB
subgraph L7["第7層 アプリ"]
CALC2["CALC＋条件付き書式IF/FMT"]
MDV2["MDV/MDVOVLチェーン先KSCED"]
WP2["日本語ワープロ 45<br/>TOS-V/フォント/辞書/印刷の消費者"]
GAME["ゲーム群（希望67等）"]
end
subgraph L6["第6層 バインディング"]
ABI249["249 Scheme呼出ABI統一<br/>ARGC/ARGV式、全言語共通"]
CFIO2["CFIO"]
TIAD["TIAD ゲーム開発言語"]
TLST["TLST Smalltalk"]
end
subgraph L5["第5層 言語"]
LANG2["TinyBASIC/SmallC/TSCM/TSCMSH/YAHBI"]
KSCED3["KSCED段3 SKK変換<br/>KJDICT実辞書43KB"]
IME139["139 IME<br/>ローマ字半角カナ、EMM辞書"]
end
subgraph L4["第4層 互換レイヤ"]
SOS2["S-OSラッパー"]
CPM2["CP/Mラッパー 54"]
end
subgraph L3["第3層 ドライバ"]
DISP248["248 ディスプレイ層<br/>モード/寸法/表示ON-OFF/パレット"]
GFX248["248 グラフィック層<br/>点/線/転写/グリフ（42の分割先）"]
FONT136["136 フォントドライバ<br/>136aデータ契約/136b描画API"]
TOSV137["137 TOS-V 仮想コンソール<br/>DOS\\V式漢字コンソール"]
FMT2["形式層 FS1/FAT/CP/M/Hu-BASIC"]
DIR75["FS1ディレクトリ"]
TOSW110["110 TOSW FS1書込み"]
end
subgraph L25["第2.5層 コアサービス層（新設）"]
SYS247["247 システムコール化<br/>番号ディスパッチ、既存IOCS表と共存<br/>本命: RST 08H＋インライン番号"]
PSG250["250 PSG/PCGサービス<br/>247吸収候補（ファイル層の次）"]
FILEABS["ファイル層の吸収<br/>複写13件の集約、FS1合流が最大の実利"]
end
subgraph L2["第2層 シェル＋シェルサービス層"]
FRONT2["CLI前面 TMSH/TSCMSH"]
SVC2["シェルサービス表→247番号空間へ段階移行"]
end
subgraph L1["第1層 IOCS"]
IOCS2["IOCS呼出テーブル互換として残存<br/>GETLINフック系は247へ吸収"]
end
subgraph L0["第0層 コア"]
CORE2["xmil/QUASI88/EmuZWASM公開"]
end
L7 --> L6 --> L5 --> L4
L5 --> L3
L4 --> L25
L3 --> L25
L25 --> L2 --> L1 --> L0
TOSV137 --> FONT136 --> GFX248
DISP248 --> SYS247
GFX248 --> SYS247
IME139 --> SYS247
ABI249 --> SYS247
PSG250 --> SYS247
FILEABS --> TOSW110
DIR75 --> FMT2
```

### 2.2 ASCII

```
第7層 アプリ
CALC(+IF/FMT希望72) MDV/MDV [ワープロ45] [ゲーム群:希望]
第6層 バインディング
[249 Scheme呼出ABI統一:検討] CFIO [TIAD:希望71] [TLST:希望74]
第5層 言語
TinyBASIC/SmallC/TSCM/TSCMSH/YAHBI KSCED段3(SKK変換)
[139 IME:登録のみ]
第4層 互換レイヤ
S-OSラッパー(進行中) [CP/Mラッパー54]
第3層 ドライバ
[248 ディスプレイ層:検討] [248 グラフィック層:検討]（42の分割）
[136 フォントドライバ] [137 TOS-V:長期]
形式層 FS1/FAT/CP/M/Hu-BASIC 110 TOSW(FS1書込み)
[FS1ディレクトリ:希望75]
第2.5層 コアサービス層（新設・検討）
[247 システムコール化:番号ディスパッチ、IOCS表と共存]
[250 PSG/PCGサービス] [ファイル層吸収→FS1合流]
第2層 シェル＋シェルサービス層
CLI前面 TMSH/TSCMSH シェルサービス表(→247へ段階移行:検討)
第1層 IOCS
呼出テーブル(互換残存) GETLINフック系は247へ吸収[検討]
第0層 コア
xmil/QUASI88/EmuZ WASM(公開は19判断)
```

### 2.3 将来要素の説明（確定度つき）

- **110 TOSW**：当初案のディスク常駐ヘルパーではなく、核サービス
として実現した FS1 書込み（入口 4/17/18、登録契約緩和、fw_load）。
全保存コマンドの消費者追随まで含めて完了（2026-12-13）。
- **247 コアサービス層システムコール化**：
番号ディスパッチの薄い層を新設し、既存 IOCS 表・直接 CALL と
共存して段階移行。RST 38H は IM1 のため不可。本命規約は
RST 08H＋インライン DB 番号（引数・保存・キャリは IOCS 規約
そのまま）、次点 C＝番号。原案 A＝番号＋スタック引数は多数派が
退けた。最初の吸収対象はファイル層（複写 13 件集約、FS1 合流）
が本命候補。GETLIN フック系の吸収と IOCS 配置乖離の解消も狙い。
段0仕様確定が先で、並存の止め時を導入時に決めることが条件。
- **248 ディスプレイ／グラフィック分離**：
42 の複合イメージを、ディスプレイ層（モード・寸法・表示
ON/OFF・パレット）とグラフィック層（点・線・転写・グリフ）に
分割し、表示系を 247 吸収の第2陣候補にする。136b・232
（80文字）・能力表分離と接続。単独では投げない。
- **249 Scheme 呼出 ABI 統一**：シェル／コアサービス層に
ARGC/ARGV 式の統一呼出を新設し、Scheme 側 ABI 実装で各言語
拡張が一発で効く形。置き場所（247 接続かシェルサービス先行か）
と SCMCORE/TSCM 共通範囲が論点。
- **250 PSG/PCG サービス**：原作第12話（PSG）・第7話
（PCG）再現。コアサービス層に置き、将来ドライバ層から使われる
前提。247 吸収候補（ファイル層の次）、248・136 と接続。
- **136 フォントドライバ**：136a データ契約／
136b 描画 API の二分割案（Claude 検討）。12/16 ドット行は
半角も GRAM 描画、字形3サイズ常駐 512KiB 見込み。
- **137 TOS-V**：DOS\V 式漢字コンソール。
拡張 IOCS＋仮想コンソールドライバ＋136＋42 の4層構成。
8088/8086 DOS 線の後、Xmm より先。
- **139 IME**：ローマ字半角カタカナ IME。IOCS
KEYIN/GETLIN フック、辞書 EMM、Ctrl+ESC 変換開始。247 が
入ればフック吸収先になる。
- **42 グラフィックドライバ**：将来像では 248 の
分割で姿が変わる前提。単体で先行実装するかは 248 判断次第。
- **S-OS/CP/M ラッパー**：52/53/51→54 の順。
54 の調査で IOCS 配置決定の初消費者かどうかを判定する。
- **FS1 ディレクトリ**：RAMDISK 16MB・127 件（256）の
先。形式拡張であり、両方向互換の検証が前提。

---

## 3. 現状→将来の差分一覧

| # | 変更 | 層 | 状態 | 現状の姿 | 将来の姿 |
|---|---|---|---|---|---|
| 110 | TOSW FS1書込み | 3＋消費者 | 投入済み | FS1へ保存不可（CALC/TBC/SCC） | 常駐ヘルパー経由で保存可 |
| 256 | RAMDISK 127件 | 2/3 | 投入済み | FS1 RAMDISK最大31件 | FD同様127件 |
| 254/255 | Tiny UNI# DISK＋収録ガイド | 成果物 | 投入済み | 収録依存が暗黙 | 一式イメージ＋依存一覧文書 |
| 226-229 | KSCED段0-3 | 5 | 段2進行中 | SCED漢字表示なし | 漢字表示・全角かな・SKK変換 |
| 247 | システムコール化 | 2.5新設 | 検討・方向合意 | IOCS表直接CALL＋サービス表 | 番号ディスパッチと共存・段階移行 |
| 248 | 表示/描画分離 | 3 | 検討（247とセット） | 42複合・直描き散在 | ディスプレイ層／グラフィック層 |
| 249 | Scheme ABI統一 | 6/2.5 | 検討 | 言語ごとに不統一 | ARGC/ARGV式で統一 |
| 250 | PSG/PCGサービス | 2.5 | 検討 | BEEPのみが最低線 | コアサービスとして提供 |
| 136 | フォントドライバ | 3 | 登録のみ | MDV/KSCEDが個別にGRAM描画 | データ契約＋描画API共通化 |
| 137 | TOS-V | 3 | 登録のみ・長期 | CONOUT 0x7F無視 | 漢字コンソール（仮想VRAM） |
| 139 | IME | 5/3 | 登録のみ | KSCED内変換のみ | KEYINフック式IME |
| 42 | グラフィック | 3 | 登録のみ | 未実装 | 248分割後の姿で実装 |
| 51-54 | S-OS/CP/M | 4 | 進行中/登録のみ | 形式層のみ済み | コールレベル互換レイヤ |
| 希望75 | FS1ディレクトリ | 3 | 希望 | フラット127件 | 階層ディレクトリ |
| 19 | WASM公開 | 0/成果物 | 判断待ち | 単体動作済み・未公開 | クリック一発で起動 |

## 4. 注意

- module-dependencies.md は 2026-11-24 版で、その後の着地
（163 分離、104 RMM、140 NMADR、161 スケジューラ、88 TSCMSH、
164 WASM、KSCED 等）は本図で補った。マップ本体の更新は別途。
- 将来像のうち 247/248/249/250 は 2026-12-13 登録の検討項目で、
実装順・規約詳細は未確定。図中の「第2.5層」は説明用の仮称で、
正式な層名ではない。
- 展示凍結ラインは KSCED段1-3→110→90。247 以降は凍結後の話。

## 5. dd-mmap 以後の追記（2026-12-18）

2026-12-18 の dd-mmap 常駐化で、メモリ台帳層がコア
サービス層の根幹になりました。MM0:（メインメモリ
プール全体）／EM0:（512KB、resize 可）／EM1:／GR0:
（GRAM ストア既定）／SG0:（統合ビュー、cap は RD 占有
込み）／SYS:（実行確保）の上に、OVLS オーバーレイ
（OVLMGR）とプロセスイメージ（PROCMGR、peek／poke
簡易デバッガ）が乗ります。実行形式は平坦・TOSR・RREL
の三つ巴です。詳細は tech-19〜21 を参照してください。
本図の Mermaid／ASCII 本体は 2026-12-13 時点の姿であり、
dd-mmap 層の組み込みは図の改訂として後続に残します。
