# DDMAP：デバイス直結 mmap（dd-mmap 常駐形）

## 用途

全 RAM をビットマップ管理のファイルデバイスとして台帳化し、
そこから直接実行するための管理コマンドです（interface-spec
§3.7.8）。原作第31話の構想（メインメモリの FAT 管理、
再配置ローダのシステム移設、実行時まで再配置を遅延）の
再現が核で、デバイス名と SYS: の作法は再現側の味付けです。
2026-12-18 の常駐化で、プール席との競合解消・CFIO 結線・
get 往復・GRAM セグメント組み込みが入りました。

- `MM0:` **メインメモリ全部** 0x0000–0xFFFF
  （256B×256 ブロック、ブロック番号＝ページナンバー）。
  確保できない領域はすべて台帳内のピン留め予約エントリ
  として載り、64KB 全体が台帳で説明できます。
  予約は `.BOOT`（0x00–0x06、ベクタ＋ブートスタブ常駐部）、
  `.META`（0x1A–0x1B、この台帳自体）、
  `.KERNEL`（0x1C–0x3F）、`.FRONT`（0x40–0x7F、
  前面プログラム＋メタキャッシュ）、
  `.STAGE`（0x80–0x8F、ステージング）、
  `.SEAT9000`（0x90–0xCF、プール席 64 ブロック）、
  `.DRIVER`（0xD0–0xDF、ドライバ常駐域。種別2＋ピン＋
  予約の FSMOD オーバーレイ席で、記録ロードは入口表
  先頭 0xD008。§3.7.3）、
  `.WORK`（0xE0–0xEE、ワーク／スタック／IOCS 表）、
  `.OVLSEAT`（0xEF–0xFF、EP 管理表尾部＋TSCM
  オーバーレイ席。種別2＋ピン＋予約、記録ロードは
  席基底 0xEFA0）
  の 9 件に、プール席／ドライバ常駐域へ重なる
  `.CCSEAT`（0xC0–0xD7、CC オーバーレイ席
  24 ブロック。種別2＋ピン＋予約、ビットマップは
  持たない）を加えた 10 件です。アロケータが予約域へファイルを置くことは
  ありません。確保可能な空きは低位空きゾーン
  0x0700–0x19FF（19 ブロック、初期状態の空き）と、
  席解放時の席ゾーンです。メタを核直下 0x1A00 に置くのは、
  固定席ロード（SCI オーバーレイ変数窓は 0xCF00 で終わり、
  TISH／CC 席は 0xC000 以降）が届かないためです。
  CP/M ゲスト TPA ロードは低位域（メタと低位ファイル）を
  上書きします（ブートスタブ常駐リーダーと同じ扱い）。
  ゲスト実行後は `init` し直してください。
- `EM0:` EMM プール所有者 `DDMP` のエクステント群。
  既定 8 エクステント×256 ブロック＝2048 ブロック（512KB）。
  1 エクステントは EPOOL 記述子のオフセットが 16 ビットの
  ため 256 ブロック（17 ページ確保）です。`resize` で
  1–8 エクステントに変更でき、`init em1` で同形式の
  `EM1:`（既定 2 エクステント）も作れます。
- `GR0:` GRAM セグメント（192 ブロック）。全構成で
  ストアモードが既定で、DDMAP がプレーンを所有します
  （GRAMST トークン `D`、表示は隠蔽）。表示系が GRAM を
  使うときは、消費者が取得前に SYS_GRAM_EVICT（0x63）を
  呼び、ファイルが EM0:（優先）／MM0: へ自動退避して面が
  解放されます（2026-12-19、棚卸しB3）。明示形
  `grmode display` も使えます。再取得は `grmode store`
  明示操作です（表示消費者の解放では自動再取得しません）。
