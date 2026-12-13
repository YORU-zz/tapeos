# Termux で読む・いじる

Android の Termux でこのリポジトリを扱う場合の小技です。

公開されている tapeos リポジトリを git clone する場合、
`termux-setup-storage` で用意される `~/storage/` の中に
本体ストレージからのシンボリックリンクを作成し、それをさらに `~/` へリンク。
その中にクローンしておくと便利になります。

素の Termux はあくまでも CUI 環境なので Markdown ビューワーが存在しません。
先程のリンクにより Android 側から通常のファイル同様にアクセス出来るので、
Markdown 形式の文書は Android アプリで読むと良いでしょう。

また vim などのエディタに不慣れな場合も Android アプリから編集可能ですし、
GitHub との連携アプリがあるならそちらも使えます。

注意：本体ストレージは大文字小文字を区別しません。そのため
`index.md` → `INDEX.md` のような大文字小文字だけの改名が
含まれる更新では、pull が衝突することがあります。その場合は
変更を `git stash` で退避してから pull し、stash を捨ててください。

## Termux の中で TapeOS を動かす（x1term）

RetroArch に行かなくても、Termux の中でそのまま TapeOS を触れます。
xmil-libretro フォーク同梱のテキスト専用フロントエンド `x1term`
（`tools/termux/`）が、パッチ済みコアを読み込んで X1 のテキスト面
だけを端末に文字として描きます。グラフィック面は表示されませんが、
コア内部では通常どおりエミュレートされるので、グラフィックを使う
プログラムも壊れません。音は出ません。PCG の再定義文字と
GRAM に描かれた漢字（MDV / KSCED の漢字表示）は表示されません。

配布物（arm64）を展開して:

```
chmod +x x1term
./x1term --system system shell.d88
```

`Ctrl+]` で終了、`Ctrl+O` でディスクイメージ交換です。
起動待ちが長い場合は `--speed 4` のように倍速指定できます。
