# dict/ — かな漢字変換辞書

- `kjdict-seed.txt`：自作シード辞書（186エントリ、MIT）。
- `SKK-JISYO.S`：SKK 辞書（skk-dev/dict、コミット 0a164e6）。
  Copyright (C) 1988-1995, 1997, 1999-2003 Masahiko Sato ほか
  SKK Development Team。ライセンスは GPL-2.0-or-later
  （本文は `COPYING.GPL-2.0`）。
- `kjdict-s.bin`：`SKK-JISYO.S` から `tools/mkkjdict.py` で生成した
  KJDICT 形式の実辞書（3,377エントリ、43,149バイト）。
  生成元と同じく GPL-2.0-or-later で、TapeOS 本体（MIT）とは
  別ライセンスのデータです。

再生成：

```
python3 tools/mkkjdict.py dict/SKK-JISYO.S dict/kjdict-s.bin \
  --source-id 1 --license-id 1
python3 tools/mkkjdict.py --verify dict/kjdict-s.bin
```

形式の詳細は `docs/kjdict-format.md` を参照してください。