- `SG0:` 生きている全セグメントの統合ビュー。EM0:／EM1:
  ブロック番号には 0x8000、GR0: には 0x4000 のタグが
  付きます（原作の最上位ビット区別の拡張）。`cap` の上限には
  RAMDISK 裏付け予約も含めます（SG+RD で総メモリ）。
  RD 内ファイルは SG0: 目次に混ぜません。
- `SYS:` 実行用確保。初期サイズはゼロで、exec のたびに
  MM0: 高位ゾーンから連続ブロックを確保し、ピン留めして
  コピー＋実行時再配置して実行、終了後に解放します。
  席占有で MM0: 空き（低位 19 ブロック）が足りない
  小さい像（6 ブロック以下）は席尾部 0xC800–0xCDFF を
  借用して実行します。

`RD0:`／`EM0:`／`GR0:`／`EM1:` のファイルも直接実行できます
（内部は SYS: 確保＋コピー＋実行時再配置）。`MM0:` は
その場実行で、TOSR のデルタが 0 でなければ SYS: コピーへ
再配置して原本を温存します。配置（put／swap）では通常
バイナリを書き換えず、再配置は実行時にだけ行います。
常駐／オーバーレイ（`install`）は配置時に一度だけ再配置し、
ベクタ表へ入口を公開します。
RMM／BLINK／KEYMON のインストーラも、台帳が生きて
いれば低位ゾーンへ常駐エントリ（種別1・ピン留め）を
直接作り、既存の TMEM プール本体は状態ごと移行します
（2026-12-19、棚卸し B5。interface-spec §2.9）。平坦バイナリは `wrap` で
TOSR ヘッダー（トレーラ）を付ける変換手段があり、
平坦ラップ像は原点ページでのみ実行できます（DDMAP `exec` は
`NOT RELOCATABLE`、PATHRUN `-x -r` の非原点配置も拒否します。
2026-12-19、棚卸し B6）。
RREL 形式（RST 18H 相対ジャンプ/コール、
interface-spec §5.9、[rrel.md](rrel.md)）は像種別3として
認識され、MM0: はその場、他デバイスは SYS: コピーの
まま書換え無しで実行します。RREL 像を `wrap` しては
いけません。

メタ形式は MM0: が v3、EM0:／GR0:／EM1: が v2 で、
いずれも拡張可能です。64B スーパーブロック（版、
総ブロック数、目次件数、エントリサイズ、表オフセット、
確保形式、ブロックシフト、ベクタ表）＋確保ビットマップ＋20B 目次エントリ
（名前 10B、開始、サイズ、フラグ、種別、参照数、世代、
記録ロード）で、目次上限は MM0: 20＋EM0: 31＋GR0: 16＋
EM1: 8＝75 件、メタと予約もエントリ化されています
（MM0: は予約 10 件＋ファイル 10 件）。旧 v2 の MM メタは
拒否します（`NOT INITIALISED`）。旧 DDMAP でファイルを
`get` してから `init` してください。旧 DDMAP も v3 メタを
拒否するので、互いに読み違えることはありません。
予約エントリは既定で表示せず、`-v`／`pool` で表示します。
削除は名前解除で、参照数 0 でない実体はゾンビとして残り、
最後の `release` で解放されます（`force` は明示の強制解放、
再利用猶予はありません）。

確保戦略はゾーン分け（長寿命ピン高位下向き／短寿命実行
低位上向き）＋ゾーン内 best-fit＋オーバーレイ席サイズ
クラス（4／8／16／32／64 ブロック）＋確保失敗時限定の
コンパクション（MM0: のみ）です。SYS: 確保に足りなければ
ピン留めでない通常 MM0: ファイルを EM0:→GR0: の順に
自動スワップアウトします。

## 起動形式

`r ddmap` → `g 4000 [-v] コマンド ...`（82 引数規約、
引数形式のみ）。成功時は無言で、`dir`／`pool` の一覧、
`cat` のファイル内容、exec した子の出力だけが表示されます
（`-v` で進捗表示、`-V` はバナーのみ）。終了コードは
ARGBUF+63 に入り、exec では子の終了コードを引き継ぎます。

