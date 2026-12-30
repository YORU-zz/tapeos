# TapeOS コマンドリファレンス（完全版）

TapeOS の標準シェル組み込みコマンドと、ディスク上の全プログラムを網羅したリファレンスです。
各項目の詳細は `programs/` 配下の個別文書にあります。本書は全体像と早見のための一冊です。

- 対象：X1 を第一対象とし、PC-8801／MZ-80B／MZ-80K の差も記します。特に断りがない限り X1 標準ビルドの話です。
- 内容はソースコードとインターフェース仕様（`interface-spec.md`）で裏取りしています。古い文書の転記ではありません。
- 記述は 2026-12-08 時点の現行実装の実態です。

## 読み方・共通の約束

- 標準シェルのコマンドは1文字で、大文字・小文字を区別しません。コマンド文字の直後に英字が続く入力（`cd mm0:`、`dir`、`copy` など）は単語として扱われ、1文字コマンドとしては実行されず `?` になります（2026-12-21 修正。それ以前は `cd` が `c`、`dir` が `d` として解釈されていました）。単語形式のコマンドは `PIN`／`UNPIN` のみです。16進数を詰めた形（`d2000`、`g4000`、`u1`）と、空白・行末・`;` で区切る形は従来どおり使えます。
- 数値はすべて16進数です（アドレス、長さ、ブロック数）。`0x` や `$` の接頭辞はありません。
- ディスクプログラムの起動は、標準シェルで `r 名前` と打って読み込み、続けて `g 4000` と打って実行するのが基本形です。ほとんどのプログラムは 0x4000 配置です（interface-spec §2.3）。
- **コマンドライン引数**：プログラムの起動時に引数を渡す仕組み（ロードマップ82）は実装済みです。対応しているプログラムでは起動時に引数を渡せます（起動形式は各プログラムの文書に記載）。未対応のプログラムでは、従来どおり起動後の対話プロンプトで入力します。本書の「引数」は、標準シェルコマンドの引数、プログラムへの引数、プログラム起動後の対話での入力を指します。
- 空行（Enter のみ）では何も起きず、プロンプトに戻ります。
- **`;` による逐次実行**：1行に `;` で区切って複数のコマンドを書くと、左から順に実行されます（例：`r awk ; g 4000 sum.awk data.csv`）。引用符（`"`／`'`）の中の `;` は区切りになりません。途中のコマンドがエラーになっても、残りはそのまま実行されます。空の区間（`;;` や行末の `;`）は無視されます。
- 標準シェルの行入力カーソル（ブロック）の点滅は、X1 classic で RMM＋BLINK 常駐モジュールをインストールした場合に有効になります（ロードマップ104。手順は [programs/rmm.md](programs/rmm.md)）。未インストール時と MZ／PC-8801 では点滅しません。
- 行入力では行内編集ができます（起動ディスクに `.GTLEDIT` がある場合）：←→でカーソル移動、文字はカーソル位置に挿入、HOME で行頭へ移動します。DEL キーの効き方は機種で違い、MZ ではカーソル位置の文字を削除しますが、X1／PC-8801 では BS と同じ（カーソルの前の文字を削除）になります。X1 では Ctrl+E（行末）、Ctrl+U（カーソル以降を消去）、Ctrl+D（カーソル位置の文字を削除）も使えます。`.GTLEDIT` が無いディスクで起動した場合は従来どおり末尾への追加と BS のみですが、起動後に `.GTLEDIT` のあるディスクへ差し替えて `r .gtledit` と明示的に読み込めば、その場で行内編集が有効になります（2026-12-22。TOS 標準セット盤のドット無し `GTLEDIT` も同じ像で、`r gtledit`／テープでは `t gtledit` が明示ロードです。実行はしません。読み込むだけで席へ常駐します）。MZ-80K ではカーソルキーが行編集に届かないため、使えるのは HOME と DEL です。
- **コマンドライン履歴**（X1 classic、2026-12-17）：↑キーで以前の行を呼び戻し、↓キーで新しい方へ戻ります（最大4行、1行46文字まで。編集中の行は↓で戻ると復元されます）。呼び戻した行はそのまま編集して実行できます。連続する同じ行は1回だけ記録されます。履歴は GETLIN 層の機能なので、標準シェルで入力した行が対象です（プログラムのプロンプト行も記録されます）。起動ディスクに `.HISTMOD` と `.EPOOL` があり EMM がある場合のみ有効で、無い場合は↑↓を無視する従来動作になります。履歴の行は EMM プールの名前付き領域 `.HISTORY` に残るため、プログラム実行で履歴モジュールが追い出されても（像は保存されません）行は失われず、次のプロンプトで自動的に再ロードされます。TISH／TSCMSH の中では、プール席・ドライバ席の退避により履歴は一時停止します（標準シェルに戻ると再開）。
- 存在しないコマンドや引数の解釈に失敗した場合は `?` が出てプロンプトに戻ります。ただし `d zz`（継続ダンプ）のように、失敗してもエラーにならないコマンドもあります（`g` の非16進トークンは名前実行として解釈され、無ければ `NO SUCH FILE` です）。
- 数値の読み取りは先頭の16進数字列だけを見て、後ろのゴミは無視されます（例：`d 4000xy` は `d 4000` と同じ）。5桁以上の数値は下位16ビットへ折り返ります。
- ファイル名はディスク上の名前（例：`TBI`、`FIB.TB`）で指定します。TOSD 名は最大10文字です。
- 各コマンドの詳細は、見出しのリンク先の個別文書にあります。

## 標準シェル組み込みコマンド一覧

| コマンド | 用途 | 詳細 |
|---|---|---|
| H | 簡易ヘルプ | [programs/shell-h.md](programs/shell-h.md) |
| V | バージョン表示 | [programs/shell-v.md](programs/shell-v.md) |
| Q | 日時表示（X1のみ） | [programs/shell-q.md](programs/shell-q.md) |
| C | 範囲コピー | [programs/shell-c.md](programs/shell-c.md) |
| B | バイトパターンフィル | [programs/shell-b.md](programs/shell-b.md) |
| F | ファイル一覧 | [programs/shell-f.md](programs/shell-f.md) |
| R | ファイルの読み込み | [programs/shell-r.md](programs/shell-r.md) |
| W | ファイルの保存 | [programs/shell-w.md](programs/shell-w.md) |
| U | ドライブ選択 | [programs/shell-u.md](programs/shell-u.md) |
| I | RAMDISK の初期化 | [programs/shell-i.md](programs/shell-i.md) |
| T | テープからの読み込み（X1・MZのみ） | [programs/shell-t.md](programs/shell-t.md) |
| S | テープへの保存・新規（X1・MZのみ） | [programs/shell-s.md](programs/shell-s.md) |
| A | テープへの追加保存（X1・MZのみ） | [programs/shell-a.md](programs/shell-a.md) |
| D | メモリダンプ | [programs/shell-d.md](programs/shell-d.md) |
| E | バイトの検査・変更（MON） | [programs/shell-e.md](programs/shell-e.md) |
| M | MM0 インデックスからの削除（X1標準ビルドのみ） | [programs/shell-m.md](programs/shell-m.md) |
| G | 実行 | [programs/shell-g.md](programs/shell-g.md) |
| J | G の別名 | [programs/shell-j.md](programs/shell-j.md) |
| N | 常駐イメージ（X1標準ビルドのみ） | [programs/shell-n.md](programs/shell-n.md) |
| X | 常駐デバッグスタブ（X1標準ビルドのみ） | [programs/shell-x.md](programs/shell-x.md) |
| L | 埋め込み Scheme（ESCM） | [programs/shell-l.md](programs/shell-l.md) |
| K | 漢字デモ（MZ・PC-8801のみ。X1ではディスクプログラム KANJI） | [programs/shell-k.md](programs/shell-k.md) |

### 機種・ビルド別対応表

| コマンド | X1 標準 | X1 4800版 | MZ-80B／MZ-80K | PC-8801 |
|---|:---:|:---:|:---:|:---:|
| H, D, C, B, G, J, V, F, W, R, U, I | ○ | ○ | ○ | ○ |
| T, S, A（テープ） | ○ | ○ | ○ | — |
| Q（日時） | ○ | ○ | — | — |
| M（MM0 削除） | ○ | — | — | — |
| X（デバッグスタブ） | ○ | — | — | — |
| N（常駐イメージ） | ○ | — | — | — |
| K（漢字デモ） | —（※） | —（※） | ○ | ○ |

（※）X1 では `K` はディスクプログラム `KANJI`（`r kanji` → `g 4000`）に移行済みです。

## 第1部：標準シェル組み込みコマンド

### H：ヘルプ

- 形式：`h`
- 標準シェル常駐の簡易ヘルプを表示します。X1 は4行の簡易版、MZ／PC-8801 は12行の全一覧です。詳細なヘルプはディスクプログラムの HELP（`r help` → `g 4000`）にあります。
- 詳細：[programs/shell-h.md](programs/shell-h.md)

### V：バージョン

- 形式：`v`
- 標準シェルのバージョン表示です。機種で表示文字列が違います（X1 は `TAPEOS M5 - OUROBO/ROS REPRO PROJECT`）。
- 詳細：[programs/shell-v.md](programs/shell-v.md)

### Q：日時

- 形式：`q`（X1のみ）
- RTC から現在の日時を読み取って `20YY-MM-DD HH:MM:SS` の形式で表示します。2026-12-21 の TMSH TOS 仕様変更で旧 `C` から移りました。
- 詳細：[programs/shell-q.md](programs/shell-q.md)

### C：範囲コピー

- 形式：`c 転送元 転送先 長さ`（16進数）
- メモリ範囲をコピーします。重なり安全、長さ0は成功、成功時は無言です。
- 詳細：[programs/shell-c.md](programs/shell-c.md)

### B：バイトパターンフィル

- 形式：`b アドレス 長さ パターン [パターン ...]`（16進数、パターン1〜8バイト）
- 範囲をパターンの繰り返しで埋めます。コードバリア用途。成功時は無言で、不正トークン時は1バイトも書かれません。
- 詳細：[programs/shell-b.md](programs/shell-b.md)

### F：ファイル一覧

- 形式：`f`
- 現在のドライブ（`u` で選択中）のファイル一覧を表示します。先頭にドライブ名（`FD:`／`RAMDISK:`）が出て、各行に名前・サイズ・ロードアドレス・ブロック数・TOSR か否か（`TOSR`／`----`、FS1／FS2 盤とトレーラー読取りエラーでは判定不能 `????`。平坦ラップは `TOSR`、RREL は `----` に含まれます。細かい判定は DIR）が出ます。FS2 ではルート目次を列挙し、名前 16 文字（ディレクトリは末尾 `/`）・サイズ 16 進 32 ビットで表示します（ページ表示あり）。媒体が読めない／目録が無いときは `NO FILES`、ファイルが0件のときはドライブ名の行だけを表示します（ロードマップ 251）。
- 詳細：[programs/shell-f.md](programs/shell-f.md)

### R：ファイルの読み込み

- 形式：`r 名前 [アドレス]`
- 現在のドライブからファイルを読み込みます。読み込み先は、そのファイルに記録されたロードアドレスです（`w` で保存した時に決まります）。アドレス（16進）を指定すると記録外のそのアドレスへ読み込みます（ロードマップ 83。`0` は指定なし扱い）。
- 例：`r tbi`（TinyBASIC の読み込み。実行は続けて `g 4000`）
- 0x4000 配置のプログラムを読み込むと、その名前とドライブが記録され、実行後に `g 4000` と打つだけで再読み込み・再実行できます（上記 G の項）。0x4000 以外への読み込みでは記録は消えます。
- HOOKSV／JCON／IME／RMM 等の常駐体が生きている間は、メインメモリプール（0x9000〜0xCFFF）と重なる像（CC 等）の読み込みを `HOOK LIVE IN POOL: OFF/STOP FIRST` で明示拒否します。
- 詳細：[programs/shell-r.md](programs/shell-r.md)

### W：ファイルの保存

- 形式：`w 名前 アドレス 長さ`
- メモリのアドレスから長さバイトを、名前を付けて現在のドライブへ保存します。開始アドレスが、そのファイルのロードアドレスとして記録されます。長さ 0 はエラーです。
- 空き媒体への `W` は、自動的に FS1 形式でフォーマットしてから保存します。
- 詳細：[programs/shell-w.md](programs/shell-w.md)

### U：ドライブ選択

- 形式：`u [ドライブ]`
- `f`／`r`／`w` の対象ドライブを切り替えます。`0`＝FD（起動時の既定）、`1`＝RAMDISK。引数を省略すると現在の選択を表示します。RAMDISK が未設定の状態で `u 1` を選ぶとエラーになります。
- 詳細：[programs/shell-u.md](programs/shell-u.md)

### I：RAMDISK の初期化

- 形式：`i [ブロック数]`／`i 2 [ブロック数]`／`i m [ブロック数]`／`i g [ブロック数]`（`2` と後二者は X1 classic のみ。裸の `i` は RD0、`i 2` は RD1 表示）
- RAMDISK を初期化（再設定）します。ブロック数は16進で、1ブロック＝256バイトです。X1 classic EMM 裏付けに 64KB 制限はなく、256 ブロック超は `RDBIG0`／`RDBIG1` エクステント自動確保です（展示 A 用 novel64 ビルドのみ 256 へクランプ）。他機種上限は MZ-80B＝96／MZ-80K＝80／PC-8801＝68。通常形式で EMM が必要なのは X1 のみです。`i m` はメインメモリプール裏付け、`i g` は GRAM 48KB＋プール領域 16KB＝64KB の合成裏付けへ切り替えます（第19話構成の代替内訳。作中は 32＋32）。`i g` にはドライブ 0 の GRAMSV／GWDRV が必要です。初期化すると平坦 FS0 で整形され以前の内容は失われます。引数を省略すると現在の設定と裏付け（`BACKING: EMM`／`MEM`／`GRAM+MEM`）をユニット名付き（`RAMDISK RD0 ...`／`RAMDISK RD1 ...`、未初期化は `RAMDISK RD0 NOT INITIALIZED` 等）で表示し、未初期化なら取得可能な最大ブロック数も表示します（ロードマップ 251）。予約・台帳エントリや `z` 確保だけでは初期化済みになりません（三層の区別は programs/shell-i.md）。`i 0` はエラーです。
- 詳細：[programs/shell-i.md](programs/shell-i.md)

### T：テープからの読み込み

- 形式：`t [名前]`（X1・MZのみ。PC-8801 にはありません）
- テープからプログラムを読み込みます。読み込み先は、テープの情報ブロックに記録されたロードアドレスです。名前を省略するとテープの先頭のプログラムを読み込みます。
- 詳細：[programs/shell-t.md](programs/shell-t.md)

### S：テープへの保存（新規）

- 形式：`s アドレス 長さ [名前]`（X1・MZのみ）
- メモリのアドレスから長さバイトをテープへ保存します。新規作成で、テープの内容は置き換わります。名前を省略すると `TAPEOS` になります。長さ 0 は拒否されません（情報ブロックだけが書かれます）。
- 詳細：[programs/shell-s.md](programs/shell-s.md)

### A：テープへの追加保存

- 形式：`a アドレス 長さ [名前]`（X1・MZのみ）
- 現在のテープ位置へ、プログラムを追加で保存します（EJECT はしません）。`S`／`A` の直後に続けて記録した場合のみ追加として扱われます。
- 詳細：[programs/shell-a.md](programs/shell-a.md)

### D：メモリダンプ

- 形式：`d [アドレス]`
- 128バイトを表示します（1行＝16バイトの16進表示＋文字表示）。アドレスを省略すると、前回の続きから表示します。`d zz` のように16進数字が無い引数は、エラーにならず継続ダンプになります。
- 詳細：[programs/shell-d.md](programs/shell-d.md)

### E：バイトの検査・変更（MON）

- 形式：`e アドレス`（外部プログラム MON のコマンド。TMSH 内蔵にはありません）
- 対話式に1バイトずつ検査・変更します。各バイトで `アドレス: 現在の値` と表示されるので、16進のバイト値を入力すると書き換えて次へ進みます。空行では書き換えずに次へ進み、`.` を入力すると終了します。
- 詳細：[programs/shell-e.md](programs/shell-e.md)、[programs/mon.md](programs/mon.md)

### M：MM0 インデックスからの削除

- 形式：`m [MM0:]名前`（X1標準ビルドのみ）
- MM0 台帳のエントリを削除し、ビットマップのランを解放します。SYS／予約は `RESERVED ENTRY`、常駐は `RESIDENT - CLEANUP FIRST`、参照中は `IN USE` で拒否します。成功時は無言です。旧モニタのバイト列書き込み `M` は MON の機能で、別物です。
- 詳細：[programs/shell-m.md](programs/shell-m.md)

### G／J：実行

- 形式：`g [アドレス] [引数 ...]`／`g 名前 [引数 ...]`／`g MM0:名前 [引数 ...]`（`J` は `G` の別名です。名前形式は X1標準ビルドのみ）
- 指定アドレスのルーチンを呼び出します。ルーチンが `RET` で戻ると、標準シェルに帰ってきます。アドレスを省略すると、内蔵のデモ（案内文の表示）が動きます。アドレスの後に書いた引数は、起動するプログラムへコマンドライン引数として渡されます（ロードマップ82、最大 8 個）。16進数字でない文字を含むトークンは名前形式で、メモリプールのイメージ（記録ロードアドレスへ復元してコール、HL＝エントリポイント。旧 `n r` の統合）を優先し、無ければ MM0 台帳のエントリをその場実行します。名前衝突はプール優先、`MM0:` 接頭辞で MM0 強制。16進数字だけの名前はアドレス解釈で到達不可。origin 不一致・外部参照ありの TOSR は拒否し DDMAP exec を案内します。
- `g 4000` の連続実行（2026-12-19、PATH 検索経由は 2026-12-21）：標準シェルの前面像も 0x4000 にあり、プログラム終了時に前面像が復元されてプログラム像は消えます。そのため以前は2回目の `g 4000` が `4000 IS THE SHELL - R <PROG> FIRST` になりました（メモリ破壊ではなく席の共有です）。現在は `r` で 0x4000 配置のプログラムを読み込んだ時に名前（トークン）とドライブを記録し、前面像が戻った状態で `g 4000 [引数 ...]` と打つと、記録したプログラムをディスクから再読み込みして新しい引数で実行します。FS2 階層盤（root 盤・UNI# 盤など）ではプログラムが `/BIN` 配下にあり `r` が PATHRUN 経由になるため、PATHRUN が読み込み成功時に記録します（2026-12-21 修正。それ以前は階層盤では記録されず連続実行できませんでした）。像は毎回ディスクから新しくなる点が、他アドレスのプログラムの連続 `g`（メモリ上の像をそのまま再実行）と違います。記録が無い場合と、再読み込みに失敗した場合（ディスク交換等）は、`4000 IS THE SHELL`／`R SHOWS THE ENTRY` と案内して起動しません（2026-12-23 文言是正。0x8000 配置等へ `r` した直後は記録が意図的に消えているため、旧文言の「先に `r` しろ」は事実と食い違いました。`r`／`t` の成功表示末尾に入口アドレスが出るようになったので、そちらで起動します）。記録されないのは、テープから読み込んだプログラム、名前トークンが 10 文字を超える場合、`#!` スクリプトと `-r` 再配置実行（`r`＋`g` では再現できないため）、配置アドレス上書き（`r 名前 4000` で記録配置が 0x4000 でない場合。再読み込みは記録配置で行われるためエラーになります）です。TISH から実行して TMSH へ戻った場合も、前面像の起動で記録が消えるため記録は残りません。PC-8801 は記録の置き場所（ワークページの穴）が無いため従来どおり `r` からやり直しです。
- 詳細：[programs/shell-g.md](programs/shell-g.md)、[programs/shell-j.md](programs/shell-j.md)

### N：常駐イメージ

- 形式：`n`／`n s 名前 アドレス 長さ`／`n w 名前 アドレス`／`n f 名前`（X1標準ビルドのみ）
- メモリ上のプール（0x9000–0xCFFF、最大64ブロック）に、プログラムを「イメージ」として名前付きで保持・再利用するための仕組みです。一覧・格納・書き戻し・解放の4機能を持ちます。実行は `g 名前` です。`n w` は指定アドレスへの書き戻し（実行しません）。
- プールは初期サイズ0で開始し、`n s`／ENSURE（nmlib 経由）／`i m` の需要で自動伸長します。`n f` はコンパクト化して余りブロックを MM0 へ返却します。旧 `n i`／`n r` は廃止で、打つと案内が出ます。総量0の一覧は `MEMORY 0000 BLOCKS` で正常表示です。
- 詳細：[programs/shell-n.md](programs/shell-n.md)

### X：常駐デバッグスタブ

- 形式：`x`（X1標準ビルドのみ）
- 常駐デバッグスタブ（リモートデバッガの下層）に入ります。スタブのコマンドは `D`／`M`／`R`／`B`／`G`／`C`／`Q`／`?` です。使い方の詳細は [remote-debug-protocol.md](remote-debug-protocol.md) を参照してください。ディスク版のデバッガは RDBG（`r rdbg` → `g 4000`）です。 対話部は `x` の時にディスクファイル `.DBGOVL` を席 0xEFA0 へ読み込む分離形です（ロードマップ109。無い場合は `NO DBGOVL` で標準シェルへ戻ります）。
- 詳細：[programs/shell-x.md](programs/shell-x.md)

### K：漢字デモ

- 形式：`k`（MZ-80B／MZ-80K／PC-8801のみ。X1 にはありません）
- 美咲フォントのグリフを FD 上のファイル `.MISAKI8` から読み、2倍で描きます。X1 ではディスクプログラム `KANJI` に移行済みです。
- 詳細：[programs/shell-k.md](programs/shell-k.md)、[programs/kanji.md](programs/kanji.md)

## 第2部：ディスクプログラム（ファイル・メディア系）

いずれも TOSD プログラムで、起動は `r 名前` → `g 4000`（0x4000 配置）です。ファイル・メディア系の 16 つ（DEL／REBUILD／DIR／FDIR／FCOPY／FNEW／MKTOSD／MKTAPE／FS1T／MT／TAR／COPY／REN／NEWFILE／TLINK／SAR）は `g 4000` の後にコマンドライン引数を付けられます（TLINK／SAR は引数なしで使い方表示、DIR／FDIR は引数なしで既定の一覧表示、その他は引数なしの起動が従来どおり対話形式です）。

