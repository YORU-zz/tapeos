# CASLⅡ言語仕様（TCASL）

TCASL は CASLⅡアセンブラと COMETⅡエミュレータです。
GR0〜GR7、SP、PR、FR（OF／SF／ZF）を持ち、語は16ビットです。
メモリは4,096語です（COMETⅡ本来の65,536語はプログラム席に
128KBを置けないため縮小。空きセルとして明記）。

## 対称性・網羅性マトリクス

| 領域 | 実装 | 空きセルと理由 |
|---|---|---|
| 転送 | `LD`（メモリ形・レジスタ形）`ST` `LAD` | なし |
| 算術 | `ADDA SUBA ADDL SUBL`（両形） | なし |
| 論理 | `AND OR XOR`（両形） | なし |
| 比較 | `CPA CPL`（両形） | なし |
| シフト | `SLA SRA SLL SRL` | なし |
| 分岐 | `JMI JNZ JZE JUMP JPL JOV` | なし |
| スタック・呼出 | `PUSH POP CALL RET` | なし |
| その他 | `NOP SVC`（1=IN、2=OUT、0=終了） | 他のSVC番号は未定義（定義済み失敗） |
| 指示 | `START END DS DC` | なし |
| マクロ | `IN OUT RPUSH RPOP` | なし |
| 記法 | ラベル、GR1〜GR7指標、`=n`／`=#hhhh`／`='c'`リテラル、`label+1`式、`;`コメント、`#hhhh`、文字定数、文字列DC | 複雑な式（括弧・乗除）なし |

## 制限

- ソース4,096バイト、ラベル128、リテラル64、実行100万ステップ。
- `IN` はコンソール1行を1語1文字で格納し、長さ語へ実長を書きます。
  `OUT` は長さ語の文字数を出力して改行します。
- アドレス範囲外・未知SVC・不正命令は定義済み失敗です。
- 引数形式はプログラムの `OUT` だけを標準出力へ出します（82規約）。
  `-t` トレースと `-r` レジスタ表示は明示指定時のみです。

## 例

```casl
HELLO   START
        OUT     MSG,LEN
        RET
MSG     DC      'HELLO, CASL II'
LEN     DC      14
        END
```
