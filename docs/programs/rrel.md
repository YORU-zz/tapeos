# RREL：RST 18H 相対ジャンプ/コール形式と RRELDEMO

## 用途

再配置情報を一切持たず、書換え無しで任意アドレス
（ページ整列不要）に置いて実行できる実行形式です
（interface-spec §5.9）。原作第31話目標 (5)
「RST を用いた 16bit 相対ジャンプ/コール、
IX=ヒープベース、IY=スタックフレームポインタの
新実行形式」の再現で、形式名 RREL、RST 18H の
割当て、op 符号化、ヘッダ配置は再現側の味付けです。

像内のジャンプ/コール/データ参照は全て
`RST 18H`＋op バイト＋符号付き16bit変位の
4バイト形式で書きます。対価は1箇所4バイトと
ハンドラ実行の約60–110 Tステートで、原作の
「再配置情報不要だがオーバーヘッド大」という
位置づけそのままです。大きなプログラムは
書換え方式の TOSR（§5）が正規形で、RREL は
配置先を実行直前まで決められない・移動しながら
実行する・整列できない配置が要る小さい
プログラム向けです。固定席は平坦形式のままです。

## 書き方

ホスト pasmo では `src/rrel.inc` を include します。
像は org 0 でアセンブルし、4つのラベルを定義します。

```
        org     0
        include "src/rrel.inc"
rrel_main:
        rcall   sub             ; 無条件コール
        rjz     done            ; 条件ジャンプ
        rlea_hl msg             ; HL = msg の実アドレス
        call    0e409h          ; IOCS 等の固定アドレスは通常どおり
        ret
sub:    rframe                  ; IY フレーム開始
        ld      a, (iy + 4)     ; 引数
        ld      (ix + 0), a     ; ヒープ変数
        rleave
msg:    db      "hi", 0
rrel_heap:
        ds      64, 0
rrel_heap_end:
rrel_end:
```

マクロは RJMP / RCALL / RJNZ・RJZ・RJNC・RJC・
RJPO・RJPE・RJP・RJM / RCNZ・RCZ・RCNC・RCC・
RCPO・RCPE・RCP・RCM / RLEA_HL・RLEA_DE・
RLEA_BC・RLEA_IX・RLEA_IY / RFRAME / RLEAVE です。
機上アセンブラ（EDAS/NEWASM）にはマクロが無いため、
4バイト形式を手書きします
（`RST 18H` / `DB op` / `DW 対象-($+2)`）。
平坦バイナリからの自動変換はありません。
コード自体が相対形式で書かれている必要があります。

入口（rrel_main）では IX=ヒープ先頭
（ヒープはゼロ初期化済み）、IY=戻り番地を指す
フレームポインタです。IX/IY は呼出し先保存、
AF/BC/DE/HL は呼出し側保存のスクラッチです。
有効 op は転送自体では全レジスタとフラグを
保存します（RLEA は対象ペアだけ変更）。
予約 op は変位を読み飛ばしてキャリセットで
戻るため、将来拡張の検出に使えます。

ハンドラは像に内蔵され（固定費約380バイト）、
入口スタブが RST 18H ベクタを自己設置して
終了時に復元します。割込みハンドラから
RST 18H を使ってはいけません（ハンドラは
再入不可）。ゲスト（CP/M 等）セッション中も
使えません。

## 実行方法

- PATHRUN: `g 4000 -x rreldemo`（記録アドレス）、
  `g 4000 -x -r 6123 rreldemo`（非整列アドレス可）。
  ヘッダが不正な RREL 像は LOAD ERROR で拒否されます。
- DDMAP: `g 4000 exec em0:rreldemo` 等。MM0: は
  その場、他デバイスは SYS: コピーのまま
  書換え無しで実行します。
- 旧ローダーでも平坦ロード＋入口ジャンプで
  そのまま実行できます（自己設置のため）。
- RREL 像を DDMAP `wrap` してはいけません。

引数形式は82規約に従い、成功時は無言です
（出力はプログラム自身のものだけ）。
終了コードは ARGBUF+63 にプログラムが書きます。

## RRELDEMO

ddmap.d88 収録の実証サンプルです。条件分岐の
成立・不成立、レジスタ/フラグ保存、RLEA、
IX ヒープ、IY フレーム引数・局所変数、予約 op、
JR 到達外の遠ジャンプを検査し、
`RREL PASS @配置アドレス` を表示します
（失敗時は `RREL FAIL`、終了コード1）。

xmil 実走で平坦ロード 4000H、PATHRUN 既定配置、
`-r 6123`、`-r C001`、DDMAP exec EM0:/FD0:
（SYS: C800H）での無書換え実行を確認済みです。
MM0: その場実行は初期空き1ブロックにサンプル
（5ブロック）が入らず未実証です。実機は未検証です。

## 関連文書

- [interface-spec §5.9](../interface-spec.md)
- [ddmap.md](ddmap.md)