| プログラム | 用途 | 収録 | 詳細 |
|---|---|---|---|
| DEL | ファイルの削除 | fd.d88 | [programs/del.md](programs/del.md) |
| REBUILD | 空き目次の再構築 | fd.d88 | [programs/rebuild.md](programs/rebuild.md) |
| DIR | TOSD ディスクと dd-mmap セグメント（MM0:/EM0:/GR0:/EM1:/SG0:/SYS:）の一覧（ドライブ・パターン指定可、裸のディレクトリ名は中身一覧、`-r` 再帰） | shell.d88、fd.d88、root.d88、tools.d88、cc2.d88、cc3.d88、tos.d88 | [programs/dir.md](programs/dir.md) |
| CFILER | C 実装の簡易ファイルマネージャー（hjkl 移動、Enter 実行して戻る、v／e／c／r／d／u、階層対応。`-l` 一覧のみ） | cdev.d88 | [programs/cfiler.md](programs/cfiler.md) |
| PWD／CWD／CD／MKDIR／DELDIR | TOS 標準名のカレントディレクトリ表示・変更、ディレクトリ作成・空目次削除（FSUTIL 本体の標準名版） | tos.d88、tos.cmt | [programs/pwd.md](programs/pwd.md)、[programs/cwd.md](programs/cwd.md)、[programs/mkdir.md](programs/mkdir.md)、[programs/deldir.md](programs/deldir.md) |
| DATE／TIME／CAL | 日時・時刻・カレンダー表示（RTC、X1専用） | DATE／TIME は shell.d88、fd.d88、uni.d88。CAL は uni3.d88（2026-12-30 B43 で fd.d88 から移動）（TSCM モジュール系で .TSCMOVL が増え shell.d88 から移動） | [programs/datetime.md](programs/datetime.md) |
| DIFF／PATCH | unified diff の作成と適用（GNU diff/patch と相互運用） | shell.d88、fd.d88 | [programs/diffpatch.md](programs/diffpatch.md) |
| RCS | 単一ファイルの版管理（ci/co/log、アーカイブ FILE,V） | fd.d88、uni3.d88 | [programs/rcs.md](programs/rcs.md) |
| FDIR | 外来形式ディスクの一覧（FAT／CP/M／Hu-BASIC、FD／RD0／RD1、ページング） | fd.d88、root.d88、tos.d88、uni.d88 | [programs/fdir.md](programs/fdir.md) |
| FCOPY | 外来形式⇔TOSD のファイル複写 | fd.d88 | [programs/fcopy.md](programs/fcopy.md) |
| FNEW | 外来ディスクの新規フォーマット（CP/M／FAT12） | fd.d88 | [programs/fnew.md](programs/fnew.md) |
| MKTOSD | 起動可能FDの作成（源ディスクから複写） | shell.d88、fd.d88 | [programs/mktosd.md](programs/mktosd.md) |
| MKTAPE | 起動可能テープの作成（源ディスクから複写） | shell.d88、fd.d88 | [programs/mktape.md](programs/mktape.md) |
| FS1T | テープ・ブロックデバイス（FS2 ボリュームのテープ保管・交換） | fd.d88 | [programs/fs1t.md](programs/fs1t.md) |
| MT | テープ操作（mt 相当：巻き戻し／早送り／再生／録音／一覧／読み戻し確認／書込み確認） | fd.d88、uni2.d88、tools.d88 `/BIN`、ddmap.d88 | [programs/mt.md](programs/mt.md) |
| WAVTAPE | テープ音声と WAV の往復、T1B1 圧縮・展開・PSG ミュージックプレイヤー（8000Hz 1ビット矩形波） | uni2.d88 | [programs/wavtape.md](programs/wavtape.md) |
| USELOOP | ループデバイス LO0: へのファイル束縛（一瞬のマウント） | ddmap.d88 | [programs/useloop.md](programs/useloop.md) |
| USE | ドライバの組み込み／切り離し（INITRC 統一インターフェース） | tos.d88、ddmap.d88、tools.d88 `/BIN` | [programs/use.md](programs/use.md) |
| DEVCTRL | 統一デバイス管理（`/dev/<name> <sub>` 入口、MT／USE／USELOOP へ委譲） | ddmap.d88 | [programs/devctrl.md](programs/devctrl.md) |
| DTERM | シリアル・ダム端末（CON⇔SE直結、Ctrl-]エスケープでローカルコマンド／SXFER実行） | ddmap.d88 | [programs/dterm.md](programs/dterm.md) |
| SXFER | シリアル・ファイル転送（X/Y/ZMODEM・Kermit） | ddmap.d88 | [programs/sxfer.md](programs/sxfer.md) |
| DD | ブロックコピー（if=/of=/bs=/count=/skip=/seek=） | ddmap.d88 | [programs/dd.md](programs/dd.md) |
| TAR | ustar アーカイブの作成・一覧・展開（LZRC 圧縮対応） | shell.d88、fd.d88 | [programs/tar.md](programs/tar.md) |
| COPY | TOSD ファイルのドライブ間複写・再帰複写と FD 丸ごと複写 | root.d88、tools.d88、cc2.d88、cc3.d88（`/BIN`） | [programs/copy.md](programs/copy.md) |
| REN | ファイル名変更（TOSD／RAMDISK／CP/M／FAT12／Hu-BASIC） | fd.d88 | [programs/ren.md](programs/ren.md) |
| NEWFILE | サイズ0ファイルの作成（TOSD／RAMDISK） | fd.d88 | [programs/newfile.md](programs/newfile.md) |
| TLINK | TOSOBJ 1 モジュール／TOSAR 1 アーカイブの機上リンク | shell.d88、fd.d88、uni3.d88、cc.d88 | [programs/tlink.md](programs/tlink.md) |
| SAR | TOSAR 1 オブジェクトアーカイブ（Small AR） | fd.d88、uni3.d88、cc2.d88 | [programs/sar.md](programs/sar.md) |
| TMAKE | Tiny Make（依存関係による再ビルド） | cc2.d88、cdev.d88 | [programs/tmake.md](programs/tmake.md) |
| TOUCH／ECHO／TRUE／FALSE | UNIX 定番の外部コマンド（作成／mtime更新・表示・成否） | TOUCH は uni3.d88、fd.d88、tools.d88 `/BIN`。ECHO／TRUE／FALSE は uni3.d88、cc2.d88、tools.d88 `/BIN`（2026-12-19 に CFIO 版10 成長で fd.d88 から再配分） | [programs/touch.md](programs/touch.md) |
| CPP | C プリプロセッサ（CC の前段） | cc.d88 | [programs/cpp.md](programs/cpp.md) |
| CC | フル K&R C コンパイラ（常駐＋オーバーレイ13本） | cc.d88（相方盤 cc2.d88） | [programs/cc.md](programs/cc.md)、[lang-cc.md](lang-cc.md) |
| SOSCRN | S-OS画面・キーコールのTOS実装（X1専用） | tools.d88 | [programs/soscrn.md](programs/soscrn.md) |
| SOSFIL | S-OSファイルコールのTOS実装（X1専用） | shell.d88 | [programs/sosfil.md](programs/sosfil.md) |
| SOSWRAP | TapeOS用S-OSラッパー（互換レイヤ＋ローダー、X1専用） | shell.d88 | [programs/soswrap.md](programs/soswrap.md) |
| CPMWRAP | TapeOS用CP/Mラッパー（互換レイヤ＋ローダー、X1専用） | shell.d88 | [programs/cpmwrap.md](programs/cpmwrap.md) |
| HELP | 詳細ヘルプ（X1専用） | ep56.d88 | [programs/help.md](programs/help.md) |
| KANJI | 漢字表示デモ（X1専用） | font.d88、ep56.d88 | [programs/kanji.md](programs/kanji.md) |
| EP56TEST | IOCS 診断テスト（X1専用） | ep56.d88 | [programs/ep56test.md](programs/ep56test.md) |
| EMMDIAG | EMM 診断（IPLロード型。標準シェルからは起動できません） | emmdiag.d88（ブートイメージ） | [programs/emmdiag.md](programs/emmdiag.md) |
| DDMAP | デバイス直結 mmap 常駐形（MM0:/EM0:/EM1:/GR0:/SG0:/SYS: 台帳＋実行時再配置＋CFIO 結線） | ddmap.d88 | [programs/ddmap.md](programs/ddmap.md) |
| OVLMGR | OVLS オーバーレイ容器／OVLA 単一ファイルの差し替え・呼び出し（席は MM0: 高位ピン確保。本体実行は PATHRUN `-x` が本体のみ読込） | ddmap.d88 | [programs/ovlmgr.md](programs/ovlmgr.md) |
| PAGEBIN | ページングバイナリ実行（PGB1、2KBページ＋8KB窓＋協調ゲート、64KB超単一像） | pagebin.d88 | [programs/pagebin.md](programs/pagebin.md) |
| PROCMGR | プロセスイメージのファイル化（run/resume/list/info/kill/peek/poke、協調 yield＋CTC スライス・プリエンプション） | ddmap.d88 | [programs/procmgr.md](programs/procmgr.md) |
| FDDIAG | FDD 診断（IPLロード型。標準シェルからは起動できません） | 実行方法は未確認 | [programs/fddiag.md](programs/fddiag.md) |

### DEL：ファイルの削除

- 標準シェルに削除コマンドはなく、削除は DEL が担います。ドライブを選び、ファイル名を入力すると、削除前に名前・サイズ・ロードアドレスを表示して確認（`Y`/`y` のみ実行）します。空行で終了し、複数ファイルを連続して削除できます。引数形式 `g 4000 [-v] [0|1] ファイル名 ...` では質問・確認を省略して即削除し、成功時は無言です（`-v` で従来表示、エラーは常時表示）。ファイル操作系・フィルター系全般に共通する原則です。
- 旧形式 FD を開くと、その場で FS1 形式へ自動移行します。FS1 の空き目次が壊れているディスクでは削除せず、REBUILD の実行を促します。旧形式 RAMDISK では削除しても空きは回収されません。FS2 ではパス指定で削除できます（例：`g 4000 0 BIN/FOO.TXT`。ディレクトリ削除は FSUTIL の `rmdir`）。
- 詳細：[programs/del.md](programs/del.md)

### REBUILD：空き目次の再構築

- FS1 空き目次を、ディレクトリエントリから作り直します。空き目次が壊れて読み出し専用になった FS1 ディスクの修復手段です。旧形式の FD は FS1 へ移行してから再構築します。要約の数値はすべて16進です。空き区間の上限は62件です。確認プロンプトはありません。引数形式 `g 4000 [0|1]` でドライブを指定できます。FS2 では FS2 REBUILD サービスで TOSG を再計算します。**本対応以前の REBUILD バイナリは FS2 を破壊します**（interface-spec §3.7.2）。
- 詳細：[programs/rebuild.md](programs/rebuild.md)

### FDIR：外来形式ディスクの一覧

- `g 4000 [-p|--page] [0|1|2]` で対象ドライブ（0=FD 既定、1=RD0、2=RD1）の形式を自動判定し、外来形式（FAT／CP/M／Hu-BASIC）のファイル一覧を表示します（2026-12-26、棚卸し B15。`-p` は 23 件ページング、DIR `-p` と同じキー）。TOSD ディスクの一覧は DIR（または標準シェルの `F` コマンド）の仕事で、FDIR は TOSD に対して一覧を出しません。ディスクへは一切書き込みません。
- 注意：名前から TOSD の一覧と誤読されやすいですが、FDIR は外来形式専用です。
- 詳細：[programs/fdir.md](programs/fdir.md)

### DIR：TOSD ディスクの一覧

- TOSD ディスク（FD／RAMDISK）のファイル一覧を表示します。外来形式専用の FDIR に対するネイティブ側の対です。引数形式 `g 4000 [-v] [-p] [-r] [0|1|2] [--] [パターン]`（`--` の次は `-v` 等でもパターンそのまま、2026-12-26） でドライブと名前パターン（`*`／`?`）を指定でき、`-r`／`-R`／`--recursive` は FS2 ツリーの再帰一覧（「パス:」見出し＋エントリ＋空行、パターンは各階層に効きディレクトリは常時辿る。平坦形式とセグメント記述子では通常一覧と同じ。深さ16・パス120文字上限、超過は `TOO DEEP` 表示で部分木を飛ばす、2026-12-21）で、引数なしは既定（FD の cwd）の一覧をそのまま表示します（2026-12-20、旧対話形式の `DRIVE?`／`PAGE?` は廃止）。バナーは出さず一覧だけを表示します（`-v` でバナー表示、`-V` はバナーのみ）。`-p`／`--page` で 23 件ごとのページング表示になります（SPACE 次ページ／ENTER 1件／q 打ち切り、MORE・シェル `F` と同じキー。打ち切り時は末尾の件数・空き容量なし。コンソール専用で、既定の無ページング出力は従来どおりスクリプト向けです）。各行の末尾にリロケータブル可否マーク（`TOSR`／`WRAP` 平坦ラップ原点のみ／`RREL` 位置独立／`----` 不可／`????` 判定不能。FS0・FS1・FS2・セグメントは実データで判定し、64KB超・読取不能のみ `????`、ディレクトリは `----`。2026-12-26 公式人柱修正）を出し、末尾にファイル数と空きブロック数を表示します。dd-mmap セグメント記述子（`MM0:`／`EM0:`／`GR0:`／`EM1:`／`SG0:`／`SYS:`、後ろに名前パターン可）では台帳一覧を直接表示します（2026-12-20、DDMAP dir と同じ行形式＋マーク、メタは読み取り専用。未初期化は `NOT INITIALISED`、無いセグメントは `NO DEVICE`）。ディスクへは書き込みません。FS2 では `BIN/`・`BIN/*.TXT` の目次付きパターン、名前 16 文字、サイズ 10 進 32 ビットに対応します。
- 詳細：[programs/dir.md](programs/dir.md)

### FSUTIL：FS1／FS2 ディレクトリ／リンク／PATH 操作

- `r fsutil` → `g 4000 [-v] [0|1|2] mkdir|rmdir|deldir|cd|cwd PATH`／`g 4000 [-v] [0|1|2] link OLD NEW`／`g 4000 [-v] [0|1|2] pwd|which NAME|lwhich NAME`／`g 4000 [-v] [0|1|2] format FS1|FS2`／`g 4000 [-v] path|libpath [VALUE]`。FS1／FS2 のディレクトリ作成・空目次削除・ハードリンク作成・明示整形と、カレントディレクトリ／PATH／LIBPATH（interface-spec §3.7.4）の表示・設定・検索を担います。パスは `FD0:/BIN/FOO` 形式（裸の名前はカレントディレクトリ相対）。引数形式は成功時無言（表示系は本出力として常時表示。`-v` でバナー、`-V` はバナーのみ）、引数なしは対話形式です。平坦な FS0 では `pwd` はルート表示、`cd` はルート形式のみ成功し、作成・削除・リンクは `NOT A HIERARCHY VOLUME` で明示拒否します。
- 詳細：[programs/fsutil.md](programs/fsutil.md)

FS1 ボリューム（interface-spec §3.7.9、名前10文字・階層1段階・127件）でも階層操作が動きます。`FSUTIL [-v] [0|1|2] format FS1|FS2` でボリュームを整形します（破壊的・成功時無言。`i` 初期化直後の RD0／RD1 を FS1 化する明示経路で、整形で対象ドライブの cwd はルートに戻ります。2026-12-22）。

### PWD／CWD／CD／MKDIR／DELDIR：TOS 標準名コマンド

- TOS 標準セットの標準外部コマンドで、FSUTIL 本体にサブコマンドを焼き込んだ標準名版です（2026-12-21）。`r pwd` → `g 4000 [-v] [0|1|2] [FD0:|RD0:|RD1:]` はカレントディレクトリ表示、`r cwd`（別名 `r cd`）→ `g 4000 [-v] [0|1|2] [PATH]` は変更（PATH 省略時は表示）、`r mkdir`／`r deldir` → `g 4000 [-v] [0|1|2] PATH` は作成／空目次削除です。対話形式はなく、MKDIR／DELDIR の PATH 省略は使い方表示です。成功時は無言（表示系を除く。`-v` でバナーと `DONE`、`-V` はバナーのみ）、エラーは常時表示します。収録は tos.d88 とテープ tos.cmt です。
- 詳細：[programs/pwd.md](programs/pwd.md)、[programs/cwd.md](programs/cwd.md)、[programs/mkdir.md](programs/mkdir.md)、[programs/deldir.md](programs/deldir.md)、[tos-disk.md](tos-disk.md)

### DATE／TIME／CAL：日時・カレンダー

- スクリプトから使える日時コマンドです。DATE は `2026-12-15 TUE 14:06:06`、TIME は `14:06:06`、CAL は月カレンダー（今日に `*`）を表示します。CAL は `g 4000 [MM [YYYY]|YYYY]` で任意の月・年も出せます。時計の源は IOCS RTGET 席（X1 のサブ CPU RTC）で、RTC の無い機種では `NO RTC` と表示して終了コード 1 で終わります（CAL の年月明示は RTC 不要）。バナーは `-v` のときだけ、`-V` はバナーのみです。標準シェルの `Q` コマンドのスクリプト形式に当たります。
- 詳細：[programs/datetime.md](programs/datetime.md)

### DIFF／PATCH：差分作成と適用

- DIFF は `g 4000 [-v] [-u] [0|1] OLD NEW [-o OUT]` で unified diff を画面（`-o` でファイル）へ出します。PATCH は `g 4000 [-v] [0|1] FILE PATCHFILE [-o OUT]` で適用し、既定は上書きです。GNU diff のパッチを適用でき、DIFF の出力は GNU patch で適用できます。文脈・削除行は全照合し、合わなければ何も書かずに `PATCH FAILED` で終わります（fuzz／オフセット探索なし、複数ファイル分は拒否）。引数形式ではバナーを出さず（`-v` でバナーと結果、`-V` はバナーのみ）、引数なしは対話形式です。終了コードは DIFF が 0＝同一／1＝差異／2＝エラー、PATCH が 0＝適用／1＝適用失敗／2＝エラーです。入力は各 10,240 バイト・512 行までです。出力は予約区間へセクタ単位でストリーミングし（最大 24,576 バイト予約）、失敗時は予約を破棄して旧ファイルを無傷に保ちます（2026-12-30、棚卸しB43）。
- 詳細：[programs/diffpatch.md](programs/diffpatch.md)

### RCS：単一ファイルの版管理

- 原作 RCS の ci/co/rlog 形のサブコマンドです。`g 4000 [-v] [0|1|2] ci FILE [-m MSG]` で現在の FILE をアーカイブ `FILE,V` へ新しい版として追加し（初回は作成、ヘッドと同一内容は `NO CHANGE` で終了コード1）、`g 4000 [-v] [0|1|2] co FILE [REV] [-o OUT]` で版 REV（省略時はヘッド）を FILE（`-o` で別ファイル）へ書き戻し、`g 4000 [0|1|2] log FILE` で版の一覧（サイズとログ）を表示します。旧版を `-o` で取り出して DIFF に掛けるのが差分確認の手順です。FILE の最終成分は FS2 で14文字、FS1／旧形式で8文字までです（`FILE,V` が名前欄に収まる範囲）。アーカイブはテキスト形式（TRCS1）で各版はスナップショット保存、全体を検証してから書くため壊れたアーカイブは `BAD ARCHIVE` で無傷のまま終わります。引数形式ではバナーを出さず（`-v` でバナーと結果、`-V` はバナーのみ）、引数なしは対話形式です。終了コードは 0＝完了／1＝NO CHANGE・NO SUCH REVISION／2＝エラーです。アーカイブは 65,535 バイトまで（目録のサイズ欄の上限）で、セクタ単位ストリーミング転送のため旧来の 8,192 バイト固定バッファ上限はありません。
- 詳細：[programs/rcs.md](programs/rcs.md)

### FCOPY：外来形式⇔TOSD のファイル複写

- 方向は3つ：`F`＝外来→TOSD、`T`＝TOSD→外来、`D`＝外来 FD 上のファイル削除（Hu-BASIC のみ）。16KB ずつステージングして複写します。TOSD 側が FD の場合、チャンクごとにディスク交換を求められます。TOSD ファイルは最大 65535 バイトです。CP/M への書き込みだけは確認ゲートがあります。引数形式では、対話の質問へ順に充てる形で `g 4000 F 外来名 TOSD名 ロードアドレス [ドライブ]`／`g 4000 T [ドライブ] TOSD名 外来名 [Y]`（末尾の `Y` は CP/M ゲートへの回答）／`g 4000 D 外来名` と指定できます。不足分は対話で聞かれます。
- 詳細：[programs/fcopy.md](programs/fcopy.md)

### FNEW：外来ディスクの新規フォーマット

- 空（ブランク）または形式不明の FD を、CP/M（X1-2D）または FAT12 として新規フォーマットします。**TOSD ファイルを作るプログラムではありません。** TOSD ディスクと Hu-BASIC ディスクは拒否されます。ディスク全体を消去するので、確認（`Y`/`y`）があります。引数形式 `g 4000 [C|F] [Y]` では形式と確認を引数で与えられます（確認は第 2 引数 `Y` の明示が必要で、省略時はプロンプトで聞かれます）。
- 詳細：[programs/fnew.md](programs/fnew.md)

### TAR：ustar アーカイバ（LZRC 圧縮対応）

- `r tar` → `g 4000 c[z] アーカイブ ファイル...`（作成、`FILE` に `*` で全ファイル）、`g 4000 t[z] アーカイブ`（一覧）、`g 4000 x[z] アーカイブ [ファイル...]`（展開）。引数規約適合、引数なしは対話形式（`TAR>` に1行）。`-d1` で RAMDISK 対象。形式は ustar 互換でホスト GNU tar と相互運用でき、TOSD ロードアドレスは uname 欄の `tosd:XXXX` で往復します。`z` は tar ストリーム全体を LZRC プロファイル0（ACoward 氏の圧縮形式、Unlicense）で圧縮した容器形式で、参照実装 `lzrc c0`／`lzrc d` と互換です。一覧・展開は圧縮の有無を自動判別します。
- FS1／旧形式の両方に書けます（FS1 は最大空き区間へ予約書き込み＋尾部返却、旧形式は追記）。tar ストリーム上限 65535 バイト、最大64ファイル。付随ファイル不要（.CFIO 不使用）。
- 詳細：[programs/tar.md](programs/tar.md)

### COPY：ファイルコピー／ディスク丸ごとコピー

- `r copy` → `g 4000 元 先 ファイル名 ...`（ドライブは 0=FD、1=RD0。RD1 は `RD1:` 記述子形式で指定。`*` で全ファイル一括、`-r`／`-R`／`--recursive` でディレクトリ配下を再帰複写（cp -r 相当。宛先 FS1／FS2 ではディレクトリを作成、空の FS0 宛先は一括・ディレクトリ・選択ファイルのいずれでも元の階層形式（FS1→FS1、FS2→FS2）に自動整形してから複写し、空でない FS0 では最上位ファイルのみ平置きでサブディレクトリは報告して飛ばす。`-r` の無い通常複写は整形しない。FD→FD 交換再帰は拒否。2026-12-22））、`g 4000 d [Y]`（FD 丸ごと複写。`Y` は消去確認の先行回答）、`g 4000 FD0: RD0: [Y]`（ボリューム丸ごとセクタコピー、仕様 §3.7.7）。引数規約適合、引数なしは対話形式（MODE／SOURCE／DEST／FILE?）。名前・サイズ・ロードアドレスを保存し、個別失敗は報告して続行、最後に `COPIED n FAILED m` の要約が出ます。想定運用は起動ディスクを RAMDISK へ一括コピーし、FD を保存用に差し替えて結果を書き戻す形です。
- コピー先は FS1／旧形式の両対応（FS1 は空き区間予約＋確定、旧形式は追記）で、容量不足・目録満杯・空き目次破損（モード2）はコピー先を壊さず明確に失敗します。FS2⇔FS0・両 FS2 にも対応し、元 FS2 はパス指定可、宛先 FS0 では名前 11 文字超・65,535 バイト超を拒否、一括はルートのファイルのみ最大 127 件で、`-r *` は木全体を再帰複写します。FD→FD は交換プロンプト併用で最大16KB、異ドライブ間は分割転送で最大65535バイト（FS2 同士は上限なし）。ディスク丸ごと複写は16KBチャンクの交換転送＋読み戻し照合で、結果は元と同一（起動可能）です。付随ファイル不要。
- 詳細：[programs/copy.md](programs/copy.md)