TMSH（標準シェル）には MM0: 専用の内蔵コマンドもあります。

```
PIN                  MM0: ファイルとピン状態の一覧
PIN [MM0:]NAME       スワップ禁止＋高位ゾーン上詰め移動
UNPIN [MM0:]NAME     スワップ禁止解除（その場に残る）
```

内蔵 PIN は MM0: メタ（0x1A00）を直接編集するため
DDMAP のロードが要りません。設定形式は成功時無言で、
状態表示は引数なし `PIN` が担います。予約／SYS 台帳
エントリは DDMAP・内蔵ともピン切替を拒否します。

`pin`（DDMAP・内蔵とも）はスワップ禁止に加えて、MM0: の
通常ファイルを高位ゾーンの最上位へ寄せて配置します
（長寿命ピン高位下向きと整合。断片化時はコンパクションを
一度試み、それでも入らなければその場でピン留めします）。
常駐／ゾンビ／参照保持中／MM0: 以外はその場でピン留め
します。`unpin` はその場に残します。解除後の配置は
アロケータの仕事（スワップアウト／コンパクション）であり、
低位へ戻すコピーは断片化と再ピンの往復を増やすだけのため
です（対称性の判断として文書化）。

## コマンド

```
DDMAP [-v] init [em1]
DDMAP dir [DEV:] / pool
DDMAP put|replace SRC DEV:NAME
DDMAP install SRC MM0:NAME [SEATBLK]
DDMAP wrap SRC DEV:NAME
DDMAP get DEV:NAME FD0:|RD0:|RD1:NAME
DDMAP cat DEV:NAME
DDMAP exec DEV:NAME [ARGS...]
DDMAP del|force DEV:NAME
DDMAP pin|unpin DEV:NAME
DDMAP acquire|release DEV:NAME
DDMAP rename DEV:OLD NEW / move DEV:OLD DEV:NEW
DDMAP swapout NAME [EM0:|GR0:] / swapin NAME
DDMAP cap SG0: N
DDMAP alloc SYS:NAME BLOCKS / overlay NAME BLOCKS
DDMAP free SYS:NAME
DDMAP seat claim|release
DDMAP cleanup DEV:NAME
DDMAP grmode store|display
DDMAP rd
DDMAP resize EM0:|EM1: PAGES
DDMAP compact
```

台帳一覧は [DIR](dir.md) でも直接表示できます（`dir SG0:` 等、2026-12-20。`dir -v SG0:` は EMM プール名前台帳と TMEM 目録も所有者付きで出します（2026-12-23）。`DDMAP pool` 自体にはその節がありません。DDMAP の席余裕が 22 バイト（上限 14,336 に対し 14,314、2026-12-23 実測）しかないためで、空きセルとして記録します。DIR がメタを読み取り専用で読み、`DDMAP dir` と同じ行形式にリロケータブル可否マーク（TOSR／WRAP／RREL／----／????、2026-12-21）を加えて出します。`DDMAP dir` 自体にはマークがありません（席余裕が1桁バイトのため）。名前パターンと `-p` ページングは DIR 側の追加です）。root disk は INITRC で `DDMAP init` を自動実行するので、起動直後から `dir SG0:` が出ます（[root-disk.md](../root-disk.md)）。

- `init` は MM0:／EM0:／GR0: を初期化します（既存ファイルは
  消えます）。`init em1` は初期化後に EM1: を追加します。
  RD 裏付けは `.RD0`／`.RD1`（種別5）で台帳化します
  （EMM=EM0:目次＋cap、MM=チェーン刻み、GRAM=RD128＋
  ストア64分割・メタ128、128超合成は拒否）。
- `rd` は再構成後の台帳合わせ（未ピンは自動スワップ、
  ピン／常駐／ゾンビ／参照中は拒否）。
