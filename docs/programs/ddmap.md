# DDMAP：デバイス直結 mmap（dd-mmap）

## 用途

メインメモリと EMM を FAT16 のファイルデバイスとして管理し、
そこから直接実行するための管理コマンドです（interface-spec
§3.7.8）。原作第31話の構想（メインメモリの FAT 管理、
再配置ローダのシステム移設、実行時まで再配置を遅延）の
再現が核で、デバイス名と SYS: の作法は再現側の味付けです。

- `MM0:` メインメモリ arena 0xBA00–0xCFFF（256B×22 ブロック、
  先頭 2 ブロックはメタ）。直接実行できます。
- `EM0:` EMM プール所有者 `DDMP` のエクステント
  （256B×64 ブロック）。直接実行はできず、SYS: へ
  コピーして実行します。プールが無い環境では無効で、
  MM0: のみの縮小動作になります。
- `SG0:` 全 RAM の統合ビュー。EM0: 側のブロック番号には
  0x8000 のタグが付きます（原作の最上位ビット区別）。
  MM0: にファイルを作ると SG0: の残りも減る競合デバイスで、
  `cap` で SG0: 経由確保の上限を設定できます。
- `SYS:` 実行用確保。初期サイズはゼロで、exec のたびに
  MM0: の空きから連続ブロックを高位側から確保し、
  ピン留めしてコピー＋再配置して実行、終了後に解放します。

ファイルは連続ブロック列で確保され、FAT16 チェーンとして
記録されます。配置（put／swap）ではバイナリを書き換えず、
再配置は実行時にだけ行います。TOSR 形式（§5）はビットマップで
再配置し、MM0: 上で原点と配置が一致すればそのまま直接実行、
ずれていれば SYS: コピーへ再配置して原本を温存します。
TOSR でない平坦バイナリは、MM0: からは配置アドレスで直接実行、
EM0:／FD0: からは記録ロードアドレスと SYS: 配置が一致する
場合のみ実行し、それ以外は拒否します。

SYS: 確保に足りる連続空きが無い場合は、ピン留めでない
MM0: ファイルを EM0: へ自動スワップアウトして空きを作ります
（`-v` で通知）。手動の `swapout`／`swapin` もあります。

## 起動形式

`r ddmap` → `g 4000 [-v] コマンド ...`（82 引数規約、
引数形式のみ）。成功時は無言で、`dir` の一覧、`cat` の
ファイル内容、exec した子の出力だけが表示されます
（`-v` で進捗表示、`-V` はバナーのみ）。終了コードは
ARGBUF+63 に入り、exec では子の終了コードを引き継ぎます。

## コマンド

```
DDMAP [-v] init
DDMAP dir [MM0:|EM0:|SG0:|SYS:]
DDMAP put SRC MM0:|EM0:|SG0:NAME
DDMAP cat DEV:NAME
DDMAP exec DEV:NAME [ARGS...]
DDMAP del DEV:NAME
DDMAP pin|unpin DEV:NAME
DDMAP swapout NAME / swapin NAME
DDMAP cap SG0: N
DDMAP alloc SYS:NAME BLOCKS
DDMAP free SYS:NAME
```

- `init` は MM0:／EM0: を初期化します（既存ファイルは消えます）。
  RAMDISK 裏付けがメインメモリプール／GRAM 合成のときは
  arena 競合のため拒否します。
- `put` の SRC は FD0:／RD0: のパス形式か裸の名前
  （PATH→LIBPATH 検索）です。NAME は 10 文字まで。
- `exec` の DEV は MM0:／EM0:／SG0:／SYS:／FD0:／RD0:／
  RD1:／裸の名前です。ARGS は子の argv になります。
- `alloc` はワーク／オーバーレイ席として高位・ピン留めの
  ゼロ埋め領域を確保し、`free`（または `del SYS:NAME`）で
  解放します。
- `pin` したファイルはスワップ対象になりません。

## 実行例（ddmap.d88）

```
> r ddmap
> g 4000 -v init
DDMAP: INITIALISED MM0: EM0: SG0: SYS:
> r ddmap
> g 4000 put ddhello mm0:ddhello
> r ddmap
> g 4000 exec mm0:ddhello
DDHELLO @BC
> r ddmap
> g 4000 swapout ddhello
> r ddmap
> g 4000 exec em0:ddhello
DDHELLO @CE
```

DDHELLO は mkreloc 生成のスタブ無し TOSR サンプルで、
自分の配置ページを表示します。MM0: 直接実行では原点
0xBC00、EM0: から SYS: コピーでは高位確保先のページが
表示され、再配置が効いていることが分かります。
PATHRUN のシステムローダーでも同じ像を実行できます:
TISH から `pathrun -x -r c000 ddhello` で `DDHELLO @C0`。

## 対称性・網羅性（空きセルの理由）

| 操作 | MM0: | EM0: | SG0: | SYS: | 備考 |
|---|---|---|---|---|---|
| init | ○ | ○ | ○（両方） | － | SYS: は初期ゼロが定義 |
| dir | ○ | ○ | ○ | ○ | |
| put（FD→） | ○ | ○ | ○ | × | SYS: は実行時確保専用 |
| cat（→stdout） | ○ | ○ | ○ | ○ | put の読み側の対 |
| get（→FD） | × | × | × | × | FS_ALLOC/COMMIT 結線が要るため後続項目 |
| exec | ○直接 | ○SYS経由 | ○ | ○ | |
| del | ○ | ○ | ○ | ○ | |
| pin/unpin | ○ | ○ | ○ | ○ | SYS: は既定でピン |
| swapout/in | ○→EM | ○→MM | － | × | SYS: はスワップ禁止が定義 |
| alloc/free | － | － | － | ○ | ワーク席は SYS: のみ |
| cap | － | － | ○ | － | 競合上限は SG0: の概念 |
| rename/move | × | × | × | × | swap がデバイス間移動を兼ねる。同デバイス内は後続 |

## 注意・制限

- MM0: arena はプール席（CFIO／SCMCORE／TISH 常駐席等）と
  重なります。それらのプログラムを走らせると MM0: の
  内容は壊れます。常駐化と席競合の解消は後続項目です。
- ディレクトリはデバイスあたり 8 件まで、ファイル名は
  10 文字まで、階層はありません。
- 実機未検証です（xmil 実走で検証）。

## 収録ディスク

- `ddmap.d88`（DDMAP＋DDHELLO＋PATHRUN＋TISH＋常駐一式）

## 関連文書

- [interface-spec §3.7.8](../interface-spec.md)
- [完全コマンドリファレンス](../command-reference.md)