### REN：ファイル名変更

- `r ren` → `g 4000 [0|1] 旧名 新名 [Y]`（ドライブは 0=FD、1=RAMDISK。`Y` は CP/M 形式の書込み確認の先行回答）。引数規約適合、引数なしは対話形式（DRIVE?／OLD NAME?／NEW NAME?）。FD は形式を自動判定し、TOSD 旧形式／FS1／FS2（旧名・新名ともパス、ファイルは目次跨ぎ移動可、ディレクトリは同一親内のみ）に加え CP/M（ユーザー領域・属性ビット保持）／FAT12（サブディレクトリ内改名可）／Hu-BASIC（ファイル型不変）も改名できます。ディレクトリ情報だけを書き換え、内容・サイズ・日時・ロードアドレスは不変です。同名宛先への上書きはせず、判定できない形式・空き目次破損（モード2）は変更せずに拒否します。付随ファイル不要。
- 詳細：[programs/ren.md](programs/ren.md)

### NEWFILE：サイズ0ファイルの作成

- `r newfile` → `g 4000 [0|1] 名前 ...`（ドライブは 0=FD、1=RAMDISK。先頭の `0`/`1` がドライブになるのは名前が続く場合のみで、`g 4000 1` は「1」という名前のファイルを FD に作ります）。引数規約適合、引数なしは対話形式（DRIVE?／FILE? の繰り返し、空行で終了）。ディレクトリエントリだけを予約し、データ領域は確保しません（サイズ0・ロードアドレス 0x4000）。対応はネイティブ形式（TOSD 旧形式／FS1／RAMDISK）のみで、旧形式は FS1 へ移行せず旧目録のまま作成します。同名ファイルがある場合は上書きせず失敗し、目録満杯（旧形式15件／FS1 127件）・空き目次破損（モード2）も変更せずに拒否します。付随ファイル不要。
- 詳細：[programs/newfile.md](programs/newfile.md)

### TLINK：機上リンカー（TOSOBJ 1／TOSAR 1）

- `r tlink` → `g 4000 [-v] [-r] [-Hn] [-P] [-d0|-d1] OUT BASE IN1 [IN2 ...]` または `g 4000 [-v] [-r] [-Hn] [-P] [-d0|-d1] OUT BASE @LIST`（BASE は16進の配置開始アドレス、入力は直接形式で最大6モジュール、`@LIST` のリストファイル形式（1行1モジュール名）で最大32モジュール、入出力は同一ドライブ）。TOSOBJ 1 テキストオブジェクトをホスト側 tlink と同じ意味論でリンクします（REL は BASE から逐次配置、絶対モジュールは自アドレス、PUB／ABS 解決、EXT 未定義はエラー、REL A16／H8／L8・`@SEG` 適用、リンカ定義 `__end`＝像末尾、隙間ゼロ埋め、出力ロードアドレス＝最小配置アドレス）。入力に TOSAR 1 アーカイブ（SAR、`CLIB.A` 等）を指定すると、未定義シンボルを定義するメンバーだけを引き込みます（UNIX ar の規則、再走査あり。展開後も最大32モジュール）。引数規約適合、引数なしは使い方表示（対話形式なし）、成功時無言（`-v` でモジュール配置と要約、`-V` でバナーのみ）。エラー時は出力ファイルを書き換えません。PUB／ABS 最大1,024件、1モジュール最大768シンボル（可変長表のバイト予算超過は `SYMBOL FULL`）。出力スパン上限は49,152バイトで、主メモリに収まらない像は EMM プールへステージングします（プール無しでは `IMAGE TOO BIG`）。`-r` で TOSR v1 スタブ無し再配置可能イメージを出力します（2026-12-18。全モジュール `BASE REL`＋原点ページ整列が条件、DDMAP exec／PATHRUN `-x -r` で任意ページ配置実行、旧ローダーでも原点配置なら実行可。機上 `-r` の上限もビットマップ＋トレーラ込み49,152バイトで、スパン27,000バイト級の機上リンクと CC 生成像 CCHELLO の DDMAP exec を2026-12-25に実証しました。`-Hn` はヒープ要求、`-P` は純粋宣言です。interface-spec §5.4）。TOSOBJ `RELB` レコード（CCRT.OBJ の再配置印）も解釈します。付随ファイル不要。
- 詳細：[programs/tlink.md](programs/tlink.md)

### SAR：オブジェクトアーカイブ（Small AR）

- `r sar` → `g 4000 [-v] [-d0|-d1] r ARCHIVE.A MEM.OBJ...`（作成・置換）、`t`（一覧。データ出力、`-v` でサイズ付き）、`x ARCHIVE.A [MEM...]`（取り出し）、`d ARCHIVE.A MEM...`（削除）。形式は TOSAR 1 テキスト（`MEMBER 名前 サイズ`＋TOSOBJ 1 本体）。メンバー名は10文字以内、メンバー指定は最大6件、アーカイブ・メンバーとも 64KB 未満。書き換えは予約＋確定方式で、エラー時は元のアーカイブが残ります。引数規約適合、引数なしは使い方表示、成功時無言（`t` の一覧と `-v` を除く）。CC ライブラリは `CLIB.A` としてこの形式です。付随ファイル不要。shell.d88 は満杯のため未収録です。
- 詳細：[programs/sar.md](programs/sar.md)

### TOUCH／ECHO／TRUE／FALSE：UNIX 定番の外部コマンド

- TOUCH は `r touch` → `g 4000 [-v] [0|1] FILE [FILE ...]`。無いファイルは空ファイルを作成し、あるファイルは FS2 の mtime を現在時刻へ進めます（内容・サイズ・ロードアドレス・属性は不変、ハードリンクはコピーオンライトで他方に影響なし）。FS2 ではパス指定可、ディレクトリと読取り専用は拒否。FS0／旧形式には mtime 欄が無いため、あるファイルは成功する無操作、無いファイルは空作成です。成功時無言（`-v` で表示）、エラーは表示して続行、終了コードは失敗があれば 1。TMAKE の再ビルド判定（mtime 比較）の相方です。
- ECHO は `g 4000 [-n] [TEXT ...]` で引数を空白1つでつないで表示します（出すのが仕事なので無言原則の例外）。TRUE／FALSE は何も表示せず終了コード 0／1 で終わります。TISH 組み込みの外部版で、TMAKE レシピから使えます。いずれも `-V` はバナーのみです。
- 詳細：[programs/touch.md](programs/touch.md)

### TMAKE：Tiny Make（依存関係による再ビルド）

- `r tmake` → `g 4000 [-n] [-B] [-k] [-f MAKEFILE] [-C DIR] [VAR=value ...] [TARGET ...]`。Makefile（既定名 `MAKEFILE`、パス指定可、include 先含め 3,583 バイト以内）の変数（`=`／`:=`／`+=`／`?=`、置換参照、関数12種）・明示／パターン／サフィックス／組み込みルール（`%.C`→`%.I`→`%.OBJ`→プログラム、`%.S`／`%.Z80`／`%.M4`）・include・条件分岐・`.PHONY` を読み、依存を深さ優先（最大8）で処理して、古くなったターゲットのレシピだけ実行します。`-n` は表示のみ（`+` レシピは実行）、`-B` は無条件再ビルド、`-k` は失敗後も継続。時刻は FS2 の mtime で比較し、FS0／時刻不明では安全側に再ビルドします。裸の依存名は LIBPATH→PATH、レシピのプログラムは実行時に cwd→PATH→LIBPATH→FD0:/RD0: ルートの順で探します。自動変数は `$@`／`$<`／`$^`／`$?`／`$*`。引数規約適合、バナーは `-V` のみ、レシピは実行前に表示します（`@` で抑制）。判定相は 0x4000、実行相は常駐席 0xC600–0xCF7F（TISH 席の前半と共有、同時使用不可）へ複写して走り、レシピ起動ごとに席ごとスワップアウトするので実行中に席を上書きする子（CC のオーバーレイ席）でも戻って次のレシピが走ります（退避先は EMM 予約ページ 57–60、無ければ GRAM 末尾。退避できない環境では従来どおり戻れません）。子イメージの終端が席開始 0xC600 を超えるレシピはロードを拒否します。収録は cc2.d88（`/BIN`）と cdev.d88（ルート）。2026-12-23 拡張で本体 2,448→13,471 バイトになり cc3.d88 から移設、2026-12-24 スワップアウトで 14,462 バイトになりました。
- 詳細：[programs/tmake.md](programs/tmake.md)

### CPP：C プリプロセッサ

- `r cpp` → `g 4000 [-v] [-DNAME[=VALUE]] [-UNAME] [-IPREFIX] SRC.C [OUT.I]`（`-V` でバナーのみ）。CC の内蔵プリプロセッサを分離した別コマンドで、`#include`（入れ子深さ4、`-I` 探索付き）／`#define`（関数形式・`#` 文字列化・`##` 連結）／条件分岐（`defined()` 含む）／`#error`／`#line` を処理し、前処理済みテキストを出します。出力ファイル省略時は標準出力がデータそのもの（フィルター無言原則、`-v` は出力ファイル指定時のみ）。入力 `-` は GETLIN 行入力（空行で終了）。定義済みマクロは `__CC__`／`__CPP__`。本体 31,206 バイト、付随ファイルなし、GRAM／EMM 不要。収録は `images/cc.d88` のみです。
- 詳細：[programs/cpp.md](programs/cpp.md)

### CC：フル K&R C コンパイラ

- `r cpp` → `g 4000 SRC.C SRC.I`、`r cc` → `g 4000 SRC.I OUT.OBJ`（`-S SRC.I OUT.Z80` でラベル・EXT／PUB 付きアセンブリ出力、NEWASM の TOSOBJ 入力形式。最適化水準 `-O0`／`-O1`（既定）／`-Os`（サイズ優先）／`-O2`（速度優先、`-O` も可）は `-S` と併用可。`-V` でバナーのみ）。入力は CPP の前処理済みテキストで、生の `.C` は拒否されます。K&R 第1版＋`enum`／`void`、ビットフィールド入り、浮動小数点（IEEE 754 単精度、float／double 同一）対応の C をコンパイルして TOSOBJ 1 オブジェクトを出力します。リンクは TLINK です（例：`g 4000 SAMPLE 4000 @LINK.LST`。`LINK.LST` の `RD0:CLIB2.A` は cc2.d88 から RAMDISK へ複写しておくこと）。2026-12-24 に OVLA 単一ファイルへ移行し、常駐部＋オーバーレイ13本（席 0xC000、容量 6,144 バイト）は `/BIN/CC` 1ファイルに内包（自己同定は ENV 起動パス、旧形式の `.CC1.OVL`〜`.CCD.OVL` 別ファイルも旧盤互換）、作業バッファに GRAM 48KB を使うため GRAM モードでは JCON／GRAM RAMDISK と併用できません。EMM モードでも JCON 等の常駐体と席が重なるため、導入中の `r cc` は `HOOK LIVE IN POOL: OFF/STOP FIRST` で明示拒否されます（先に OFF／STOP）。EMM があればオーバーレイを先読みして高速化し、無ければ FD セクタ読み込みに落ちてかなり遅くなります。ライブラリは K&R＋当時標準のフルセット（stdio/scanf/低レベル I/O（.CFIO 経由、同時オープン最大4本、printf %f 対応）／string／ctype／stdlib／math／time／setjmp 等。棚卸しと例外は lang-cc.md）で、アーカイブは CLIB.A／MATHLIB.A（cc.d88）と CLIB2.A／MATHLIB2.A／SCHEME.A（cc2.d88）と CLIB3.A／CLIB4.A（cc3.d88）に分かれ、リンク順序は CLIB4.A、CLIB3.A、CLIB2.A、CLIB.A の順で、printf を使うプログラムは MATHLIB.A もリンクします。`system`／`exec` は成功時に戻らず、`signal` の非同期配送は SIGINT のみ（HOOKSV 必須、cc2.d88 収録）で、他信号は登録と `raise` が効きます。一式が 100KB 超のため収録は専用盤 `images/cc.d88` と相方盤 `images/cc2.d88`、第3盤 `images/cc3.d88` のみです。
- 詳細：[programs/cc.md](programs/cc.md)、言語仕様：[lang-cc.md](lang-cc.md)

### TPERL：Tiny Perl

- `r tperl` → `g 4000 SCRIPT.PL [ARGS...]`（`-V` でバナーのみ、`-e` 一行実行、`-I PATH` で `@INC` 前置）。Perl の互換サブセットで、型のないスカラー／配列／ハッシュ・参照、正規表現（`m//`・`s///`・`tr///`、捕捉・後方参照・非貪欲）、モジュール機構（`use`／`require`／`do`、LIBPATH 探索、`@EXPORT` インポート、`package`）、sub・sort/grep/map ブロック・eval・BEGIN/END・ファイル入出力（.CFIO 経由、同時オープン1本）を持ちます。引数形式ではスクリプトの出力以外は表示しません。2026-12-24 に OVLA 単一ファイルへ移行し、常駐部＋オーバーレイ21本（席 0xC000、容量 4,608 バイト）は `/BIN/TPERL` 1ファイルに内包（自己同定は ENV 起動パス、旧形式の `.TP1.OVL`〜`.TPL.OVL` 別ファイルも旧盤互換）、EMM があれば先読み高速化、無ければ FD セクタ読み込みに落ちてかなり遅くなります。スクリプト上限 1,024 バイト。収録は専用盤 `images/tperl.d88`（FS2 盤、サンプル HELLO.PL／GREET.PM 入り）のみです。
- 詳細：[programs/tperl.md](programs/tperl.md)、言語仕様：[lang-tinyperl.md](lang-tinyperl.md)

### TPYTHON：Tiny Python

- `r tpython` → `g 4000 SCRIPT.PY [ARGS...]`（`-V` でバナーのみ、`-c` 一行実行）。Python の核（int/str/list/bool/None、インデントブロック、if/elif/else、while、for-in、def/return と再帰、global、import sys の sys.argv/sys.exit、組み込み関数と文字列・リストメソッド、添字・スライス）を持つ互換サブセットで、整数のみ（`/` は床除算）。引数形式ではスクリプトの出力以外は表示しません。スクリプト上限 3,840 バイト。収録は専用盤 `images/tpython.d88`（サンプル HELLO.PY 入り）です。
- 詳細：[programs/tpython.md](programs/tpython.md)、言語仕様：[lang-tinypython.md](lang-tinypython.md)

### TFORTH：Tiny Forth

- `r tforth` → `g 4000 SCRIPT.FTH [ARGS...]`（`-V` でバナーのみ、`-c` 一行実行、引数なしで対話プロンプト）。ANS Forth の核（データ／リターンスタック、コロン定義と RECURSE、IF/BEGIN/DO/CASE 制御、VARIABLE/CONSTANT/CREATE/VALUE、文字列、BASE、INCLUDE/EVALUATE、WORDS/SEE）を持つ互換サブセットで、セルは16ビット整数のみです。引数形式ではプログラムの出力以外は表示しません。スクリプト上限 2,048 バイト。収録は専用盤 `images/tforth.d88`（サンプル HELLO.FTH 入り）です。
- 詳細：[programs/tforth.md](programs/tforth.md)、言語仕様：[lang-tinyforth.md](lang-tinyforth.md)

### THSP：Tiny HSP

- `r thsp` → `g 4000 SCRIPT.HSP [ARGS...]`（`-V` でバナーのみ、`-c` 一行実行、引数なしで対話プロンプト）。HSP（Hot Soup Processor）の核（型のない変数・配列（dim/sdim）、repeat/loop＋cnt、while/wend、do/until、if/else、switch/case、goto/gosub/on＋ラベル、#deffunc/#defcfunc（int/str/var/local、再帰）、#define/#const/#enum/#include、ノート命令、exist/bload）を持つ互換サブセットで、整数は16ビットのみです。GUI・描画命令は無操作として受け付けます。引数形式ではプログラムの出力以外は表示しません。スクリプト上限 1,280 バイト。収録は専用盤 `images/thsp.d88`（サンプル HELLO.HSP 入り）です。
- 詳細：[programs/thsp.md](programs/thsp.md)、言語仕様：[lang-tinyhsp.md](lang-tinyhsp.md)

### TPROLOG：Tiny Prolog

- `r tprolog` → `g 4000 SCRIPT.PRO [ARGS...]`（`-V` でバナーのみ、`-c` 一行実行、引数なしで対話プロンプト）。Prolog の核（事実・規則・単一化（occurs check 付き）・バックトラッキング・カット・失敗による否定・once/findall/forall、リスト処理と算術、assert/retract/listing）を持つ互換サブセットで、整数のみです。引数形式ではプログラムの出力と質問への回答以外は表示しません。スクリプト上限 2,048 バイト。収録は専用盤 `images/tprolog.d88`（サンプル FAMILY.PRO 入り）です。
- 詳細：[programs/tprolog.md](programs/tprolog.md)、言語仕様：[lang-tinyprolog.md](lang-tinyprolog.md)

### TJULIA：Tiny Julia

- `r tjulia` → `g 4000 SCRIPT.JL [ARGS...]`（`-V` でバナーのみ、`-c` 一行実行、引数なしで対話プロンプト）。Julia の核（多重ディスパッチ、構造体、1始まり配列、範囲、内包表記、文字列補間、ブロードキャスト、Dict、クロージャ）を持つ互換サブセットで、整数のみ（`/` は切り捨て除算）です。引数形式ではプログラムの出力以外は表示しません。スクリプト上限 2,048 バイト。収録は専用盤 `images/tjulia.d88`（サンプル HELLO.JL 入り）です。
- 詳細：[programs/tjulia.md](programs/tjulia.md)、言語仕様：[lang-tinyjulia.md](lang-tinyjulia.md)

### TPJS：Tiny PocketJS

- `r tpjs` → `g 4000 SCRIPT.JS [ARGS...]`（`-V` でバナーのみ、`-c` 一行実行）。JavaScript の核（整数/文字列/配列/真偽値、let/const/var、if/else、while、for、for-of、function/return と再帰、console.log、Math、配列・文字列メソッド）を持つ互換サブセットで、整数のみ（`/` は切り捨て除算）。引数形式ではスクリプトの出力以外は表示しません。スクリプト上限 2,048 バイト。収録は専用盤 `images/tpjs.d88`（サンプル HELLO.JS 入り）です。
- 詳細：[programs/tpjs.md](programs/tpjs.md)、言語仕様：[lang-tinypocketjs.md](lang-tinypocketjs.md)

### TLUA：Tiny Lua

- `r tlua` → `g 4000 SCRIPT.LUA [ARGS...]`（`-V` でバナーのみ、`-c` 一行実行、引数なしで対話プロンプト）。Lua の核（テーブル、第一級関数と多値返却・可変長引数、local、if/elseif/else、while、repeat-until、数値・汎用 for、文字列連結 `..`、pairs/ipairs、pcall、string/math/table ライブラリ）を持つ互換サブセットで、整数のみ（`/` は切り捨て、`//`／`%` は床）。引数形式ではプログラムの出力以外は表示しません。スクリプト上限 2,560 バイト。収録は専用盤 `images/tlua.d88`（サンプル HELLO.LUA 入り）です。
- 詳細：[programs/tlua.md](programs/tlua.md)、言語仕様：[lang-tinylua.md](lang-tinylua.md)

### TGO：Tiny Go

- `r tgo` → `g 4000 SCRIPT.GO [ARGS...]`（`-V` でバナーのみ、`-c` 一行実行）。Go の核（goroutine と channel、クロージャ、defer、select、スライス、fmt/strings/strconv ライブラリ）を持つ互換サブセットで、整数のみ。協調スケジューリングで同時 goroutine は最大4、全停止は deadlock エラーです。引数形式ではプログラムの出力以外は表示しません。スクリプト上限 2,048 バイト。常駐 32,523 バイト＋オーバーレイ `.TG1.OVL`〜`.TGB.OVL`（席 0xC000）が起動ドライブのルートに必要です。収録は専用盤 `images/tgo.d88`（サンプル HELLO.GO 入り）です。
- 詳細：[programs/tgo.md](programs/tgo.md)、言語仕様：[lang-tinygo.md](lang-tinygo.md)

### TERL：Tiny Erlang

- `r terl` → `g 4000 SCRIPT.ERL [ARGS...]`（`-V` でバナーのみ、`-eval` 一行実行、引数なしでシェル）。Erlang の核（プロセス spawn／!／receive・選択的受信・リンク、パターンマッチ関数節とガード、リスト／タプル／アトム、fun クロージャ、io:format／lists: BIF）を持つ互換サブセットで、整数のみ。協調スケジューリングで同時プロセスは最大4、全停止は deadlock エラーです。引数形式ではプログラムの出力以外は表示しません。スクリプト上限 1,536 バイト。常駐 31,620 バイト＋オーバーレイ `.TE1.OVL`〜`.TE7.OVL`（席 0xC000）が起動ドライブのルートに必要です。収録は専用盤 `images/terl.d88`（サンプル HELLO.ERL 入り）です。
- 詳細：[programs/terl.md](programs/terl.md)、言語仕様：[lang-tinyerlang.md](lang-tinyerlang.md)

### TOZ：Tiny Oz

- `r toz` → `g 4000 SCRIPT.OZ [ARGS...]`（`-V` でバナーのみ、`-c` 一行実行、引数なしでシェル）。Oz の核（データフロー変数の単一代入・ユニフィケーション・束縛待ちサスペンド、`thread`、ポート／ストリーム、セル、レコード、`case` パターンマッチ、`fun`／`proc` クロージャ）を持つ互換サブセットで、整数のみ。協調スケジューリングで同時スレッドは最大6、全停止は deadlock エラーです。引数形式ではプログラムの出力以外は表示しません。スクリプト上限 1,536 バイト。常駐 32,565 バイト＋オーバーレイ `.TO1.OVL`〜`.TO9.OVL`（席 0xC000）が起動ドライブのルートに必要です。収録は専用盤 `images/toz.d88`（サンプル HELLO.OZ 入り）です。
- 詳細：[programs/toz.md](programs/toz.md)、言語仕様：[lang-tinyoz.md](lang-tinyoz.md)

### TLUCID：Tiny Lucid

- `r tlucid` → `g 4000 SCRIPT.LUC [整数...]`（`-V` でバナーのみ、`-c` 一行実行、引数なしでシェル）。Lucid の核（全変数が無限の時系列ストリーム、需要駆動評価、`fby`／`first`／`next`／`current`／`asa`／`upon`／`wvr`、`where` 節、関数定義、`if-then-else-fi`）を持つ互換サブセットで、整数のみ。追加引数は入力ストリーム `args` です。引数形式ではプログラムの出力以外は表示しません。スクリプト上限 1,536 バイト。常駐 40,025 バイト単体（オーバーレイなし）です。収録は専用盤 `images/tlucid.d88`（サンプル HELLO.LUC 入り）です。
- 詳細：[programs/tlucid.md](programs/tlucid.md)、言語仕様：[lang-tinylucid.md](lang-tinylucid.md)

