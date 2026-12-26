# PAGEBIN：ページングバイナリ実行

## 用途

64KB を超える単一バイナリを、8KB の実行窓
（0xA000–0xBFFF）を通して実行するランタイムです
（tech-22 の比較検証で決めた協調ゲート形）。
容器形式 PGB1 は 256B ヘッダー＋2KB ページ群で、
ページ数に上限はありません（像全体は常駐しません）。
TOSR（64KB 以下の単一像再配置形式）とは別形式で、
TOSR フラグにページング用ビットはありません
（interface-spec §5.10）。

- 窓は 2KB × 4 スロット。スロット0が実行スロット
  （ページは org 0xA000 前提）、残り3つがページ
  キャッシュ（ラウンドロビン追出し）です。
- ページを跨ぐ制御移行は協調ゲート：ページコードが
  `HL=対象ページ, DE=対象オフセット` で 0x4003 を
  CALL すると、ゲートがページを窓へ読み込み、呼び、
  呼び出し元ページを再読込みして戻ります。入れ子可。
- コードページは読専用です。書込みデータは常駐域
  （窓外）に置いてください。書戻しはありません
  （空きセル、理由は tech-22）。
- ページミス時は容器の対象レコードを直接読みます
  （pl_search で解決し DREAD/RREAD。容器は連続
  エクステント前提で、FS2 の 32bit サイズが
  64KB 超容器の置き場所になります。FS1 ver.0 盤は
  サイズ欄 16bit のため 64KB 超容器を置けません）。
- 窓 0xA000–0xBFFF は実行中 PAGEBIN が占有します
  （CFIO 席 0x9000 とは重なりませんが、窓内の
  常駐物は壊れます）。

## 起動形式

`r pagebin` → `g 4000 [-v] PGDEMO`
（82 引数規約、引数形式のみ）。成功時はプログラム
自身の出力以外無言で、`-v` で FAULTS/HITS を表示
します。終了コードは ARGBUF+63 に入ります。

```
PAGEBIN [-v] FILE.pgb
PAGEBIN -V
```

## 容器の生成（ホスト）

`tools/mkpage` が対になります。

```
tools/mkpage pack OUT.pgb [--name NAME] [--entry P:O] PAGE...
tools/mkpage packbin OUT.pgb [--name NAME] BINFILE
tools/mkpage list FILE.pgb
tools/mkpage verify FILE.pgb
tools/mkpage demo OUT.pgb
```

`demo` は 40 ページ（80KB 超）の検証像で、各ページが
自分の番号（16進1桁）を表示して次ページをゲート
呼出しし、最終ページが `!` を表示します。

収録は pagebin.d88（PAGEBIN＋PGDEMO、FS2）。
実機未検証（xmil 実走で検証）。
