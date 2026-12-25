# シリアル／PTY 外部ターミナル接続手順

TapeOS（X1）と外部ターミナルをシリアル線で繋ぐ手順です。
方向は2つあります。どちらも同じ配線（9600bps 8N1 固定）を使います。

| 方向 | TapeOS 側 | 外側 |
|---|---|---|
| こちらから外へ入る | `DTERM`（ダム端末） | ログイン先・別機械のシリアルコンソール等 |
| 外から TapeOS を操作する | `DEVCTRL /dev/pty bind se` | ターミナルソフト（picocom／minicom／screen 等） |

原作に明示は無く、再現側の味付けです。ボーレート・フレーミングの
変更経路は無く、9600bps 8N1 固定です（IOCS 契約）。
モデム線（DTR／RTS／CD）・ブレーク・受信エラー表示は空きセルです。

## 1. 配線を用意する

### 実機の場合

X1 の RS-232C ボードと相手をクロスケーブル（ヌルモデム）で繋ぎ、
相手側を 9600bps 8N1 に設定します。以下「2.」以降の
エミュレータ固有の手順は不要です。

### エミュレータ（xmil-libretro）の場合

xmil コアの i8251（RS-232C ボード）にはホストブリッジがあり、
環境変数 `XMIL_SERIAL` にキャラクタデバイス名を渡すと、その
デバイスへ配線されます。指定が無ければボードは未接続で、
送信は虚空へ流れ、受信は来ません。

Debian 等のホストでは、PTY ペアを作って片側をコアへ、
もう片側をターミナルソフトへ渡します。`socat` の例：

```sh
socat PTY,link=/tmp/x1ser,raw,echo=0 PTY,link=/tmp/x1term,raw,echo=0 &
XMIL_SERIAL=/tmp/x1ser retroarch -L <x1_libretro.so へのパス> <ディスクイメージ>
```

別ターミナルで外側を開きます（9600 は名目値。ホスト側 PTY は
バイトをそのまま運び、9600bps はエミュレートされた
TxRDY／TxEMPTY のタイミングにだけ効きます）：

```sh
picocom -b 9600 /tmp/x1term
# または: screen /tmp/x1term 9600 / minicom -D /tmp/x1term -b 9600
```

注意：

- `XMIL_SERIAL` はコア起動時に読まれます。RetroArch 起動後に
  変えても効きません。変えたら RetroArch ごと再起動してください。
- Android 版 RetroArch には環境変数を渡す口が無いため、
  この配線は未対応です（G64 等では使えません）。
- `socat` を終了すると配線は切れます。使い終わったら
  `socat` のプロセスを終了してください。

## 2. こちらから外へ入る（DTERM）

外側にログイン先等を用意した状態で、TapeOS 側（ddmap.d88 収録、
DEVCTRL／`.SEROVL` と同席、X1 専用）で：

```
r dterm
g 4000          ダム端末開始（リモートエコー前提）
g 4000 -e       ローカルエコー付き（相手がエコーしない場合）
```

- ESC を含むキーはすべて線へ送ります（Ctrl-] を除く）。
  受信バイトはそのまま画面へ出します（生表示）。
- Ctrl-] でエスケーププロンプト `DTERM>` へ落ちます
  （telnet 形。**即終了ではなくなりました**。終了は `q`）。
  セッションを維持したままローカルコマンドを実行して
  復帰できます。ファイル転送はここから SXFER を呼びます
  （下の「ログイン中にファイル転送する」）。
- `.SEROVL` が無い環境では `DTERM: NO SERIAL (.SEROVL)` を出して
  終了コード 1 です。

詳細は [DTERM 個別文書](programs/dterm.md) を見てください。

### Debian へログインする（agetty を繋ぐ）

外側が Debian の場合、ターミナルソフトの代わりに PTY の
片割れへ `agetty` を繋ぐと、DTERM がそのまま Debian の
ログイン端末になります。`agetty` は root 権限で実行します。

エミュレータの場合（配線は「1.」の socat の例。ただし
agetty 側の PTY には `clocal=1` を付けます）：

```sh
socat PTY,link=/tmp/x1ser,raw,echo=0,clocal=1 PTY,link=/tmp/x1term,raw,echo=0,clocal=1 &
XMIL_SERIAL=/tmp/x1ser retroarch -L <x1_libretro.so へのパス> <ディスクイメージ>
```

別ターミナルで、agetty 側 PTY の実体（`/tmp/x1term` の
リンク先）を agetty に渡します。agetty の行名は `/dev/` からの
相対名で渡す決まりなので、リンク先の `pts/<番号>` を切り取ります：

```sh
sudo agetty -L -J -i -8 "$(readlink /tmp/x1term | sed 's|^/dev/||')" 9600 vt100
```

- `-L` はローカル回線（モデム線のキャリア待ちをしない）、
  `-J` は画面クリア抑止、`-i` は issue 表示抑止、`-8` は
  8 ビット端末です。端末タイプは `vt100` を名乗ります。