### TRUST：Tiny Rust

- `r trust` → `g 4000 SCRIPT.RS`（`-V` でバナーのみ、`-c` 一行実行、引数なしでシェル）。Rust の核（所有権と借用、`let`／`let mut`、`fn`、`match`、Option／Result と `?`、`println!` 等のマクロ、構造体と `impl`、クロージャ）を持つ互換サブセットで、整数のみ。借用検査は動的・字句的で、エラーは Rust のエラーコードと理由付きです。引数形式ではプログラムの出力以外は表示しません。スクリプト上限 1,664 バイト。常駐 32,270 バイト＋オーバーレイ `.TR1.OVL`〜`.TRB.OVL`（席 0xC000）が起動ドライブのルートに必要です。収録は専用盤 `images/trust.d88`（サンプル HELLO.RS 入り）です。
- 詳細：[programs/trust.md](programs/trust.md)、言語仕様：[lang-tinyrust.md](lang-tinyrust.md)

### TASH：Tiny ash

- `r tash` → `g 4000 SCRIPT.SH [ARGS...]`（`-V` でバナーのみ、`-c CODE [NAME [ARGS...]]` 一行実行、引数なし対話形式）。POSIX sh（ash 系）の互換サブセットで、クォート・変数／算術／コマンド置換・パイプ・リダイレクト・ヒアドキュメント・if/while/until/for/case・関数・test・組み込み（echo/printf/read/eval/./set/export/shift/alias/getopts/trap 等）とグロブ展開を持ちます。関数・組み込みに当たらない名前は外部コマンドとして PATHRUN `-x` 経由で実行して戻ります（平坦／平坦ラップ／TOSR／RREL／`#!`、要 EMM と PATHRUN。キャプチャ・リダイレクト下では 126 で拒否。ジョブ制御と EXIT 以外の信号配送は単一プロセス前提で空きセル。理由は言語仕様のマトリクス）。引数形式ではスクリプトの出力以外は表示しません。常駐 20,438 バイト＋オーバーレイ13本（席 0xC000）は OVLA 単一ファイル `/BIN/TASH` に内包されます（旧形式 `.TA1.OVL`〜`.TA9.OVL`／`.TAA.OVL`〜`.TAD.OVL` 別ファイルも読めますが旧8本構成とは互換しません）。スクリプト上限 1,024 バイト。収録は専用盤 `images/tash.d88`（サンプル HELLO.SH、PATHRUN、DDHELLO 入り）です。
- 詳細：[programs/tash.md](programs/tash.md)、言語仕様：[lang-tash.md](lang-tash.md)

### TCOBOL / TFORT / TPASCAL：Tiny古典言語

- `r tcobol` → `g 4000 SCRIPT.COB [ARGS...]`、`r tfort` → `g 4000 SCRIPT.FOR [ARGS...]`、`r tpascal` → `g 4000 SCRIPT.PAS [ARGS...]`（`-V` でバナーのみ、`-c` 一行実行）。COBOL / FORTRAN / Pascal の核を持つ互換サブセットで、整数と短い文字列のみ。入力文は残りの引数を消費します。引数形式ではプログラムの出力以外は表示しません。スクリプト上限 3,840 バイト。収録は専用盤 `images/tclas.d88`（サンプル HELLO.COB / HELLO.FOR / HELLO.PAS 入り）です。
- 詳細：[programs/tclas.md](programs/tclas.md)、言語仕様：[lang-tinyclassical.md](lang-tinyclassical.md)

### TIAD：Tiny Intelligent Action Pad

- `TIAD FILE list|show [NAME]|get NAME.slot|set NAME.slot VALUE|add KIND NAME [X Y W H]|del NAME|move NAME DX DY|move-left NAME [N]|resize NAME W H|attach PARENT CHILD|detach CHILD|visible NAME 0/1|press NAME|tick [N]|inc NAME|dec NAME|reset NAME|save [OUT]`（`-V` でバナーのみ、`TIAD new FILE` で新規作成）。パッドを貼り合わせてアプリを作るテキストモードの GUI 環境で、共通スロット（id／name／x／y／w／h／visible／move-*／parent／children[]／depth／descendants）と種別スロット（root（非表示ルートパッド）／base／label／numin／textin／button／calc／dict／timer／counter／code）を持ちます。変更コマンドは状態を含めてアプリファイルへ保存します。`TIAD FILE run`／`edit` は対話形式で、Tab 選択・Enter 決定です。収録は専用盤 `images/tiad.d88`（サンプルアプリ TIADAPP 入り）です。
- 詳細：[programs/tiad.md](programs/tiad.md)

### TUPL：Tiny Update Propagation Language

- `TUPL FILE` で全パッド一覧、`TUPL FILE get NAME` で1件、`TUPL FILE set NAME VALUE ...` で値パッドを変更してスロット伝播させ、変わったパッドとアクションを印字します（`-V` でバナーのみ）。旧 TIAD の改名で、テキスト部品をスロット参照で接続し更新が伝播するデータフロー言語です。収録は専用盤 `images/tiad.d88`（SAMPLEPAD 入り）です（2026-12-24、FEM の CLIB4.A 追加で cc3.d88 から外しました）。
- 詳細：[programs/tupl.md](programs/tupl.md)

### MKTOSD：起動可能FDの作成

- 起動ディスク（源）からシステム領域（IPL＋ブートスタブ）と起動ファイル（.TOSBODY／.SHELL、あれば .EPOOL／.GTLEDIT／MKTOSD 自身）を読み込み、差し替えた対象 FD へ FS1 目録の初期化込みで書き込んで、読み戻し照合まで行います。対象は全体消去のため確認（`Y`/`y`）があり、引数形式 `g 4000 Y` で確認を先に与えられます（ディスク交換の ENTER は常に対話）。X1／PC-8801 版のみ（MZ は FD 起動でないため無し）。
- 詳細：[programs/mktosd.md](programs/mktosd.md)

### MKTAPE：起動可能テープの作成

- 起動ディスク（源）の `.TOSBODY` から標準シェル本体を 0x1C00 配置へ再配置し、`.SHELL`（必須）と、あれば `.EPOOL`／`.GTLEDIT`／`MKTAPE` 自身をプログラム列としてテープへ書き、巻き戻して読み戻し照合まで行います。テープは先頭から上書きのため確認（`Y`/`y`）があり、引数形式 `g 4000 Y` で確認を先に与えられます（テープ挿入の ENTER は常に対話）。標準速度のTMSHから実行してください（4800bps 版から書いたテープは IPL で起動できません）。X1／MZ-80B／MZ-80K 版（PC-8801 はテープ IOCS が無いため無し）。
- 詳細：[programs/mktape.md](programs/mktape.md)

### FS1T：テープ・ブロックデバイス

- テープを 4KB 固定長ブロック列として扱い、FS2 ボリュームを載せるブロックデバイス層です（原作に明示なし、再現側の味付け。interface-spec §4.7）。引数形式は `g 4000 [-v] info|check|dir [PATH]|format N [Y]|load [Y]|save [Y]|get PATH|put NAME [Y]`、引数なしは対話形式、成功時は無言（info／check／dir の表示を除く）、`-V` はバナーのみです。load で RAMDISK（16 ブロック以下）へ展開、save でテープへ保管、get／put はファイル単位複写（新規のみ）です。put は実デッキのブロック単位再書き込みであり、エミュレータでは実行できません。FS1T テープは IPL ブート不可です。X1／MZ-80B／MZ-80K 版（PC-8801 はテープ IOCS が無いため無し）。
- 詳細：[programs/fs1t.md](programs/fs1t.md)

### MT：テープ操作（mt 相当）

- FS1T／MKTAPE が扱わない素のテープ操作です（原作に明示なし、再現側の味付け。interface-spec §4.8）。引数形式は `g 4000 [-v] rew|ff|stop|eject|play|rec Y|status|list|check|eot|fsf [N]|wtest Y`（別名 rewind／offline）、引数なしは対話形式、成功時は無言（status／list／check／wtest の表示を除く）、`-V` はバナーのみです。list／check／eot は巻き戻してから走査しテープ末尾で終わり、fsf は現在位置から前へスキップします。wtest はテープを消す書込み確認で、引数形式では `Y` 必須です。状態・位置の読出し IOCS が無いため status は位置不明と表示し、後退スキップ（bsf）はありません（rew＋fsf で代替）。24576 バイト超のプログラムはスキップ／確認できません。MZ-80K では FF／REW が無操作です。収録は fd.d88／uni2.d88／tools.d88 `/BIN`／ddmap.d88（2026-12-25 追加、DEVCTRL 委譲先）。X1／MZ-80B／MZ-80K 版（PC-8801 はテープ IOCS が無いため無し）。
- 詳細：[programs/mt.md](programs/mt.md)

### WAVTAPE：テープ音声と WAV の往復

- 音楽テープを WAV にし、WAV をテープへ録音します（原作に明示なし、再現側の味付け。interface-spec §3.7.7／§4.8、CFIO 版10）。X1 のテープ入力は 1 ビットデジタル信号のため、取り込めるのは 8000Hz・8 ビット・モノラルの矩形波（0／255）で、旋律とリズムは残り音色は残りません。引数形式は `g 4000 [-v] rec OUT.WAV 秒数（1〜180。FS2ドライブで180秒まで、旧形式は8秒まで）`、`g 4000 [-v] play IN.WAV Y`（play はテープを消すため `Y` 必須）に加え、1 ビット圧縮形式 T1B1 の `pack IN.WAV OUT.T1B`／`unpack IN.T1B OUT.WAV`／`music IN.T1B`（PSG チャンネル A の 1 ビット音量 DAC で再生、ESC 停止）／`info IN.T1B`（検証と件数表示、常時表示）があります。引数なしは対話形式、成功時は無言（info を除く）、`-V` はバナーのみです。rec／pack／unpack の出力はカレントドライブのルート直下（rec は FS2 で16文字以内、それ以外10文字以内）で、RAMDISK 向けです。play／pack が受け付けるのは正規 44 バイトヘッダの 8000Hz／8 ビット／モノラル WAV のみです（play は180秒まで）。uni2.d88 に収録（`.CFAUOVL` は fd.d88／uni2.d88／tools.d88 `/SHARE`）。X1 専用。
- 詳細：[programs/wavtape.md](programs/wavtape.md)

### USELOOP：ループデバイス LO0: の束縛

- 通常ファイルを `LO0:`（`/DEV/LO0`）に束縛し、ディスクデバイスとして扱えるようにします（一瞬のマウント。原作に明示なし、再現側の味付け。interface-spec §3.7.7、CFIO 版9）。引数形式は `g 4000 [-v] [-r] LO0: FILE`（束縛、`-r` は読取り専用、FS2 読取り専用属性は自動で読取り専用）、`g 4000 [-v] -d LO0:`（解除）、`g 4000 [LO0:]`（状態表示、常時出力）、引数なしは対話形式、成功時は無言（`-v` で状態行）、`-V` はバナーのみです。FILE は `FD0:`／`RD0:`／`RD1:` 接頭辞または裸の名前（cwd 相対／ルート10文字名）。デバイスは LO0: のみで、束縛中の裏付けファイルの書換え・改名・削除と裏付けドライブのフォーマットはロック台帳で拒否されます（2026-12-25、棚卸し B12。照合はドライブ＋区間開始、DEL／REN／FSUTIL は `LOCKED BY LO0:` 表示。生デバイス書込みは対象外）。解除なしの媒体交換は禁止です（open 時の媒体指紋照合あり）。束縛区間はファイル層でも開けます（2026-12-25、ドライブ4。`FSUTIL 4 FORMAT FS2` で整形し DIR／COPY 等が `LO0:/PATH` を扱います）。ddmap.d88 に収録（`.CFLOOVL` は fd.d88／tools.d88 `/SHARE` にも）。
- 詳細：[programs/useloop.md](programs/useloop.md)

### USE：ドライバの組み込み／停止／切り離し

- 常駐ドライバを組み込み／切り離す統一インターフェースです（2026-12-23、USELOOP の一般化。原作に明示なし、再現側の味付け）。引数形式は `g 4000 [-v] DRIVER [args...]`（組み込み、追加引数はインストーラへ素通し）、`g 4000 [-v] -s DRIVER`（停止のみ、常駐体・登録保持）、`g 4000 [-v] -u DRIVER`（切り離し＋プール領域解放）、`g 4000 [-l]`（一覧）、`-V` はバナーのみです。組み込み・切り離しとも冪等で、成功時は無言（`-v` で状態行、インストーラ自身の表示は出ます）。対応は RMM／BLINK／KEYMON／HOOKSV／JCON／IME／HDDRV／MMLDRV／SEDRV／GTLEDIT（席像形）で、BLINK／KEYMON は RMM を、JCON／IME は HOOKSV を先に自動組み込みし、依存中はサービス層（RMM／HOOKSV）の切り離しを拒否します（HOOKSV は登録者照会で判定、2026-12-23 是正）。台帳は名前付き領域 USEDRV です。INITRC に `USE SEDRV` と書くことで盤毎のドライバ構成を変更できます。台帳形 RMM／BLINK／KEYMON の最終除去は ddmap cleanup→del、HDDRV は停止・切り離し作法が無く `-s`／`-u` 拒否です。tos.d88、ddmap.d88、tools.d88 `/BIN` に収録。X1 専用。
- 詳細：[programs/use.md](programs/use.md)

### DEVCTRL：統一デバイス管理

- `DEVCTRL /dev/<name> <sub> [args...]` でデバイス操作を一つの入口から行います（2026-12-24 ユーザー提案、原作に明示なし、再現側の味付け。interface-spec §3.7.7）。テープ（MT0／FS1T／MT／MTB／MTC。MTB はブロック面、MTC はキャラクター面、MT は MTB の別名）は MT へ、PTY は bind con|jcon|se と block／nonblock／cursor [x y]（ioctl 相当。CON も cursor [x y]）を自前で、SE は block／nonblock を自前で、ループデバイス LO0 は USELOOP へ、ドライバ名（RMM／BLINK／KEYMON／HOOKSV／JCON／IME／HDDRV／MMLDRV／SEDRV／GTLEDIT）は USE へ、戻り実行（要 EMM プール＋PATHRUN）で委譲します。既存コマンドは廃止せず併存します。AUX は搬送（play／rec／stop）を MT へ委譲し info は自前、FD0／RD0／RD1／HD0／MM0／EM0／EM1／GR0／SG0／SYS／NULL／ZERO／CON／MML／SE／PTY は info／status の自前表示（BLOCK／CHAR 種別付き）（FD0／RD0／RD1 は MINFO の総ブロック数等付き）で、それ以外のサブコマンドは代替手段（DD／COPY／DDMAP 等）を案内して拒否します。引数なし／`list`／`-l` はデバイス一覧、`-V` はバナーのみ、`-h` は usage、サブコマンド省略は status 相当、デバイス名は大小不問で `/` と `DEV/` の省略・末尾コロン可、`-v` は子へ引き継ぎます。操作系は成功時無言（委譲先の無言を継承）、list／info／status は常時出力、終了コードは子を伝播（子不在 127）、未知デバイス／サブコマンドは 1 です。ddmap.d88 に収録（MT も同席追加。tools.d88 `/BIN` は空き不足で見送り）。X1 専用（委譲先 USE が X1 classic のみのため。list／info 自体は機種非依存ですが、収録と検証は X1 のみ）。
- 詳細：[programs/devctrl.md](programs/devctrl.md)

### DTERM：シリアル・ダム端末

- ローカルのキーボード／画面（`/DEV/CON` の顔）をシリアル線（`/DEV/SE` の顔、IOCS SIN／SOUT／SPOLL）へ直結します（2026-12-19 ユーザー依頼、原作に明示なし、再現側の味付け）。引数形式は `g 4000 [-e]`（`-e` ローカルエコー、既定はリモートエコー前提）、`-h` は usage、`-V` はバナーのみです。ESC を含むキーは線へ送り（Ctrl-] を除く）、受信バイトは生表示します。Ctrl-] はエスケーププロンプト `DTERM>` へ落ちます（2026-12-25、telnet 形。**即終了ではなくなりました**。終了はプロンプトで `q`）。プロンプトではローカルコマンド（`!CMD ARGS` または `CMD ARGS`、例 `sxfer send zmodem FILE`）を戻り実行（EMM プール＋PATHRUN、子は平坦像 20,479 バイトまで）で走らせて端末へ復帰でき、セッションとエコー設定は維持されます。`e` はローカルエコー切替え、`]` は Ctrl-] そのものの送出、`?` はヘルプ、Enter／`c` は復帰です。`.SEROVL` が無い環境はエラー＋終了コード 1 です。逆方向（外部ターミナルから TapeOS を操作）は `DEVCTRL /dev/pty bind se` です。ddmap.d88 に収録。X1 専用。
- 詳細：[programs/dterm.md](programs/dterm.md)

### SXFER：シリアル・ファイル転送

- XMODEM（チェックサム／CRC、128B／1K）／YMODEM（バッチ、名前＋サイズ）／ZMODEM（ZRPOS 再開、CRC-16／32 受信）／Kermit（型1チェックサム、制御クォート）の4プロトコルで送受信します（2026-12-25 ユーザー依頼、原作に明示なし、再現側の味付け）。引数形式は `SXFER [-v] send|recv xmodem|ymodem|zmodem|kermit [-k] [FILE...]`、成功時無言（`-v` 進捗）、`-h` usage、`-V` バナーのみ、終了コード 0／1 です。9600bps 8N1 固定、`.SEROVL` が無い環境はエラー＋1。ddmap.d88 に収録。X1 専用。
- 詳細：[programs/sxfer.md](programs/sxfer.md)

### DD：ブロックコピー

- ファイルとデバイスの間をブロック単位でコピーします（LO0: の相方。原作に明示なし、再現側の味付け。interface-spec §3.7.7）。引数形式は `g 4000 [-v] if=IN of=OUT [bs=N] [count=N] [skip=N] [seek=N] [conv=notrunc]`（bs 1〜1024、既定 256。skip／seek は bs 単位で、生デバイスでは cf_ctl 9 ブロック seek）、引数なしは対話形式（IF?／OF?／COUNT?）、成功時は無言（`-v` でレコード数要約）、`-V` はバナーのみです。if／of 省略時は `/DEV/CON`、同一文字列は拒否、未知オペランドはエラーです。通常ファイル出力（FD0:／RD0:／RD1: または裸の名前、seek= なし）は ALLOC ストリーミング宛先で、CFIO ステージ上限 2048 バイトに当たりません（2026-12-25、棚卸し B12。FS0 は確定長16ビットで上限 65535 バイト、FS2 は階層パス可。束縛中ファイルはロック台帳で拒否）。ddmap.d88 に収録。
- 詳細：[programs/dd.md](programs/dd.md)

### SOSCRN：S-OS画面・キーコールのTOS実装

- 主人公が開発の息抜きに S-OS のゲームで遊ぶ為の改造の第一歩です。S-OS 本体は含まず、画面・キーボード系システムコール（固定ジャンプテーブル `0x1Fxx`／`0x20xx` 帯）を TOS IOCS 上に翻訳する自作モジュールです。`g 4000` で対話デモ（MPRNT／LOC／GETL／INKEY 等）、`g 4000 t` でキー待ちなしのテストモードが走ります。テーブル帯は核と重なるため設置前に退避・終了時に復元し、ファイル系コールは未対応スタブで、ファイル担当は SOSFIL です。X1専用。
- 詳細：[programs/soscrn.md](programs/soscrn.md)

### SOSFIL：S-OSファイルコールのTOS実装

- 主人公が開発の息抜きに S-OS のゲームで遊ぶ為の改造の第二歩です。S-OS 本体は含まず、ファイル系システムコール（`#FILE`／`#ROPEN`／`#RDD`／`#WOPEN`／`#WRD`／`#DIR`／`#FCB`／`#SET`／`#RESET`／`#NAME`／`#KILL` 等）を TOSD 上にコールレベル翻訳する自作モジュールです。物理フォーマット互換は行わず、名前変換規則で TOSD ファイルに対応付けます。逐次アクセスは全体読み書きのチャンク形で対応します（棚卸し B33）。`g 4000`／`g 4000 t` でサンプル（自作テストバイナリ SOSTST の名前指定ロード・実行、保存→読戻し往復、ディレクトリ取得、保護・改名・削除）が走ります。入口 `0x4003` は SOSCRN 等が設置済みのテーブルへファイル系だけを差す差し込み形式です。X1専用。
- 詳細：[programs/sosfil.md](programs/sosfil.md)

### SOSWRAP：TapeOS用S-OSラッパー（互換レイヤ＋ローダー）

- 主人公が開発の息抜きに S-OS のゲームで遊ぶ為の改造の本編です。SOSCRN（画面・キー）と SOSFIL（ファイル）を同時常駐させ、ゲストを S-OS コールで名前指定ロードして実行し、戻ると標準シェルへ復帰します。削除・改名・保護・逐次チャンク読み書き対応（棚卸し B33）。生セクタ系は意図的未対応、環境切替は TOS 本体側の受け口待ちです。`g 4000 [ゲスト名]`（省略時は自作検証ゲスト SOSGST）。Scheme 経由は `r tscm`／`g 4000 SOSLD.SCM`。S-OS 本体は含みません。X1専用。
- 詳細：[programs/soswrap.md](programs/soswrap.md)

### CPMWRAP：TapeOS用CP/Mラッパー（互換レイヤ＋ローダー）

- 主人公が開発の息抜きに CP/M のゲームで遊ぶ為の改造です。CP/M 2.2 の BDOS/BIOS 規約を TOS 上に翻訳し、核を再配置して TPA 約34KB でゲストを実行、ウォームブートで標準シェルへ復帰します。`g 4000 [ゲスト名] [引数...]`（省略時は自作検証ゲスト CPMGST）。Scheme 経由は `r tscm`／`g 4000 CPMLD.SCM`。CP/M 本体は含みません。X1専用。
- 詳細：[programs/cpmwrap.md](programs/cpmwrap.md)

### HELP：詳細ヘルプ

- 標準シェルの全コマンドの詳細ヘルプ文（16行）を表示するだけのプログラムです。X1専用です。引数形式 `g 4000 <トピック>` では、そのトピックを定義する行だけを表示します（無ければ `NO SUCH TOPIC` と表示）。
- 詳細：[programs/help.md](programs/help.md)

### KANJI：漢字表示

- 美咲フォント（8×8ドット、JIS X 0208）を使った日本語表示のデモです。固定の2行（「王将」「こんにちは、王将の世界へようこそ」）を2倍で描きます。フォントファイル `.MISAKI8` が FD（ドライブ0）に必要です。引数形式 `g 4000 <フォントファイル名>` で別のフォントファイルを指定できます。X1専用です。GRAM 所有権層と協調し、所有者 `'N'` で取得して表示と所有を残します（他所有者中は `GRAM HELD BY x` で描画しません。解放は GRAMOFF。2026-12-30、棚卸しB43）。
- 詳細：[programs/kanji.md](programs/kanji.md)

### EP56TEST：IOCS 診断テスト

