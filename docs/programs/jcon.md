# JCON／JCONTST：日本語コンソールドライバと実証

HOOKSV（[hooksv.md](hooksv.md)）の登録者として
働く日本語コンソールドライバです。SJIS の
全角文字を 2 セルで表示し、GETLIN 行入力で
SKK 方式のかな漢字変換ができます。IME は
吸収せず、チェーンの下流として利用します。
仕様は [interface-spec.md](../interface-spec.md)
§2.16 が正です。X1 classic のみです。

## 使い方

```
n i
r hooksv
g 4000
r jcon
g 4000
```

- `g 4000`：導入／再導入。`JCON ON` と
  表示します。HOOKSV が無いと
  `JCON: HOOKSV REQUIRED` で拒否します。
- `g 4000 QUERY`：状態表示（`JCON ON`／
  `SHADOW: EMM SEGMENT` 等、辞書・フォントの
  有無）。照会の前に毎回 `r jcon` で
  再ロードしてください。
- `g 4000 OFF`：解除（グリフ消去、GRAM
  解放、登録解除）。

GRAM を他者が所有している場合は
`JCON: GRAM HELD BY X` と所有者を表示して
導入を拒否します。自動縮退はしません。

桁数は 40 桁固定です。全角ペアは 8px セル
2 個＝16px グリフという幾何が理由で、80 桁
（[WIDTH](width.md)）では 2 セルが 8px になり
GRAM 平面と合いません。80 桁での導入は
`JCON: 40-COLUMN MODE ONLY (WIDTH 40 FIRST)`
と表示して拒否します（QUERY／OFF は可）。
導入中に 80 桁へ切り替えた場合は縮退します：
CONOUT は次段へ素通し（ASCII／半角カナのみ、
SJIS ペアは表示されません）、KEYIN は
SKK マーカーを付けず素通し、GETLIN は
変換なしの追記＋BS 入力になります。40 桁へ
戻すと全機能が復帰しますが、影バッファは
切替時の画面消去とずれるため、スクロール
再描画で切替前の行が残ることがあります
（再導入で同期し直せます）。常駐体は
19 ブロックです。

CC（[cc.md](cc.md)）は EMM モードでは GRAM を
占有しないため、GRAM 所有の競合では拒否され
ません。ただし JCON／HOOKSV 常駐体（0x9000 席）は
CC 常駐像と重なるため、JCON 導入中の `r cc` は
標準シェルがロード前に
`HOOK LIVE IN POOL: OFF/STOP FIRST` と表示して
明示拒否します（以前は常駐体が上書きされ
プロンプトに戻りませんでした）。CC を使う前に
`r jcon` → `g 4000 OFF` → `r hooksv` →
`g 4000 STOP` としてから `r cc` してください。
終了後は `n i` → HOOKSV 再導入 → JCON 再導入で
戻ります。同じガードで、導入中の `l`（SCMCORE
ロード）と `i g`（GRAMSV／GWDRV ロード）も
明示拒否されます。

## 表示

SJIS ペアは全角 2 セルで、.MISAKI8 の
8×8 グリフを横倍角（16×8）で描きます。
ASCII／半角カナは 1 セルです。漢字 ROM は
当面使わず MISAKI8 横倍角で代替します
（主人公構成に漢字 ROM がある点とは
ズレます。仕様 §2.16 に明記）。

フォントと辞書は共有 EMM 割当て
`MDVFONT`／`GAIJI8`／`.KJDICT` の再利用
のみで、ファイル自体の読み込みは未実装です。
先に MDV／KSCED で割当てを作ってください
（例：uni1 で MDV、uni2 で KSCED の変換を
1 回行うと割当てが残ります）。無ければ
〓表示・かな確定のみに縮退します。
uni3.d88 には JCON／JCONTST のみ収録し、
IME／.KJDICT／.MISAKI8 は作業盤の空きを
保つため入れていません。

影バッファ（40×25 セル）は名前付き
セグメント `JCONSHDW` で、EMM プールを
先に試し駄目なら MM プールに置きます。
スクロールは影シフト＋全行再描画です。
導入時のスナップショットは単独文字のみで
属性を保持しないため、色付き表示は初回
スクロールで現在属性（白）になります。

## SKK 変換（GETLIN）

IME と併用する場合の導入順序は
HOOKSV→JCON→IME→JCON 再導入です
（IME は管理者経由化済みで、GETLIN は
JCON が所有したまま IME は変換段として
登録されます。最後の JCON 再導入は
IME 本体アドレスの解決のためです）。

ESC で IME のかなモードを ON にしてから、
大文字で読み入力を始めます（▽表示）。
2 つ目の大文字で送り仮名開始、スペースで
変換、候補は最下行を借用して表示します
（▼＋選択候補を `[]` で囲み＋他候補＋
`n/m`）。スペース／TAB 次候補、BS 前候補、
Enter 確定、^G 取消です。辞書が無い場合は
`NOT FOUND / NO DICT` 表示でかな入力のみ
継続します。

## 実証

```
n i
r hooksv
g 4000
r jcon
g 4000
r jcontst
g 4000
```

6 群（常駐／有効旗／GRAM 所有者、ペア出力
2 セル＋影、右端折り返し、BS ペア移動、
ASCII 回帰、スクロールで影移動）を検証し
`JCONTST PASS` と表示します。引数 `SKK`
形式は GETLIN 1 回で変換確定した行を
検査します（要 IME＋.KJDICT 割当て）。
証拠ブロックは 0xE680 に残ります。
uni3.d88 に収録されています。