- この状態で TapeOS 側で `r dterm`、`g 4000`（ローカル
  エコー無し。エコーは Debian 側が返します）とすると、
  数秒で `<ホスト名> login:` が出ます。あとは通常の
  ログインです（パスワード入力も Debian 側の作法どおり）。
- root でログインしたい場合は、その行名が `/etc/securetty`
  に無いと拒否されます。通常ユーザーはそのまま入れます。
- ログアウトすると agetty は終了します。再ログインには
  agetty を再実行してください（常駐させたい場合は systemd の
  `serial-getty@<行名>.service` の形に寄せますが、PTY の
  番号は socat 起動ごとに変わるため、手動実行が素直です）。
- 実機シリアルの場合は socat の代わりに実デバイス名を
  そのまま渡します（例：`sudo agetty -L -J -i -8 ttyS0 9600 vt100`）。

この手順はホスト側（socat PTY ペア＋agetty）で
login プロンプト表示まで実走確認済みです。DTERM 経由の
実ログインと実機は未検証です。

### ログイン中にファイル転送する（エスケープ＋SXFER）

Debian にログインしたままファイルを送受信する形です
（2026-12-25 ユーザー指摘が本筋）。相手側で受信／送信
コマンドを先に実行しておき、DTERM からエスケープして
SXFER を実行します。セッションは切れません。

送る場合（TapeOS → Debian）:

1. Debian 側で `rz` を実行する（受信待ちになる）。
2. Ctrl-] で `DTERM>` へ落ちる。
3. `sxfer send zmodem FILE` を実行する。
4. 終了表示のあと自動で端末へ戻る。Debian の
   プロンプトが続いているはずです（出なければ Enter）。

受け取る場合（Debian → TapeOS）は逆で、Debian 側で
`sz FILE` を実行してからエスケープし、
`sxfer recv zmodem` です。XMODEM／YMODEM／Kermit も
同じ形で、相手側コマンドは `rx`／`rb`／`kermit` 等に
読み替えてください（[SXFER 個別文書](programs/sxfer.md)）。

注意：

- 子コマンドの実行には EMM プール＋PATHRUN が要ります
  （ddmap.d88 には同席しています）。無い環境では起動を
  拒否してプロンプトに留まり、端末は使い続けられます。
- プロンプト表示中と子実行中は受信バイトを表示しません。
  相手が待ち状態でないと出力が取りこぼれることがあります。
- プロンプトの他の入力は `?`（ヘルプ）で確認できます。
  `e` ローカルエコー切替え、`]` Ctrl-] そのものの送出、
  Enter／`c` 復帰、`q` 終了です。

## 3. 外から TapeOS を操作する（逆側）

`/DEV/PTY` は「お行儀の良いプログラム」のコンソール正規入口で、
標準は `/DEV/CON` に繋がっています。これをシリアルへ繋ぎ替えると、
PTY を使うプログラムの入出力が外部ターミナルへ出ます
（画面はグラフィック等に空けられます）：

```
DEVCTRL /dev/pty bind se     PTY の繋ぎ先をシリアルへ
DEVCTRL /dev/pty bind con    ローカル画面へ戻す
DEVCTRL /dev/pty bind jcon   日本語コンソール層へ（常駐 JCON が要る）
```

- 繋ぎ替えはプログラムを跨いで残ります。戻し忘れると次の
  PTY 利用プログラムも外部ターミナル側に出ます。
- ブロッキング／ノンブロッキング入力の切替えは
  `DEVCTRL /dev/pty block|nonblock`（`/dev/se` も同様）です。
- 空きセル：外部端末向け getty（PTY を SE に繋いでシェルを
  起動する形）は消費者追随として未了です。現行は繋ぎ替えまでで、
  繋ぎ替えただけでは標準シェル自体は外部ターミナルへ移りません。
  PTY をコンソールとして使うプログラムから効きます。

## 4. 終了と後片付け

1. DTERM は Ctrl-] のエスケーププロンプトで `q` と入れて抜けます。
2. 逆側は `DEVCTRL /dev/pty bind con` で戻します。
3. エミュレータの場合は RetroArch を終了し、`socat` も終了します。
   agetty を繋いでいた場合は、ログアウトで agetty 自体は
   終了しています（ログイン中のまま切る場合は agetty を
   終了してください）。

## 空きセル

- ボーレート変更、モデム線表示・制御、ブレーク送出、受信エラー表示。
- Android 版 RetroArch への環境変数口（コア側の対応が要る）。
- getty 形消費者追随（逆側：TapeOS 自身が外部端末へ
  ログインを出す形）、既存プログラムの PTY 移行。
  Debian 側 agetty へのログインは「2.」の手順で可能です。
- 実機未検証（xmil まで）。DTERM 経由の実ログインも未検証です。