- `put` の SRC は FD0:／RD0: のパス形式か裸の名前です。
  NAME は 10 文字まで、階層はありません。`replace` は
  新実体を確保してから旧実体を解放／ゾンビ化し、世代を
  進めます。`install` は MM0: 専用の常駐配置で、席サイズ
  （ブロック数）の固定指定ができます。
- `get` は FS_ALLOC／FS_COMMIT 結線で FD0:／RD0:／RD1: へ
  書き戻します（put の対）。記録ロードアドレスも保存します。
- `seat release` は常駐自身の後始末完了報告を受けて席ゾーンを
  ファイルへ返し、`seat claim` は未ピンの通常ファイルを
  スワップアウトして席を取り戻します（ピン／常駐／ゾンビ／
  SYS:／参照保持中は拒否）。
- `cleanup DEV:NAME` は常駐（種別1）／オーバーレイ（種別2）
  毎の後始末完了報告です。報告済みフラグ（128、`dir` 表示
  `CLN`）を立て、ベクタ表の当該スロットを消して入口を
  非公開化します。本体は `del` まで残ります。報告前の
  常駐／オーバーレイは `del` と `replace`／`install` の
  上書きを `CLEANUP FIRST` で拒否し、`force` だけが明示の
  上書き手段です。差し替え・削除・ゾンビ最終解放でも旧
  ベクタスロットは消えます。既存 ENSURE 常駐（HOOKSV／
  JCON／IME／RMM／BLINK／KEYMON／MMLDRV／SEDRV／HDDRV）は
  台帳が生きている場合に導入時に本体ベースをベクタ表へ
  公開します（種別2、同一ベースはスロット再利用）。
  HOOKSV 結線として、KEYIN／CONOUT／GETLIN の席か
  POLLVEC がプール内を指す間の `seat release` は
  `HOOK LIVE: STOP FIRST` で拒否されます。
- `alloc`／`overlay` の数はブロック単位です。`overlay` は
  席サイズクラスへ切り上げます。
- `cap` は SG0: 経由確保の上限です。デバイス直接確保は
  上限の対象外です。

## CFIO 結線

CFIO（版 6）から dd-mmap ファイルをストリームとして
読み書きできます。接頭辞は `MM0:NAME`／`EM0:NAME`／
`GR0:NAME`／`EM1:NAME`／`SG0:NAME` で、SG0: 読みは
MM0:→EM0:→GR0:→EM1: の順に探し、書きは入る最初の
セグメントへ確保します。dd ストリームコードは席内では
なく `.CFDDOVL` オーバーレイ（0xC600、FATBUF 内実行）で、
現在のドライブか `/SHARE` に無いと dd オープンだけが
失敗します（DDMAP 自体は影響を受けません）。

`/DEV/MM0`／`/DEV/EM0`／`/DEV/SG0`／`/DEV/GR0` は生読み
専用です。生書きは台帳を迂回し MM0: では席／メタを
上書きするため拒否します。CFIO 書き込み上限は確保した
連続ラン（最大 8 ブロック＝2048B）で、同一デバイスへの
並行書き込みは
後勝ちです。検証プログラムは `DDTST`（DDMAP init 後に
`r ddtst` → `g 4000`、`DDTST PASS` 表示）です。

## 実行例（ddmap.d88）

```
> r ddmap
> g 4000 -v init
DDMAP: INITIALISED MM0: EM0: GR0: SYS:
> r ddmap
> g 4000 put ddhello em0:ddhello
> r ddmap
> g 4000 exec em0:ddhello
DDHELLO @18
> pin
> r ddmap
> g 4000 get em0:ddhello fd0:ddback
> r ddmap
> g 4000 put ddback gr0:ddback
> r ddmap
> g 4000 exec gr0:ddback
DDHELLO @18
```

