# TCASL：CASLⅡ＋COMETⅡ

CASLⅡアセンブラと COMETⅡエミュレータです。専用盤
`images/casl.d88` に `HELLO.CASL` 入りで収録します。

```
r tcasl
g 4000 HELLO.CASL
g 4000 -r HELLO.CASL
g 4000 -t HELLO.CASL
g 4000 -V
```

引数形式は対話なしで完走し、標準出力はプログラムの
`OUT` だけです。言語仕様と制限は
[lang-casl.md](../lang-casl.md) を参照してください。
メモリは4,096語（COMETⅡ本来は65,536語）です。
実機未検証です。