- ロードマップ26で追加された IOCS 本体（シリアル入出力・BEEP・RTGET・BREAK）の自動検証プログラムです。結果はメモリ上の結果ブロック（0xE620）に書き込みます。画面に合否は出ません。ドット表示中に ESC キーを押す操作が必須です。X1専用です。
- 詳細：[programs/ep56test.md](programs/ep56test.md)

### DDMAP：デバイス直結 mmap（dd-mmap 常駐形）

- 全 RAM を台帳化します。`MM0:` はメインメモリ全部 0x0000–0xFFFF（256 ブロック、ブロック＝ページ。確保できない領域は `.BOOT`〜`.OVLSEAT`＋`.CCSEAT` の予約 10 件として台帳に載り、空きは低位 0x0700–0x19FF と席解放時の席ゾーン）、`EM0:` は 512KB（resize 可、`EM1:` も作成可）、`GR0:` は GRAM ストアモード既定、`SG0:` は統合ビュー（cap は RD 占有込み）、`SYS:` は初期ゼロの実行時確保です（interface-spec §3.7.8）。再配置は通常実行が実行時遅延、常駐／オーバーレイが配置時一度です。RREL 形式（RST 18H 相対ジャンプ/コール、§5.9）は書換え無しで実行します（PATHRUN `-x -r` は非整列アドレス可）。CFIO 版 6 から `MM0:NAME` 等のストリーム読み書きと `/DEV/MM0` 等の生読みが使えます（`.CFDDOVL` が要ります）。OVLA オーバーレイ付き単一ファイル（本体＋オーバーレイ、2026-12-22）は PATHRUN `-x` が本体だけを読んで実行し、OVLMGR info／swap／call が同一ファイルからモジュールを差し替えます（実例 OVLDEMO は ddmap.d88。詳細は [programs/ovlmgr.md](programs/ovlmgr.md)）。
- `r ddmap` → `g 4000 [-v] init [em1]|dir [DEV:]|pool|put|replace SRC DEV:NAME|install SRC MM0:NAME [SEATBLK]|wrap SRC DEV:NAME|get DEV:NAME FD0:NAME|cat|exec DEV:NAME [ARGS]|del|force|pin|unpin|acquire|release DEV:NAME|rename DEV:OLD NEW|move DEV:OLD DEV:NEW|swapout|swapin NAME|cap SG0: N|alloc SYS:NAME BLOCKS|overlay NAME BLOCKS|free SYS:NAME|seat claim|release|cleanup DEV:NAME|grmode store|display|resize EM0: PAGES|compact|rd`。引数形式は成功時無言（dir／pool／cat／子の出力と `-v` のみ表示）、終了コードは ARGBUF+63 です。`pin` はスワップ禁止＋高位上詰め、`unpin` はその場解除です。TMSH 内蔵 `PIN [NAME]`／`UNPIN NAME`（MM0: 専用、引数なし PIN は状態一覧）もあります。
- 詳細：[programs/ddmap.md](programs/ddmap.md)

### PROCMGR：プロセスイメージのファイル化

- プロセス（本体＋ヒープ＋スタック）を台帳種別7の MM0: ファイルとして扱います。`r procmgr` → `g 4000 run SRC NAME [SLICE=n]|resume NAME [SLICE=n]|list|info NAME|kill NAME|peek NAME OFFSET|poke NAME OFFSET VALUE`（82引数、成功時無言、list／info／peek と子の出力のみ表示、終了コードは ARGBUF+63）。子は yield ベクタ 4003H を CALL して機械状態を PROC ヘッダーへ保存し SUSPENDED でシェルへ戻り、`resume` で続きを実行します。`SLICE=n`（n ティック、約16.3ms／ティック）を付けると CTC チャンネル0（turbo系）の IM 2 タイマ割込みで yield しない子も強制停止でき、停止理由 YIELD／PREEMPT／EXIT が list／info に出ます。CTC の無い素のX1で SLICE 指定は定義済みエラー、未指定は従来の協調型と同一です。子が DI 中は止められず、MMLDRV の CTC モードとは競合します。複数プロセスが共存できます（前面は1つ、再開は明示 resume）。停止中像は DDMAP の dir／del／swapout／get／put 対象で、peek／poke の上書き読み書きが簡易デバッガの形です。前提は DDMAP 初期化と MM0: 連続空き（通常は `seat release` 後）です。
- 詳細：[programs/procmgr.md](programs/procmgr.md)

### EMMDIAG：EMM 診断

- EMM ポート（0xD00〜0xD03）とバンクレジスタ（0xB00）が本当に使えるかを調べるプローブです。`org 02000h` の IPL ロード型で、標準シェルからは起動できません。`emmdiag.d88` をブートして実行します。X1専用です。
- 詳細：[programs/emmdiag.md](programs/emmdiag.md)

### FDDIAG：FDD 診断

- 互換 IPL の FDC 読み取りシーケンスを再現し、ステータスバイトと読み取りバイト数を RAM に記録する低水準診断です。`org 02000h` の IPL ロード型で、標準シェルからは起動できません。X1専用です。実行方法（`.d88` への焼き方）は未確認です。
- 詳細：[programs/fddiag.md](programs/fddiag.md)

## 第3部：ディスクプログラム（開発ツール系）

いずれも TOSD プログラムで、起動は `r 名前` → `g 4000`（0x4000 配置）が基本です。EDIS だけは例外で、単体起動を想定しないモジュールです。

| プログラム | 用途 | 収録 | 詳細 |
|---|---|---|---|
| EDAS | 行エディタ＋アセンブラ | dev.d88、edas.d88 | [programs/edas.md](programs/edas.md) |
| NEWASM | アセンブラ単体 | uni.d88 | [programs/newasm.md](programs/newasm.md) |
| M4 | マクロプロセッサ（NEWASM 前段） | cc2.d88 | [programs/m4.md](programs/m4.md) |
| LINT | C ソース静的チェッカ | cdev.d88 | [programs/lint.md](programs/lint.md) |
| FMT | ソースフォーマッタ | cdev.d88 | [programs/fmt.md](programs/fmt.md) |
| PROF | プロファイラ（サンプル集計＋静的） | cdev.d88 | [programs/prof.md](programs/prof.md) |
| KPROF | カーネルプロファイラ表示（KPROF構成） | cdev.d88 | [programs/kprof.md](programs/kprof.md) |
| SDBG | シンボリックデバッガ | cdev.d88 | [programs/sdbg.md](programs/sdbg.md) |
| DISASM | 逆アセンブラ | disasm.d88 | [programs/disasm.md](programs/disasm.md) |
| EDIS | EDAS 内蔵の逆アセンブラ（モジュール） | EDAS に内蔵 | [programs/edis.md](programs/edis.md) |
| MCED | モードレス Emacs 風エディタ | mced.d88 | [programs/mced.md](programs/mced.md) |
| SCED | モーダル tiny-vim 風エディタ（X1のみ） | mdv.d88（MDV と同梱） | [programs/sced.md](programs/sced.md) |
| KSCED | 漢字表示・SKKかな漢字変換対応 SCED（ペア単位編集、X1のみ） | mdv.d88（MDV と同梱） | [programs/ksced.md](programs/ksced.md) |
| PRT | 印刷（テキスト／ビットマップ） | prt.d88 | [programs/prt.md](programs/prt.md) |
| MDV | Markdown ビューワー（旧 MDB から改名済み） | mdv.d88 | [programs/mdv.md](programs/mdv.md) |
| RDBG | 単独デバッガ（リロケータブル） | rdbg.d88 | [programs/rdbg.md](programs/rdbg.md) |

### EDAS：行エディタ＋アセンブラ

- 機上でソースを打ち込み、アセンブルしてバイナリを保存する、編集とアセンブルの一体型ツールです。エディタコマンドは `H`（ヘルプ）／`N`（新規）／`P`（表示）／`A`（追加）／`I`（挿入）／`D`（削除）／`E`（編集）／`R`（読込）／`W`（保存）／`F`（ドライブ選択）／`U`（ドライブ選択の別系）／`B`（アセンブル）／`Z`（逆アセンブル）／`Q`（終了）です。
- 起動引数 `g 4000 SRC [OUT]` で `R SRC` → `B [OUT]` を対話なしで実行して標準シェルへ戻ります（ロードマップ171）。`g 4000 -z ...` では Z コマンドを即実行し、残りの引数が EDIS のプロンプトへの答えになります。エラー時は表示だけして標準シェルへ復帰します。行全体 40 文字以内の制約があります。
- 統合版（2026-12-15）：RELOC 対応常駐＋Z コマンド同居、旧 EDASR は廃止。現行 9,182 バイトで上限まで残り 34 バイト。2026-12-28 に式の乗除・剰余、`ラベル/256` の RELOC マーク、変位式、DS／ORG 前方参照、B サフィックス修正、SLL に対応。起動時は標準シェルの現在ドライブを引き継ぎます（2026-12-22、MCED／SCED と対称）。既知バグ2件（EQU シンボル参照破壊、IM 第2バイト化け）は修正済み。`LD (nn),HL` の ED 63 形式は仕様差として維持。
- 詳細：[programs/edas.md](programs/edas.md)

### NEWASM：アセンブラ単体

- エディタを持たないアセンブラ単体です。ソース先頭の `TOSOBJ` 擬似命令で TOSOBJ 1 オブジェクト出力になり、`EXT`／`PUB` 宣言・`シンボル±加数`（A16）・`シンボル / 256`（H8）・`シンボル % 256`（L8）再配置が使えます。CC の `-S` 出力はこの形式で、アセンブラ記述モジュールも SAR 経由でライブラリ収録できます。シンボル照合は大文字小文字を区別しませんが最初の綴りを保持し、名前は最大18文字です。`SRC:`（ソースファイル）／`OUT:`（出力ファイル。空欄＝保存なし）の2項目だけを聞いてアセンブルします。起動引数 `g 4000 [ドライブ] ソース名 [[ドライブ] 出力名]` を付けるとプロンプトなしにアセンブルします（出力名を省くと保存しません）。ドライブは `0`＝FD、`1`＝RAMDISK で、ソースと出力で別々に指定できます（混在可、省略時は FD／ソース側。プロンプトでも `SRC: 1 名前` の形で指定できます）。EDAS とは別実装で、EDAS に無い RLD／RRD、ブロック IN／OUT、IM 命令も実装しています。
- シンボルアリーナとフィックスアップリストは共有プール 4,352 バイト（0x6F00–0x8000）を分け合い、合算上限はアリーナ使用量＋2×フィックスアップ件数 ≦ 4,352 です（EXT／PUB／TOSOBJ 追加でプログラム枠が 0x4000–0x6C00 へ広がった分、ロードマップ190の 6,400 バイトから縮小）。
- 詳細：[programs/newasm.md](programs/newasm.md)

### M4：マクロプロセッサ

- GNU m4 のサブセットです。主用途は NEWASM の前段で、併録サンプル `MACRO.M4`（PRINT／PUTCH／CRLF／TIMES／CHLOOP の定義集＋使用例）を `g 4000 -o MACRO.Z80 MACRO.M4` で展開し、NEWASM でアセンブルします。`define`／`pushdef`／`popdef`／`undefine`／`ifdef`／`ifelse`／`eval`（四則・剰余・比較・三項・短絡・ビット演算・シフト・`**`）／`incr`／`decr`／`len`／`substr`／`index`／`include`／`sinclude`／`dnl`／`divert`／`undivert`／`changequote`／`changecom`／`shift`／`translit`／`errprint`／`m4exit` と `$1`〜`$9`・`$#`・`$@`・`$*`・`$0`、引用符 `` `...' ``、再走査展開に対応します。`format`／`regexp`／`syscmd`／`defn`／`indir`／`__file__`／`__line__` は像の席上限のため未対応です（空きセル）。
- 引数形式 `g 4000 [-V] [-Dname[=v]] [-Uname] [-o OUT] [FILE...]` で、標準出力はデータのみ、バナーは `-V` のみです。ファイル名はルート名のみ（階層不可）。`-o` 出力は GRAM バッファ経由（上限 8,192 バイト、FS1 媒体では実質 2,048 バイト。大きな出力は TSCMSH リダイレクト）。ヒープ 2KB のため深い再帰は枯渇します（`fact(4)` 可、`fact(5)` 不可の実測）。
- 詳細：[programs/m4.md](programs/m4.md)

### LINT／FMT／PROF／SDBG：C 開発補助ツール

- M4 に続く言語系補助ツールです（2026-12-19、FMT は 2026-12-22 追加）。いずれも C 実装で stdio をリンクせず CFIO 入口を直接呼ぶ M4 方式、収録は専用盤 cdev.d88（サンプル入り）です。引数形式は82規約、バナーは `-V` のみです。
- LINT は C ソースの静的チェッカです。`g 4000 FILE.C...` で `FILE:LINE: CODE` 形式の診断だけを出し、終了コードは診断なし 0／あり 1／エラー 2。検査はコメント・文字列の未終了、括弧の不釣合い、二重定義、条件式中の代入、gets／strcpy 等の危険な呼び出し、return の無い非 void 関数、戻り型なし・K&R 形式の定義、未宣言呼び出し、未使用関数、127文字超の行、末尾改行なし。`-s` で SmallC 向け（暗黙 int／K&R 合法化、SmallC clib、無い構文・識別子長・マクロ数の W-SMALLC）。複数ファイルは横断チェックし、走査はストリーミングでソースの大きさに上限はありません。
- FMT は C／SmallC ソースのフォーマッタです。`g 4000 [-s] [-2|-4|-8] FILE...` で整形済みソースだけを標準出力へ出し、冪等です。`-s` は SmallC 指定（配置規則は共通、LINT `-s` と対称）。
- PROF はプロファイラです。`g 4000 MAP [SAMPLE...]` で PC サンプル列をシンボル（`NAME HEXADDR` または TLINK `--map` 行）へ集計し、`-a` でアドレス順。`g 4000 -s FILE.C...` は静的プロファイル（関数ごとの行数・分岐数・呼び出し数）。サンプル採取側は未実装で、空きセルとして明記しています。
- SDBG はシンボリックデバッガです。`g 4000 [PROG [MAP]]` で対話（`SDBG>`）、`-c 'b entry;r;c;q'` でコマンド列を完走。ブレークポイントは RST 30H 書き換え＋0x0030 ハンドラで、レジスタ・SP 保存と継続再開に対応します。対象は専用1KBスタックで走り RET で戻ります。シングルステップは RDBG の領分です。
- KPROF はカーネルプロファイラ表示です。プロファイラ埋め込み版カーネル（`KCFG=config/kprof.kcfg`、X1turboZ の CTC ch3 で IOCS／シェルサービスの回数と tick を計測）の表を `g 4000` で表示し、`g 4000 RESET` でクリアします。通常カーネルでは表なしで終了します。詳細は [kprof.md](kprof.md)。
- 詳細：[programs/lint.md](programs/lint.md)、[programs/fmt.md](programs/fmt.md)、[programs/prof.md](programs/prof.md)、[programs/kprof.md](programs/kprof.md)、[programs/sdbg.md](programs/sdbg.md)

### DISASM：逆アセンブラ

- バイナリを逆アセンブルして表示・保存します。範囲内の制御フロー飛び先とデータ参照（`LD rp,nn`／`LD (nn),rp・A`／`LD rp・A,(nn)`、ED 形含む）をラベル化します（2026-12-27、棚卸し B24／ロードマップ 119）。範囲外は数値のままです。ソースは `src/disasm.z80` にあります。
- 起動引数（`g 4000 <SRC> <BASE> [DATA ...] [OUT]`、メモリモードは SRC の位置に `-`）でプロンプトなしに実行できます（ロードマップ127）。
- 詳細：[programs/disasm.md](programs/disasm.md)

### EDIS：EDAS 内蔵の逆アセンブラ

- EDAS の `Z` コマンドから呼ばれる逆アセンブラモジュールです。単体での起動は想定していません。
- EDAS を `g 4000 -z ...` で起動すると、プロンプトへの答えが引数から供給されます。現行 6,116 バイトです。
- 詳細：[programs/edis.md](programs/edis.md)

### MCED：モードレス Emacs 風エディタ

- モードレスの Emacs 風スクリーンエディタです。現行 10,238 バイトで、上限の目安 10,240 バイトまで残り 2 バイトです。ファイル層は核サービス経由で FS0／FS1／FS2 対応です（ロードマップ110。空き媒体への保存は FS1 整形）。起動時は標準シェルの現在ドライブを引き継ぎ、標準シェルの現在ドライブは最後のファイル操作ドライブに追随します（2026-12-22。あわせて読込み上限判定の反転で上限内ファイルが全て `FILE TOO BIG` になっていたバグと、`C-x C-s` が常に `NO FILE NAME` になっていたバグを修正）。
- 起動引数 `g 4000 NAME` で、そのファイルを開いた状態で起動します（ロードマップ170。意味論は `C-x C-f` と同一。存在しないファイルは `NOT FOUND` 表示で空バッファのまま。2 つ目以降の引数は無視）。
- 詳細：[programs/mced.md](programs/mced.md)

### SCED：モーダル tiny-vim 風エディタ

- モーダル（NORMAL／INSERT／COMMAND／REPLACE）の tiny-vim 風スクリーンエディタです。移動は `hjkl 0 $ gg G w b W B`、編集は `i a A I o O x dd yy cc p P J r{c} u` のほか `d`／`c`＋モーション（`w W b B 0 $`）、`C`、`D`、`R`（上書き）が使えます。SKK 風ローマ字変換の小書きかなは `x` 前置（`xa`〜`xo`、`xya xyu xyo`、`xtu`）です。X1のみです。EMM が無い環境では主メモリ裏付け（6KB×2 バッファ）にフォールバックします。行長は80文字で、EDAS の72文字切り詰めとは違います。現行 9,957 バイトです。起動時は標準シェルの現在ドライブを引き継ぎます（2026-12-22。KSCED は上限のため FD 起動のまま）。漢字表示対応ビルドは KSCED（下記）です。
- 起動引数 `g 4000 NAME` で、そのファイルを開いた状態で起動します（ロードマップ170。意味論は `:e NAME` と同一。存在しないファイルは `NOT FOUND` 表示で空バッファのまま。2 つ目以降の引数は無視）。
- 詳細：[programs/sced.md](programs/sced.md)

### KSCED：漢字表示対応スクリーンエディタ

- SCED と同じソースの漢字表示対応ビルドです（ロードマップ227、全角かな入力は228、SKK方式かな漢字変換は229）。SJIS の日本語文書を漢字グリフで表示し、移動・削除・置換・行分割／結合はペア単位で行います。表示・入力・変換はオーバーレイ `.KJOVL` が担い、フォントは MDV と同じ EMM プール名前確保 `MDVFONT` を共有し、辞書は `.KJDICT` ファイルを EMM プール名前確保 `.KJDICT` へ遅延ロードして常駐させます。`.KJOVL`／`.MISAKI8`／`.EPOOL` が無い環境では半角2セル表示に落ちますが、ペア単位編集のまま編集・保存できます。フォールバック理由はステータス行に表示されます（`NO.KJOVL`／`HALF: GRAM HELD BY x`／`HALF: NO EPOOL`／`HALF: NO.MISAKI8`／`HALF: POOL FULL` 等。2026-12-30、棚卸しB43）。現行 10,223 バイトです。
- 起動は `r ksced`／`g 4000 [NAME]` で、操作は SCED と同一です。ファイル上限は 20,480 バイトです（.EPOOL 常駐域との競合回避）。NORMAL の `Z` で SKK ローマ字変換の出力先を半角カタカナ→全角ひらがな→全角カタカナと循環切替できます（`.KJOVL` が無い環境では半角のまま）。INSERT で SKK 有効時に大文字を打つと読み入力（▽）が始まり、`SPACE` で変換・候補送り、`Enter` で確定、`ESC` で取消／読みへ戻る、という SKK 方式の作法でかな漢字変換できます（送り仮名は読み途中の大文字で指定。辞書が無い環境では `NO DICT` 表示でかな入力のみ継続）。
- 詳細：[programs/ksced.md](programs/ksced.md)

### PRT：印刷

- テキストとビットマップ（`'B'` タグ付き）を自動判別して印刷します。FD専用です。X1 は 8255 を直接叩き、PC-8801 は IOCS の PRTOUT を使います。
- 起動引数 `g 4000 FILE` で、そのファイルをプロンプトなしで印刷します（ロードマップ172。消費は最初の引数のみ。引数が無い場合は `FILE? ` プロンプトでファイル名を答えます）。印刷されるバイト列は対話起動と同一です。
- 詳細：[programs/prt.md](programs/prt.md)

### MDV：Markdown ビューワー

- TapeOS 上で Markdown 文書を読み、リンクを辿るビューワーです。起動直後に `INDEX.MD` を開きます。`o` で別ファイルを開き、`q` で終了します。`e` でエディタへチェインロードし、エディタを終了するとそのまま MDV へ戻って編集結果を再描画します（ロードマップ230。チェーン先は `MDV.CFG` の先頭トークンで選択でき、無ければ SCED、公開ディスクの同梱設定では KSCED。MDV ファイルが同ドライブに無い場合等は標準シェルへ戻り、再起動で復元）。
- 起動引数 `g 4000 FILE` で、そのファイルを開いた状態で起動します（ロードマップ168。消費は最初の引数のみ。開けない場合はファイル名プロンプトに入ります）。
- 漢字表示に対応します（ロードマップ203）。オーバーレイ `.MDVOVL` とフォント `.MISAKI8` が同ディスクにあり、`.EPOOL` が起動していれば、SJIS の日本語文書を属性色付きで表示します（フォントは EMM プールの名前付き割当て `MDVFONT` に常駐）。揃わない環境では従来の半角 2 セル表示になります。
- 起動時・文書オープン時・エディタチェーン時は、処理前にステータス行へ `Formating now ...` と表示します（2026-12-15）。フォント `.MISAKI8` の読み込みは SJIS 文書を最初に開いたときまで遅延され、ASCII 文書だけの利用では発生しません。
- **改名について：** 旧名 MDB から **MDV（Markdown Viewer）** への改名は、ロードマップ74として2026-12-13に実施済みです。起動コマンドは `r mdv` です。日本語表記は「Markdownビューワー」に統一されています。
- 詳細：[programs/mdv.md](programs/mdv.md)

### RDBG：単独デバッガ

- リロケータブルな単独デバッガです。コマンドは `D`／`M`／`R`／`B`／`G`／`C`／`L`／`U`／`Q`／`?` です。
- 起動引数 `g 4000 NAME` で、そのファイルを読み込んだ状態で起動します（ロードマップ169。消費は最初の引数のみ。処理は `L NAME` と同一で、ファイルが無い場合は `ERR 7` を表示してプロンプトに入ります）。
- **注意：** RDXP/1（[remote-debug-protocol.md](remote-debug-protocol.md)）は RDBG の仕様書ではなく、ロードマップ26の二層デバッガのものです。RDBG は RDXP/1 を実装していません。標準シェルの `X` スタブとも別物です。
- 詳細：[programs/rdbg.md](programs/rdbg.md)

## 第4部：言語系プログラム＋CALC

| プログラム | 用途 | 収録 | 詳細 |
|---|---|---|---|
| TinyBASIC（TBI／TBC） | 関数定義型・行番号なし BASIC | tinybasic.d88 | [programs/tinybasic.md](programs/tinybasic.md)、[lang-tinybasic.md](lang-tinybasic.md) |
| SmallC（SCC／SCI） | C サブセット | smallc.d88 | [programs/smallc.md](programs/smallc.md)、[lang-smallc.md](lang-smallc.md) |
| Tiny Scheme（TSCM） | Scheme（単体版＋組み込み SCMCORE） | tsboot.cmt、shell.d88（TSCM／.SCMCORE） | [programs/tiny-scheme.md](programs/tiny-scheme.md)、[lang-tiny-scheme.md](lang-tiny-scheme.md) |
| YAHBI | Hu-BASIC 互換インタープリタ | yahbi.d88 | [programs/yahbi.md](programs/yahbi.md) |
| CALC | 表計算 | calc.d88 | [programs/calc.md](programs/calc.md) |
| CALCCFG | CALC の設定（`.CALC.CFG` の編集） | calc.d88 | [programs/calccfg.md](programs/calccfg.md) |
| OBASE | OUROBase 小さいデータベース（TSCM スクリプト） | shell.d88 | [programs/obase.md](programs/obase.md) |
| AWK（TinyAWK） | CSV／テキスト処理の小さい AWK | shell.d88 | [programs/awk.md](programs/awk.md)、[lang-tinyawk.md](lang-tinyawk.md) |
| SED | ストリームエディタ | shell.d88 | [programs/sed.md](programs/sed.md)、[lang-sed.md](lang-sed.md) |
| GREP | テキスト検索 | shell.d88 | [programs/grep.md](programs/grep.md) |
| WC | 行数・文字数・バイト数カウント | shell.d88 | [programs/wc.md](programs/wc.md) |
| CAT／MORE／LESS | テキストファイル表示（流す／前進ページング／前後ページング） | shell.d88、uni.d88 | [programs/pager.md](programs/pager.md) |
| TVI | 小さい vi 風スクリーンエディタ（単一バッファ、EMM 不要） | shell.d88、fd.d88、uni3.d88、root.d88 | [programs/tvi.md](programs/tvi.md) |
| TISH | 小さいシェル（単純コマンドライン、EMM 不要） | shell.d88、fd.d88、uni3.d88 | [programs/tshell.md](programs/tshell.md) |
| RMM／BLINK／KEYMON | 常駐モジュール基盤、行入力カーソル点滅、サンプル | fd.d88 / uni3.d88（BLINK は shell.d88 から移転） | [programs/rmm.md](programs/rmm.md) |
| IME | ローマ字→半角カタカナ入力（ESCトグル） | shell.d88、uni.d88、uni3.d88 | [programs/ime.md](programs/ime.md) |
| GRAMON／GRAMOFF | グラフィック面の表示切替（GVRAM表示規約） | font.d88、uni3.d88 | [programs/gramon.md](programs/gramon.md) |
| WIDTH | テキスト桁数／画面幅・行数の切替（40／80、320／640、x25／x16／x12）・現在サイズの表示 | shell.d88、uni3.d88 | [programs/width.md](programs/width.md) |
| RESCTL | リソース管理（標準シェル i／n／z 相当：RAMDISK裏付け・常駐イメージ・EMM名前層） | shell.d88、uni3.d88、root.d88 | [programs/resctl.md](programs/resctl.md) |
| MON | 単独機械語モニタ（D／E／M／U／G／Q、標準シェル E／M の分離先） | cc2.d88 | [programs/mon.md](programs/mon.md) |
| RGCS | PCG／外字エディタ（GAIJI8 作成・編集、生ダンプ入出力） | uni3.d88、mdv.d88 | [programs/rgcs.md](programs/rgcs.md) |
| RGEDIT | RGCS エディタ群（マップ／シナリオ／ミュージック／マップチップ／効果音、VSDATA 編集、原作第25話） | fd.d88 | [programs/rgedit.md](programs/rgedit.md) |
| CAPSUM／CAPDET | 能力サマリ／詳細表ドライバ（3値問い合わせ） | shell.d88、uni.d88 | [programs/capability.md](programs/capability.md) |
| STDIOTST | stdio ライブラリ実証（入出力切り替え） | uni3.d88 | [programs/stdio.md](programs/stdio.md) |
| SYSTST | システムコール層（RST 08H）実証 | uni2.d88 | [syscall.md](syscall.md) |
| GWDRV／GWTST | GRAM 窓ドライバ（4KB窓越し読み書き）と実証 | shell.d88、uni3.d88 | [programs/gwdrv.md](programs/gwdrv.md) |
| GRAMSV／GRMTST | GRAM リソース管理層（所有・調停）と実証 | uni3.d88 | [programs/gramsv.md](programs/gramsv.md) |
| HOOKSV／HOOKTST | フック管理者（JP リソース汎用化 v2）と実証 | uni3.d88 | [programs/hooksv.md](programs/hooksv.md) |
| JCON／JCONTST | 日本語コンソールドライバ（全角2セル表示＋SKK変換）と実証 | uni3.d88 | [programs/jcon.md](programs/jcon.md) |
| HDDRV／HDDTST／HDFTST | SASI HDD ブロックドライバ（256バイトブロック、容量512MBまで）、HD0: ファイル層と実証 | uni3.d88（HDDRV）、fd.d88（HDDTST/HDFTST） | [programs/hddrv.md](programs/hddrv.md) |
| MMLDRV／MMLTST | MML音楽ドライバ（PSG 3チャンネル、CTC割込み／ポーリング駆動）と実証 | fd.d88、uni3.d88（MMLTST は fd.d88） | [programs/mmldrv.md](programs/mmldrv.md) |
| MATCH3 | Match 3 tiles Unlimited（マッチスリー、PCG／MML最初の消費者） | uni3.d88 | [programs/match3.md](programs/match3.md) |
| GGTST | GGDRV ゲーム専用グラフィックライブラリ（PCGダブルバッファ）の実証 | fd.d88 | [programs/ggdrv.md](programs/ggdrv.md) |
| GFXSET／GFXCTL／GFXTST | フォント・グラフィック・テキストディスプレイドライバ（.GFXDRV）の組み込み・設定（GFXCTL は DEVCTRL 委譲先）と実証 | ddmap.d88 | [programs/gfxdrv.md](programs/gfxdrv.md) |
| SEDRV／SETST | 効果音ドライバ（MMLとは別系統、3声多声・最古声奪取、BGM共存仲裁）と実証 | fd.d88 | [programs/sedrv.md](programs/sedrv.md) |
| VSHOOT | 縦スクロールシューティング（原作第21話、GGDRV＋SEDRV消費者、2本目の展示ゲーム） | fd.d88 | [programs/vshoot.md](programs/vshoot.md) |
| .CFIO／CFIOTST | 共通ファイルサービス（版3：上限指定可能な並行オープン）と実証 | fd.d88 ほか | [programs/cfiotst.md](programs/cfiotst.md) |
| RDGTST | GRAM 合成 RAMDISK（`i g`）の境界ブロック実証 | tos.d88（GRAMSV／GWDRV 同梱） | [programs/rdgtst.md](programs/rdgtst.md) |
| RAYDEMO | bf16 演算ライブラリ（原作第41話）のレイトレーシング・デモと自己検証 | uni3.d88 | [programs/raydemo.md](programs/raydemo.md) |
| WICS／WICSC | 整数インタープリタ／コンパイラ互換サブセット（原作第14話） | uni3.d88 | [programs/wics.md](programs/wics.md)、[programs/wicsc.md](programs/wicsc.md)、[lang-wics.md](lang-wics.md) |

### TinyBASIC（TBI／TBC）

- 関数定義型・行番号なしの BASIC です。`r tbi` → `g 4000` で起動し、`SRC:` プロンプトでソースファイル名を聞きます。`&&`／`||` は非短絡評価で、ゼロ除算は 0 を返します。TBC（コンパイラ版）の出力と TBI `/w` 保存は FS1 ディスクへも書き込めます（ロードマップ110。空き媒体は FS1 整形。保存失敗は容量不足等も含め全てエラー 7）。引数対応はロードマップ124で実施済みです（`g 4000 ソース名 引数…` でプロンプト省略、プログラム側は `argc()`／`argptr(n)`／`argval(n)` で読み取り）。対話基盤はロードマップ143で実施済み、対話フロントエンドはロードマップ144で完成しました（`g 4000 -i ソース名` で登録のみ→対話モード。要 `.TBIOVL`、編集モード・保存・一覧には `.TBIOVL2` も。ダイレクトモード＝行番号なし文は即実行、行番号つきは格納、行番号だけは削除。`/g` 全実行、`/l`・`/p` 表示（関数単位も）、`/e` 行編集と編集モード、`/w` 保存、`/r` 再登録、`/f` ファイル一覧、`/u` ドライブ切替、`/s` Scheme 駆動フロントエンド（ロードマップ159、要 `.TBIOVL3`／`.TBIOVL4`／`.SCMCORE`／`.EPOOL`／`FE1.SCM`）ができ、Scheme からもベクタテーブル経由で使えます。ファイル名を省略するとソースなしで対話モードに入ります）。
- 詳細：[programs/tinybasic.md](programs/tinybasic.md)、言語仕様は [lang-tinybasic.md](lang-tinybasic.md)

### SmallC（SCC／SCI）

- C 言語のサブセットです。`r scc` → `g 4000` で起動し、`SRC:`／`OUT:` を聞きます。`&&`／`||` は短絡評価（TinyBASIC と異なります）。ポインタは1段まで、プリプロセッサは `#include`／`#define` を使えます。トップレベル関数・グローバルには `static`／`extern` が付けられ、SCC は `OUT:` 名 `.OBJ` で TOSOBJ を出して TLINK＋`SCCLIB.A` と分割リンクできます（2026-12-22）。SCC の出力と SCI の `/w` 保存・行書換えも FS1 ディスクへ書き込めます（ロードマップ110。空き媒体は FS1 整形。保存失敗は容量不足等も含め全てエラー 7）。引数対応はロードマップ123で実施済みです（`main(argc, argv)`、`g 8000 引数…`）。smallc.d88 には SmallC 版フィルター系ツール `SCAT.C`／`SGREP.C`／`SWC.C`（2026-12-22、機上セルフビルド第1段。SCC でコンパイルして `r 名前 4000` → `g 4000 引数…` で実行。詳細は [programs/c-tools.md](programs/c-tools.md)）と、SmallC で書いたコンパイラのソース `SCCSELF1.C`〜`SCCSELF5.C` も収録されています（2026-12-21。SCC でコンパイルし、各段を `r 名前 4000` → `g 4000` で起動して中間ファイルを順に渡す5段構成。自分自身も再生成できます）。SCI はロードマップ141で対話モードが付き、142でフロントエンドが揃いました（`g 4000 ファイル名` で登録のみ→REPL。断片実行・`/g`・`/c`・`/p`・`/e`（行エディタ。定義の無い名前は骨格追記で新規作成、終了時に全体再登録。2026-12-22）・`/w`（保存）・`/r`（再読込み）・`/f`（ファイル一覧）・`/s`（Scheme 駆動フロントエンド、ロードマップ158。要 `.SCIOVL4`／`.SCIOVL5`／`.SCMCORE`／`.EPOOL`／`FE1.SCM`（本体、ロードマップ159））・`/q`。要 `.SCIOVL`／`.SCIOVL2`／`.SCIOVL3`。ドライブ切替え `/u` は未実装（オーバーレイ容量とソース読み直し先の問題。lang-smallc.md 参照））。
- 詳細：[programs/smallc.md](programs/smallc.md)、言語仕様は [lang-smallc.md](lang-smallc.md)