DDHELLO は mkreloc 生成のスタブ無し TOSR サンプルで、
自分の配置ページを表示します。席占有中は低位空き
ゾーンの上詰め SYS: 配置で0x18（2026-12-25実測。
低位が埋まれば席尾部借用0xC8）、席解放後の
`install` では配置先ページが表示され、再配置が
効いていることが分かります。

## TOSR ヒープと再配置済み標識（棚卸しB10、2026-12-25）

DDMAP exec は汎用ローダの一つです（interface-spec §5.10）。
TOSR 像のヒープ要求（トレーラ +7、bit6＝ヒープ必須）は、
像直後をページ整列した位置にゼロ初期化して渡し、入口
レジスタは HL＝ヒープ先頭（無ければ 0）、BC＝ヒープ
バイト数、DE＝像基底です。SYS: 経由では確保と台帳
エントリのサイズがヒープ分だけ大きくなります（像を
一度読み直して確保し直します）。MM0: その場実行は原点
一致に加えて直後のヒープブロックが全て空きの場合だけ
で、塞がっていれば SYS: 経由になります。パッチした像
には bit4（再配置済み）が立ち、原点欄とスタブ +62 即値が
現在ページへ書き換わりチェックサムが更新されるため、
`get` で保存し直したコピーは現在ページから再配置
できます（本体が純粋＝bit5 の場合。書込み静的変数で
変異した bit4 像はチェックサム不一致で拒否します）。
bit7（非互換拡張）／bit0（外部参照）／ラップ＋スタブ
併用も拒否します。常駐 `install` は再配置と bit4 標識を
行いますがヒープ確保は空きセルです。

HEAPDEMO（ddmap.d88 収録）は mkreloc `--heap 4 --pure`
生成のヒープ消費者サンプルです。入口レジスタ・ヒープ
ゼロ初期化・両端の書込み／読戻しを検査し
`HEAP PASS @BB HH`（BB＝像基底ページ、HH＝ヒープ
ページ）を表示します。`put heapdemo mm0:heapdemo` →
`exec mm0:heapdemo` の連続実行と、`get mm0:heapdemo
fd0:heap2` 後の PATHRUN `-x -r 5000 heap2` 再配置を
xmil で実証しました。実機は未検証です。

## 対称性・網羅性（デバイス対応表）

| 操作 | MM0: | EM0:/EM1: | GR0: | SG0: | SYS: | FD0:/RD0: | テープ FS1T/MT | HD0: |
|---|---|---|---|---|---|---|---|---|
| init | ○ | ○ | ○ | ○（全て） | －初期ゼロ | － | × | ×後続 |
| dir | ○ | ○ | ○ | ○ | ○ | ○ | △容器一覧 | ×後続 |
| put（FD→） | ○ | ○ | ○ | ○ | ×実行専用 | － | △容器経由 | ×後続 |
| get（→FD） | ○ | ○ | ○ | ○ | ○ | － | △容器経由 | ×後続 |
| cat | ○ | ○ | ○ | ○ | ○ | ○ | × | ×後続 |
| exec | ○その場 | ○SYS経由 | ○SYS経由 | ○ | ○ | ○SYS経由 | ×順次媒体 | △SYS経由（後続） |
| del/force | ○ | ○ | ○ | ○ | ○ | ○ | × | ×後続 |
| pin/unpin | ○上詰め | ○その場 | ○その場 | ○ | ×台帳 | － | × | ×ディスク |
| acquire/release | ○ | ○ | ○ | ○ | ○ | － | × | ×後続 |
| rename/move | ○ | ○ | ○ | ○ | × | ○ | × | ×後続 |
| swapout/in | ○→EM/GR | ○→MM | ○→MM | － | ×定義 | － | ×ランダム不可 | △EMM無し時候補（後続） |
| alloc/overlay/free | － | － | － | － | ○ | － | × | × |
| cap | － | － | － | ○ | － | － | ×内包不可 | ×内包不可 |
| CFIO ストリーム | ○ | ○ | ○ | ○ | － | ○ | ○順次（MT0:） | ○順次（HD0:） |
| /DEV 生読み | ○ | ○ | ○ | ○ | － | ○ | ○順次 | ○順次 |
| /DEV 生書き | ×台帳迂回 | ×同左 | ×同左 | ×同左 | － | ○ | ○武装必須 | ○順次上書き |

