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