### Tiny Scheme（TSCM）

- 単体版（テープブート `tsboot.cmt`、`TS>` セレクタシェル）と組み込み版 SCMCORE（0x9000、標準シェル `L` コマンド）の2形態が実装・公開済みです。数値塔（Byte／Word／Long／Char／BigInt）、統一 ABI（ゲート版数7）、オーバーレイ化（OVLA）まで進んでいます。BCD は見送り確定で型予約のみです（2026-12-17ユーザー決定）。
- 詳細：[programs/tiny-scheme.md](programs/tiny-scheme.md)、言語仕様は [lang-tiny-scheme.md](lang-tiny-scheme.md)

### YAHBI（Yet Another Hu-BASIC Interpreter）

- Hu-BASIC 互換の行番号 BASIC インタープリタです。プロンプトは `Ready` です。JIT はなく、トークン列を毎回読み直す逐次解釈です。受入は 17/17 PASS で、yahbi.d88 として公開済みです。引数対応はロードマップ166で実施済みです（TOSD 形態で `g 4000 NAME` とすると、その BASIC プログラムを読み込んで直ちに実行します。プログラム側への引数は TapeOS 拡張の `ARGC`／`ARG$(n)` で読めます（2026-12-29、B36。Hu-BASIC の言語面には無い追加と明記）。グラフィック（SCREEN／PSET／LINE／CIRCLE／POINT、LINE 等は GFXDRV 常駐が前提）と PLAY／MUSIC（MMLDRV 常駐が前提、無ければ FC エラー）も同日追加しました。PAINT は裏付けが無く FC エラーの空きセルです）。
- 詳細：[programs/yahbi.md](programs/yahbi.md)

### OBASE：OUROBase 小さいデータベース

- 単体版 Tiny Scheme 上のスクリプト `OBASE.SCM` です（ロードマップ84）。起動は `r tscm` → `g 4000 OBASE.SCM`、プロンプトは `obase>` です。
- 1テーブル＝1ファイル `NAME.OB`（行指向テキスト、先頭行が列名、空白区切り、384バイト上限の小テーブル専用。C版 COBASE は2048バイト上限で形式互換）。ドットコマンド（`.create`／`.open`／`.insert`／`.select`／`.update`／`.delete`／`.tables`／`.export`／`.import`／`.memo`／`.blob`／`.browse`／`.syntax`／`.close`／`.quit`／`.help`）と S 式の両対応で、`.syntax` で SQL／dBASE 構文へも明示切替できます（2026-12-26 B31、両版共通）。MEMO／BLOB は別ファイル `NAME.MEM`／`NAME.BLB` です。`.browse` は CSV を書き出して CALC を起動します（CALC は `.CSV` 引数を起動時取込。OBASE は戻り、COBASE は片道チェーン）。変更は `.close`／`.quit` 等でフラッシュします。
- 詳細：[programs/obase.md](programs/obase.md)

フィルター系（AWK／SED／GREP／WC／HEAD／TAIL／SORT／CAT）はバナーを表示しません。第1引数に `-V` または `--version` を付けたときだけバナーを表示します（GREP／WC／HEAD／TAIL／SORT はオプション列の中の `V` でも可）。**標準出力はデータだけ**です（2026-12-16 ユーザー原則）：見出し・表示用変換・末尾改行の追加はせず、複数ファイルの途中にある存在しないファイルは無言で飛ばして終了コードで知らせます（TapeOS には標準エラーの独立チャネルが無く、診断を混ぜるとリダイレクト／パイプのデータを壊すため）。致命的エラー（`NO CFIO`・使い方・出力失敗）はデータが無いので表示し、終了コードも付けます。MORE／LESS は対話表示が本分なのでフィルター系には含めません。

### AWK（TinyAWK）

- CSV／テキスト処理の小さい AWK です（ロードマップ128）。`r awk` → `g 4000 SCRIPT INPUT [OUTPUT]` で対話入力なしに完走します（引数規約適合）。`{print$1}` のようなインライン形式と、引数なしの対話形式（SCRIPT?／INPUT?／OUTPUT?）もあります。
- BEGIN／パターン／END、`$0`〜`$NF`、NF／NR／FS／OFS、print・代入・四則と比較・文字列連結・if／while／for・next、正規表現の小さいサブセット（リテラル・`.`・`*`・`^`・`$`・文字クラス）を持ちます。数値は符号付き16ビット整数のみで、小数・連想配列はありません。
- ファイル入出力は CFIO 経由（AWK がディスク上の `.CFIO` を自分で読み込み、無ければ `NO CFIO` で戻ります）。`FS=","` では CALC の CSV 書き出し（クォート付きフィールド）をそのまま集計できます。数値は YAHBI と同じ FP5 形式の浮動小数点数です（`7 / 2` は `3.5`）。X1 のみです。
- 詳細：[programs/awk.md](programs/awk.md)、言語仕様は [lang-tinyawk.md](lang-tinyawk.md)

### SED：ストリームエディタ

- 行単位のテキスト変換を行う小さい sed です（ロードマップ220）。`r sed` → `g 4000 [-n] SCRIPT INPUT [OUTPUT]` で対話入力なしに完走します（引数規約適合）。`g 4000 s/old/new/ INPUT` のようなインライン形式と、引数なしの対話形式（SCRIPT?／INPUT?／OUTPUT?）もあります。
- アドレス指定（行番号／`$`／`/パターン/`、範囲、`!` 反転）と `s///`（`g`／`p` フラグ、置換中の `&`、任意の区切り文字、空正規表現の再利用）・`d`・`p`・`y///`・`q`・`=` に対応します。正規表現は TinyAWK と共有の小さいサブセット（リテラル・`.`・`*`・`^`・`$`・文字クラス）です。ホールドスペースや `a`／`i`／`c` はありません。
- ファイル入出力は CFIO 経由（SED がディスク上の `.CFIO` を自分で読み込み、無ければ `NO CFIO` で戻ります）。X1 のみです。
- 詳細：[programs/sed.md](programs/sed.md)、言語仕様は [lang-sed.md](lang-sed.md)

### GREP：テキスト検索

- パターンに一致する行を出力する小さい grep です（ロードマップ219）。`r grep` → `g 4000 [-nvc i] [-o OUTPUT] PATTERN FILE...` で対話入力なしに完走します（引数規約適合）。ファイル指定なしではキーボード入力、引数なしでは対話形式（PATTERN?／FILE?／OUTPUT?）もあります。
- `-n` 行番号、`-v` 反転、`-c` 件数、`-i` 大文字小文字無視、`-V` バナー表示、`-o` ファイル出力に対応し、複数ファイルでは `NAME:` 接頭辞（`-n` 併用で `NAME:NUM:`）が付きます。正規表現は TinyAWK／SED と共有の小さいサブセット（リテラル・`.`・`*`・`^`・`$`・文字クラス）です。
- ファイル入出力は CFIO 経由（GREP がディスク上の `.CFIO` を自分で読み込み、無ければ `NO CFIO` で戻ります）。入力は1ファイル上限5KB、`-o` 出力は上限4KBです。X1 のみです。
- 詳細：[programs/grep.md](programs/grep.md)

### WC：行数・文字数・バイト数カウント

- 行数／単語数／文字数／バイト数を数える小さい wc です（ロードマップ218）。`r wc` → `g 4000 [-lwmc] [-o OUTPUT] FILE...` で対話入力なしに完走します（引数規約適合）。既定は行数・文字数・バイト数の3値で、文字数は Shift_JIS の2バイト文字を1文字と数えます。ファイル指定なしではキーボード入力、引数なしでは対話形式（FILE?／OUTPUT?）もあります。
- ファイル入出力は CFIO 経由（WC がディスク上の `.CFIO` を自分で読み込み、無ければ `NO CFIO` で戻ります）。入力はストリーミング計数でサイズ上限なし、`-o` 出力は上限4KBです。X1 のみです。
- 詳細：[programs/wc.md](programs/wc.md)

### HEAD／TAIL：先頭・末尾の切り出し

- 先頭／末尾の行・バイトをそのまま流す小さい head／tail です（2026-12-19 追加、共通本体 `src/filter.inc`）。`r head` → `g 4000 [-n NUM] [-c NUM] [-o OUTPUT] FILE...`（既定10行、`-n -NUM` は末尾 NUM 行を除く形）、`r tail` → `g 4000 [-n NUM] [-c NUM] [-o OUTPUT] FILE...`（既定10行、`-n +NUM` は NUM 行目から）。ファイル指定なしではキーボード入力、引数なしでは対話形式（FILE?／OUTPUT?）もあります。
- 選択範囲はバイト単位で同一に流し、複数ファイルの見出し・末尾改行追加はありません（`-q`／`-v` なし）。追随表示 `-f`、接尾辞・長いオプションはありません。保持容量は TAIL 末尾形 9,216 バイト、HEAD 遅延形 5,120 バイトで、超えると致命的エラーで何も出しません。
- ファイル入出力は CFIO 経由（自分で読み込みます）。X1 のみです。
- 詳細：[programs/head.md](programs/head.md)、[programs/tail.md](programs/tail.md)

### SORT：行の並べ替え

- 行を並べ替える小さい sort です（2026-12-19 追加、共通本体 `src/filter.inc`）。`r sort` → `g 4000 [-rnufbc] [-o OUTPUT] FILE...` で、既定は行全体のバイト順、安定ソートです。`-r` 逆順、`-n` 数値キー（行頭整数）、`-u` キー重複除去、`-f` 大小無視、`-b` 先頭空白無視、`-c` 整列検査のみ。複数ファイルはまとめて並べ替えます。キー位置 `-k`／区切り `-t`／汎用数値 `-g` はありません。
- 最初に入力サイズ合計を取得し、小さい入力は RAM（行＋表で10,752バイト）、大きい入力は中間ファイル `.SORTTMP0`／`.SORTTMP1`（カレント FD／RD 直下、FD0: フォールバック）による外部マージで処理します（2026-12-26）。サイズ不明の入力（標準入力・キーボード・外来形式）も RAM 満杯時に移行します。外部方式は1行2,048バイト・128ランまで、確保失敗は `NO TMP`。`-c` は大入力でストリーミング検査。`-o` は入力を全部読んでから書くため入力名への上書きも安全で、FD／RD 通常ファイルは ALLOC ストリーミング宛先（CFIO 2,048バイト上限なし）です。
- ファイル入出力は CFIO 経由（自分で読み込みます）。X1 のみです。
- 詳細：[programs/sort.md](programs/sort.md)

### CAT／MORE／LESS：テキストファイル表示

- テキストファイルを「ただ表示する」3段です。CAT はフィルターで、`r cat` → `g 4000 FILE...` でファイルのバイト列をそのまま流します（見出し・表示変換・末尾改行追加なし）。`-` または引数なしは標準入力を GETLIN で1行ずつ読み（行内編集可、空行で終了）、TISH の `cat - > FILE.TXT` で小さいファイルが作れます。無いファイルは無言で飛ばし終了コード1です。`r more` は23行ずつ止まって SPACE（次画面）／ENTER（1行）／q（終了）、`r less` は SPACE／f・b・j／k・g／G・q で前後にページングし、`/`・`?`・n・N でパターン検索（大文字小文字区別、回り込み・NOT FOUND表示）もできます。MORE／LESS も `-` または引数なしは標準入力です（2026-12-26、`FILE?` プロンプト廃止。破壊的変更。`dir -v sg0: | more` の形で、ページキーはコンソールから読みます）。複数ファイルでは MORE が `==> NAME <==` 見出しを出します。
- MORE／LESS の表示規則：CRLF／LF／単独CRは1改行、TABは8桁展開、長い行は右端で折り返し、制御バイトは `^X`、0x80以上は1文字につき `?` 1つ（Shift_JISは `?` 1つ。日本語は MDV／KSCED で）。LESS は上限14,848バイト・1,024行まで読み込み（2026-12-29 B34で検索追加のため15,872から縮小。破壊的変更）、超えた分は `TRUNC` 表示で先頭のみです。
- ファイル入出力は CFIO 経由（各コマンドがディスク上の `.CFIO` を最初のファイル指定で読み込み、無ければ `NO CFIO` で戻ります。標準入力だけなら `.CFIO` 不要）。TOSD／FS1・CP/M・FAT12・Hu-BASIC が読めます。X1 のみです。
- 詳細：[programs/pager.md](programs/pager.md)