テープ行の理由：FS1T／MT は順次媒体でランダムアクセスと
巻き戻し前提のため、直接実行・スワップ先・SG0: 内包は不可、
put/get 相手は FS1T 容器経由のアーカイブとしてのみ可能です。
CFIO ストリームと /DEV 生読み書きは `/DEV/MT0`（裸の
`MT0:`、別名 `/DEV/FS1T`）で順次アクセスとして可能です
（ステージと書込み武装の条件は仕様 §3.7.7）。

HD0: 列の理由：HD0 はメモリではなくディスクです。
CFIO ストリームと /DEV 生読み書きは `/DEV/HD0`
（裸の `HD0:`、常駐 HDDRV 版2 経由、500MB 級）で
順次アクセスとして可能です。その場実行・SG0: 内包・
cap 算入は不可で、直接実行は SYS: コピー経由が
前提です。dd-mmap セグメント化（EMM 無し時の
スワップフォールバック、末尾生ブロック域案）は
ddmap.bin の容量制約のため後続項目で、
現行の自動スワップ順は EM0:→GR0: のままです。

## NMADR からの名前解決（RESOLVE／RELEASE）

プログラムが常駐／オーバーレイを名前で引く場合は、
NMADR（IOCS 席 35）の RESOLVE／RELEASE（kind 2、
仕様 §2.8）を使います。解決と参照取得が一体で、
RESOLVE で参照数が増え、RELEASE で減ります
（`DDMAP acquire`／`release` のプログラム接口版で、
対象は MM0: の常駐・オーバーレイ種別のみ。通常
ファイルはエラー 7）。消費者は `src/nmlib.inc` の
`nm_resolve`／`nm_release` を呼び、戻りのベース＋
自前の接口オフセットで入口へ届きます。実証は
DDTST stage A（HELLO 常駐時の正経路＋拒否経路）。

## プロセスイメージ（PROCMGR）

プロセス（本体＋ヒープ＋スタック）は台帳種別7の
MM0: ファイルとして置けます。管理は
[PROCMGR](procmgr.md)（run／resume／list／info／
kill／peek／poke、協調 yield ベクタ 4003H、
`SLICE=n` での CTC プリエンプション）です。
停止中プロセスは dir で見え、del／swapout／
get／put の対象になり、peek／poke で上書き
モードに読み書きできます（簡易デバッガの形）。

## 注意・制限

- 予約エントリ（`.BOOT`〜`.OVLSEAT`＋`.CCSEAT` の 10 件）は削除・pin 切替
  だけでなく、replace／install／rename／acquire／release／
  exec でも拒否します（席競合検査 2026-12-19 でガードを
  統一。以前は replace で席予約そのものを解放できました）。
  refcount は 0 で止まり、借用 SYS エントリの削除は
  ビットマップを触りません。
- 席解放後に席ゾーン低位へ置いたファイルは、シェルの
  履歴モジュール再ロード等、後始末報告をしていない常駐の
  再ロードで壊れることがあります。席占有が既定であり、
  解放は常駐の後始末完了が前提です。
- ファイルサイズは 16 ビットで、単一ファイルは 64KB まで
  です（EM0: 総容量 512KB とは別）。ブロックサイズは
  スーパーブロック +27 にシフト（現行 8＝256B）として
  記録され、将来変更可能な形になっています。現行実装は
  シフト 8 のみ対応で、異なる記録値は拒否します。
- RD 予約サイズ欄は16ビット（真値は `RDRESV`）。RD 内は
  SG0: 目次に混ぜません。分割時ストア実空き62、`I G`
  既定128、RD GRAM 裏付け中は `grmode display` 拒否。
