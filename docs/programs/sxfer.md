# SXFER シリアル・ファイル転送

XMODEM／YMODEM／ZMODEM／Kermit の4プロトコルで、シリアル線
（`/DEV/SE`、IOCS SIN／SOUT／SPOLL、9600bps 8N1）越しに
ファイルを送受信します。2026-12-25 ユーザー依頼
（「ほな全部くれ」）。原作に明示は無く、再現側の味付けです。
ddmap.d88 に収録（DTERM／DEVCTRL／`.SEROVL` と同席）。X1 専用。

## 使い方

```
SXFER [-v] send xmodem [-k] FILE
SXFER [-v] recv xmodem FILE
SXFER [-v] send ymodem|zmodem|kermit FILE...
SXFER [-v] recv ymodem|zmodem|kermit
SXFER -h | -V
```

- 引数形式は成功時無言（`-v` で進捗をコンソールへ表示。
  線へは出しません）。終了コード 0／1。
- 外側の用意は [シリアル／PTY 外部ターミナル手順](../serial-pty-terminal.md)
  と同じです（実機は RS-232C、エミュレータは `XMIL_SERIAL` の
  PTY へ相手側ターミナル／転送ソフトを繋ぐ）。相手側は
  9600bps 8N1・フロー制御なしで合わせてください。
- 受信ファイル名（YMODEM／ZMODEM／Kermit）は相手の通知から
  決まります。パス部分は落とし、16 文字までで切ります。
- DTERM でログイン中のセッションから使う場合は、相手側で
  受信／送信コマンドを実行してから Ctrl-] のエスケープ
  プロンプトで `sxfer send|recv ...` と実行します。終了後は
  自動で端末へ戻ります（[DTERM 個別文書](dterm.md)、
  [接続手順](../serial-pty-terminal.md)）。

## プロトコル別の範囲

| | 送信 | 受信 | 備考 |
|---|---|---|---|
| XMODEM | ○ | ○ | チェックサム／CRC-16 両対応（受信は CRC 優先、応答が無ければチェックサムへ落とす）、128B／1K（`-k`）。ファイルサイズ通知が無いため、末尾のパディング（1Ah）は残ります |
| YMODEM | ○ | ○ | バッチ（複数ファイル）、ブロック0で名前＋サイズ通知、データは 1K／128B、EOT 二段。受信はサイズで切り詰めます |
| ZMODEM | ○ | ○ | ZRINIT／ZFILE／ZDATA／ZEOF／ZFIN、HEX ヘッダ送信、HEX／BIN／BIN32 ヘッダ受信、CRC-16／CRC-32 サブパケット受信。送信は ZCRCW で1サブパケットごとに ZACK を待つ形（ストリーミング送信は空きセル）。誤り時は ZRPOS でセッション内の再開（相手が ZRPOS を返せばその位置から送り直す） |
| Kermit | ○ | ○ | S／F／D／Z／B、チェックサム型1、制御文字クォート（`#`）、最大94バイト・パケット、複数ファイル。8ビット・クォート（`&`）とロングパケット、再送回数（repeat count）は空きセル（線は 8N1 クリーン前提） |

## 空きセル

- ZMODEM のストリーミング送信（ZCRCG 連送）、セッションを
  跨いだ再開（受信側は stdio の追記モードが無いため既存
  ファイルへの追記ができず、常に新規作成）、ZSINIT／
  ZCOMMAND、ボーレート変更（9600 固定）。
- Kermit の CRC 型3、ロングパケット、属性パケット（A）。
- XMODEM のサイズ通知（YMODEM で代替）。
- 実機未検証（xmil とホスト側ピア検証まで）。