### MAN：マニュアルページの表示

- 個別文書（`docs/programs/`）を機上で man ページとして引くコマンドです（2026-12-19 追加）。`r man` → `g 4000 [1] NAME...` でページ表示（MORE と同じ SPACE／ENTER／q）、`-k KEYWORD` は索引検索（apropos）、`-f NAME` は索引1行（whatis）、`-w NAME` は所在表示、`-l FILE` は任意ファイルのページ表示、引数なしは `TOPIC?` 対話形式です。セクションは1だけ、トピック名の大小は不問、別名（CAT／MORE／LESS 等）も直接開けます。
- ページ実体はビルド時に `tools/mkmanpages` が全個別文書から生成する Shift_JIS テキスト（`<トピック先頭8文字>.1`＋別名コピー＋索引 `MANINDEX`）で、専用の man 盤4枚組（`images/man.d88`／`man2.d88`／`man3.d88`／`man4.d88`、起動可能）に分けて収録しています。無いページは所在盤を示します。日本語表示は JCON 環境で（無ければ半角グリフ化け、ASCII 骨格は読めます。MDV でも開けます）。
- ファイル入出力は CFIO 経由（自分で読み込みます）。X1 のみです。
- 詳細：[programs/man.md](programs/man.md)

### TVI：小さい vi 風スクリーンエディタ

- 素の X1 で動く単一バッファのモーダルエディタです。`r tvi` → `g 4000 [0|1] NAME`（ドライブは 0=FD、1=RAMDISK）で質問なしに開き、引数なしは対話形式（DRIVE?／FILE?）です。EMM・オーバーレイ・付随ファイルは不要で、ASCII テキスト専用（12,288 バイトまで、行長・行数の上限なし）です。
- NORMAL／INSERT／コマンド行の 3 モードで、`h l j k w b 0 $ gg G`、Ctrl-D／Ctrl-U、`i a A I o O x D C J r{文字} ~ dd yy p P u`、`ZZ`、`:w [name]`／`:q`／`:q!`／`:wq`／`:x`／`:e[!] name`、`/` 検索と `n` が使えます。数字カウントとビジュアルモードはありません。アンドゥは単一レベルの全体スナップショット方式です。
- 対応はネイティブ形式（TOSD 旧形式／FS1／RAMDISK）のみ。保存は空き区間予約→書き込み→目録確定の順で、失敗時に元のファイルは壊れません。読込みは LF／CRLF 両対応、保存は LF です。
- 詳細：[programs/tvi.md](programs/tvi.md)

### TISH：小さいシェル