- GRAM 表示系の開始時自動退避は SYS_GRAM_EVICT（0x63）
  として消費者へ結線済みです（JCON／MDV／KSCED／VSHOOT／
  MATCH3／GRAMSV 取得／RAYDEMO。2026-12-19、棚卸しB3）。
  ピン／常駐／ゾンビ／参照保持中ファイルと RD GRAM
  裏付け中は拒否され、消費者は縮小動作へ落ちます。
  自動形は途中失敗時に部分退避が残る等の乖離があります
  （仕様書 §3.7.8／§13.4）。TISH 常駐席退避と GRAMON は
  意図的に結線していません。
- 展示組み込みは専用盤 `ddmap.d88` と `tools.d88`
  （`/BIN/DDMAP`＋`/SHARE/.CFDDOVL`）です。UNI# 3 枚は満杯で、
  UNI# への収録は再配分を伴う後続判断です。
- 実機未検証です（xmil 実走で検証）。

## CC 生成像の exec と SYS: 容量（棚卸しB9、2026-12-25）

CC 生成 TOSR 像の DDMAP exec は CCHELLO
（`src/cchello.c`、puts のみ、8,355バイト TOSR、
33ブロック）で実証しました（xmil 実走、実機
未検証）。SYS: 確保の容量は状態で変わります。

| 状態 | 連続確保上限 | CCHELLO（33ブロック） |
|---|---|---|
| 席占有（既定） | 低位19ブロック、不足時は席尾部借用6ブロック | `NO SYS: SPACE` |
| `seat release` 後 | 席ゾーン64ブロック（全体83ブロック空き） | SYS: コピー再配置で実行可 |

```
> r ddmap
> g 4000 -v init
> r ddmap
> g 4000 put cchello em0:cchello
> r ddmap
> g 4000 exec em0:cchello
DDMAP: NO SYS: SPACE
> r ddmap
> g 4000 -v seat release
> r ddmap
> g 4000 exec em0:cchello
CCHELLO OK
```

機上生成も同じ盤で完結します。`r tlink` →
`g 4000 -v -r cchello2 4000 CCRT.OBJ CCHELL.OBJ
CLIB.A`（入力名は盤上の大文字どおり）で生成した
像はホスト生成 CCHELLO とバイト一致し、
`put cchello2 em0:cchello2` → `exec em0:cchello2`
で実行できます。RREL の MM0: その場実行も
`put rreldemo mm0:rreldemo` → `exec mm0:rreldemo`
で `RREL PASS @0700` を実証しました（2回連続、
無書換え）。

空きセル：サンプル級 CC 像（スパン26,986バイト、
TOSR 30,376バイト＝119ブロック）は席解放後でも
MM0: 連続空き64ブロックに収まらず DDMAP exec
できません。DDMAP 自身がプログラム領域
0x4000 を占めるため SYS: をそこへ広げることも
できません。正規経路は PATHRUN `-x -r` です。
printf を使う CC 像も %f 書式化の引き込みで
64ブロックを超えやすいため、CCHELLO は意図的に
puts のみにしています。

## 収録ディスク

- `ddmap.d88`（DDMAP＋DDHELLO＋HEAPDEMO＋RRELDEMO＋CCHELLO＋TLINK＋
  CCRT.OBJ／CCHELL.OBJ／CLIB.A／CCHELLO.C＋PATHRUN＋
  .CFIO＋.CFDDOVL＋.CFHDOVL＋HDDRV＋DDTST＋常駐一式。
  容量のため TISH は外しました）
- `tools.d88`（`/BIN/DDMAP`、`/SHARE/.CFIO`＋`/SHARE/.CFDDOVL`）

## 関連文書

- [interface-spec §3.7.8](../interface-spec.md)
- [完全コマンドリファレンス](../command-reference.md)