- 素の X1 で動く小さいシェルです（旧 TSHELL、2026-12-16 改名。旧名エイリアスは fd.d88 のみ）。`r tish` → `g 4000` で対話形式（`ts> `、起動時に `.TSHRC` を実行）、`g 4000 SCRIPT` でスクリプト実行（82規約、最大128バイト・1行127文字。2026-12-26 縮小、破壊的変更）、`-V` はバナーのみです。EMM・Scheme は不要で、本体は常駐席 0xC600–0xDF7F へ自己再配置します（PATH 検索のフォールバックには PATHRUN ファイルが必要です）。
- 外部コマンド実行（引数・終了コード付き、ルートで無ければ PATH→LIBPATH 検索、無い場合は `NO EXEC NAME` で127）、`;`／`&&`／`||`、ブロック `{ }`、`while 条件 { }`／`loop { }`／`break`、ラベル＋`goto`、行末 `\` 継続行、リダイレクト `>`／`>>`／`<` と多段パイプ `|`（TMPDIR 中間ファイルへスプール、最大32KB、PATHRUN 経由解決のコマンドにも可。2026-12-26 公式人柱修正。席退避不可時は `REDIR: NO STASH`、入れ子は `REDIR: NESTED` で拒否）、組み込み `echo`／`set`／`VAR=value`／`drv`／`cd`／`pwd`／`exit`／`help`／`true`／`false`、環境変数4個（値16文字）と `$VAR`／`$?` 展開が使えます。`PATH`／`LIBPATH` はシステム共有状態です。引用符はありません。
- 子が常駐席を上書きするプログラム（SCED／KSCED／MCED 等）からは戻れません。X1 のみです。
- 詳細：[programs/tshell.md](programs/tshell.md)

### RMM／BLINK／KEYMON：常駐モジュール基盤

- キーボード入力待ちのポーリングで駆動される常駐モジュールの基盤です（ロードマップ104）。プールは ENSURE 需要で自動伸長するので事前初期化は不要です。`r rmm` → `g 4000` でディスパッチャを常駐させてから、`r blink` → `g 4000`、`r keymon` → `g 4000` のようにモジュールを登録します。引数形式は引数規約適合です。
- `RMM` は引数なしでインストール／再開、`g 4000 list` で登録一覧、`g 4000 stop` で停止します。停止中と未常駐時は従来挙動と同一です。再インストールしても登録表は保持されます。dd-mmap 台帳が生きている環境では本体は台帳常駐エントリ（低位ピン留め席）へ置かれ、既存プール本体は移行します（棚卸し B5、[programs/rmm.md](programs/rmm.md)）。
- `BLINK`（id 1）は行入力カーソルの点滅で、ロードマップ173の核内暫定単位から常駐モジュールへ移行しました。未インストール時は点滅しません。`g 4000 PERIOD`（半周期のポーリング回数、100〜20000、既定3000）で点滅タイミングを変更できます。スクロールで運ばれたブロックの残像は同列上方走査で消します（2026-12-17）。`KEYMON`（id 2）はサンプルで、ポーリング回数・キー押下回数を数え、Ctrl+T で画面右上の印をトグルします。どちらも `g 4000 off` で登録解除します。
- モジュール領域を解放する前に登録解除し、RMM 領域を解放する前に停止してください（プール形 `n f`／台帳形 `ddmap cleanup`→`del`）。X1 classic のみです。
- 詳細：[programs/rmm.md](programs/rmm.md)

### IME：ローマ字→半角カタカナ入力

- HOOKSV 導入後（プールは自動伸長）、`r ime` → `g 4000` で常駐し（HOOKSV 無しでは旧方式フォールバック）、ESC（Ctrl+ESCも同コード）でかなモードをトグルします。かなモードでは標準シェルの行入力でも KEYIN を使うプログラムでもローマ字が半角カタカナ（0xA1〜0xDF）になります。`g 4000 off` でフック解除、`g 4000 query` で状態表示です。引数規約適合です。
- HOOKSV の KEYIN 段（優先度100）／CONOUT 段（優先度40、JCON の 50 より下流で SJIS 第2バイトを横取りしない）として登録され、GETLIN は空いていれば単一所有します（JCON 所有時は段のみ登録し所有者を表示）。半角カタカナの表示（VRAM直書き）と行入力への取り込みが可能です。GETLIN 所有中は GTLEDIT の行内編集は使えず、ESC は消費されます。変換表は EMM 名前領域 `IMEDICT` へも書かれます（EMM無しでも変換は働きます）。X1 classic のみです。
- 詳細：[programs/ime.md](programs/ime.md)

### GRAMON／GRAMOFF：グラフィック面の表示切替

- グラフィック面（GRAM／GVRAM）は非表示がデフォルトで、ブート時に確立されます（ロードマップ86、GVRAM表示規約）。GRAM へ描画するプログラムは自分で表示を有効化し、標準シェルへ戻る前に非表示へ戻します（MDV／KSCED は開始で有効化・終了で非表示。K コマンド／KANJI は表示デモのため有効のまま残します）。
- `r gramon` → `g 4000` で表示、`r gramoff` → `g 4000` で非表示に戻します。引数は取りません。標準シェルへ戻った後も状態が残るのがこの2コマンドの目的です。GRAM 所有権層と協調します（2026-12-30、棚卸しB43）：GRAMOFF は KANJI 所有 `'N'` の面だけ解放して消し、他所有者は `GRAM HELD BY x` で拒否。GRAMON は格納系所有者 `'T'`／`'R'`／`'D'` の面を表示せず拒否し、表示系所有者は表示して `GRAM OWNER: x` を追加表示します。
- 詳細：[programs/gramon.md](programs/gramon.md)

### WIDTH：テキスト桁数／画面幅・行数の切替

- `r width` → `g 4000 80` で 80 桁（640×200）、`g 4000 40` で 40 桁（320×200）へ戻ります。`640`／`320` 引数も同じ切替です。`80x16` のように行数（25／16／12＝セル高8／12／16）も同時に切り替えられます（.GFXDRV 組み込みが必要）。引数なしは現在のサイズを `80x16` 形で表示し、引数形式は無言、`-V` はバナーです（ロードマップ232）。状態はコンソール層が保持し、標準シェル TMSH／TISH／TSCMSH で共通です。切替時は画面が消去されます。
- 実体は X1 のみで、他機種は定義済み失敗です。消費者追随は B23（2026-12-26）で完了：TMSH 行入力は 40／63 文字、エディタ・JCON・CALC 等のステータス行は最下行（24／15／11）へ追随します。
- 詳細：[programs/width.md](programs/width.md)

### RESCTL：リソース管理（i／n／z の外部コマンド版）

- 標準シェル TMSH の `i`（RAMDISK 裏付け）／`n`（常駐イメージ）／`z`（EMM プール名前層）と同じ管理を外部コマンド化したものです。TISH／TSCMSH からも同じに実行でき、`.tshrc` の常駐読み込み行にも通常の外部プログラムとして書けます。標準シェルの内蔵 `i`／`n`／`z` は残っています。
- `r resctl` → `g 4000 i 40` の形で使います（TISH では `resctl i 40`）。引数なしは i／n／z の現況要約（z 一覧には所有者別内訳 `OWN` 行付き）、一覧・現況表示以外は無言、`-V` はバナー、エラーは `RESCTL: ...` 1行＋終了コード1です。数値は16進です。
- 詳細：[programs/resctl.md](programs/resctl.md)

### RGCS：PCG／外字エディタ

- `r rgcs` → `g 4000` で外字フォント `GAIJI8`（区85〜94）を機上で編集します。引数は `[0|1] [NAME]`、生ダンプ（7,520バイト）の取り込みと `e` キーでの `RGCS.PCG` 書き出しで `tools/mkgaiji` と連携します。
- 詳細：[programs/rgcs.md](programs/rgcs.md)

### RGEDIT：RGCS エディタ群（第25話）

- `r rgedit` → `g 4000 map|scen|chip|se|music [NAME]` で VSHOOT のツールデータ `VSDATA`（1,648バイト固定、マップ／シナリオ／マップチップ／効果音／音楽の5セクション全部入り、仕様§2.20）を編集します。原作第25話の3エディタにマップチップ／効果音を足した5種です。`g 4000 new|show|test [NAME]` の引数形式（82規約、`new` は無言）と `-v` バナーがあります。fd.d88 に VSHOOT／SEDRV と同盤で、サンプル `VSDATA` 同梱です（収録のため M4／MACRO.M4 は cc2.d88 へ再配分）。
- 詳細：[programs/rgedit.md](programs/rgedit.md)

### CAPSUM／CAPDET：能力問い合わせ

- `r capsum` → `g 4000` で能力サマリ、`r capdet` → `g 4000` で詳細表を表示します。引数にID（0〜7）を渡すと1件だけ表示します。値は `YES`／`NO`／`UNKNOWN` の3値で、不明は無に丸めません。
- サマリと詳細表は独立ドライバで、表示機能のない構成では `CAPSUM` だけを入れることもできます。
- 詳細：[programs/capability.md](programs/capability.md)

### STDIOTST：標準入出力の切り替え

- stdio ライブラリ（ロードマップ103、`src/stdiolib.inc`）は HOOKSV へ優先度200で登録され（不在時はフォールバック自前パッチ、解除時の LIFO 違反はエラー11で拒否）、入力・出力を独立にコンソール／バッファ／カスタムハンドラへ切り替えます。リダイレクトの受け口で、シェル側意味論は TSCMSH の領分です。
- `r stdiotst` → `g 4000` でコンソール表示・捕捉・再生・供給・復帰確認を実行します。HOOKSV 導入後なら非 LIFO 解除で後続段が孤児化しないことも確認します。
- 詳細：[programs/stdio.md](programs/stdio.md)

### SYSTST：システムコール層の実証

- 核サービスは `RST 08H`＋番号バイトでも呼べます（ロードマップ247。IOCS 席は番号そのまま、シェルサービスは `40H`＋入口番号、ファイル層は `41H`–`48H`／`51H`／`52H`、ディスプレイ／グラフィック層は `60H`–`62H`／`70H`–`71H`（248・232）、PSG／PCG層は `80H`–`82H`／`90H`–`91H`（250）、`F0H` SYSCAP、`F1H` SYSVER＝8）。既存のアドレス表直呼びと共存し、標準シェルの `F` コマンドは番号形式へ移行済みです。
- `r systst` → `g 4000` で同値性・フック・ファイル層往復を実証し `SYSTST PASS` と表示します。RAMDISK を64ブロックで再初期化・整形するので従来内容は失われます。
- 詳細：[syscall.md](syscall.md)

### GWDRV／GWTST：GRAM 窓ドライバ

- GRAM を4KBページ×12に切り、ドライバ像内の窓バッファ越しに読み書きするモジュールです（ロードマップ192）。`r gwdrv` で `0x9000` プール席へ読み込み、利用プログラムがサービス表経由で呼びます。.SCMCORE／.CFIO／.EDIS と排他です。
- turbo 系では保存は非表示バンクで画面無干渉、素の X1 では表示バンク保存を明示有効化した場合のみ使えます。形はフラグで報告されます。
- `r gwdrv` → `r gwtst` → `g 4000` で6群の実証が走り `GWTST PASS` と表示します。GRAM の中身は破壊されます。
- 詳細：[programs/gwdrv.md](programs/gwdrv.md)

### RDGTST：GRAM 合成 RAMDISK の実証

- `i g 100` で GRAM 合成裏付けを初期化した後、`r rdgtst` → `g 4000` で合成状態、GRAM セグメントとセグメント B の境界ブロック往復、範囲外ブロック拒否を検証し `RDGTST PASS` と表示します。対象ブロックは破壊されるため、後で `i g 100` を再実行してください。
- 詳細：[programs/rdgtst.md](programs/rdgtst.md)

### RAYDEMO：bf16 レイトレーシング

- 原作第41話の精度を削った浮動小数点（実質 bf16）演算ライブラリ `src/bf16.inc` と、そのデモです。乗算は7ビット×7ビットの16KBテーブル、除算は逆数テーブル128バイト、平方根はテーブル256バイトで、表は `bf_init` が実行時に生成します。形式は HL に指数部（バイアス127）と符号＋小数部7ビットで、オーバーフローは飽和、アンダーフローはゼロへフラッシュします。原作の「符号込み7ビット」との差異（小数部7ビットを符号と分離）は個別文書に明記しています。
- `r raydemo` → `g 4000` で球2個と市松模様の床を 160×100 レイで描画します（ディスプレイ／グラフィック層 §13 経由、アナログパレット無し前提の8色ディザ。面が無ければテキスト陰影表示へ縮退）。キー待ちの後、面を非表示へ戻します。
- `g 4000 -t` で自己検証6群と実測1フレームを引数形式で実行し、結果1行（演算回数と RTC 秒数）と終了コード（失敗群数）を返します。証跡ブロックは 0xE680（`"RAYD"`）です。
- 詳細：[programs/raydemo.md](programs/raydemo.md)

### WICS／WICSC：整数インタープリタ／コンパイラ

- 原作第14話で主人公が X1 へ移植する WICS の互換サブセットです。行番号・16ビット整数のみ・`DIM`／`DIM8` ポインタ配列・REPEAT-UNTIL・PRMODE・USR 関数を持ち、WHILE-WEND は味付け追加です。詳細構文は再現側の再構成として言語仕様に明記しています。
- `r wics` → `g 4000` で対話形式（行番号編集、RUN／LIST／NEW／VLIST／LOAD／SAVE／BYE）、`g 4000 SAMPLE.WIC` でソースファイルを実行して戻ります（引数形式、バナーなし、終了コードつき）。`g 4000 -t` は自己検証です。
- 実行中は RST 28H 面（C＝機能番号 0〜27 → IOCS、§1.4）を X1 側に新設して設置し、終了時に旧ベクタへ復帰します。
- `r wicsc` → `g 4000 SAMPLE.WIC SAMPLE` でランタイム込み単体実行ファイルを生成します（文と1対1コード生成、最適化なし、同一ソース2回コンパイルでバイト一致）。`ASM` 文で機械語バイト列を埋め込めます。引数形式は無言で終了コードつき、`g 4000 -t` は自己検証です。ファイル入出力は並行オープン上限2（FUSE／FFLUSH 追加、2026-12-29 B36）。セルフコンパイル段3は WICS ソースのサブセットコンパイラ `src/WICSC3.WIC` として着手済みで、完全な自己再生成は空きセルです。
- WICS版ツール（CAT／WC／GREPのWICSソース変換、引数接口 ARGC／ARGCH／FOPENA／EXIT を追加）はソースが src/ にあります（WCAT.WIC／WWC.WIC／WGREP.WIC とも容量確保で盤からは外れています）。詳細：[programs/wics-tools.md](programs/wics-tools.md)
- 詳細：[programs/wics.md](programs/wics.md)、[programs/wicsc.md](programs/wicsc.md)、言語仕様は [lang-wics.md](lang-wics.md)

### GRAMSV／GRMTST：GRAM リソース管理層

- GRAM の所有・調停を行う薄いサービス層です（ロードマップ193）。状態取得・取得・初期化・解放・機能情報のみを持ち、描画はグラフィック層と将来のグラフィックドライバ（42）の領分です。`r gramsv` で `0x9000` プール席へ読み込み、サービス表経由で呼びます。GWDRV／.SCMCORE／.CFIO／.EDIS と排他ですが、所有状態はワークページに置かれるため GWDRV ロードで像が上書きされても（再ロード前提）残ります。
- `r gramsv` → `r grmtst` → `g 4000` で4群の実証が走り `GRMTST PASS` と表示します。GRAM の中身は破壊されます。
- 詳細：[programs/gramsv.md](programs/gramsv.md)

### HOOKSV／HOOKTST：フック管理者

- JP リソース（特定アドレスの JP 命令）の管理者です（仕様 §2.15、v2）。事前登録は KEYIN／CONOUT／cursor チェーン、GETLIN 単一所有、POLLVEC（RMM 所有の宣言済み）で、任意の JP 命令も登録できます。モジュール側常駐（RMM 型）。登録者は優先度付きチェーン（共有16段）へ入り、登録時に渡される「次」トランポリンで下流へ届きます。登録・解除は順序自由で、旧方式の解除順序違反による黙った孤児化を防ぎます。
- `r hooksv` → `g 4000` で導入（プールは ENSURE 需要で自動伸長）、`g 4000 LIST` で照会表示、`g 4000 STOP` で停止（登録保持）。IME／stdio／JCON は登録者として移行済みです。旧方式で自前パッチした層より先に導入してください。
- `r hooktst` → `g 4000` でダミー登録者による12群の実証が走り `HOOKTST PASS` と表示します。
- 詳細：[programs/hooksv.md](programs/hooksv.md)

### JCON／JCONTST：日本語コンソールドライバ

- HOOKSV の登録者として働く日本語コンソールドライバです（仕様 §2.16）。SJIS ペアを全角2セルで表示し（.MISAKI8 横倍角。漢字 ROM は当面不使用で、これは主人公構成とのズレです）、GETLIN 行入力で SKK 方式のかな漢字変換ができます。IME は吸収せずチェーンの下流として利用します。
- `r hooksv` → `g 4000` → `r jcon` → `g 4000` で導入、`g 4000 QUERY` で照会、`g 4000 OFF` で解除（照会・解除の前に毎回 `r jcon`）。HOOKSV が無い環境では導入を拒否し、GRAM 他所有時も所有者を表示して拒否します。導入中はプールと重なる像の `r` ロード（CC 等）と `l`／`i g` が `HOOK LIVE IN POOL: OFF/STOP FIRST` で明示拒否されます。
- フォント／辞書は共有 EMM 割当て `MDVFONT`／`GAIJI8`／`.KJDICT` を再利用し、無ければ JCON 自身が `.MISAKI8`／`GAIJI8`／`.KJDICT` ファイルから読み込みます（現ドライブ→FD0、`/SHARE/`→ルート→旧形式検索、2026-12-25 B13）。無ければ〓表示・かな確定のみに縮退します。IME 併用時の導入順序は HOOKSV→JCON→IME→JCON 再導入です（GETLIN は JCON が所有し、IME は変換段として登録されます。再導入は IME 本体解決のため）。
- `r jcontst` → `g 4000` で6群の実証が走り `JCONTST PASS` と表示します（引数 `SKK` で変換確定も検査）。
- 詳細：[programs/jcon.md](programs/jcon.md)

### HDDRV／HDDTST／HDFTST：SASI HDD ブロックドライバと HD0: ファイル層

- SASI ハードディスク（原作第128話 X1turbo SASI-IF の延長、I/O ページ 0x0E は再現側選定）のブロックデバイスドライバ層です（仕様 §2.17）。モジュール側常駐（RMM 型）で核は不変。256 バイトブロック読み書き（32 ビット版含む）と容量照会を提供し、CFIO `/DEV/HD0` 生ストリームに加え、2026-12-23 からファイル層消費者（ドライブ3＝`HD0:` FS2 ボリューム、総量65,535ブロック上限）が DIR/COPY/DEL/REN/FSUTIL/TOUCH、CFIO で使えます（SASI 本体埋込み、HDDRV 導入不要。PATH 検索・直接実行は空きセル）。ENV cwd セルは無く相対パスはルート相対です。
- エミュレータ側で `XMIL_HDD_IMAGE` にイメージ（配布像 `images/tapeos-hd.img`、または `tools/hddimg create`＋`tools/hddimg format` で作成）を接続し、`r hddrv` → `g 4000` で導入・プローブ、`g 4000 INFO` で容量表示です。デバイス無しでは `NO HDD` です。
- `r hddtst` → `g 4000` でドライバ層の実証が走り `HDDTST PASS` と表示します（末尾3ブロックはスクラッチとして壊れます）。`r hdftst` → `g 4000` でファイル層6群の実証が走り `HDFTST PASS` と表示します。
- 詳細：[programs/hddrv.md](programs/hddrv.md)

### MMLDRV／MMLTST：MML音楽ドライバ

- PSG 3チャンネルのMMLインタープリタ／スケジューラです（仕様 §2.18）。モジュール側常駐（RMM型）で核は不変、PSGアクセスはコアサービス層（§14.1）経由のみです。ティックは公称60Hzで、CTCが応答すればチャンネル0のIM 2割込み駆動、無ければ消費者がフレームペースで呼ぶポーリング駆動に落ちます（自動選択）。CTC確保中はチャンネル0とIM 2ベクタを排他所有し、`EI` は消費者の責任です。
- `r mmldrv` → `g 4000` で導入、`g 4000 PLAY` でデモ曲、`g 4000 INFO` で照会、`g 4000 STOP` で全停止＋CTC解放です。消費者接口は `src/mmllib.inc`（play／stop／tick／status／setmode／getmml）です。playは255文字以下のMMLをドライバのチャンネル別バッファへコピー保持し（呼び出し側の保持不要）、getmmlで停止・終了後も読み戻せます。256文字以上はポインタ形式です。文法には繰り返し括弧 `[ ... ]n`（合計n回、省略時2、入れ子深度4）があります。
- `r mmltst` → `g 4000` で8群の実証が走り `MMLTST PASS` と表示します。
- 詳細：[programs/mmldrv.md](programs/mmldrv.md)

### MATCH3：Match 3 tiles Unlimited

- マッチスリー系パズルです。12×10フィールドに重ねた2×2セルタイルを最大7枚のタワーへ取り、同じ柄3枚連続で消してスコア、連鎖ボーナスあり。ステージは解が存在する形で自動生成され、進むほど柄・枚数・重なりが増えます。
- PCG層とMMLドライバの最初の消費者です。タイル四分画は `PCG_DEF` で定義し、素のX1でもラスタ同期ライタでPCG表示になります（定義失敗時のみ内蔵グリフ＋色の代替表示）。GRAM取得時（所有者トークン `'3'`）は市松・枠・星屑・カーソル枠のグラフィック背景を描き、他所有者時は他所有者の面に触れずテキスト形式へ縮小します。MMLDRV常駐時はBGM＋効果音、無ければ無音です。
- `r match3` → `g 4000` で起動、`g 4000 TEST` で自己検証（`MATCH3 TEST PASS`、証拠0xE680「M3T1」）です。
- 詳細：[programs/match3.md](programs/match3.md)

### SEDRV／SETST：効果音ドライバ

- MML音楽ドライバとは別系統の効果音ドライバです（仕様 §2.19、原作第21話）。モジュール側常駐（RMM型）で核は不変、PSGアクセスはコアサービス層（§14.1）経由のみです。3声（チャンネルごとに1声）を持ち、基底チャンネル（既定2）から順に空き声へ割り当て、満杯なら最古の声を奪います（原作の後勝ちの多声形）。各声がチャンネルを奪ってティックごとに再主張する仲裁で BGM と共存します（効果音1声のときの推奨は BGM 2チャンネル＋効果音1チャンネル）。ティックはゲームループからの消費者ポーリングで、CTC駆動BGM中でも呼べます。
- `r sedrv` / `g 4000` で導入、`g 4000 PLAY` で全プリセット再生、`g 4000 INFO` で照会、`g 4000 STOP` で停止です。消費者接口は `src/selib.inc`（play／playp／stop／tick／status／setchan／stopvoice／statusvoice。play は割当てチャンネルを返します）で、プリセット6種（SHOOT／EXPLODE／PICKUP／HIT／JUMP／BEEP）とパラメータ指定（周期／スイープ／長さ／音量／ノイズ）の両方があります。SEDRV 不在時は全呼出しが定義済み失敗になり無音へ縮退できます。
- `r setst` → `g 4000` で7群の実証が走り `SETST PASS` と表示します（BGM共存・CTC群は MMLDRV 不在／CTC不在で証拠フラグ2の縮退）。fd.d88に収録（uni3.d88の空き1レコードに入らないため。.EPOOL も fd.d88 へ追加し、fd単独起動でも導入可能にしました）。
- 詳細：[programs/sedrv.md](programs/sedrv.md)

### GGTST：GGDRV ゲーム専用グラフィックライブラリの実証

- GGDRV（`src/ggdrv.inc`）はゲームが取り込む消費者側ライブラリで、PCGテキスト画面のダブルバッファ＋差分描画（原作第20話の構成）と表示リスト解釈（第8話形式）を提供します。常駐モジュールではなく、核・SYSVERは不変です。
- `r ggtst` → `g 4000` で面構成デモ、`g 4000 TEST` で自己検証（`GGTST TEST PASS`、証拠0xE680「GGT1」）です。fd.d88に収録（uni3.d88の空き1レコードに8レコードが入らないため）。
- 詳細：[programs/ggdrv.md](programs/ggdrv.md)

### VSHOOT：縦スクロールシューティング

- 原作第21話の縦シューティングの再現で、MATCH3 に続く2本目の展示ゲームです。描画20fps（3フレームで1描画）、自機は2ドット単位移動＋専用描画、敵座標は固定小数点（整数11ビット＋小数5ビット、GRAMアドレス形式合わせ）、効果音は3フレーム毎にパターンを進める簡易PSGドライバ形（SEDRV ティックをロジック1回に1回、多声割当て）です。面構成は第20話の320×200・左240×200ゲーム＋右80×200スコアで、GGDRV のダブルバッファ＋差分描画を使います。
- PCG字形は `PCG_DEF` で定義し、素のX1でもラスタ同期ライタでPCG表示になります（定義失敗時のみ内蔵グリフ＋色の代替表示）。SEDRV常駐時のみ効果音（発射／撃墜／被弾／レベルアップ）、無ければ無音です。敵3種・敵弾・残機3・スコア・レベル制は再現側の味付けです。
- ツールデータ `VSDATA`（第25話、RGEDIT で編集、仕様§2.20）が FD0／RD0 にあれば読み込み、マップ背景スクロール・シナリオ出現（終了後は乱数出現へ復帰）・チップPCG定義試行・効果音パラメータ再生・MMLDRV常駐時のBGMループに使います。無ければ従来動作です。画面右に `DATA:`／`MML:` 状態を表示します。
- `r vshoot` → `g 4000` で起動（SPACE開始、矢印／HJKL移動、SPACE発射、M消音、Q終了）、`g 4000 TEST` で自己検証11群（`VSHOOT TEST PASS`、証拠0xE680「VST1」）、`g 4000 AUTO` でスクリプト再生デモです。背景と弾はGRAM取得時にグラフィック描画（背景マップは2ドット／ステップのドット単位スムーズスクロール。2026-12-30、棚卸しB43）、他所有者時はテキスト形式へ縮小します。fd.d88に収録（SEDRV／MMLDRV／VSDATA と同じ盤で、効果音も BGM も1枚完結）。
- 詳細：[programs/vshoot.md](programs/vshoot.md)

### CALC：表計算

- `r calc` → `g 4000` で起動します。`g 4000 SAMPLE` のようにシート名を引数で渡すと、起動直後にそのシートを読み込んで開きます（ロードマップ125、186 で着地）。40×25画面、A〜Z×1〜99、1,124セル、BCD 10桁です。数式は `=` で始める中置式と、`(` で始める S 式（内蔵の専用評価器。SCMCORE ではありません）があります。**空セルへの参照は 0 として扱います。**カーソルのある列見出し・行番号は赤で強調されます。`/` メニューには `M`（入力確定後のカーソル移動方向。N／U／D／L／R、既定は R）があり、CSV 書き出しでは文字列フィールドが常に `"` で囲まれます。キー操作は Tab 確定（常に右へ移動）、ROLL UP／DOWN のページ移動、Ctrl+A 行頭、Ctrl+G 最終データ行に対応します（ロードマップ205）。セル参照は `$A$1` のような `$` 付きの形も受け付けます（値は `$` 無しと同じです。ロードマップ207）。ボタンには `>ラベル S式` と書くラベル付きの形があり、グリッドにはラベルだけが見え、実行されるのは S 式の部分だけです（ロードマップ206）。`/` `G` でセルをコピーし `/` `P` で貼り付けると、式の相対参照がずれの分だけずらされ、`$` の付いた軸は固定されます（数値・ラベル・ボタンはそのまま貼られます。ロードマップ208）。名前付きセル（`&名前 式` で定義、`&名前` で参照、`(CELL 列 行)`／`(COL 参照)`／`(ROW 参照)`）は本体の機能で、モジュール無しでも使えます（ロードマップ209／239）。`/` `W` で列幅（ピッチ 4〜20、列ごとに混在可）、`/` `F` でセルの寄せ（L／C／R／A）と前景色（0〜7）と反転（`V` で切替。前景色が背景色になります。2026-12-22、棚卸しB38）を設定できます（ロードマップ211。設定 UI は同梱モジュール `.EXCLAY` が担当し変更時に自動読込、描画は本体側なので設定後はモジュール無しでも表示されます。レイアウトと名前付きセルは CALC2 形式でファイルへ保存され、拡張情報の無いシートは従来の CALC1 で保存されます。ロードマップ212。貼り付けの参照ずらしと `/` `M` 設定プロンプト、入力中の Ctrl+Y セル指定（矢印キーで選んだセルの参照を入力欄へ挿入、ESC で中止、ファイル名プロンプトでは無効）も `.EXCLAY` が担当し、使えない場合は原文貼り付け／`NO EXCLAY` に縮小します。ロードマップ213）。入力欄の行内編集（←→カーソル移動・途中挿入・BS／Ctrl+D 削除・HOME／Ctrl+E／Ctrl+U、カーソル位置に `_` 表示）は本体機能です（ロードマップ253）。`/` `X` で拡張モジュールを読み込めます：同梱の `.EXCALC` は MIN／MAX、CSV 入出力、ボタンの GRAPH／LOADCSV／LOADIF／SEQ 形式を、`.EXCSFX` はボタンの副作用系特殊形式（GOTO／SET／SETF／STORE／MERGE／INSROW／DELROW、ボタン文脈限定）を提供します（ロードマップ210／211。`.EXCSFX` とボタンの形式は需要時の自動読込が無いので、CALCCFG の自動読み込みリストへ登録するか `/` `X` で一度読み込みます）。窓には同時に 1 つだけ常駐しますが、EMM プールがある環境では一度読み込んだモジュール（id 1〜5）が保持され、必要に応じて自動で差し替えられるため同時使用できます。EMM が無ければ従来どおり差し替え運用で、モジュール無しでも本体は完結します（ロードマップ224／225／240）。
- **FS1 ディスクへの保存・読込みができます**（ロードマップ110 TOSW で核サービス経由に置換。EXCALC の CSV 書き出しと EXCSFX の STORE も同様です。空き媒体への保存は FS1 整形。旧核（サービス表 v3 以前）では全ファイル操作が失敗します）。`/` `D` のドライブ切替は、初期化されていない RAMDISK へは切り替わらず `ERROR` と表示されます。
- 詳細：[programs/calc.md](programs/calc.md)

### CALCCFG：CALC の設定

- `r calccfg` → `g 4000` で起動します。CALC の挙動（キー読み替え、入力後の移動方向の初期値、開始セル、見出し／メニューの色、列の表示幅、終了確認）を編集し、設定ファイル `.CALC.CFG` へ保存します。CALC は起動時にこのファイルを読み、登録された拡張モジュールを自動で読み込みます。ファイルが無い／壊れている場合は内蔵の既定値で起動します。`g 4000 名前` で編集対象のファイル名を指定でき、`g 4000 -add モジュール`／`-remove モジュール`／`-list` で自動読み込みリストだけを引数形式で編集できます（ロードマップ204）。
- 詳細：[programs/calccfg.md](programs/calccfg.md)

### Hu-BASIC 形式層（ロードマップ56）

- プログラムではなく、X1 Hu-BASIC 2D 形式の読み書き層です。FDIR／FCOPY／FNEW から使われます。YAHBI（言語の実行側）とは別層です。
- 詳細は [programs/tinybasic.md](programs/tinybasic.md) ではなく、仕様書の該当節と [programs/yahbi.md](programs/yahbi.md) の関連節を参照してください。

## 第5部：デモ・診断・ブート系

| 項目 | 用途 | 起動 | 詳細 |
|---|---|---|---|
| TAPEDMO | テープデモ | テープから 0x8000 へ | [programs/diagnostics.md](programs/diagnostics.md) |
| FDDEMO | FD デモ（保存・読込の往復用） | テープから持ち込み、`w` で FD 保存→`r`→`g 8000` | [programs/diagnostics.md](programs/diagnostics.md) |
| DEMO1 | EDAS 用サンプルソース | EDAS に打ち込み→`B DEMO1` でアセンブル→`r demo1`→`g 8000` | [programs/diagnostics.md](programs/diagnostics.md) |
| EXTDEMO | 拡張 IOCS デモ | `r extdemo` → `n s extdemo 8000 29` → `g extdemo`（プールは `n s` で自動伸長） | [programs/diagnostics.md](programs/diagnostics.md) |
| EXTTEST | 拡張 IOCS テスト | `r exttest` → `g 4000` | [programs/diagnostics.md](programs/diagnostics.md) |
| FNTTST／GRAMTST | フォント／GRAM の切り分け診断 | IPLロード型（起動手順は未確認） | [programs/diagnostics.md](programs/diagnostics.md) |
| TPDIAG／TPDIAG2 | テープ診断 | IPLロード型（起動手順は未確認） | [programs/diagnostics.md](programs/diagnostics.md) |
| DBGDEMO | デバッグスタブ検証用ターゲット | 0x8000 ロード | [programs/diagnostics.md](programs/diagnostics.md) |
| BOOT／BOOTSTUB | ブートと2段階ブートのスタブ | ブートイメージ | [programs/diagnostics.md](programs/diagnostics.md) |
| TOSBODY | 標準シェル本体イメージ（ディスク上の名前） | 直接実行しません | [programs/diagnostics.md](programs/diagnostics.md) |

- EXTDEMO について、ユーザーから「動かない」との報告がありましたが、**解決しました（2026-12-09）：手順の誤解と判明し、EXTDEMO は動作しています**。なお EXTDEMO／EXTTEST は `ext-iocs/build/dev.d88` にしか収録されておらず、tapeos の build.sh のディスクや公開イメージには入っていません。
- DBGDMEO と綴る資料がありますが、実名は **DBGDEMO** です。

## 付録A：ホストツール

ディスクイメージを作る側の道具です。TapeOS 上で動くものではありません。詳しくは [make-your-own-disk.md](make-your-own-disk.md) と [tech/tech-08-tools.md](tech/tech-08-tools.md) を参照してください。

| ツール | 用途 |
|---|---|
| putfiles | ディスクイメージへファイルを入れる（`--fs1` で FS1 形式。`--append` で後から追加） |
| mkd88 | 空の .d88 イメージを作る |
| mkcmt | .cmt テープイメージを作る |
| mkfont | 美咲フォント BDF から MISAKI8 フォントファイルを作る |
| putfont | フォントファイルをディスクイメージへ入れる |
| mkreloc | 標準シェル本体から TOSR（自己再配置）イメージを作る |
| harness | ヘッドレスでエミュレータを動かす検証用ハーネス |
| wavclean | テープ音声の整形 |
| ppm2png | ハーネスの画面出力（PPM）を PNG に変換する |

## 付録B：収録ディスク一覧

同梱 `.d88` 全盤の用途・形式・収録物は
[盤毎概要](disk-overview.md)、コマンドやシステム要素から
収録盤を引く場合は [逆引き目次](disk-reverse-index.md) を
参照してください。どちらも実イメージ走査で生成するため、
本書に手書きの一覧は置きません。


## 付録C：検証メモ（既知の食い違い・未確認事項）

本書の執筆過程で見つかった、既存文書や仕様書との食い違いと、未確認の事項です。コードは直していません。

1. **K コマンドの扱い：** 既存文書は X1 前提で「`K` は KANJI プログラムへ移行」と書いていますが、MZ-80B／MZ-80K／PC-8801 では `K` は今も標準シェル組み込みです。
2. **C・N・X・T／S／A の機種限定：** `C` は X1 のみ、`N`・`X` は X1 標準ビルドのみ（4800版にはありません）、`T`／`S`／`A` は PC-8801 にはありません。既存文書は全機種で使える書き方になっていました。
3. **I コマンドの上限：** X1 classic EMM 裏付けの 64KB 制限は 2026-12-17 に撤廃済みです（256 ブロック超は RDBIG エクステント、novel64 のみクランプ）。MZ-80B＝96、MZ-80K＝80、PC-8801＝68が上限です。通常形式で「EMM が必要」は X1 のみ正しく、MZ／PC-8801 の RAMDISK は実 RAM 裏付けです。X1 では `i m`（メインメモリプール）と `i g`（GRAM 48KB＋プール領域 16KB 合成）も使えます。
4. **CALC の空セル参照：** 仕様書側の文書に「空セルの参照も #ERR」とありますが誤りで、ソースでは BCD 0 を返して正常復帰します。本書と CALC ガイドの「0扱い」が正しいです。
5. **X1 のバージョン文字列：** X1 の `V` 表示は `TAPEOS M5` のままで、MZ の `M7S5` と食い違って見えます。意図的なものか、更新漏れかは未確認です。
6. **EDAS の B サフィックス2進数：** 解決しました（2026-12-28。`1010B`＝10 として解釈します。従来は B を 16 進数字として収集して `BAD NUMBER` になっていました）。
7. **PRT のサイズ：** 解決しました（2026-12-11、ロードマップ172の文書追随で prt.md のサイズを現行ビルド値 1,952／1,869バイトに同期。それ以前は文書値 1,845／1,764バイトとビルド値に差がありました）。
8. **MDB→MDV の改名：** 解決しました（2026-12-13、ロードマップ74で実施済み。起動コマンドは `r mdv` です）。
9. **RDBG と RDXP/1：** RDXP/1 は RDBG の仕様書ではありません。混同に注意してください。
10. **FDDIAG の実行方法：** 解決しました（2026-12-25、棚卸しB42。`org 02000h` の IPL ロード型診断で、build.sh が `build/fddiag.bin` まで組み立て、`tools/mkd88` でブートイメージ化して直接ブートします。手順は [programs/fddiag.md](programs/fddiag.md)）。
11. **HELP 文面の照合：** 解決しました（2026-12-25、棚卸しB42。現行 TMSH のディスパッチと行単位で照合し、欠けていた `J`（G の別名）・`Z`（プール）・`PIN`／`UNPIN` を HELP 文面へ追加しました）。
12. **EXTDEMO「動かない」報告：** 解決しました（2026-12-09、手順の誤解と判明。EXTDEMO は動作しています。第5部参照）。
13. **EDAS の既知バグ3件：** 解決しました。EQU 式のシンボル参照破壊と IM 命令の第2バイト化けは修正済み（2026-12-15）で、`LD (nn),HL` の ED 63 形式はバグではなく仕様差として維持しています（第5部 EDAS の項）。
14. **DISASM のラベラ弱点：** 解決しました（2026-12-27、棚卸し B24。データ参照もラベル化します。データ表中のポインタは DB のままです）。
15. **MCED の残り容量：** EMM 無しフォールバック追加で 9,911 バイトとなり、上限の目安まで残り 329 バイトです。
16. **SCC 出力の起動手順：** ロードマップ123で言語仕様書に記載しました（`r 名前` → `g 8000 引数…`、`run 名前` は引数なし）。
17. **孤立ファイル `cmd_media_x1.inc`：** 解決しました（2026-12-25、棚卸しB42。どのターゲットからもインクルードされていない旧版の残骸だったため削除しました。現行の実体は `cmd_media.inc` です）。
18. **TSCM の扱い：** 解決しました（単体版・組み込み版とも実装・公開済みです。本書の旧「計画中・未実施」表記は2026-12-25、棚卸しB42で修正しました）。
## デバイス記述子（2026-12-17）

共通規約の正本は [ファイル指定規約](file-specification.md) です。
以下は現行実装の対象範囲と制限の記録であり、規約との差は
後続項目で解消します。

対象コマンド（CAT／MORE／LESS、GREP、WC、SED、AWK、HEAD、TAIL、SORT、MAN、TOUCH、DIR、COPY、REN、DEL、FSUTIL、TAR、RCS、DIFF、PATCH、SAR、NEWFILE、MDV、TVI、SCED、MCED、EDAS、NEWASM、TLINK、TMAKE、CC、CPP）のファイル／ディレクトリ指定は `FD0:/BIN/FOO`、`RD0:/BIN/FOO` のデバイス記述子形式を受け付けます。接頭辞がドライブを決定します。接頭辞が無い指定は現在のドライブのカレントディレクトリ相対です。FS2 では階層パスと16文字までのコンポーネント名が使えます。FS0／旧形式では `FD0:/FOO` のようなルート表記までで、階層指定は拒否されます。`RD1:`（X1 classic の第2 RAMDISK ユニット）も受け付けます。`FD1:` など未対応の記述子はエラーになります。`HD0:` はファイル層のパス解決（`HD0:/FOO` 形式、FS2 ボリューム）に対応します（DIR/COPY/DEL/REN/FSUTIL/TOUCH と CFIO 経由のフィルター系。エディタ・NEWASM・RCS・SAR・TAR 等の自前接頭辞解析は定義済み拒否）。`LO0:` は CFIO の生デバイス（§3.7.7）に加え、2026-12-25 からファイル層のパス解決（`LO0:/FOO` 形式、束縛区間上の FS2 ボリューム、ドライブ4）に対応します（DIR/COPY/DEL/REN/FSUTIL/TOUCH/DIFF/PATCH と CFIO 経由のフィルター系。整形は `FSUTIL 4 FORMAT FS2`。ENV cwd・PATH 検索・直接実行は空きセル）。

引数バッファは64バイトのため、長い記述子を複数並べると入り切らないことがあります。その場合は `FSUTIL cd FD0:/SAMPLE` のようにカレントディレクトリを移して短い相対名で指定してください。

DIR でディレクトリ配下を一覧する場合は `DIR FD0:/SAMPLE/` のように末尾スラッシュを付けてください。末尾スラッシュ無しの `DIR FD0:/SAMPLE` は SAMPLE 自体1件の表示です。COPY はコピー元／コピー先に `FD0:/BIN`、`RD0:/LIB`、`FD0:`（そのドライブのカレントディレクトリ）、`FD0:/`（ルート）のディレクトリ記述子も受け付けます。

未対応・制限：KSCED、WICS／TinyBASIC／SmallC系の言語側ファイル指定、シェル内蔵コマンド（F は ENUM 一覧のみ）、RESCTL／MON、OBASE／COBASE、CALC／SCALC、PRT 等は階層パスの対象外です（両形式ともルート10文字まで）。TSCM／TISH／TSCMSH／FILER.SCM／INIT は副機能により階層対応とルート制限が混在します。FCOPY／CALCCFG は TOSD 側ルート10文字で FS2 に対応します（2026-12-20）。CC／CPP は2026-12-22に階層パス・16文字名へ、2026-12-26（棚卸し B15）に `RD1:` へ対応しました（`/DEV/*`・セグメント記述子は明示拒否）。TISH の `drv` は同日に記述子形式（`drv FD0:`／`drv RD0:`）へ統一し、旧 `drv 0`／`drv 1` は明示エラーになりました。区切りは `/` のみで、`\` は明示エラーです（外来形式ラッパーは除く）。CFIO の名前全体63文字上限を超える指定は明示エラーです（従来の無言切り捨てを廃止）。全プログラムの棚卸しマトリクスと空きセルは [file-specification.md](file-specification.md)、形式対応分類は [fs1-compatibility.md](fs1-compatibility.md) を参照してください。WICS系は CFIO ローダーの FS2 対応のみ入っています。
